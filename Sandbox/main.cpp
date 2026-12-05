#include "Components.hpp"
#include "DeviceStreamingStrategy.hpp"
#include "MyInput.hpp"
#include "MyWindow.hpp"
#include "RenderData.hpp"
#include "RenderMediator.hpp"
#include "SceneQuery.hpp"

#include <Clock.hpp>
#include <EventDispatcher.hpp>
#include <Events/WindowEvents.hpp>
#include <GLFW/glfw3.h>
#include <Log.hpp>
#include <PerspectiveCamera.hpp>
#include <RenderPacket.hpp>
#include <RenderSystem.hpp>
#include <Scene.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include "LinearResourceRepository.hpp"

#include <glm/ext/matrix_transform.hpp>
#include <glm/gtx/component_wise.hpp>
#include <memory>

using namespace Lithe;

#define TINYGLTF_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../Editor/tiny_gltf.h"

#include <vector>

std::string err, warn;

MeshID loadScene(const std::string& path, IResourceRepository& repo) {
	tinygltf::TinyGLTF loader;

	tinygltf::Model model;

	loader.LoadASCIIFromFile(&model, &err, &warn, path);

	for (auto const& img : model.images) {
		TextureData td;
		td.name	  = img.uri;
		td.width  = static_cast<uint32_t>(img.width);
		td.height = static_cast<uint32_t>(img.height);
		td.pixels = img.image; // RGBA8 by default via tinygltf
		repo.addTexture(td);
	}

	for (auto const& mat : model.materials) {
		MaterialData md;
		md.name = mat.name;

		// Base color factor
		auto const& pbr = mat.pbrMetallicRoughness;

		md.color = glm::vec4(
			(float) pbr.baseColorFactor[0], (float) pbr.baseColorFactor[1], (float) pbr.baseColorFactor[2], 1.0f
		);
		if (pbr.baseColorFactor.size() == 4)
			md.color.a = (float) pbr.baseColorFactor[3];

		md.diffuseTextureID	  = {0};
		md.specularTextureID  = {0};
		md.normalTextureID	  = {0};
		md.roughnessTextureID = {0};

		if (pbr.baseColorTexture.index >= 0) {
			auto  item	= model.textures[pbr.baseColorTexture.index];
			auto& image = model.images[item.source];
			md.name		= mat.name;
			// md.diffuseTextureID = {repo.getTexture(image.uri).value()};
		}

		if (pbr.metallicRoughnessTexture.index >= 0) {
			auto  item	= model.textures[pbr.metallicRoughnessTexture.index];
			auto& image = model.images[item.source];
			// md.specularTextureID = TextureID{0}; //{repo.getTexture(image.uri).value()};
		}

		if (mat.normalTexture.index >= 0) {
			auto  item	= model.textures[mat.normalTexture.index];
			auto& image = model.images[item.source];
			// md.normalTextureID = 0; //{repo.getTexture(image.uri).value()};
		}

		if (pbr.metallicRoughnessTexture.index >= 0) {
			auto  item	= model.textures[pbr.metallicRoughnessTexture.index];
			auto& image = model.images[item.source];
			// md.roughnessTextureID = 0; //{repo.getTexture(image.uri).value()};
		}
		repo.addMaterial(md);
	}

	MeshData md;
	md.name = path;
	std::vector<Submesh> submeshes;

	glm::vec3 bmin(100);
	glm::vec3 bmax(-100);

	for (auto const& mesh : model.meshes) {

		for (auto const& prim : mesh.primitives) {
			auto const& posAcc	= model.accessors[prim.attributes.find("POSITION")->second];
			auto const& posView = model.bufferViews[posAcc.bufferView];
			auto const& posBuf	= model.buffers[posView.buffer];

			auto const* pos = reinterpret_cast<const float*>(&posBuf.data[posView.byteOffset + posAcc.byteOffset]);

			bmin = glm::min(bmin, {posAcc.minValues[0], posAcc.minValues[1], posAcc.minValues[2]});
			bmax = glm::max(bmax, {posAcc.maxValues[0], posAcc.maxValues[1], posAcc.maxValues[2]});

			// glm::vec3 extent = bmax - bmin;
			// float	  scale	 = 2.0f / glm::compMax(extent); // largest axis becomes 2 units
			// glm::vec3 center = (bmin + bmax) * 0.5f;

			const float* nor = nullptr;
			if (prim.attributes.count("NORMAL")) {
				auto const& acc	 = model.accessors[prim.attributes.find("NORMAL")->second];
				auto const& view = model.bufferViews[acc.bufferView];
				auto const& buf	 = model.buffers[view.buffer];
				nor				 = reinterpret_cast<const float*>(&buf.data[view.byteOffset + acc.byteOffset]);
			}

			const float* uv = nullptr;
			if (prim.attributes.count("TEXCOORD_0")) {
				auto const& acc	 = model.accessors[prim.attributes.find("TEXCOORD_0")->second];
				auto const& view = model.bufferViews[acc.bufferView];
				auto const& buf	 = model.buffers[view.buffer];
				uv				 = reinterpret_cast<const float*>(&buf.data[view.byteOffset + acc.byteOffset]);
			}

			size_t base = md.positions.size();

			for (size_t i = 0; i < posAcc.count; ++i) {
				glm::vec3 p(pos[i * 3 + 0], pos[i * 3 + 1], pos[i * 3 + 2]);
				// p = (p - center) * scale;
				md.positions.emplace_back(p);

				if (nor)
					md.normals.emplace_back(nor[i * 3 + 0], nor[i * 3 + 1], nor[i * 3 + 2]);
				if (uv)
					md.uvs.emplace_back(uv[i * 2 + 0], uv[i * 2 + 1]);
				else
					md.uvs.emplace_back(0.0f);
			}

			if (prim.indices >= 0) {
				auto const& acc	 = model.accessors[prim.indices];
				auto const& view = model.bufferViews[acc.bufferView];
				auto const& buf	 = model.buffers[view.buffer];
				auto const* data = &buf.data[view.byteOffset + acc.byteOffset];

				for (size_t i = 0; i < acc.count; ++i) {
					uint32_t idx;
					if (acc.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT)
						idx = ((uint16_t*) data)[i];
					else if (acc.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE)
						idx = ((uint8_t*) data)[i];
					else
						idx = ((uint32_t*) data)[i];

					md.indices.push_back(base + idx);
				}
			}

			Submesh sm;
			sm.positions = std::span {md.positions.begin() + base, posAcc.count};
			sm.indices =
				std::span {md.indices.begin() + base, static_cast<std::size_t>(model.accessors[prim.indices].count)};
			sm.normals	 = std::span {md.normals.begin() + base, posAcc.count};
			sm.uvs		 = std::span {md.uvs.begin() + base, posAcc.count};
			sm.cullMode	 = CullMode::BACK;
			// sm.materialID = repo.getMaterial(model.materials[prim.material].name).value();
			sm.primitive = Primitive::TRIANGLE;

			submeshes.push_back(sm);
		}
	}

	md.bounds = {.min = bmin, .max = bmax};

	LT_LOG_TRACE("min ({}, {}, {})", bmin.x, bmin.y, bmin.z);
	LT_LOG_TRACE("max ({}, {}, {})", bmax.x, bmax.y, bmax.z);

	return *repo.addMesh(md, submeshes);
}

int main() {
	LT_LOG_TRACE("Hello World");

	EventDispatcher dispatcher;
	MyWindow		w;
	if (not w.init(dispatcher, 720, 480, "Window")) {
		LT_LOG_CRITICAL("Could not init window");
		return 1;
	}
	MyInput input(dispatcher, w.glfwHandle());

	using Extension = const char*;

	uint32_t	 glfwExtensionCount = 0;
	const char** glfwExts			= glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

	std::vector<Extension> glfwExtensions(glfwExts, glfwExts + glfwExtensionCount);
#if defined(GLFW_EXPOSE_NATIVE_X11)
	glfwExtensions.push_back("VK_KHR_xlib_surface");
#elif defined(GLFW_EXPOSE_NATIVE_WAYLAND)
	glfwExtensions.push_back("VK_KHR_wayland_surface");
#endif

	bool running = true;

	dispatcher.on<WindowEvents::WindowClosedEvent>([&running](auto&& e) {
		running = false;
		return true;
	});

	// clang-format off
	LinearResourceRepository repo;

	auto cube = loadScene("/home/vullnet/dev/Lithe/Lithe/assets/scenes/cube/scene.gltf", repo);

	auto defaultTexture = repo.addTexture({
		.width = 1, .height = 1, .pixels = {255, 255, 255, 255}
	});

	// clang-format on

	// auto cod = loadScene("/home/vullnet/dev/Lithe/Lithe/assets/scenes/cod/scene.gltf", repo);

	// repo.getMesh(cube).transform = glm::scale(glm::mat4(1.0f), glm::vec3(0.5));

	RenderSystem system;
	if (not system.init(w, {glfwExtensions.begin(), glfwExtensions.end()})) {
		LT_LOG_CRITICAL("Could not init renderer");
		return 1;
	}

	Scene scene;
	scene.setCamera(std::make_unique<PerspectiveCamera>(dispatcher, glm::vec3(0, 0, 10), glm::vec3(0.0f)));

	{
		// std::mt19937						  rng(std::random_device {}());
		// std::uniform_real_distribution<float> posDist(-20.0f, 20.0f);
		// std::uniform_real_distribution<float> zDist(0.0f, 10.0f);
		// std::uniform_int_distribution<int>	  meshChoice(0, 1);
		//	for (int i = 0; i < 100; ++i) {
		//		auto	  entity = scene.createEntity();
		//		glm::vec3 position(posDist(rng), posDist(rng), zDist(rng));
		//		scene.emplace<TransformComponent>(
		//			entity, glm::scale(glm::translate(glm::mat4(1.0f), position), glm::vec3 {zDist(rng) / 100})
		//		);
		//		scene.emplace<RenderComponent>(entity, true);
		//		scene.emplace<StaticComponent>(entity, true);
		//		scene.emplace<MeshComponent>(entity, meshChoice(rng) == 0 ? cube : cube2);
		//	}
	}

	auto entity = scene.createEntity();
	scene.emplace<RenderComponent>(entity, true);
	scene.emplace<StaticComponent>(entity, true);
	scene.emplace<MeshComponent>(entity, cube);

	auto light = scene.createEntity();
	scene.emplace<StaticComponent>(light, true);
	scene.emplace<RenderComponent>(light, true);
	scene.emplace<LightComponent>(light, glm::vec3 {5, 0, 0}, glm::vec4 {0.4, 0.6, 0.2, 1});

	Clock  clock(60);
	double acc = 0.0;

	// StaticUploadSheduler sus(player);

	WholeSceneMeshQuery			query(scene); // or ChunkStreaming() then streamer.update(observerPos)
	WholeSceneStreamingStrategy streamer(query);

	RenderMediator mediator;
	auto		   statics = mediator.staticPass(scene, repo);

	while (running) {
		acc += clock.timeSinceLastUpdate();

		while (acc >= clock.tickInterval()) {
			scene.update(clock.tickInterval(), input);
			acc -= clock.tickInterval();
			input.reset();
		}

		// if (sus.readyToUpload())
		// system.uploadStaticData(repo);

		auto dynamics = mediator.dynamicPass(scene);
		system.render(streamer, statics, dynamics, repo);
		w.update(dispatcher);
	}

	LT_LOG_TRACE("Bye world");
}

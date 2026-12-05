#include "EventDispatcher.hpp"
#include "ISurface.hpp"

#include <Lithe/Lithe.hpp>
#include <QApplication>
#include <QDockWidget>
#include <QHBoxLayout>
#include <QMainWindow>
#include <QQmlApplicationEngine>
#include <QQuickWidget>
#include <QSplitter>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

using namespace Lithe;

#define TINYGLTF_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <tiny_gltf.h>
#include <vector>

auto loadScene(const std::string& path) {
	tinygltf::TinyGLTF loader;

	tinygltf::Model model;
	std::string		err, warn;

	MeshData scene;
	loader.LoadASCIIFromFile(&model, &err, &warn, path);

	for (auto const& mesh : model.meshes) {
		for (auto const& prim : mesh.primitives) {

			auto const& posAcc	= model.accessors[prim.attributes.find("POSITION")->second];
			auto const& posView = model.bufferViews[posAcc.bufferView];
			auto const& posBuf	= model.buffers[posView.buffer];

			auto const* pos = reinterpret_cast<const float*>(&posBuf.data[posView.byteOffset + posAcc.byteOffset]);

			scene.bounds.min =
				glm::min(scene.bounds.min, glm::vec3(posAcc.minValues[0], posAcc.minValues[1], posAcc.minValues[2]));
			scene.bounds.max =
				glm::max(scene.bounds.max, glm::vec3(posAcc.maxValues[0], posAcc.maxValues[1], posAcc.maxValues[2]));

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

			size_t base = scene.positions.size();

			for (size_t i = 0; i < posAcc.count; ++i) {
				scene.positions.emplace_back(pos[i * 3 + 0], pos[i * 3 + 1], pos[i * 3 + 2]);

				if (nor)
					scene.normals.emplace_back(nor[i * 3 + 0], nor[i * 3 + 1], nor[i * 3 + 2]);
				if (uv)
					scene.uvs.emplace_back(uv[i * 2 + 0], uv[i * 2 + 1]);
				else
					scene.uvs.emplace_back(0.0f);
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

					scene.indices.push_back(base + idx);
				}
			}
		}
	}

	return scene;
}

class Viewport: public QDockWidget {

public:

	Viewport() {
		setAttribute(Qt::WA_NativeWindow);
		setAttribute(Qt::WA_OpaquePaintEvent);
		setAttribute(Qt::WA_ForceUpdatesDisabled);
		// setUpdatesEnabled(false);
	}
};

class ViewportSurface: public Lithe::ISurface {
public:

	ViewportSurface(QApplication& a, Viewport& d) : app(&a), dock(&d) { }

	NativeHandle native() const noexcept override {
		auto*	w = dock; //->nativeWidget();
		QString p = QGuiApplication::platformName();

		if (p == "xcb") {
			auto* ni = app->nativeInterface<QNativeInterface::QX11Application>();
			return {.handle = {.id = w->winId()}, .display = ni->display()};
		}

		return {.handle = {.ptr = reinterpret_cast<void*>(w->winId())}};
	}

	Size size() const noexcept override {
		auto* w = dock; //->nativeWidget();
		return {(uint32_t) w->width(), (uint32_t) w->height()};
	}

	void update(EventDispatcher&) const noexcept override { }

private:

	QApplication* app;
	Viewport*	  dock;
};

int main(int argc, char* argv[]) {
	qputenv("QT_QPA_PLATFORM", "xcb");
	QApplication app(argc, argv);

	QMainWindow w(nullptr);

	w.setWindowTitle("Engine Editor");
	Viewport viewport;
	viewport.setFixedSize(1'024, 720);
	ViewportSurface surf(app, viewport);
	w.addDockWidget(Qt::RightDockWidgetArea, &viewport);
	w.resize(1'280, 720);
	w.show();

	// Create central widget with layout
	QWidget* central = new QWidget(&w);
	w.setCentralWidget(central);

	QHBoxLayout* mainLayout = new QHBoxLayout(central);
	mainLayout->setContentsMargins(0, 0, 0, 0);

	// Main horizontal splitter
	QSplitter* hSplitter = new QSplitter(Qt::Horizontal, &w);

	// Left: Hierarchy panel (QML)
	auto hierarchyPanel = new QQuickWidget(&w);
	hierarchyPanel->setSource(QUrl("Editor/hierarchy.qml"));
	hierarchyPanel->setResizeMode(QQuickWidget::SizeRootObjectToView);
	hierarchyPanel->setMinimumWidth(150);
	hSplitter->addWidget(hierarchyPanel);

	// Vulkan viewport (QWidget)
	struct Viewport: Lithe::ISurface, QWidget {
		QApplication* app;

		Viewport(QWidget* parent, QApplication& a) : QWidget(parent) { app = &a; }

		void update(EventDispatcher&) const noexcept override { }

		[[nodiscard]] NativeHandle native() const noexcept override {
			auto* platform = app->nativeInterface<QNativeInterface::QWaylandApplication>();
			return {.handle = {.ptr = reinterpret_cast<void*>(winId())}, .display = platform->display()};
		}

		[[nodiscard]] Size size() const noexcept override {
			return {
				.width = static_cast<uint32_t>(geometry().width()), .height = static_cast<uint32_t>(geometry().height())
			};
		}
	};

	Lithe::EventDispatcher dispatcher;
	Lithe::RenderSystem	   sys;
	if (not sys.init(dispatcher, surf, {"VK_KHR_xlib_surface"}))
		return 1;
	//
	// clang-format off
	ResourceCache cache;
	//auto cube = cache.addMesh({
//		.positions = {
//			{-3.0f, -3.0f,  1.0f},
//			{ 3.0f, -3.0f,  1.0f},
//			{ 3.0f,  3.0f,  1.0f},
//			{-3.0f,  3.0f,  1.0f},
//			{-3.0f, -3.0f, -1.0f},
//			{ 3.0f, -3.0f, -1.0f},
//			{ 3.0f,  3.0f, -1.0f},
//			{-3.0f,  3.0f, -1.0f}
//		},
//		.indices = {
//			0, 1, 2, 2, 3, 0,
//			4, 7, 6, 6, 5, 4,
//			1, 5, 6, 6, 2, 1,
//			7, 4, 0, 0, 3, 7,
//			3, 2, 6, 6, 7, 3,
//			0, 4, 5, 5, 1, 0
//		}
//	});

	auto cubeData = loadScene("/home/vullnet/dev/Lithe/Lithe/assets/scenes/cube/scene.gltf");
	auto cube = cache.addMesh(cubeData, {
			{
			.positions = cubeData.positions,
			.indices = cubeData.indices,
			.normals = cubeData.normals,
			.uvs = cubeData.uvs,
			.primitive = Primitive::TRIANGLE,
			.cullMode = CullMode::BACK,
			.materialID = {0},
			}
		}
	);

	auto material = cache.addMaterial({.color = glm::vec4(1.0f), .diffuseTextureID = {0}});

	auto white = cache.addTexture({
		.width = 1, .height = 1, .pixels = {255, 255, 255, 255}
	});

	// clang-format on

	Scene scene;
	scene.setCamera(std::make_unique<PerspectiveCamera>(glm::vec3(0.0f, 0, 5), glm::vec3(0.0f, 0.0f, -1.0f)));

	auto e = scene.createEntity();
	scene.emplace<TransformComponent>(e, glm::translate(glm::mat4 {1.0f}, glm::vec3(-20, 0, 0)));
	scene.emplace<RenderComponent>(e, true);
	scene.emplace<MaterialComponent>(e, material.value());
	scene.emplace<MeshComponent>(e, cube.value());
	scene.emplace<TextureComponent>(e, white.value());

	auto red = cache.addTexture({
		.width = 1, .height = 1, .pixels = {255, 0, 0, 1}
	});

	auto green = cache.addTexture({
		.width = 1, .height = 1, .pixels = {128, 255, 0, 1}
	});
	// scene.emplace<MeshComponent>(e3, cube.value());
	// scene.emplace<TextureComponent>(e3, red.value());

	Clock  clock(60);
	double acc = 0.0;

	RenderMediator mediator;
	auto		   statics = mediator.staticPass(scene);
	sys.uploadStaticData(statics, cache);

	hSplitter->addWidget(&viewport);
	// Right: Inspector panel (QML)
	auto inspectorPanel = new QQuickWidget(&w);
	inspectorPanel->setSource(QUrl("Editor/inspector.qml"));
	inspectorPanel->setResizeMode(QQuickWidget::SizeRootObjectToView);
	inspectorPanel->setMinimumWidth(200);
	hSplitter->addWidget(inspectorPanel);

	// Set splitter sizes
	hSplitter->setStretchFactor(0, 1);
	hSplitter->setStretchFactor(1, 3);
	hSplitter->setStretchFactor(2, 1);

	mainLayout->addWidget(hSplitter);

	QTimer* updateTimer = new QTimer(&w);
	QObject::connect(updateTimer, &QTimer::timeout, [&]() {
		const auto& dynamics = mediator.dynamicPass(scene);
		sys.render(dynamics, cache);
	});
	updateTimer->start(16); // ~60 FPS

	return app.exec();
}

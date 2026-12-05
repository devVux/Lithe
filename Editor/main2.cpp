#include "EventDispatcher.hpp"
#include "ISurface.hpp"

#include <iostream>
#include <qboxlayout.h>
#include <qmainwindow.h>
#include <qnamespace.h>
#include <qwidget.h>

#define QT_QPA_PLATFORM = xcb
#include <Lithe/Lithe.hpp>
#include <QAction>
#include <QApplication>
#include <QDockWidget>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QMainWindow>
#include <QMenuBar>
#include <QQmlApplicationEngine>
#include <QQuickWidget>
#include <QSplitter>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#define TINYGLTF_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <tiny_gltf.h>
#include <vector>
using namespace Lithe;

tinygltf::TinyGLTF loader;
tinygltf::Model	   model;
std::string		   err, warn;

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
	QMainWindow	 mainWindow;

	ResourceCache cache;

	{
		QMenuBar* menuBar = mainWindow.menuBar();

		QMenu* fileMenu = menuBar->addMenu("Scene");

		QAction* importScene = new QAction("Import", &mainWindow);
		QAction* saveScene	 = new QAction("Export", &mainWindow);
		QAction* exitApp	 = new QAction("Exit", &mainWindow);

		fileMenu->addAction(importScene);
		fileMenu->addAction(saveScene);
		fileMenu->addSeparator();
		fileMenu->addAction(exitApp);

		QObject::connect(exitApp, &QAction::triggered, &mainWindow, &QMainWindow::close);
		QObject::connect(importScene, &QAction::triggered, &mainWindow, [&cache]() {
			qDebug() << "importing";
		});
	}

	// Viewport
	Viewport viewport;
	viewport.setFixedSize(1'024, 720);
	ViewportSurface surf(app, viewport);
	mainWindow.addDockWidget(Qt::RightDockWidgetArea, &viewport);
	mainWindow.show();

	//
	//

	MeshData cubeData;
	loader.LoadASCIIFromFile(&model, &err, &warn, "/home/vullnet/dev/Lithe/Lithe/assets/scenes/cube/scene.gltf");

	for (auto const& mesh : model.meshes) {
		for (auto const& prim : mesh.primitives) {

			auto const& posAcc	= model.accessors[prim.attributes.find("POSITION")->second];
			auto const& posView = model.bufferViews[posAcc.bufferView];
			auto const& posBuf	= model.buffers[posView.buffer];

			auto const* pos = reinterpret_cast<const float*>(&posBuf.data[posView.byteOffset + posAcc.byteOffset]);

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

			size_t base = cubeData.positions.size();

			for (size_t i = 0; i < posAcc.count; ++i) {
				cubeData.positions.emplace_back(pos[i * 3 + 0], pos[i * 3 + 1], pos[i * 3 + 2]);

				if (nor)
					cubeData.normals.emplace_back(nor[i * 3 + 0], nor[i * 3 + 1], nor[i * 3 + 2]);
				else
					cubeData.normals.emplace_back(0.0f);

				if (uv)
					cubeData.uvs.emplace_back(uv[i * 2 + 0], uv[i * 2 + 1]);
				else
					cubeData.uvs.emplace_back(0.0f);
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

					cubeData.indices.push_back(base + idx);
				}
			}
		}
	}

	auto cube = cache.addMesh(cubeData);

	// clang-format off

//	auto cube = cache.addMesh({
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

	auto material = cache.addMaterial({.color = glm::vec4(1.0f), .albedoTextureID = 0});

	auto white = cache.addTexture({
		.width = 1, .height = 1, .pixels = {255, 255, 255, 255}
	});

	// clang-format on

	Scene scene;
	scene.setCamera(std::make_unique<PerspectiveCamera>(glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, -1.0f)));
	auto e = scene.createEntity();
	scene.emplace<TransformComponent>(e, glm::translate(glm::mat4 {1.0f}, glm::vec3(0, 0, -5)));
	scene.emplace<RenderComponent>(e, true);
	scene.emplace<MaterialComponent>(e, material.value());
	scene.emplace<MeshComponent>(e, cube.value());
	scene.emplace<TextureComponent>(e, white.value());

	Lithe::EventDispatcher dispatcher;
	Lithe::RenderSystem	   sys;
	if (not sys.init(dispatcher, surf, {"VK_KHR_xlib_surface"}))
		return 1;

	RenderMediator mediator;
	auto		   statics = mediator.staticPass(scene);
	sys.uploadStaticData(statics, cache);

	QTimer* updateTimer = new QTimer(&mainWindow);
	QObject::connect(updateTimer, &QTimer::timeout, [&]() {
		const auto& dynamics = mediator.dynamicPass(scene);
		sys.render(dynamics, cache);
	});
	updateTimer->start(16);
	return app.exec();
}

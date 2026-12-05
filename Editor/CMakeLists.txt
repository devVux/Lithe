
cmake_minimum_required(VERSION 3.16)

project(Editor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Qml Quick QuickWidgets)

qt_standard_project_setup()


add_executable(Editor
    main.cpp
)
qt_add_qml_module(Editor
    URI EngineEditor
    VERSION 1.0
    QML_FILES 
		ui.qml
		hierarchy.qml
		inspector.qml
)

target_link_libraries(Editor
    PRIVATE
        Qt6::Core
        Qt6::Qml
        Qt6::Quick
		Qt6::QuickWidgets
        Qt6::Gui
        Qt6::Widgets

		Lithe
)

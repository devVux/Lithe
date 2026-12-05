import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    visible: true
    width: 1280
    height: 720
    title: "Engine Editor"

    SplitView {
        anchors.fill: parent
        orientation: Qt.Horizontal

        // Left: Hierarchy View
        Rectangle {
            SplitView.preferredWidth: 250
            SplitView.minimumWidth: 150
            color: "#2b2b2b"

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 5
                spacing: 5

                Label {
                    text: "Hierarchy"
                    color: "white"
                    font.bold: true
                }

                ScrollView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    TreeView {
                        id: hierarchyTree
                        model: hierarchyModel
                        delegate: Rectangle {
                            implicitWidth: hierarchyTree.width
                            implicitHeight: 25
                            color: "transparent"

                            Text {
                                text: model.name
                                color: "white"
                                anchors.verticalCenter: parent.verticalCenter
                                leftPadding: 20 * model.depth
                            }
                        }
                    }
                }
            }
        }

        // Center: Main area with viewport and asset explorer
        SplitView {
            SplitView.fillWidth: true
            orientation: Qt.Vertical
			Text {
				anchors.centerIn: parent
				text: "Vulkan Viewport\n(Custom renderer goes here)"
				color: "#666666"
				font.pixelSize: 16
				horizontalAlignment: Text.AlignHCenter
            }

            // Bottom: Asset Explorer
            Rectangle {
                SplitView.preferredHeight: 200
                SplitView.minimumHeight: 100
                color: "#2b2b2b"

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 5
                    spacing: 5

                    Label {
                        text: "Assets"
                        color: "white"
                        font.bold: true
                    }

                    ScrollView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        GridView {
                            id: assetGrid
                            cellWidth: 80
                            cellHeight: 80
                            model: assetModel

                            delegate: Rectangle {
                                width: 70
                                height: 70
                                color: "#3c3c3c"
                                radius: 4

                                Column {
                                    anchors.centerIn: parent
                                    spacing: 5

                                    Rectangle {
                                        width: 40
                                        height: 40
                                        color: "#555555"
                                        anchors.horizontalCenter: parent.horizontalCenter
                                    }

                                    Text {
                                        text: model.name
                                        color: "white"
                                        font.pixelSize: 10
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        // Right: Inspector
        Rectangle {
            SplitView.preferredWidth: 300
            SplitView.minimumWidth: 200
            color: "#2b2b2b"

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 5
                spacing: 5

                Label {
                    text: "Inspector"
                    color: "white"
                    font.bold: true
                }

                ScrollView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    Column {
                        width: parent.width
                        spacing: 10

                        GroupBox {
                            width: parent.width
                            title: "Transform"
                            
                            Column {
                                spacing: 5

                                Row {
                                    spacing: 5
                                    Label { text: "Position:"; color: "white"; width: 70 }
                                    TextField { placeholderText: "X"; implicitWidth: 50 }
                                    TextField { placeholderText: "Y"; implicitWidth: 50 }
                                    TextField { placeholderText: "Z"; implicitWidth: 50 }
                                }

                                Row {
                                    spacing: 5
                                    Label { text: "Rotation:"; color: "white"; width: 70 }
                                    TextField { placeholderText: "X"; implicitWidth: 50 }
                                    TextField { placeholderText: "Y"; implicitWidth: 50 }
                                    TextField { placeholderText: "Z"; implicitWidth: 50 }
                                }

                                Row {
                                    spacing: 5
                                    Label { text: "Scale:"; color: "white"; width: 70 }
                                    TextField { placeholderText: "X"; implicitWidth: 50 }
                                    TextField { placeholderText: "Y"; implicitWidth: 50 }
                                    TextField { placeholderText: "Z"; implicitWidth: 50 }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // Mock data models
    ListModel {
        id: hierarchyModel
        ListElement { name: "Scene"; depth: 0 }
        ListElement { name: "Camera"; depth: 1 }
        ListElement { name: "Light"; depth: 1 }
        ListElement { name: "Cube"; depth: 1 }
    }

    ListModel {
        id: assetModel
        ListElement { name: "Mesh1" }
        ListElement { name: "Mesh2" }
        ListElement { name: "Texture1" }
        ListElement { name: "Material1" }
    }
}

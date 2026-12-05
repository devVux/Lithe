
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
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

            ListView {
                model: ListModel {
                    ListElement { name: "Scene" }
                    ListElement { name: "  Camera" }
                    ListElement { name: "  Light" }
                    ListElement { name: "  Cube" }
                }
                delegate: ItemDelegate {
                    width: ListView.view.width
                    text: model.name
                    
                    contentItem: Text {
                        text: parent.text
                        color: "white"
                    }
                }
            }
        }
    }
}

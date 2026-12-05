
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
            text: "Inspector"
            color: "white"
            font.bold: true
        }

        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true

            Column {
                width: parent.width - 20
                spacing: 10

                GroupBox {
                    width: parent.width
                    title: "Transform"
                    
                    GridLayout {
                        columns: 4
                        columnSpacing: 5
                        rowSpacing: 5

                        Label { text: "Pos:"; color: "white" }
                        TextField { placeholderText: "X"; Layout.fillWidth: true }
                        TextField { placeholderText: "Y"; Layout.fillWidth: true }
                        TextField { placeholderText: "Z"; Layout.fillWidth: true }

                        Label { text: "Rot:"; color: "white" }
                        TextField { placeholderText: "X"; Layout.fillWidth: true }
                        TextField { placeholderText: "Y"; Layout.fillWidth: true }
                        TextField { placeholderText: "Z"; Layout.fillWidth: true }

                        Label { text: "Scale:"; color: "white" }
                        TextField { placeholderText: "X"; Layout.fillWidth: true }
                        TextField { placeholderText: "Y"; Layout.fillWidth: true }
                        TextField { placeholderText: "Z"; Layout.fillWidth: true }
                    }
                }
            }
        }
    }
}

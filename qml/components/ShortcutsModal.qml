import QtQuick
import QtQuick.Layouts

Item {
    id: root

    property Item backdropSource: null
    property bool open: false
    signal closed()

    visible: opacity > 0.01
    opacity: open ? 1.0 : 0.0
    Behavior on opacity {
        NumberAnimation {
            duration: root.open ? Theme.animEnter : Theme.animExit
            easing.type: Easing.OutQuint
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0, 0, 0, 0.45)

        MouseArea {
            anchors.fill: parent
            onClicked: root.closed()
        }
    }

    Item {
        id: sheet
        anchors.centerIn: parent
        width: Math.min(480, parent.width - 40)
        height: contentCol.implicitHeight + 36
        scale: root.open ? 1.0 : 0.95
        Behavior on scale { NumberAnimation { duration: Theme.animEnter; easing.type: Easing.OutQuint } }

        GlassSurface {
            anchors.fill: parent
            backdropSource: root.backdropSource
            cornerRadius: 20
            tintColor: Theme.popoverTint
        }

        MouseArea {
            anchors.fill: parent
            onPressed: function(mouse) { mouse.accepted = true; }
        }

        ColumnLayout {
            id: contentCol
            anchors.fill: parent
            anchors.margins: 18
            spacing: 14

            RowLayout {
                Layout.fillWidth: true
                Text {
                    text: "Keyboard Shortcuts"
                    font.family: Theme.fontUi
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                    color: Theme.textPrimary
                    Layout.fillWidth: true
                }
                IconButton {
                    iconName: "close"
                    buttonSize: 28
                    iconSize: 16
                    circular: true
                    onClicked: root.closed()
                }
            }

            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 18
                rowSpacing: 8

                Repeater {
                    model: [
                        { keys: "Space / K", desc: "Play / Pause" },
                        { keys: "F / Double-Click", desc: "Toggle Fullscreen" },
                        { keys: "← / →", desc: "Seek ±5s" },
                        { keys: "J / L", desc: "Seek ±10s" },
                        { keys: "Shift + ← / →", desc: "Seek ±30s" },
                        { keys: "[ / ] / ⌫", desc: "Speed ±0.25× / Reset" },
                        { keys: "↑ / ↓ / Scroll", desc: "Volume ±5%" },
                        { keys: "N / P", desc: "Next / Previous Video" },
                        { keys: "B / Tab", desc: "Toggle Library Sidebar" },
                        { keys: "I", desc: "Cinema Focus Mode" },
                        { keys: "A", desc: "Cycle A–B Loop" },
                        { keys: ", / .", desc: "Step Frame Back / Forward" },
                        { keys: "V", desc: "Toggle Subtitles" },
                        { keys: "S", desc: "Capture Frame Screenshot" }
                    ]

                    delegate: RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: 8

                        Rectangle {
                            implicitWidth: keyText.implicitWidth + 12
                            height: 22
                            radius: 6
                            color: Theme.surfaceWell
                            border.width: 1
                            border.color: Theme.rimSubtle

                            Text {
                                id: keyText
                                anchors.centerIn: parent
                                text: modelData.keys
                                font.family: Theme.fontUi
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                                font.features: ({ "tnum": 1 })
                                color: Theme.textPrimary
                            }
                        }

                        Text {
                            text: modelData.desc
                            font.family: Theme.fontUi
                            font.pixelSize: 11
                            color: Theme.textSecondary
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                }
            }
        }
    }
}

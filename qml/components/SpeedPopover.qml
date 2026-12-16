import QtQuick
import QtQuick.Layouts

Item {
    id: root

    required property var player
    property Item backdropSource: null
    property bool open: false

    signal closed()

    width: 256
    height: col.implicitHeight + 28
    visible: opacity > 0.01
    opacity: open ? 1.0 : 0.0
    scale: open ? 1.0 : 0.95
    transformOrigin: Item.Bottom

    Behavior on opacity {
        NumberAnimation {
            duration: root.open ? Theme.animEnter : Theme.animExit
            easing.type: root.open ? Easing.OutQuint : Easing.InQuad
        }
    }
    Behavior on scale {
        NumberAnimation {
            duration: root.open ? Theme.animEnter : Theme.animExit
            easing.type: Easing.OutQuint
        }
    }

    GlassSurface {
        anchors.fill: parent
        backdropSource: root.backdropSource
        cornerRadius: 18
        tintColor: Theme.popoverTint
    }

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        onPressed: function(mouse) { mouse.accepted = true; }
    }

    ColumnLayout {
        id: col
        anchors.fill: parent
        anchors.margins: 14
        spacing: 11

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: "Playback Speed"
                font.family: Theme.fontUi
                color: Theme.textPrimary
                font.pixelSize: 13
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }
            Rectangle {
                implicitWidth: badgeTxt.implicitWidth + 12
                height: 20
                radius: 10
                color: Math.abs(player.speed - 1.0) > 0.02 ? Theme.accentSoft : Theme.surfaceWell

                Text {
                    id: badgeTxt
                    anchors.centerIn: parent
                    text: player.speed.toFixed(2).replace(/\.00$/, ".0").replace(/(\.\d)0$/, "$1") + "×"
                    color: Math.abs(player.speed - 1.0) > 0.02 ? Theme.accent : Theme.textSecondary
                    font.family: Theme.fontUi
                    font.pixelSize: 11
                    font.weight: Font.Bold
                    font.features: ({ "tnum": 1 })
                }
            }
        }

        // Apple borderless inset grid of presets
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: presetGrid.implicitHeight + 8
            radius: 11
            color: Theme.surfaceWell

            GridLayout {
                id: presetGrid
                anchors.fill: parent
                anchors.margins: 4
                columns: 3
                columnSpacing: 4
                rowSpacing: 4

                Repeater {
                    model: [0.5, 0.75, 1.0, 1.25, 1.5, 1.75, 2.0, 2.5, 3.0]
                    delegate: Rectangle {
                        required property real modelData
                        readonly property bool isSelected: Math.abs(player.speed - modelData) < 0.02

                        Layout.fillWidth: true
                        height: 27
                        radius: 8
                        color: isSelected
                            ? Theme.accentSoft
                            : (spdMouse.containsMouse ? Theme.surfaceHover : "transparent")
                        border.width: 1
                        border.color: isSelected
                            ? Theme.accentRing
                            : (spdMouse.containsMouse ? Theme.rimSubtle : "transparent")
                        Behavior on color { ColorAnimation { duration: Theme.animFast } }

                        Text {
                            anchors.centerIn: parent
                            text: modelData + "×"
                            font.family: Theme.fontUi
                            font.pixelSize: 11
                            font.weight: parent.isSelected ? Font.DemiBold : Font.Medium
                            font.features: ({ "tnum": 1 })
                            color: parent.isSelected ? Theme.accent : Theme.textPrimary
                        }

                        MouseArea {
                            id: spdMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                player.setSpeed(modelData);
                                Library.savedSpeed = modelData;
                            }
                        }
                    }
                }
            }
        }

        // Precision fine slider 0.25x - 3.50x
        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            IconButton {
                buttonSize: 24
                iconSize: 15
                circular: true
                iconName: "remove"
                onClicked: {
                    const s = Math.max(0.25, Math.round((player.speed - 0.05) * 20) / 20);
                    player.setSpeed(s);
                    Library.savedSpeed = s;
                }
            }

            Item {
                Layout.fillWidth: true
                height: 22

                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width
                    height: 5
                    radius: 2.5
                    color: Theme.surfaceWell

                    Rectangle {
                        readonly property real frac: Math.max(0, Math.min(1, (player.speed - 0.25) / 3.25))
                        width: parent.width * frac
                        height: parent.height
                        radius: 2.5
                        color: Theme.accent
                    }
                }

                Rectangle {
                    readonly property real frac: Math.max(0, Math.min(1, (player.speed - 0.25) / 3.25))
                    x: Math.max(0, Math.min(parent.width - width, parent.width * frac - width / 2))
                    anchors.verticalCenter: parent.verticalCenter
                    width: 14
                    height: 14
                    radius: 7
                    color: Theme.textPrimary
                    border.width: 2
                    border.color: Theme.accent
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    function applyPos(mx) {
                        const frac = Math.max(0, Math.min(1, mx / Math.max(1, width)));
                        const raw = 0.25 + frac * 3.25;
                        const stepped = Math.round(raw * 20) / 20;
                        player.setSpeed(stepped);
                        Library.savedSpeed = stepped;
                    }
                    onPressed: function(mouse) { applyPos(mouse.x); }
                    onPositionChanged: function(mouse) { if (pressed) applyPos(mouse.x); }
                }
            }

            IconButton {
                buttonSize: 24
                iconSize: 15
                circular: true
                iconName: "add"
                onClicked: {
                    const s = Math.min(3.5, Math.round((player.speed + 0.05) * 20) / 20);
                    player.setSpeed(s);
                    Library.savedSpeed = s;
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: Theme.divider
        }

        // Apple-style Pitch Correction switch
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Text {
                text: "Preserve Pitch"
                font.family: Theme.fontUi
                color: Theme.textSecondary
                font.pixelSize: 12
                Layout.fillWidth: true
            }

            Rectangle {
                width: 36
                height: 20
                radius: 10
                color: player.pitchCorrection ? Theme.accent : Theme.surfaceActive
                Behavior on color { ColorAnimation { duration: 140 } }

                Rectangle {
                    x: player.pitchCorrection ? parent.width - width - 2 : 2
                    anchors.verticalCenter: parent.verticalCenter
                    width: 16
                    height: 16
                    radius: 8
                    color: "#ffffff"
                    Behavior on x { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        const nextVal = !player.pitchCorrection;
                        player.setPitchCorrection(nextVal);
                        Library.savedPitchCorrection = nextVal;
                    }
                }
            }
        }
    }
}

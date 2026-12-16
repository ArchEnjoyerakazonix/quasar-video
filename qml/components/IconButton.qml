import QtQuick
import QtQuick.Controls

Rectangle {
    id: root

    property string iconName: ""
    property string tooltipText: ""
    property int buttonSize: 32
    property int iconSize: 18
    property bool active: false
    property bool filled: false
    property int iconWeight: 400
    property bool circular: false
    property color iconColor: active ? Theme.accent : Theme.textPrimary

    signal clicked()

    implicitWidth: buttonSize
    implicitHeight: buttonSize
    radius: circular ? (buttonSize / 2) : Math.min(9, Math.round(buttonSize * 0.28))
    opacity: enabled ? 1.0 : 0.34

    color: {
        if (!enabled) return "transparent";
        if (mouse.pressed) return Theme.surfaceActive;
        if (mouse.containsMouse) return Theme.surfaceHover;
        if (active) return Theme.accentSoft;
        return "transparent";
    }

    border.width: activeFocus ? 1.5 : 0
    border.color: activeFocus ? Theme.accentRing : "transparent"

    Behavior on color { ColorAnimation { duration: Theme.animFast } }

    Text {
        anchors.centerIn: parent
        text: root.iconName
        font.family: Theme.fontIcons
        font.pixelSize: root.iconSize
        font.variableAxes: ({
            "FILL": (root.filled || root.active) ? 1 : 0,
            "wght": root.iconWeight,
            "opsz": 24
        })
        color: root.iconColor
        renderType: Text.NativeRendering
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        scale: mouse.pressed ? 0.90 : 1.0
        Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        enabled: root.enabled
        hoverEnabled: true
        cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: root.clicked()
    }

    ToolTip {
        visible: mouse.containsMouse && root.tooltipText !== ""
        delay: 480
        timeout: 3500
        y: -implicitHeight - 6
        x: (root.width - implicitWidth) / 2

        contentItem: Text {
            text: root.tooltipText
            font.family: Theme.fontUi
            font.pixelSize: 11
            font.weight: Font.Medium
            color: Theme.textPrimary
        }

        background: Rectangle {
            radius: 7
            color: Theme.popoverTint
            border.width: 1
            border.color: Theme.rimLight
        }
    }
}

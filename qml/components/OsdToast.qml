import QtQuick

Item {
    id: root

    property Item backdropSource: null
    property string iconName: ""
    property string message: ""
    property bool showing: false

    function show(icon, text) {
        iconName = icon;
        message = text;
        showing = true;
        hideTimer.restart();
    }

    implicitWidth: row.implicitWidth + 28
    implicitHeight: 38
    visible: opacity > 0.01
    opacity: showing ? 1.0 : 0.0
    scale: showing ? 1.0 : 0.92

    Behavior on opacity {
        NumberAnimation {
            duration: root.showing ? Theme.animEnter : Theme.animExit
            easing.type: root.showing ? Easing.OutQuint : Easing.InQuad
        }
    }
    Behavior on scale {
        NumberAnimation {
            duration: root.showing ? Theme.animEnter : Theme.animExit
            easing.type: root.showing ? Easing.OutQuint : Easing.InQuad
        }
    }

    Timer {
        id: hideTimer
        interval: 1350
        repeat: false
        onTriggered: root.showing = false
    }

    GlassSurface {
        anchors.fill: parent
        backdropSource: root.backdropSource
        cornerRadius: 19
        tintColor: Theme.popoverTint
    }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 8

        Text {
            visible: root.iconName !== ""
            anchors.verticalCenter: parent.verticalCenter
            text: root.iconName
            font.family: Theme.fontIcons
            font.pixelSize: 17
            font.variableAxes: ({ "FILL": 1, "wght": 450, "opsz": 24 })
            color: Theme.textPrimary
            renderType: Text.NativeRendering
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.message
            font.family: Theme.fontUi
            font.pixelSize: 12
            font.weight: Font.DemiBold
            font.features: ({ "tnum": 1 })
            color: Theme.textPrimary
        }
    }
}

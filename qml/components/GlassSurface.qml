import QtQuick
import QtQuick.Effects

Item {
    id: root

    property Item backdropSource: null
    property real cornerRadius: 20
    property color tintColor: Theme.glassTint
    property color borderColor: Theme.rimSubtle
    property color highlightColor: Theme.rimLight
    property bool enableShadow: true
    property real blurAmount: 0.92

    // Compute live source rectangle in backdropSource's coordinate space
    readonly property point mappedOrigin: {
        const deps = root.x + root.y + root.width + root.height
                   + (root.parent ? (root.parent.x + root.parent.y + root.parent.width + root.parent.height) : 0)
                   + (backdropSource ? (backdropSource.width + backdropSource.height) : 0);
        return (backdropSource && root.visible && deps > -1e12)
            ? root.mapToItem(backdropSource, 0, 0)
            : Qt.point(0, 0);
    }

    // Ambient drop shadow behind the glass capsule
    MultiEffect {
        visible: root.enableShadow
        anchors.fill: maskShape
        source: shadowCaster
        shadowEnabled: true
        shadowColor: "#98000000"
        shadowBlur: 0.9
        shadowVerticalOffset: 8
        shadowHorizontalOffset: 0
    }

    Rectangle {
        id: shadowCaster
        anchors.fill: parent
        radius: root.cornerRadius
        color: "#000000"
        visible: false
        layer.enabled: true
    }

    // Rounded mask for live blurred backdrop
    Rectangle {
        id: maskShape
        anchors.fill: parent
        radius: root.cornerRadius
        color: "#ffffff"
        visible: false
        layer.enabled: true
    }

    ShaderEffectSource {
        id: liveBackdrop
        visible: false
        live: root.visible && root.backdropSource !== null
        sourceItem: root.backdropSource
        sourceRect: Qt.rect(root.mappedOrigin.x, root.mappedOrigin.y, Math.max(1, root.width), Math.max(1, root.height))
    }

    MultiEffect {
        visible: root.backdropSource !== null
        anchors.fill: parent
        source: liveBackdrop
        blurEnabled: true
        blurMax: 52
        blur: root.blurAmount
        saturation: 0.28
        brightness: -0.05
        maskEnabled: true
        maskSource: maskShape
    }

    // Vibrancy dark material tint
    Rectangle {
        id: glassBody
        anchors.fill: parent
        radius: root.cornerRadius
        color: root.tintColor
        border.width: 1
        border.color: root.borderColor

        // Subtle top optical sheen (Apple Liquid Glass specular reflection)
        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            radius: Math.max(0, root.cornerRadius - 1)
            gradient: Gradient {
                GradientStop { position: 0.0; color: Qt.rgba(1, 1, 1, 0.075) }
                GradientStop { position: 0.38; color: Qt.rgba(1, 1, 1, 0.012) }
                GradientStop { position: 1.0; color: Qt.rgba(0, 0, 0, 0.06) }
            }
        }

        // Top 1px specular rim catch-light
        Rectangle {
            anchors.top: parent.top
            anchors.topMargin: 1
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.max(0, parent.width - root.cornerRadius * 1.5)
            height: 1
            color: root.highlightColor
            opacity: 0.75
        }
    }
}

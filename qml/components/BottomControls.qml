import QtQuick
import QtQuick.Effects
import QtQuick.Layouts

Item {
    id: root

    required property var player
    property Item backdropSource: null
    property bool speedPopoverOpen: false
    property bool settingsPopoverOpen: false
    property bool showRemainingTime: true
    property bool isFullscreen: false
    property bool cinemaFocusMode: false
    readonly property bool isSeeking: seekMouse.pressed || volMouse.pressed
    readonly property bool pointerInside: bodyHover.hovered
    readonly property bool compactMode: width < 565

    signal toggleSpeedPopover()
    signal toggleSettingsPopover()
    signal toggleFullscreen()
    signal toggleCinemaFocus()
    signal userInteracted()

    height: 84

    readonly property string encodedVideoPath: App.encodePathForThumb(player.currentPath)
    property int previewBucketSec: 0

    function activeChapterAt(sec) {
        const list = player.chapters;
        if (!list || list.length === 0) return "";
        let found = "";
        for (let i = 0; i < list.length; ++i) {
            if (sec >= list[i].time) {
                found = list[i].title;
            } else {
                break;
            }
        }
        return found;
    }

    Timer {
        id: thumbDebounce
        interval: 45
        repeat: false
        onTriggered: {
            if (seekMouse.containsMouse && player.duration > 0) {
                const rawSec = seekTrackArea.hoverFrac * player.duration;
                // Quantize to 4-second buckets for instant cache hits while gliding
                root.previewBucketSec = Math.max(0, Math.floor(rawSec / 4) * 4);
            }
        }
    }

    // LIVE VIDEO THUMBNAIL PREVIEW CARD (gracefully shrinks to compact timecard if ffmpeg missing)
    Item {
        id: previewCard
        readonly property bool active: (seekMouse.containsMouse || seekMouse.pressed)
                                       && player.hasVideo && player.duration > 0
                                       && root.encodedVideoPath !== ""
        readonly property real hoverSec: seekTrackArea.hoverFrac * player.duration
        readonly property string chapterTitle: root.activeChapterAt(hoverSec)
        readonly property bool showFrame: App.hasFfmpeg

        width: showFrame ? 176 : Math.max(64, Math.min(180, (chapterTitle !== "" ? 160 : 68)))
        height: showFrame ? (chapterTitle !== "" ? 132 : 116) : (chapterTitle !== "" ? 46 : 30)
        x: {
            const targetX = seekTrackArea.x + seekMouse.mouseX - width / 2;
            return Math.max(4, Math.min(root.width - width - 4, targetX));
        }
        y: -height - 12

        visible: opacity > 0.01
        opacity: active ? 1.0 : 0.0
        scale: active ? 1.0 : 0.94
        transformOrigin: Item.Bottom

        Behavior on opacity { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
        Behavior on scale { NumberAnimation { duration: 140; easing.type: Easing.OutQuint } }

        GlassSurface {
            anchors.fill: parent
            backdropSource: root.backdropSource
            cornerRadius: 13
            tintColor: Theme.popoverTint
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 5
            spacing: 4

            Item {
                visible: previewCard.showFrame
                Layout.fillWidth: true
                Layout.fillHeight: true

                Rectangle {
                    id: thumbMask
                    anchors.fill: parent
                    radius: 9
                    color: "#ffffff"
                    visible: false
                    layer.enabled: true
                }

                Rectangle {
                    anchors.fill: parent
                    radius: 9
                    color: "#080a0f"
                }

                Image {
                    id: thumbImg
                    anchors.fill: parent
                    visible: false
                    asynchronous: true
                    cache: false
                    fillMode: Image.PreserveAspectCrop
                    source: (previewCard.active && previewCard.showFrame)
                        ? ("image://thumb/" + root.encodedVideoPath + "/" + root.previewBucketSec)
                        : ""
                }

                MultiEffect {
                    anchors.fill: thumbImg
                    source: thumbImg
                    maskEnabled: true
                    maskSource: thumbMask
                }

                // Crisp timestamp pill inside bottom of frame
                Rectangle {
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 5
                    anchors.horizontalCenter: parent.horizontalCenter
                    implicitWidth: previewTimeTxt.implicitWidth + 12
                    height: 19
                    radius: 9.5
                    color: Qt.rgba(8, 10, 14, 0.82)
                    border.width: 1
                    border.color: Qt.rgba(1, 1, 1, 0.14)

                    Text {
                        id: previewTimeTxt
                        anchors.centerIn: parent
                        text: App.formatTime(previewCard.hoverSec)
                        font.family: Theme.fontUi
                        font.pixelSize: 10
                        font.weight: Font.Bold
                        font.features: ({ "tnum": 1 })
                        color: "#ffffff"
                    }
                }
            }

            Text {
                visible: !previewCard.showFrame
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: App.formatTime(previewCard.hoverSec)
                font.family: Theme.fontUi
                font.pixelSize: 11
                font.weight: Font.Bold
                font.features: ({ "tnum": 1 })
                color: Theme.textPrimary
            }

            Text {
                visible: previewCard.chapterTitle !== ""
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: previewCard.chapterTitle
                font.family: Theme.fontUi
                font.pixelSize: 10
                font.weight: Font.Medium
                color: Theme.textSecondary
                elide: Text.ElideRight
            }
        }
    }

    // MAIN LIQUID GLASS CAPSULE
    GlassSurface {
        anchors.fill: parent
        backdropSource: root.backdropSource
        cornerRadius: 22
        tintColor: Theme.glassTint
    }

    HoverHandler {
        id: bodyHover
        onHoveredChanged: if (hovered) root.userInteracted()
    }

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        onEntered: root.userInteracted()
        onPositionChanged: root.userInteracted()
        onPressed: function(mouse) {
            mouse.accepted = true;
            root.userInteracted();
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 18
        anchors.rightMargin: 18
        anchors.topMargin: 10
        anchors.bottomMargin: 10
        spacing: 6

        // ROW 1: APPLE PRECISION TIMELINE [elapsed] ———●—————— [-remaining]
        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Text {
                text: App.formatTime(player.position)
                font.family: Theme.fontUi
                font.pixelSize: 11
                font.weight: Font.Medium
                font.features: ({ "tnum": 1 })
                color: Theme.textSecondary
                Layout.minimumWidth: 34
            }

            Item {
                id: seekTrackArea
                Layout.fillWidth: true
                height: 20

                readonly property real progress: (player.duration > 0)
                    ? Math.max(0, Math.min(1, player.position / player.duration))
                    : 0
                readonly property real hoverFrac: Math.max(0, Math.min(1, seekMouse.mouseX / Math.max(1, width)))

                Rectangle {
                    id: trackBg
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width
                    height: (seekMouse.containsMouse || seekMouse.pressed) ? 7 : 4
                    radius: height / 2
                    color: Qt.rgba(1, 1, 1, 0.16)
                    Behavior on height { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }

                    // Hover ghost preview bar
                    Rectangle {
                        visible: seekMouse.containsMouse && player.duration > 0
                        width: parent.width * seekTrackArea.hoverFrac
                        height: parent.height
                        radius: parent.radius
                        color: Qt.rgba(1, 1, 1, 0.18)
                    }

                    // A-B Loop span
                    Rectangle {
                        visible: player.duration > 0 && player.abLoopA >= 0 && player.abLoopB > player.abLoopA
                        readonly property real fracA: Math.max(0, Math.min(1, player.abLoopA / Math.max(1, player.duration)))
                        readonly property real fracB: Math.max(0, Math.min(1, player.abLoopB / Math.max(1, player.duration)))
                        x: parent.width * fracA
                        width: Math.max(3, parent.width * (fracB - fracA))
                        height: parent.height
                        radius: parent.radius
                        color: Theme.warning
                        opacity: 0.85
                    }

                    // Active luminous progress fill in palette accent
                    Rectangle {
                        width: parent.width * seekTrackArea.progress
                        height: parent.height
                        radius: parent.radius
                        color: (seekMouse.containsMouse || seekMouse.pressed)
                            ? Qt.lighter(Theme.accent, 1.12)
                            : Theme.accent
                        Behavior on color { ColorAnimation { duration: 130 } }
                    }

                    // Chapter tick notches
                    Repeater {
                        model: player.chapters
                        delegate: Rectangle {
                            required property var modelData
                            visible: player.duration > 0 && modelData.time > 0
                            x: Math.max(0, Math.min(trackBg.width - 2, trackBg.width * (modelData.time / Math.max(1, player.duration))))
                            width: 2
                            height: trackBg.height
                            color: Qt.rgba(0, 0, 0, 0.65)
                        }
                    }
                }

                // Tactile scrubber knob
                Rectangle {
                    visible: player.hasVideo && (seekMouse.containsMouse || seekMouse.pressed)
                    x: Math.max(0, Math.min(parent.width - width, parent.width * seekTrackArea.progress - width / 2))
                    anchors.verticalCenter: parent.verticalCenter
                    width: seekMouse.pressed ? 15 : 13
                    height: width
                    radius: width / 2
                    color: Theme.textPrimary
                    border.width: 2
                    border.color: Theme.accent
                    Behavior on width { NumberAnimation { duration: 90 } }
                }

                MouseArea {
                    id: seekMouse
                    anchors.fill: parent
                    enabled: player.hasVideo && player.duration > 0
                    hoverEnabled: true
                    cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor

                    function seekToX(mx) {
                        const frac = Math.max(0, Math.min(1, mx / Math.max(1, width)));
                        player.seekAbsolute(frac * player.duration);
                        root.userInteracted();
                    }

                    onEntered: thumbDebounce.restart()
                    onPressed: function(mouse) {
                        thumbDebounce.restart();
                        seekToX(mouse.x);
                    }
                    onPositionChanged: function(mouse) {
                        root.userInteracted();
                        thumbDebounce.restart();
                        if (pressed) seekToX(mouse.x);
                    }
                }
            }

            Text {
                text: root.showRemainingTime
                    ? App.formatRemaining(player.position, player.duration)
                    : App.formatTime(player.duration)
                font.family: Theme.fontUi
                font.pixelSize: 11
                font.weight: Font.Medium
                font.features: ({ "tnum": 1 })
                color: Theme.textSecondary
                horizontalAlignment: Text.AlignRight
                Layout.minimumWidth: 40

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.showRemainingTime = !root.showRemainingTime
                }
            }
        }

        // ROW 2: BALANCED 3-ZONE TRANSPORT & CONTROLS
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            // LEFT ZONE: Audio Volume
            RowLayout {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                spacing: 4

                IconButton {
                    buttonSize: 30
                    iconSize: 18
                    circular: true
                    filled: true
                    iconName: {
                        if (player.muted || player.volume <= 0.5) return "volume_off";
                        if (player.volume < 45) return "volume_down";
                        return "volume_up";
                    }
                    tooltipText: "Mute (M)"
                    onClicked: { player.toggleMute(); root.userInteracted(); }
                }

                Item {
                    visible: !root.compactMode || volMouse.pressed
                    Layout.preferredWidth: root.compactMode ? 46 : 70
                    height: 24

                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width
                        height: (volMouse.containsMouse || volMouse.pressed) ? 6 : 4
                        radius: height / 2
                        color: Qt.rgba(1, 1, 1, 0.16)
                        Behavior on height { NumberAnimation { duration: 100 } }

                        Rectangle {
                            readonly property real frac: Math.max(0, Math.min(1, (player.muted ? 0 : player.volume) / 150.0))
                            width: parent.width * frac
                            height: parent.height
                            radius: parent.radius
                            color: player.volume > 105 ? Theme.warning : Theme.accent
                        }
                    }

                    Rectangle {
                        visible: volMouse.containsMouse || volMouse.pressed
                        readonly property real frac: Math.max(0, Math.min(1, (player.muted ? 0 : player.volume) / 150.0))
                        x: Math.max(0, Math.min(parent.width - width, parent.width * frac - width / 2))
                        anchors.verticalCenter: parent.verticalCenter
                        width: 11
                        height: 11
                        radius: 5.5
                        color: Theme.textPrimary
                        border.width: 1.5
                        border.color: Theme.accent
                    }

                    MouseArea {
                        id: volMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        function setVolX(mx) {
                            const frac = Math.max(0, Math.min(1, mx / Math.max(1, width)));
                            const v = Math.round(frac * 150);
                            if (player.muted && v > 0) player.toggleMute();
                            player.setVolume(v);
                            Library.savedVolume = v;
                            root.userInteracted();
                        }
                        onPressed: function(mouse) { setVolX(mouse.x); }
                        onPositionChanged: function(mouse) { if (pressed) setVolX(mouse.x); }
                    }
                }
            }

            // CENTER ZONE: Apple TV+ Centered Primary Transport
            RowLayout {
                anchors.centerIn: parent
                spacing: root.compactMode ? 4 : 8

                IconButton {
                    buttonSize: 32
                    iconSize: 20
                    circular: true
                    filled: true
                    iconName: "skip_previous"
                    tooltipText: "Previous Video (P)"
                    enabled: Library.hasPrev
                    onClicked: { Library.prevVideo(); root.userInteracted(); }
                }

                IconButton {
                    buttonSize: 32
                    iconSize: 19
                    circular: true
                    iconName: "replay_10"
                    tooltipText: "Back 10s (J)"
                    enabled: player.hasVideo
                    onClicked: { player.seekRelative(-10); root.userInteracted(); }
                }

                // Hero Play / Pause Glass Circle (Pure Apple restraint — white filled glyph, tactile spring)
                Rectangle {
                    width: 40
                    height: 40
                    radius: 20
                    color: {
                        if (!player.hasVideo) return Theme.surfaceWell;
                        if (playMouse.pressed) return Qt.rgba(1, 1, 1, 0.28);
                        if (playMouse.containsMouse) return Qt.rgba(1, 1, 1, 0.22);
                        return Qt.rgba(1, 1, 1, 0.15);
                    }
                    border.width: 1
                    border.color: Qt.rgba(1, 1, 1, 0.18)
                    Behavior on color { ColorAnimation { duration: Theme.animFast } }

                    Text {
                        anchors.centerIn: parent
                        text: player.playing ? "pause" : "play_arrow"
                        font.family: Theme.fontIcons
                        font.pixelSize: 24
                        font.variableAxes: ({ "FILL": 1, "wght": 500, "opsz": 24 })
                        color: "#ffffff"
                        renderType: Text.NativeRendering
                        scale: playMouse.pressed ? 0.88 : 1.0
                        Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                    }

                    MouseArea {
                        id: playMouse
                        anchors.fill: parent
                        enabled: player.hasVideo
                        hoverEnabled: true
                        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                        onClicked: {
                            player.togglePlay();
                            root.userInteracted();
                        }
                    }
                }

                IconButton {
                    buttonSize: 32
                    iconSize: 19
                    circular: true
                    iconName: "forward_10"
                    tooltipText: "Forward 10s (L)"
                    enabled: player.hasVideo
                    onClicked: { player.seekRelative(10); root.userInteracted(); }
                }

                IconButton {
                    buttonSize: 32
                    iconSize: 20
                    circular: true
                    filled: true
                    iconName: "skip_next"
                    tooltipText: "Next Video (N)"
                    enabled: Library.hasNext
                    onClicked: { Library.nextVideo(); root.userInteracted(); }
                }
            }

            // RIGHT ZONE: Speed Capsule, Subtitles/Inspector, Cinema Focus, Fullscreen
            RowLayout {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: 4

                // Speed capsule — subtly highlighted ONLY when modified != 1.0x
                Rectangle {
                    readonly property bool modified: Math.abs(player.speed - 1.0) > 0.02
                    implicitWidth: spdText.implicitWidth + 14
                    height: 26
                    radius: 13
                    color: {
                        if (root.speedPopoverOpen || modified) return Theme.accentSoft;
                        if (spdBtnMouse.containsMouse) return Theme.surfaceHover;
                        return Theme.surfaceWell;
                    }
                    border.width: 1
                    border.color: (root.speedPopoverOpen || modified) ? Theme.accentRing : "transparent"
                    Behavior on color { ColorAnimation { duration: Theme.animFast } }

                    Text {
                        id: spdText
                        anchors.centerIn: parent
                        text: player.speed.toFixed(2).replace(/\.00$/, ".0").replace(/(\.\d)0$/, "$1") + "×"
                        font.family: Theme.fontUi
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        font.features: ({ "tnum": 1 })
                        color: parent.modified ? Theme.accent : Theme.textPrimary
                    }

                    MouseArea {
                        id: spdBtnMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.toggleSpeedPopover();
                            root.userInteracted();
                        }
                    }
                }

                IconButton {
                    visible: !root.compactMode && player.subtitleTracks.length > 0
                    buttonSize: 30
                    iconSize: 17
                    circular: true
                    iconName: "closed_caption"
                    active: player.subVisible && player.currentSubId > 0
                    tooltipText: "Subtitles (V)"
                    onClicked: {
                        player.toggleSubtitles();
                        root.userInteracted();
                    }
                }

                IconButton {
                    buttonSize: 30
                    iconSize: 18
                    circular: true
                    iconName: "tune"
                    tooltipText: "Playback Inspector"
                    active: root.settingsPopoverOpen
                    onClicked: {
                        root.toggleSettingsPopover();
                        root.userInteracted();
                    }
                }

                IconButton {
                    visible: !root.compactMode && !root.isFullscreen
                    buttonSize: 30
                    iconSize: 17
                    circular: true
                    iconName: "picture_in_picture_alt"
                    tooltipText: "Cinema Focus (I)"
                    active: root.cinemaFocusMode
                    onClicked: {
                        root.toggleCinemaFocus();
                        root.userInteracted();
                    }
                }

                IconButton {
                    buttonSize: 30
                    iconSize: 18
                    circular: true
                    iconName: root.isFullscreen ? "fullscreen_exit" : "fullscreen"
                    tooltipText: "Fullscreen (F)"
                    onClicked: {
                        root.toggleFullscreen();
                        root.userInteracted();
                    }
                }
            }
        }
    }
}

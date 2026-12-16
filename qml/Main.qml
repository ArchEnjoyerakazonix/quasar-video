import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QuasarVideo 1.0
import "components"

ApplicationWindow {
    id: win

    visible: true
    width: 1260
    height: 760
    minimumWidth: 640
    minimumHeight: 380
    color: Theme.bgCanvas
    title: Library.currentVideoCleanTitle !== ""
        ? (Library.currentVideoCleanTitle + " — Quasar Video")
        : "Quasar Video"

    readonly property bool isFullscreen: win.visibility === Window.FullScreen
    property bool speedOpen: false
    property bool settingsOpen: false
    property bool shortcutsOpen: false
    property bool cinemaFocusMode: false
    property bool chromeActive: true

    function bumpChrome() {
        chromeActive = true;
        if (player.playing && !speedOpen && !settingsOpen && !shortcutsOpen
                && !bottomControls.isSeeking && !bottomControls.pointerInside && !topBar.pointerInside) {
            hideChromeTimer.restart();
        } else {
            hideChromeTimer.stop();
        }
    }

    function toggleFullscreen() {
        if (win.visibility === Window.FullScreen) {
            win.showNormal();
        } else {
            win.showFullScreen();
        }
        bumpChrome();
    }

    function toggleCinemaFocus() {
        cinemaFocusMode = !cinemaFocusMode;
        if (cinemaFocusMode && Library.sidebarOpen) {
            Library.sidebarOpen = false;
        }
        bumpChrome();
    }

    function closePopovers() {
        speedOpen = false;
        settingsOpen = false;
        shortcutsOpen = false;
        bumpChrome();
    }

    Timer {
        id: hideChromeTimer
        interval: 2200
        repeat: false
        onTriggered: {
            if (player.playing && !win.speedOpen && !win.settingsOpen && !win.shortcutsOpen
                    && !bottomControls.isSeeking && !bottomControls.pointerInside && !topBar.pointerInside) {
                win.chromeActive = false;
            }
        }
    }

    Connections {
        target: App
        function onFolderPicked(path) {
            if (path !== "") Library.openFolder(path);
        }
        function onSubtitlePicked(path) {
            if (path !== "") player.addExternalSubtitle(path);
        }
    }

    Connections {
        target: Library
        function onOpenVideoRequested(path, startPos, autoPlay) {
            player.loadFile(path, startPos, autoPlay);
            win.bumpChrome();
        }
        function onToastMessage(icon, text) {
            osdToast.show(icon, text);
        }
    }

    Component.onCompleted: {
        player.setVolume(Library.savedVolume);
        player.setSpeed(Library.savedSpeed);
        player.setQualityProfile(Library.savedQualityProfile);
        player.setHwdecMode(Library.savedHwdecMode);
        player.setPitchCorrection(Library.savedPitchCorrection);
    }

    Item {
        id: keyScope
        anchors.fill: parent
        focus: true

        Keys.onPressed: function(event) {
            const focusItem = win.activeFocusItem;
            if (focusItem && (focusItem instanceof TextInput || focusItem instanceof TextEdit)) {
                return;
            }

            const key = event.key;
            const mods = event.modifiers;
            const ctrl = (mods & Qt.ControlModifier) !== 0;
            const shift = (mods & Qt.ShiftModifier) !== 0;

            if (key === Qt.Key_Escape) {
                if (win.shortcutsOpen || win.speedOpen || win.settingsOpen) {
                    win.closePopovers();
                } else if (win.isFullscreen) {
                    win.showNormal();
                } else if (win.cinemaFocusMode) {
                    win.cinemaFocusMode = false;
                }
                event.accepted = true;
                return;
            }

            win.bumpChrome();

            if (key === Qt.Key_Space || key === Qt.Key_K) {
                player.togglePlay();
                centerPulse.trigger(player.playing ? "pause" : "play_arrow");
            } else if (key === Qt.Key_F) {
                win.toggleFullscreen();
            } else if (key === Qt.Key_I) {
                win.toggleCinemaFocus();
            } else if (key === Qt.Key_Question || key === Qt.Key_H) {
                win.shortcutsOpen = !win.shortcutsOpen;
            } else if (key === Qt.Key_Left) {
                const step = ctrl ? -60 : (shift ? -30 : -5);
                player.seekRelative(step);
                osdToast.show("fast_rewind", step + "s");
            } else if (key === Qt.Key_Right) {
                const stepR = ctrl ? 60 : (shift ? 30 : 5);
                player.seekRelative(stepR);
                osdToast.show("fast_forward", "+" + stepR + "s");
            } else if (key === Qt.Key_J) {
                player.seekRelative(-10);
                osdToast.show("replay_10", "−10s");
            } else if (key === Qt.Key_L) {
                player.seekRelative(10);
                osdToast.show("forward_10", "+10s");
            } else if (key === Qt.Key_Up) {
                const vUp = Math.min(200, Math.round(player.volume + 5));
                player.setVolume(vUp);
                Library.savedVolume = vUp;
                osdToast.show("volume_up", "Volume " + vUp + "%");
            } else if (key === Qt.Key_Down) {
                const vDn = Math.max(0, Math.round(player.volume - 5));
                player.setVolume(vDn);
                Library.savedVolume = vDn;
                osdToast.show("volume_down", "Volume " + vDn + "%");
            } else if (key === Qt.Key_M) {
                player.toggleMute();
                osdToast.show(player.muted ? "volume_up" : "volume_off", player.muted ? "Unmuted" : "Muted");
            } else if (key === Qt.Key_BracketRight) {
                const sUp = Math.min(3.5, Math.round((player.speed + 0.25) * 100) / 100);
                player.setSpeed(sUp);
                Library.savedSpeed = sUp;
                osdToast.show("speed", "Speed " + sUp + "×");
            } else if (key === Qt.Key_BracketLeft) {
                const sDn = Math.max(0.25, Math.round((player.speed - 0.25) * 100) / 100);
                player.setSpeed(sDn);
                Library.savedSpeed = sDn;
                osdToast.show("speed", "Speed " + sDn + "×");
            } else if (key === Qt.Key_Backspace) {
                player.setSpeed(1.0);
                Library.savedSpeed = 1.0;
                osdToast.show("speed", "Speed 1.0×");
            } else if (key === Qt.Key_Period) {
                player.frameStep();
            } else if (key === Qt.Key_Comma) {
                player.frameBackStep();
            } else if (key === Qt.Key_N || key === Qt.Key_PageDown) {
                Library.nextVideo();
            } else if (key === Qt.Key_P || key === Qt.Key_PageUp) {
                Library.prevVideo();
            } else if (key === Qt.Key_B || key === Qt.Key_Tab) {
                win.cinemaFocusMode = false;
                Library.sidebarOpen = !Library.sidebarOpen;
            } else if (key === Qt.Key_O) {
                App.pickFolder(Library.rootFolder);
            } else if (key === Qt.Key_S) {
                player.takeScreenshot();
            } else if (key === Qt.Key_A) {
                player.toggleAbLoop();
            } else if (key === Qt.Key_V) {
                player.toggleSubtitles();
            } else if (key >= Qt.Key_0 && key <= Qt.Key_9 && player.duration > 0) {
                const digit = key - Qt.Key_0;
                player.seekAbsolute(player.duration * (digit * 0.1));
            } else {
                return;
            }
            event.accepted = true;
        }

        RowLayout {
            anchors.fill: parent
            spacing: 0

            // COLLAPSIBLE APPLE SPLIT-VIEW SIDEBAR
            LibrarySidebar {
                id: sidebar
                isPlaying: player.playing
                visible: Layout.preferredWidth > 0.5
                Layout.fillHeight: true
                Layout.preferredWidth: (!win.isFullscreen && !win.cinemaFocusMode && Library.sidebarOpen)
                    ? Library.sidebarWidth
                    : 0
                clip: true

                Behavior on Layout.preferredWidth {
                    NumberAnimation { duration: 220; easing.type: Easing.OutQuint }
                }
            }

            // CINEMA STAGE + LIQUID GLASS HUD OVERLAYS
            Item {
                id: stage
                Layout.fillWidth: true
                Layout.fillHeight: true

                // ISOLATED VIDEO LAYER (sampled by GlassSurface without self-recursion!)
                Item {
                    id: videoLayer
                    anchors.fill: parent

                    Rectangle {
                        anchors.fill: parent
                        color: Theme.bgCanvas
                    }

                    MpvItem {
                        id: player
                        anchors.fill: parent
                        visible: hasVideo

                        onPlayingChanged: win.bumpChrome()
                        onPositionChanged: {
                            if (hasVideo && !loading && currentPath !== "") {
                                Library.updateProgress(currentPath, position, duration);
                            }
                        }
                        onFileFinished: {
                            if (!loading && currentPath !== "") {
                                Library.updateProgress(currentPath, duration, duration);
                            }
                            if (Library.autoNext && Library.hasNext) {
                                Library.nextVideo();
                            }
                        }
                        onToastMessage: function(icon, text) {
                            osdToast.show(icon, text);
                        }
                    }
                }

                // EMPTY / WELCOME STATE (Apple TV+ Studio Hero)
                Item {
                    anchors.fill: parent
                    visible: !player.hasVideo

                    // Subtle ambient radial glow
                    Rectangle {
                        anchors.centerIn: parent
                        width: 440
                        height: 440
                        radius: 220
                        color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.05)
                    }

                    ColumnLayout {
                        anchors.centerIn: parent
                        width: Math.min(440, parent.width - 48)
                        spacing: 14

                        Image {
                            Layout.alignment: Qt.AlignHCenter
                            source: "qrc:/icons/org.quasar.Video.svg"
                            sourceSize.width: 160
                            sourceSize.height: 160
                            width: 80
                            height: 80
                            smooth: true
                        }

                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: "Quasar Video"
                            font.family: Theme.fontUi
                            color: Theme.textPrimary
                            font.pixelSize: 24
                            font.weight: Font.Bold
                        }

                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.WordWrap
                            font.family: Theme.fontUi
                            color: Theme.textSecondary
                            font.pixelSize: 13
                            lineHeight: 1.3
                            text: "Open a course or video collection folder. Non-video files and empty folders are filtered out automatically, while playback progress is saved per video."
                        }

                        Rectangle {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.topMargin: 4
                            implicitWidth: openBtnRow.implicitWidth + 32
                            height: 40
                            radius: 20
                            color: openBtnMouse.containsMouse ? Qt.lighter(Theme.accent, 1.12) : Theme.accent
                            Behavior on color { ColorAnimation { duration: Theme.animFast } }

                            Row {
                                id: openBtnRow
                                anchors.centerIn: parent
                                spacing: 8

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: "folder_open"
                                    font.family: Theme.fontIcons
                                    font.pixelSize: 18
                                    font.variableAxes: ({ "FILL": 1, "wght": 500 })
                                    color: Theme.accentText
                                    renderType: Text.NativeRendering
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: "Choose Folder"
                                    font.family: Theme.fontUi
                                    color: Theme.accentText
                                    font.pixelSize: 13
                                    font.weight: Font.DemiBold
                                }
                            }

                            MouseArea {
                                id: openBtnMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: App.pickFolder(Library.rootFolder)
                            }
                        }

                        Flow {
                            visible: Library.recentFolders.length > 0
                            Layout.alignment: Qt.AlignHCenter
                            Layout.maximumWidth: parent.width
                            Layout.topMargin: 8
                            spacing: 8

                            Repeater {
                                model: Library.recentFolders
                                delegate: Rectangle {
                                    required property var modelData
                                    implicitWidth: Math.min(220, recChipRow.implicitWidth + 20)
                                    height: 28
                                    radius: 14
                                    color: chipMouse.containsMouse ? Theme.surfaceHover : Theme.surfaceWell
                                    border.width: 1
                                    border.color: Theme.rimSubtle

                                    Row {
                                        id: recChipRow
                                        anchors.centerIn: parent
                                        spacing: 6

                                        Text {
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: "folder"
                                            font.family: Theme.fontIcons
                                            font.pixelSize: 14
                                            color: Theme.textSecondary
                                            renderType: Text.NativeRendering
                                        }
                                        Text {
                                            anchors.verticalCenter: parent.verticalCenter
                                            width: Math.min(170, implicitWidth)
                                            text: modelData.name
                                            font.family: Theme.fontUi
                                            color: Theme.textPrimary
                                            font.pixelSize: 11
                                            elide: Text.ElideRight
                                        }
                                    }

                                    MouseArea {
                                        id: chipMouse
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: Library.openFolder(modelData.path)
                                    }
                                }
                            }
                        }
                    }
                }

                // VIDEO STAGE POINTER GESTURES
                Timer {
                    id: clickDisambigTimer
                    interval: 205
                    repeat: false
                    onTriggered: {
                        if (player.hasVideo) {
                            centerPulse.trigger(player.playing ? "pause" : "play_arrow");
                            player.togglePlay();
                        }
                    }
                }

                MouseArea {
                    id: stageMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    cursorShape: (win.chromeActive || !player.playing) ? Qt.ArrowCursor : Qt.BlankCursor

                    onPositionChanged: win.bumpChrome()
                    onEntered: win.bumpChrome()

                    onClicked: function(mouse) {
                        keyScope.forceActiveFocus();
                        if (win.speedOpen || win.settingsOpen || win.shortcutsOpen) {
                            win.closePopovers();
                            return;
                        }
                        if (mouse.button === Qt.RightButton) {
                            win.settingsOpen = !win.settingsOpen;
                            win.speedOpen = false;
                            win.bumpChrome();
                            return;
                        }
                        if (player.hasVideo) {
                            clickDisambigTimer.restart();
                        }
                    }

                    onDoubleClicked: function(mouse) {
                        if (mouse.button === Qt.LeftButton) {
                            clickDisambigTimer.stop();
                            win.toggleFullscreen();
                        }
                    }

                    onWheel: function(wheel) {
                        win.bumpChrome();
                        const delta = wheel.angleDelta.y > 0 ? 5 : -5;
                        const nextVol = Math.max(0, Math.min(200, Math.round(player.volume + delta)));
                        player.setVolume(nextVol);
                        Library.savedVolume = nextVol;
                        osdToast.show(nextVol === 0 ? "volume_off" : "volume_up", "Volume " + nextVol + "%");
                    }
                }

                // SUBTLE CINEMA TOP VIGNETTE SCRIM (ensures legibility on white video slides!)
                Rectangle {
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: 92
                    visible: topBar.visible && player.hasVideo
                    opacity: topBar.opacity
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: Qt.rgba(0, 0, 0, 0.58) }
                        GradientStop { position: 1.0; color: Qt.rgba(0, 0, 0, 0.0) }
                    }
                }

                // CENTER SPATIAL PLAY/PAUSE RIPPLE (Apple TV+ tactile feedback)
                Item {
                    id: centerPulse
                    anchors.centerIn: parent
                    width: 68
                    height: 68
                    visible: opacity > 0.01
                    opacity: 0
                    scale: 0.85

                    property string glyph: "play_arrow"

                    function trigger(icon) {
                        glyph = icon;
                        pulseAnim.restart();
                    }

                    GlassSurface {
                        anchors.fill: parent
                        backdropSource: videoLayer
                        cornerRadius: 34
                        tintColor: Theme.glassTint
                    }

                    Text {
                        anchors.centerIn: parent
                        text: centerPulse.glyph
                        font.family: Theme.fontIcons
                        font.pixelSize: 32
                        font.variableAxes: ({ "FILL": 1, "wght": 500, "opsz": 32 })
                        color: "#ffffff"
                        renderType: Text.NativeRendering
                    }

                    ParallelAnimation {
                        id: pulseAnim
                        SequentialAnimation {
                            NumberAnimation { target: centerPulse; property: "opacity"; from: 0.0; to: 1.0; duration: 110; easing.type: Easing.OutCubic }
                            PauseAnimation { duration: 240 }
                            NumberAnimation { target: centerPulse; property: "opacity"; to: 0.0; duration: 210; easing.type: Easing.InQuad }
                        }
                        NumberAnimation { target: centerPulse; property: "scale"; from: 0.84; to: 1.04; duration: 360; easing.type: Easing.OutQuint }
                    }
                }

                // TOP FLOATING LIQUID GLASS HEADER BAR
                Item {
                    id: topBar
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.topMargin: 14
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16
                    height: 44

                    readonly property bool pointerInside: topHover.hovered
                    readonly property bool shown: !win.cinemaFocusMode
                                                  && (win.chromeActive || !player.playing || !player.hasVideo)

                    HoverHandler {
                        id: topHover
                        onHoveredChanged: if (hovered) win.bumpChrome()
                    }
                    opacity: shown ? 1.0 : 0.0
                    visible: opacity > 0.01

                    Behavior on opacity {
                        NumberAnimation {
                            duration: topBar.shown ? Theme.animEnter : Theme.animExit
                            easing.type: topBar.shown ? Easing.OutQuint : Easing.InQuad
                        }
                    }

                    // Left cluster: Sidebar toggle + Breadcrumb/Title Glass Pill
                    Item {
                        anchors.left: parent.left
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(parent.width - rightCluster.width - 12, leftRow.implicitWidth + 18)
                        height: 40

                        GlassSurface {
                            anchors.fill: parent
                            backdropSource: videoLayer
                            cornerRadius: 20
                            tintColor: Theme.glassTint
                        }

                        MouseArea {
                            anchors.fill: parent
                            hoverEnabled: true
                            onEntered: win.bumpChrome()
                            onPressed: function(mouse) { mouse.accepted = true; }
                        }

                        RowLayout {
                            id: leftRow
                            anchors.fill: parent
                            anchors.leftMargin: 6
                            anchors.rightMargin: 14
                            spacing: 8

                            IconButton {
                                visible: !win.isFullscreen
                                buttonSize: 30
                                iconSize: 18
                                circular: true
                                iconName: Library.sidebarOpen ? "left_panel_close" : "left_panel_open"
                                tooltipText: "Library Sidebar (B / Tab)"
                                onClicked: {
                                    win.cinemaFocusMode = false;
                                    Library.sidebarOpen = !Library.sidebarOpen;
                                    win.bumpChrome();
                                }
                            }

                            // Lesson badge pill
                            Rectangle {
                                visible: Library.currentVideoBadge !== ""
                                implicitWidth: topBadgeTxt.implicitWidth + 10
                                height: 20
                                radius: 6
                                color: Theme.surfaceActive

                                Text {
                                    id: topBadgeTxt
                                    anchors.centerIn: parent
                                    text: Library.currentVideoBadge
                                    font.family: Theme.fontUi
                                    font.pixelSize: 10
                                    font.weight: Font.Bold
                                    font.features: ({ "tnum": 1 })
                                    color: Theme.textPrimary
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.minimumWidth: 40
                                spacing: 0

                                Text {
                                    Layout.fillWidth: true
                                    text: Library.currentVideoCleanTitle !== ""
                                        ? Library.currentVideoCleanTitle
                                        : Library.rootFolderName
                                    font.family: Theme.fontUi
                                    color: Theme.textPrimary
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                    elide: Text.ElideRight
                                }

                                Text {
                                    visible: Library.currentVideoFolder !== "" && Library.currentVideoCleanTitle !== ""
                                    Layout.fillWidth: true
                                    text: Library.currentVideoFolder
                                    font.family: Theme.fontUi
                                    color: Theme.textSecondary
                                    font.pixelSize: 10
                                    elide: Text.ElideRight
                                }
                            }
                        }
                    }

                    // Right cluster: Stream Spec + Screenshot + Shortcuts Glass Capsule
                    Item {
                        id: rightCluster
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        width: rightRow.implicitWidth + 12
                        height: 40

                        GlassSurface {
                            anchors.fill: parent
                            backdropSource: videoLayer
                            cornerRadius: 20
                            tintColor: Theme.glassTint
                        }

                        MouseArea {
                            anchors.fill: parent
                            hoverEnabled: true
                            onEntered: win.bumpChrome()
                            onPressed: function(mouse) { mouse.accepted = true; }
                        }

                        RowLayout {
                            id: rightRow
                            anchors.centerIn: parent
                            spacing: 4

                            Rectangle {
                                visible: player.hasVideo && player.videoHeight > 0 && stage.width > 560
                                implicitWidth: badgeText.implicitWidth + 14
                                height: 24
                                radius: 12
                                color: Theme.surfaceWell

                                Text {
                                    id: badgeText
                                    anchors.centerIn: parent
                                    font.family: Theme.fontUi
                                    font.pixelSize: 10
                                    font.weight: Font.DemiBold
                                    font.features: ({ "tnum": 1 })
                                    color: Theme.textSecondary
                                    text: player.videoHeight + "p" + (player.hwdecCurrent !== "" ? " · HW" : "")
                                }
                            }

                            IconButton {
                                buttonSize: 30
                                iconSize: 17
                                circular: true
                                iconName: "photo_camera"
                                tooltipText: "Capture Frame (S)"
                                enabled: player.hasVideo
                                onClicked: player.takeScreenshot()
                            }

                            IconButton {
                                buttonSize: 30
                                iconSize: 17
                                circular: true
                                iconName: "keyboard"
                                tooltipText: "Keyboard Shortcuts (?)"
                                active: win.shortcutsOpen
                                onClicked: win.shortcutsOpen = !win.shortcutsOpen
                            }
                        }
                    }
                }

                // OSD FEEDBACK TOAST
                OsdToast {
                    id: osdToast
                    backdropSource: videoLayer
                    anchors.top: topBar.bottom
                    anchors.topMargin: 10
                    anchors.horizontalCenter: parent.horizontalCenter
                }

                // POPOVERS ABOVE FLOATING BOTTOM DOCK
                SpeedPopover {
                    id: speedPopover
                    open: win.speedOpen
                    player: player
                    backdropSource: videoLayer
                    anchors.right: bottomControls.right
                    anchors.rightMargin: 56
                    anchors.bottom: bottomControls.top
                    anchors.bottomMargin: 10
                    onClosed: win.speedOpen = false
                }

                SettingsPopover {
                    id: settingsPopover
                    open: win.settingsOpen
                    player: player
                    backdropSource: videoLayer
                    anchors.right: bottomControls.right
                    anchors.bottom: bottomControls.top
                    anchors.bottomMargin: 10
                    onClosed: win.settingsOpen = false
                }

                // CENTERED FLOATING APPLE LIQUID GLASS CONTROLS CAPSULE
                BottomControls {
                    id: bottomControls
                    player: player
                    backdropSource: videoLayer
                    isFullscreen: win.isFullscreen
                    cinemaFocusMode: win.cinemaFocusMode
                    speedPopoverOpen: win.speedOpen
                    settingsPopoverOpen: win.settingsOpen

                    width: Math.min(680, parent.width - 28)
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: shown ? 16 : 8

                    readonly property bool shown: player.hasVideo && (win.chromeActive || !player.playing)
                    opacity: shown ? 1.0 : 0.0
                    visible: player.hasVideo && opacity > 0.01

                    Behavior on opacity {
                        NumberAnimation {
                            duration: bottomControls.shown ? Theme.animEnter : Theme.animExit
                            easing.type: bottomControls.shown ? Easing.OutQuint : Easing.InQuad
                        }
                    }
                    Behavior on anchors.bottomMargin {
                        NumberAnimation {
                            duration: bottomControls.shown ? Theme.animEnter : Theme.animExit
                            easing.type: Easing.OutQuint
                        }
                    }

                    onToggleSpeedPopover: {
                        win.speedOpen = !win.speedOpen;
                        win.settingsOpen = false;
                    }
                    onToggleSettingsPopover: {
                        win.settingsOpen = !win.settingsOpen;
                        win.speedOpen = false;
                    }
                    onToggleFullscreen: win.toggleFullscreen()
                    onToggleCinemaFocus: win.toggleCinemaFocus()
                    onUserInteracted: win.bumpChrome()
                }

                // KEYBOARD SHORTCUTS SHEET
                ShortcutsModal {
                    anchors.fill: parent
                    backdropSource: videoLayer
                    open: win.shortcutsOpen
                    onClosed: win.shortcutsOpen = false
                }
            }
        }

        // DRAG AND DROP SUPPORT
        DropArea {
            anchors.fill: parent
            onDropped: function(drop) {
                if (drop.hasUrls && drop.urls.length > 0) {
                    Library.openPath(drop.urls[0].toString());
                }
            }
        }
    }
}

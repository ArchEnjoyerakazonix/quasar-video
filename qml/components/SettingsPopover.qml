import QtQuick
import QtQuick.Layouts

Item {
    id: root

    required property var player
    property Item backdropSource: null
    property bool open: false
    property int currentTab: 0

    signal closed()

    width: 344
    height: Math.min(448, mainCol.implicitHeight + 28)
    visible: opacity > 0.01
    opacity: open ? 1.0 : 0.0
    scale: open ? 1.0 : 0.95
    transformOrigin: Item.BottomRight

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

    component PillOption: Rectangle {
        id: pill
        property string label: ""
        property bool active: false
        signal triggered()

        implicitHeight: 27
        implicitWidth: pillText.implicitWidth + 16
        radius: 8
        color: active
            ? Theme.accentSoft
            : (pm.containsMouse ? Theme.surfaceHover : Theme.surfaceWell)
        border.width: 1
        border.color: active
            ? Theme.accentRing
            : (pm.containsMouse ? Theme.rimSubtle : "transparent")
        Behavior on color { ColorAnimation { duration: Theme.animFast } }
        Behavior on border.color { ColorAnimation { duration: Theme.animFast } }

        Text {
            id: pillText
            anchors.centerIn: parent
            text: pill.label
            font.family: Theme.fontUi
            font.pixelSize: 11
            font.weight: pill.active ? Font.DemiBold : Font.Medium
            font.features: ({ "tnum": 1 })
            color: pill.active ? Theme.accent : Theme.textPrimary
        }

        MouseArea {
            id: pm
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: pill.triggered()
        }
    }

    component CompactSlider: RowLayout {
        id: cSlider
        property string title: ""
        property real value: 0
        property real minVal: -100
        property real maxVal: 100
        property real step: 1
        property string unit: ""
        signal valueEdited(real val)

        Layout.fillWidth: true
        spacing: 8

        Text {
            text: cSlider.title
            font.family: Theme.fontUi
            color: Theme.textSecondary
            font.pixelSize: 11
            Layout.preferredWidth: 92
            elide: Text.ElideRight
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
                    readonly property real frac: Math.max(0, Math.min(1, (cSlider.value - cSlider.minVal) / (cSlider.maxVal - cSlider.minVal)))
                    width: parent.width * frac
                    height: parent.height
                    radius: 2.5
                    color: Theme.accent
                }
            }

            Rectangle {
                readonly property real frac: Math.max(0, Math.min(1, (cSlider.value - cSlider.minVal) / (cSlider.maxVal - cSlider.minVal)))
                x: Math.max(0, Math.min(parent.width - width, parent.width * frac - width / 2))
                anchors.verticalCenter: parent.verticalCenter
                width: 13
                height: 13
                radius: 6.5
                color: Theme.textPrimary
                border.width: 2
                border.color: Theme.accent
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                function applyX(mx) {
                    const f = Math.max(0, Math.min(1, mx / Math.max(1, width)));
                    const raw = cSlider.minVal + f * (cSlider.maxVal - cSlider.minVal);
                    const snapped = Math.round(raw / cSlider.step) * cSlider.step;
                    cSlider.valueEdited(snapped);
                }
                onPressed: function(mouse) { applyX(mouse.x); }
                onPositionChanged: function(mouse) { if (pressed) applyX(mouse.x); }
            }
        }

        Text {
            text: (cSlider.step < 1 ? cSlider.value.toFixed(1) : Math.round(cSlider.value).toString()) + cSlider.unit
            color: Theme.textPrimary
            font.family: Theme.fontUi
            font.pixelSize: 11
            font.weight: Font.Medium
            font.features: ({ "tnum": 1 })
            Layout.preferredWidth: 42
            horizontalAlignment: Text.AlignRight
        }
    }

    component ToggleRow: RowLayout {
        id: toggleRow
        property string title: ""
        property bool checked: false
        signal toggled(bool nextVal)

        Layout.fillWidth: true
        spacing: 8

        Text {
            text: toggleRow.title
            font.family: Theme.fontUi
            color: Theme.textPrimary
            font.pixelSize: 12
            Layout.fillWidth: true
        }

        Rectangle {
            width: 36
            height: 20
            radius: 10
            color: toggleRow.checked ? Theme.accent : Theme.surfaceActive
            Behavior on color { ColorAnimation { duration: 140 } }

            Rectangle {
                x: toggleRow.checked ? parent.width - width - 2 : 2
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
                onClicked: toggleRow.toggled(!toggleRow.checked)
            }
        }
    }

    ColumnLayout {
        id: mainCol
        anchors.fill: parent
        anchors.margins: 14
        spacing: 11

        // Apple Sliding Segmented Control
        Rectangle {
            id: segBar
            Layout.fillWidth: true
            height: 30
            radius: 9
            color: Theme.surfaceWell

            readonly property real segW: (width - 6) / 3

            // Sliding indicator pill
            Rectangle {
                x: 3 + root.currentTab * segBar.segW
                y: 3
                width: segBar.segW
                height: parent.height - 6
                radius: 7
                color: Theme.accentSoft
                border.width: 1
                border.color: Theme.accentRing
                Behavior on x { NumberAnimation { duration: 180; easing.type: Easing.OutQuint } }
            }

            RowLayout {
                anchors.fill: parent
                anchors.margins: 3
                spacing: 0

                Repeater {
                    model: ["Video", "Audio & Sub", "Stream"]
                    delegate: Item {
                        required property string modelData
                        required property int index
                        readonly property bool active: root.currentTab === index

                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        Text {
                            anchors.centerIn: parent
                            text: modelData
                            font.family: Theme.fontUi
                            font.pixelSize: 11
                            font.weight: active ? Font.DemiBold : Font.Medium
                            color: active ? Theme.accent : Theme.textSecondary
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.currentTab = index
                        }
                    }
                }
            }
        }

        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: Math.min(365, tabStack.implicitHeight)
            contentHeight: tabStack.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ColumnLayout {
                id: tabStack
                width: parent.width
                spacing: 10

                // TAB 0: VIDEO & IMAGE
                ColumnLayout {
                    visible: root.currentTab === 0
                    Layout.fillWidth: true
                    spacing: 9

                    Text {
                        text: "Render Quality"
                        font.family: Theme.fontUi
                        color: Theme.textSecondary
                        font.pixelSize: 11
                        font.weight: Font.Medium
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        PillOption {
                            Layout.fillWidth: true
                            label: "Eco"
                            active: player.qualityProfile === "eco"
                            onTriggered: {
                                player.setQualityProfile("eco");
                                Library.savedQualityProfile = "eco";
                            }
                        }
                        PillOption {
                            Layout.fillWidth: true
                            label: "Standard"
                            active: player.qualityProfile === "standard"
                            onTriggered: {
                                player.setQualityProfile("standard");
                                Library.savedQualityProfile = "standard";
                            }
                        }
                        PillOption {
                            Layout.fillWidth: true
                            label: "Ultra"
                            active: player.qualityProfile === "high"
                            onTriggered: {
                                player.setQualityProfile("high");
                                Library.savedQualityProfile = "high";
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Text {
                            text: "Hardware Decode"
                            font.family: Theme.fontUi
                            color: Theme.textSecondary
                            font.pixelSize: 11
                            Layout.fillWidth: true
                        }

                        PillOption {
                            label: "VA-API"
                            active: player.hwdecMode !== "no"
                            onTriggered: {
                                player.setHwdecMode("auto-safe");
                                Library.savedHwdecMode = "auto-safe";
                            }
                        }
                        PillOption {
                            label: "CPU"
                            active: player.hwdecMode === "no"
                            onTriggered: {
                                player.setHwdecMode("no");
                                Library.savedHwdecMode = "no";
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 5
                        Repeater {
                            model: [
                                { label: "Auto", val: "-1" },
                                { label: "16:9", val: "16:9" },
                                { label: "4:3", val: "4:3" },
                                { label: "21:9", val: "21:9" }
                            ]
                            delegate: PillOption {
                                required property var modelData
                                Layout.fillWidth: true
                                label: modelData.label
                                active: player.aspectOverride === modelData.val
                                onTriggered: player.setAspectOverride(modelData.val)
                            }
                        }
                        PillOption {
                            label: "↻ " + player.videoRotate + "°"
                            active: player.videoRotate !== 0
                            onTriggered: player.rotate90()
                        }
                    }

                    CompactSlider {
                        title: "Zoom"
                        value: player.videoZoom * 100
                        minVal: -25; maxVal: 100; step: 5; unit: "%"
                        onValueEdited: function(v) { player.setVideoZoom(v / 100.0); }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.divider }

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: "Color Adjustments"
                            font.family: Theme.fontUi
                            color: Theme.textSecondary
                            font.pixelSize: 11
                            font.weight: Font.Medium
                            Layout.fillWidth: true
                        }
                        PillOption {
                            label: "Reset"
                            active: false
                            onTriggered: {
                                player.resetVideoEq();
                                player.setVideoZoom(0);
                                player.setVideoRotate(0);
                                player.setAspectOverride("-1");
                            }
                        }
                    }

                    CompactSlider {
                        title: "Brightness"
                        value: player.brightness
                        minVal: -40; maxVal: 40; step: 1
                        onValueEdited: function(v) { player.setBrightness(v); }
                    }
                    CompactSlider {
                        title: "Contrast"
                        value: player.contrast
                        minVal: -40; maxVal: 40; step: 1
                        onValueEdited: function(v) { player.setContrast(v); }
                    }
                    CompactSlider {
                        title: "Saturation"
                        value: player.saturation
                        minVal: -50; maxVal: 50; step: 1
                        onValueEdited: function(v) { player.setSaturation(v); }
                    }
                    CompactSlider {
                        title: "Gamma"
                        value: player.gamma
                        minVal: -40; maxVal: 40; step: 1
                        onValueEdited: function(v) { player.setGamma(v); }
                    }
                }

                // TAB 1: AUDIO & SUBTITLES
                ColumnLayout {
                    visible: root.currentTab === 1
                    Layout.fillWidth: true
                    spacing: 9

                    Text {
                        text: "Audio Track"
                        font.family: Theme.fontUi
                        color: Theme.textSecondary
                        font.pixelSize: 11
                        font.weight: Font.Medium
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        Repeater {
                            model: player.audioTracks
                            delegate: Rectangle {
                                id: audRow
                                required property var modelData
                                readonly property bool selected: modelData.id === player.currentAudioId
                                Layout.fillWidth: true
                                height: 30
                                radius: 8
                                color: selected ? Theme.surfaceActive : Theme.surfaceWell

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 10
                                    anchors.rightMargin: 10
                                    Text {
                                        text: audRow.modelData.label
                                        font.family: Theme.fontUi
                                        color: Theme.textPrimary
                                        font.pixelSize: 11
                                        font.weight: audRow.selected ? Font.DemiBold : Font.Normal
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                    Text {
                                        visible: audRow.selected
                                        text: "check"
                                        font.family: Theme.fontIcons
                                        font.pixelSize: 15
                                        color: Theme.accent
                                    }
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: player.setAudioTrack(audRow.modelData.id)
                                }
                            }
                        }

                        Text {
                            visible: player.audioTracks.length === 0
                            text: "No audio tracks"
                            font.family: Theme.fontUi
                            color: Theme.textMuted
                            font.pixelSize: 11
                        }
                    }

                    CompactSlider {
                        title: "Audio Sync"
                        value: player.audioDelay
                        minVal: -3.0; maxVal: 3.0; step: 0.1; unit: "s"
                        onValueEdited: function(v) { player.setAudioDelay(v); }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.divider }

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: "Subtitles"
                            font.family: Theme.fontUi
                            color: Theme.textSecondary
                            font.pixelSize: 11
                            font.weight: Font.Medium
                            Layout.fillWidth: true
                        }
                        PillOption {
                            label: "Load File…"
                            active: false
                            onTriggered: {
                                const file = App.pickSubtitleFile(player.currentPath);
                                if (file !== "") {
                                    player.addExternalSubtitle(file);
                                }
                            }
                        }
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: 5

                        PillOption {
                            label: "Off"
                            active: player.currentSubId <= 0 || !player.subVisible
                            onTriggered: player.setSubtitleTrack(0)
                        }
                        Repeater {
                            model: player.subtitleTracks
                            delegate: PillOption {
                                required property var modelData
                                label: modelData.label
                                active: player.subVisible && player.currentSubId === modelData.id
                                onTriggered: player.setSubtitleTrack(modelData.id)
                            }
                        }
                    }

                    CompactSlider {
                        title: "Text Scale"
                        value: player.subScale * 100
                        minVal: 50; maxVal: 200; step: 5; unit: "%"
                        onValueEdited: function(v) { player.setSubScale(v / 100.0); }
                    }
                    CompactSlider {
                        title: "Sub Sync"
                        value: player.subDelay
                        minVal: -10.0; maxVal: 10.0; step: 0.1; unit: "s"
                        onValueEdited: function(v) { player.setSubDelay(v); }
                    }
                }

                // TAB 2: STREAM & PRECISION TOOLS
                ColumnLayout {
                    visible: root.currentTab === 2
                    Layout.fillWidth: true
                    spacing: 9

                    ToggleRow {
                        title: "Auto-Play Next Video"
                        checked: Library.autoNext
                        onToggled: function(v) { Library.autoNext = v; }
                    }

                    ToggleRow {
                        title: "Loop Current Video"
                        checked: player.loopFile
                        onToggled: function(v) { player.setLoopFile(v); }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.divider }

                    Text {
                        text: "A–B Loop & Frame Stepping"
                        font.family: Theme.fontUi
                        color: Theme.textSecondary
                        font.pixelSize: 11
                        font.weight: Font.Medium
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        PillOption {
                            Layout.fillWidth: true
                            label: player.abLoopA >= 0 ? ("A · " + App.formatTime(player.abLoopA)) : "Set A"
                            active: player.abLoopA >= 0
                            onTriggered: player.setAbLoopA()
                        }
                        PillOption {
                            Layout.fillWidth: true
                            label: player.abLoopB >= 0 ? ("B · " + App.formatTime(player.abLoopB)) : "Set B"
                            active: player.abLoopB >= 0
                            onTriggered: player.setAbLoopB()
                        }
                        PillOption {
                            label: "Clear"
                            active: false
                            onTriggered: player.clearAbLoop()
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        PillOption {
                            Layout.fillWidth: true
                            label: "‹ Frame"
                            onTriggered: player.frameBackStep()
                        }
                        PillOption {
                            Layout.fillWidth: true
                            label: "Frame ›"
                            onTriggered: player.frameStep()
                        }
                        PillOption {
                            Layout.fillWidth: true
                            label: "Snapshot"
                            onTriggered: player.takeScreenshot()
                        }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.divider }

                    // Apple QuickTime Inspector telemetry grid
                    GridLayout {
                        Layout.fillWidth: true
                        columns: 2
                        columnSpacing: 6
                        rowSpacing: 6

                        Repeater {
                            model: [
                                {
                                    k: "Resolution",
                                    v: player.videoWidth > 0 ? (player.videoWidth + " × " + player.videoHeight) : "—"
                                },
                                {
                                    k: "Frame Rate",
                                    v: player.estimatedFps > 0 ? (player.estimatedFps.toFixed(2) + " fps") : "—"
                                },
                                {
                                    k: "Video / Audio",
                                    v: (player.videoCodec !== "" ? player.videoCodec.toUpperCase() : "—")
                                       + " · "
                                       + (player.audioCodec !== "" ? player.audioCodec.toUpperCase() : "—")
                                },
                                {
                                    k: "Decoder",
                                    v: player.hwdecCurrent !== "" ? ("GPU (" + player.hwdecCurrent.toUpperCase() + ")") : "Software (CPU)"
                                }
                            ]
                            delegate: Rectangle {
                                required property var modelData
                                Layout.fillWidth: true
                                height: 42
                                radius: 9
                                color: Theme.surfaceWell

                                Column {
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.margins: 9
                                    spacing: 1

                                    Text {
                                        text: modelData.k
                                        font.family: Theme.fontUi
                                        font.pixelSize: 9
                                        color: Theme.textMuted
                                    }
                                    Text {
                                        width: parent.width
                                        text: modelData.v
                                        font.family: Theme.fontUi
                                        font.pixelSize: 11
                                        font.weight: Font.DemiBold
                                        font.features: ({ "tnum": 1 })
                                        color: Theme.textPrimary
                                        elide: Text.ElideRight
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

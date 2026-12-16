import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root

    required property bool isPlaying
    property bool recentDropdownOpen: false

    // Context menu state
    property bool ctxOpen: false
    property real ctxX: 0
    property real ctxY: 0
    property bool ctxIsFolder: false
    property string ctxPath: ""
    property bool ctxWatched: false

    color: Theme.sidebarBg

    Connections {
        target: Library
        function onCurrentVideoChanged() {
            Qt.callLater(function() {
                const row = Library.model.rowForFlatIndex(Library.currentVideoIndex);
                if (row >= 0 && row < treeView.count) {
                    treeView.positionViewAtIndex(row, ListView.Contain);
                }
            });
        }
    }

    // Reusable Circular Progress Ring (Apple Fitness / Podcasts grade)
    component ProgressRing: Canvas {
        id: ringCanvas
        property real progress: 0.0
        property real strokeWidth: 2.2
        property color trackColor: Qt.rgba(1, 1, 1, 0.14)
        property color fillColor: Theme.accent

        onProgressChanged: requestPaint()
        onFillColorChanged: requestPaint()
        onTrackColorChanged: requestPaint()
        onWidthChanged: requestPaint()

        onPaint: {
            const ctx = getContext("2d");
            ctx.reset();
            const cx = width / 2;
            const cy = height / 2;
            const r = Math.max(2, Math.min(cx, cy) - strokeWidth);

            ctx.lineWidth = strokeWidth;
            ctx.lineCap = "round";

            ctx.beginPath();
            ctx.arc(cx, cy, r, 0, Math.PI * 2);
            ctx.strokeStyle = trackColor.toString();
            ctx.stroke();

            const p = Math.max(0, Math.min(1, progress));
            if (p > 0.005) {
                ctx.beginPath();
                ctx.arc(cx, cy, r, -Math.PI / 2, -Math.PI / 2 + Math.PI * 2 * p);
                ctx.strokeStyle = fillColor.toString();
                ctx.stroke();
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.rightMargin: 1
        spacing: 0

        // 1. COURSE / LIBRARY HERO HEADER (macOS Sequoia / Apple TV Sidebar)
        Item {
            Layout.fillWidth: true
            implicitHeight: heroCol.implicitHeight + 22

            ColumnLayout {
                id: heroCol
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                anchors.topMargin: 12
                anchors.bottomMargin: 10
                spacing: 10

                // Folder title switcher + Open Folder button
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Rectangle {
                        Layout.fillWidth: true
                        height: 40
                        radius: 10
                        color: rootBtnMouse.containsMouse ? Theme.surfaceHover : "transparent"
                        Behavior on color { ColorAnimation { duration: Theme.animFast } }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 6
                            anchors.rightMargin: 6
                            spacing: 9

                            // Progress Ring Avatar
                            Item {
                                width: 28
                                height: 28

                                ProgressRing {
                                    anchors.fill: parent
                                    visible: Library.totalVideos > 0
                                    progress: Library.totalVideos > 0
                                        ? (Library.watchedVideos / Library.totalVideos)
                                        : 0
                                    strokeWidth: 2.4
                                    fillColor: (Library.watchedVideos === Library.totalVideos && Library.totalVideos > 0)
                                        ? Theme.success
                                        : Theme.accent
                                }

                                Text {
                                    anchors.centerIn: parent
                                    visible: Library.totalVideos === 0
                                    text: "video_library"
                                    font.family: Theme.fontIcons
                                    font.pixelSize: 16
                                    color: Theme.textSecondary
                                    renderType: Text.NativeRendering
                                }

                                Text {
                                    anchors.centerIn: parent
                                    visible: Library.totalVideos > 0
                                    text: Math.round((Library.watchedVideos / Math.max(1, Library.totalVideos)) * 100) + ""
                                    font.family: Theme.fontUi
                                    font.pixelSize: 8
                                    font.weight: Font.Bold
                                    font.features: ({ "tnum": 1 })
                                    color: Theme.textPrimary
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 3

                                    Text {
                                        text: Library.rootFolderName
                                        font.family: Theme.fontUi
                                        color: Theme.textPrimary
                                        font.pixelSize: 13
                                        font.weight: Font.DemiBold
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }

                                    Text {
                                        visible: Library.recentFolders.length > 0
                                        text: root.recentDropdownOpen ? "expand_less" : "expand_more"
                                        font.family: Theme.fontIcons
                                        font.pixelSize: 16
                                        color: Theme.textMuted
                                        renderType: Text.NativeRendering
                                    }
                                }

                                Text {
                                    Layout.fillWidth: true
                                    font.family: Theme.fontUi
                                    font.pixelSize: 10
                                    font.features: ({ "tnum": 1 })
                                    color: Theme.textMuted
                                    elide: Text.ElideRight
                                    text: {
                                        if (Library.totalVideos === 0) return "Choose a video folder";
                                        let s = Library.watchedVideos + " of " + Library.totalVideos;
                                        const durStr = App.formatHumanDuration(Library.totalDuration);
                                        if (durStr !== "") s += " · " + durStr;
                                        return s;
                                    }
                                }
                            }
                        }

                        MouseArea {
                            id: rootBtnMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                root.ctxOpen = false;
                                if (Library.recentFolders.length > 0) {
                                    root.recentDropdownOpen = !root.recentDropdownOpen;
                                } else {
                                    const folder = App.pickFolder(Library.rootFolder);
                                    if (folder !== "") Library.openFolder(folder);
                                }
                            }
                        }
                    }

                    IconButton {
                        iconName: "folder_open"
                        tooltipText: "Open Folder (O)"
                        buttonSize: 32
                        iconSize: 18
                        circular: true
                        onClicked: {
                            root.recentDropdownOpen = false;
                            root.ctxOpen = false;
                            const folder = App.pickFolder(Library.rootFolder);
                            if (folder !== "") Library.openFolder(folder);
                        }
                    }
                }

                // RECENT FOLDERS INLINE POPOVER CARD
                Rectangle {
                    visible: root.recentDropdownOpen && Library.recentFolders.length > 0
                    Layout.fillWidth: true
                    implicitHeight: Math.min(196, recentCol.implicitHeight + 10)
                    radius: 12
                    color: Theme.surface
                    border.width: 1
                    border.color: Theme.rimSubtle
                    clip: true

                    Flickable {
                        anchors.fill: parent
                        anchors.margins: 5
                        contentHeight: recentCol.implicitHeight
                        clip: true

                        ColumnLayout {
                            id: recentCol
                            width: parent.width
                            spacing: 2

                            Repeater {
                                model: Library.recentFolders
                                delegate: Rectangle {
                                    id: recItem
                                    required property var modelData
                                    readonly property bool isCur: modelData.path === Library.rootFolder
                                    Layout.fillWidth: true
                                    height: 30
                                    radius: 8
                                    color: isCur
                                        ? Theme.accentSoft
                                        : (recMouse.containsMouse ? Theme.surfaceHover : "transparent")

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 8
                                        anchors.rightMargin: 8
                                        spacing: 7

                                        Text {
                                            text: "folder"
                                            font.family: Theme.fontIcons
                                            font.pixelSize: 14
                                            font.variableAxes: ({ "FILL": recItem.isCur ? 1 : 0, "wght": 400 })
                                            color: recItem.isCur ? Theme.accent : Theme.textSecondary
                                        }

                                        Text {
                                            text: recItem.modelData.name
                                            font.family: Theme.fontUi
                                            color: recItem.isCur ? Theme.accent : Theme.textPrimary
                                            font.pixelSize: 11
                                            font.weight: recItem.isCur ? Font.DemiBold : Font.Normal
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }

                                        Text {
                                            text: recItem.modelData.videoCount + ""
                                            color: Theme.textMuted
                                            font.family: Theme.fontUi
                                            font.pixelSize: 10
                                            font.features: ({ "tnum": 1 })
                                        }
                                    }

                                    MouseArea {
                                        id: recMouse
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            root.recentDropdownOpen = false;
                                            Library.openFolder(recItem.modelData.path);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // MACOS BORDERLESS INSET SEARCH BAR
                Rectangle {
                    Layout.fillWidth: true
                    height: 32
                    radius: 9
                    color: Theme.surfaceWell
                    border.width: searchInput.activeFocus ? 1.5 : 0
                    border.color: searchInput.activeFocus ? Theme.accentRing : "transparent"

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 9
                        anchors.rightMargin: 6
                        spacing: 6

                        Text {
                            text: "search"
                            font.family: Theme.fontIcons
                            font.pixelSize: 15
                            color: searchInput.activeFocus ? Theme.textPrimary : Theme.textMuted
                            renderType: Text.NativeRendering
                        }

                        TextInput {
                            id: searchInput
                            Layout.fillWidth: true
                            font.family: Theme.fontUi
                            color: Theme.textPrimary
                            font.pixelSize: 12
                            selectByMouse: true
                            clip: true
                            onTextChanged: Library.searchQuery = text

                            Text {
                                visible: parent.text === ""
                                text: "Search library…"
                                font.family: Theme.fontUi
                                color: Theme.textMuted
                                font.pixelSize: 12
                                anchors.verticalCenter: parent.verticalCenter
                            }

                            Keys.onEscapePressed: {
                                text = "";
                                focus = false;
                            }
                        }

                        IconButton {
                            visible: searchInput.text !== ""
                            iconName: "cancel"
                            filled: true
                            buttonSize: 20
                            iconSize: 14
                            circular: true
                            iconColor: Theme.textMuted
                            onClicked: {
                                searchInput.text = "";
                                searchInput.focus = false;
                            }
                        }
                    }
                }

                // APPLE SLIDING SEGMENTED CONTROL + COMPACT TREE ACTIONS
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    // 2-Segment Sliding Pill: MP4 | All
                    Rectangle {
                        id: formatSeg
                        Layout.preferredWidth: 112
                        height: 26
                        radius: 8
                        color: Theme.surfaceWell

                        readonly property real halfW: (width - 4) / 2

                        Rectangle {
                            x: Library.mp4Only ? 2 : (2 + formatSeg.halfW)
                            y: 2
                            width: formatSeg.halfW
                            height: parent.height - 4
                            radius: 6
                            color: Theme.accentSoft
                            border.width: 1
                            border.color: Theme.accentRing
                            Behavior on x { NumberAnimation { duration: 170; easing.type: Easing.OutQuint } }
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 2
                            spacing: 0

                            Item {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                Text {
                                    anchors.centerIn: parent
                                    text: "MP4"
                                    font.family: Theme.fontUi
                                    font.pixelSize: 10
                                    font.weight: Library.mp4Only ? Font.DemiBold : Font.Medium
                                    color: Library.mp4Only ? Theme.accent : Theme.textMuted
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: Library.mp4Only = true
                                }
                            }

                            Item {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                Text {
                                    anchors.centerIn: parent
                                    text: "All"
                                    font.family: Theme.fontUi
                                    font.pixelSize: 10
                                    font.weight: !Library.mp4Only ? Font.DemiBold : Font.Medium
                                    color: !Library.mp4Only ? Theme.accent : Theme.textMuted
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: Library.mp4Only = false
                                }
                            }
                        }
                    }

                    // Unwatched filter capsule
                    Rectangle {
                        implicitWidth: unwLabel.implicitWidth + 14
                        height: 26
                        radius: 8
                        color: Library.unwatchedOnly
                            ? Theme.accentSoft
                            : (unwMouse.containsMouse ? Theme.surfaceHover : Theme.surfaceWell)
                        border.width: 1
                        border.color: Library.unwatchedOnly ? Theme.accentRing : "transparent"
                        Behavior on color { ColorAnimation { duration: Theme.animFast } }

                        Text {
                            id: unwLabel
                            anchors.centerIn: parent
                            text: "Unwatched"
                            font.family: Theme.fontUi
                            font.pixelSize: 10
                            font.weight: Library.unwatchedOnly ? Font.DemiBold : Font.Medium
                            color: Library.unwatchedOnly ? Theme.accent : Theme.textSecondary
                        }

                        MouseArea {
                            id: unwMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: Library.unwatchedOnly = !Library.unwatchedOnly
                        }
                    }

                    Item { Layout.fillWidth: true }

                    IconButton {
                        iconName: "unfold_more"
                        tooltipText: "Expand All"
                        buttonSize: 24
                        iconSize: 15
                        circular: true
                        iconColor: Theme.textSecondary
                        onClicked: Library.expandAll()
                    }
                    IconButton {
                        iconName: "unfold_less"
                        tooltipText: "Collapse All"
                        buttonSize: 24
                        iconSize: 15
                        circular: true
                        iconColor: Theme.textSecondary
                        onClicked: Library.collapseAll()
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: Theme.divider
        }

        // 2. HIERARCHICAL TREE LIST VIEW
        Item {
            id: listContainer
            Layout.fillWidth: true
            Layout.fillHeight: true

            ListView {
                id: treeView
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                anchors.topMargin: 6
                anchors.bottomMargin: 6
                spacing: 2
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: Library.model

                onContentYChanged: root.ctxOpen = false

                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AsNeeded
                    width: 4
                    contentItem: Rectangle {
                        implicitWidth: 4
                        radius: 2
                        color: Qt.rgba(1, 1, 1, 0.18)
                    }
                }

                delegate: Item {
                    id: rowDelegate
                    required property bool isFolder
                    required property string name
                    required property string displayName
                    required property string cleanTitle
                    required property string badge
                    required property string extension
                    required property string path
                    required property int depth
                    required property bool expanded
                    required property int videoCount
                    required property int watchedCount
                    required property double duration
                    required property double progress
                    required property bool watched
                    required property bool isCurrent

                    width: treeView.width
                    height: isFolder ? 34 : 40

                    Rectangle {
                        id: rowBg
                        anchors.fill: parent
                        radius: 9
                        color: {
                            if (rowDelegate.isCurrent) return Theme.accentSoft;
                            if (rowMouse.containsMouse) return Theme.surfaceWell;
                            return "transparent";
                        }
                        Behavior on color { ColorAnimation { duration: 90 } }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8 + Math.min(4, rowDelegate.depth) * 13
                            anchors.rightMargin: 9
                            spacing: 7

                            // LEFT INDICATOR: Chevron (Folder) OR Equalizer / Check / Ring / Index Badge (Video)
                            Item {
                                width: rowDelegate.isFolder ? 16 : 22
                                height: 22

                                // 1) Folder rotating disclosure chevron
                                Text {
                                    visible: rowDelegate.isFolder
                                    anchors.centerIn: parent
                                    text: "chevron_right"
                                    font.family: Theme.fontIcons
                                    font.pixelSize: 16
                                    color: Theme.textMuted
                                    renderType: Text.NativeRendering
                                    rotation: rowDelegate.expanded ? 90 : 0
                                    Behavior on rotation { NumberAnimation { duration: 150; easing.type: Easing.OutCubic } }
                                }

                                // 2) Video currently playing: animated 3-bar Apple Music equalizer
                                Row {
                                    visible: !rowDelegate.isFolder && rowDelegate.isCurrent
                                    anchors.centerIn: parent
                                    spacing: 2
                                    height: 12

                                    Repeater {
                                        model: [
                                            { dur: 360, lo: 4, hi: 12 },
                                            { dur: 280, lo: 6, hi: 13 },
                                            { dur: 410, lo: 3, hi: 10 }
                                        ]
                                        delegate: Rectangle {
                                            id: eqBar
                                            required property var modelData
                                            width: 2.4
                                            height: root.isPlaying ? modelData.hi : 5
                                            radius: 1.2
                                            anchors.bottom: parent.bottom
                                            color: Theme.accent

                                            SequentialAnimation on height {
                                                running: !rowDelegate.isFolder && rowDelegate.isCurrent && root.isPlaying
                                                loops: Animation.Infinite
                                                NumberAnimation { to: eqBar.modelData.lo; duration: eqBar.modelData.dur; easing.type: Easing.InOutSine }
                                                NumberAnimation { to: eqBar.modelData.hi; duration: eqBar.modelData.dur; easing.type: Easing.InOutSine }
                                            }
                                        }
                                    }
                                }

                                // 3) Video watched (and not active): filled Apple Green check
                                Text {
                                    visible: !rowDelegate.isFolder && !rowDelegate.isCurrent && rowDelegate.watched
                                    anchors.centerIn: parent
                                    text: "check_circle"
                                    font.family: Theme.fontIcons
                                    font.pixelSize: 16
                                    font.variableAxes: ({ "FILL": 1, "wght": 500, "opsz": 20 })
                                    color: Theme.success
                                    renderType: Text.NativeRendering
                                }

                                // 4) Video partially watched: mini circular progress ring
                                ProgressRing {
                                    visible: !rowDelegate.isFolder && !rowDelegate.isCurrent && !rowDelegate.watched && rowDelegate.progress > 0.03
                                    anchors.centerIn: parent
                                    width: 15
                                    height: 15
                                    strokeWidth: 2.0
                                    progress: rowDelegate.progress
                                    fillColor: Theme.accent
                                }

                                // 5) Unwatched fresh video: subtle tabular index badge or dot
                                Rectangle {
                                    visible: !rowDelegate.isFolder && !rowDelegate.isCurrent && !rowDelegate.watched && rowDelegate.progress <= 0.03
                                    anchors.centerIn: parent
                                    width: rowDelegate.badge !== "" ? Math.max(20, idxTxt.implicitWidth + 6) : 6
                                    height: rowDelegate.badge !== "" ? 17 : 6
                                    radius: rowDelegate.badge !== "" ? 5 : 3
                                    color: rowDelegate.badge !== "" ? Theme.surfaceWell : Qt.rgba(1, 1, 1, 0.20)

                                    Text {
                                        id: idxTxt
                                        visible: rowDelegate.badge !== ""
                                        anchors.centerIn: parent
                                        text: rowDelegate.badge
                                        font.family: Theme.fontUi
                                        font.pixelSize: 9
                                        font.weight: Font.DemiBold
                                        font.features: ({ "tnum": 1 })
                                        color: Theme.textMuted
                                    }
                                }

                                MouseArea {
                                    visible: !rowDelegate.isFolder
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: function(mouse) {
                                        mouse.accepted = true;
                                        Library.toggleWatched(rowDelegate.path);
                                    }
                                }
                            }

                            // Folder section badge pill (e.g. "1.1")
                            Rectangle {
                                visible: rowDelegate.isFolder && rowDelegate.badge !== ""
                                implicitWidth: fBadgeTxt.implicitWidth + 10
                                height: 18
                                radius: 5
                                color: (rowDelegate.watchedCount === rowDelegate.videoCount && rowDelegate.videoCount > 0)
                                    ? Qt.rgba(Theme.success.r, Theme.success.g, Theme.success.b, 0.16)
                                    : Theme.surfaceWell

                                Text {
                                    id: fBadgeTxt
                                    anchors.centerIn: parent
                                    text: rowDelegate.badge
                                    font.family: Theme.fontUi
                                    font.pixelSize: 10
                                    font.weight: Font.DemiBold
                                    font.features: ({ "tnum": 1 })
                                    color: (rowDelegate.watchedCount === rowDelegate.videoCount && rowDelegate.videoCount > 0)
                                        ? Theme.success
                                        : Theme.textSecondary
                                }
                            }

                            // Folder fallback icon when unnumbered
                            Text {
                                visible: rowDelegate.isFolder && rowDelegate.badge === ""
                                text: "folder"
                                font.family: Theme.fontIcons
                                font.pixelSize: 15
                                font.variableAxes: ({ "FILL": 1, "wght": 400 })
                                color: Theme.textSecondary
                                renderType: Text.NativeRendering
                            }

                            // Clean human title
                            Text {
                                Layout.fillWidth: true
                                text: rowDelegate.cleanTitle
                                font.family: Theme.fontUi
                                elide: Text.ElideRight
                                font.pixelSize: 12
                                font.weight: rowDelegate.isFolder
                                    ? Font.DemiBold
                                    : (rowDelegate.isCurrent ? Font.DemiBold : Font.Normal)
                                color: {
                                    if (rowDelegate.isCurrent) return Theme.accent;
                                    if (rowDelegate.isFolder) return Theme.textPrimary;
                                    if (rowDelegate.watched) return Theme.textMuted;
                                    return Theme.textPrimary;
                                }
                            }

                            // Right metadata: folder count fraction OR tabular duration
                            Text {
                                visible: rowDelegate.isFolder || rowDelegate.duration > 0
                                text: rowDelegate.isFolder
                                    ? (rowDelegate.watchedCount > 0
                                        ? (rowDelegate.watchedCount + "/" + rowDelegate.videoCount)
                                        : ("" + rowDelegate.videoCount))
                                    : App.formatTime(rowDelegate.duration)
                                font.family: Theme.fontUi
                                font.pixelSize: 10
                                font.weight: Font.Medium
                                font.features: ({ "tnum": 1 })
                                color: rowDelegate.isCurrent ? Theme.accent : Theme.textMuted
                            }
                        }

                        MouseArea {
                            id: rowMouse
                            anchors.fill: parent
                            anchors.leftMargin: rowDelegate.isFolder ? 0 : (32 + Math.min(4, rowDelegate.depth) * 13)
                            hoverEnabled: true
                            acceptedButtons: Qt.LeftButton | Qt.RightButton
                            cursorShape: Qt.PointingHandCursor
                            onClicked: function(mouse) {
                                if (mouse.button === Qt.RightButton) {
                                    const pt = rowMouse.mapToItem(listContainer, mouse.x, mouse.y);
                                    root.ctxIsFolder = rowDelegate.isFolder;
                                    root.ctxPath = rowDelegate.path;
                                    root.ctxWatched = rowDelegate.watched;
                                    root.ctxX = Math.max(8, Math.min(listContainer.width - 216, pt.x));
                                    root.ctxY = Math.max(8, Math.min(listContainer.height - 140, pt.y));
                                    root.ctxOpen = true;
                                    return;
                                }
                                root.ctxOpen = false;
                                if (rowDelegate.isFolder) {
                                    Library.toggleFolderExpanded(rowDelegate.path);
                                } else {
                                    Library.selectVideo(rowDelegate.path, true);
                                }
                            }
                        }
                    }
                }
            }

            // RIGHT-CLICK CONTEXT MENU (macOS Sequoia dark popover)
            MouseArea {
                visible: root.ctxOpen
                anchors.fill: parent
                onPressed: root.ctxOpen = false
            }

            Rectangle {
                visible: root.ctxOpen
                x: root.ctxX
                y: root.ctxY
                width: 210
                height: ctxCol.implicitHeight + 10
                radius: 11
                color: Theme.popoverTint
                border.width: 1
                border.color: Theme.rimLight

                ColumnLayout {
                    id: ctxCol
                    anchors.fill: parent
                    anchors.margins: 5
                    spacing: 2

                    component CtxItem: Rectangle {
                        id: ci
                        property string label: ""
                        property string icon: ""
                        signal triggered()

                        Layout.fillWidth: true
                        height: 28
                        radius: 7
                        color: cim.containsMouse ? Theme.accentSoft : "transparent"

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            spacing: 8
                            Text {
                                text: ci.icon
                                font.family: Theme.fontIcons
                                font.pixelSize: 15
                                color: cim.containsMouse ? Theme.accent : Theme.textSecondary
                            }
                            Text {
                                text: ci.label
                                font.family: Theme.fontUi
                                font.pixelSize: 11
                                font.weight: Font.Medium
                                color: Theme.textPrimary
                                Layout.fillWidth: true
                            }
                        }

                        MouseArea {
                            id: cim
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                root.ctxOpen = false;
                                ci.triggered();
                            }
                        }
                    }

                    CtxItem {
                        visible: !root.ctxIsFolder
                        icon: "play_arrow"
                        label: "Play"
                        onTriggered: Library.selectVideo(root.ctxPath, true)
                    }

                    CtxItem {
                        visible: !root.ctxIsFolder
                        icon: root.ctxWatched ? "radio_button_unchecked" : "check_circle"
                        label: root.ctxWatched ? "Mark as Unwatched" : "Mark as Watched"
                        onTriggered: Library.toggleWatched(root.ctxPath)
                    }

                    CtxItem {
                        visible: !root.ctxIsFolder
                        icon: "restart_alt"
                        label: "Reset Progress"
                        onTriggered: Library.resetProgress(root.ctxPath)
                    }

                    CtxItem {
                        visible: root.ctxIsFolder
                        icon: "done_all"
                        label: "Mark Section as Watched"
                        onTriggered: Library.markFolderWatched(root.ctxPath, true)
                    }

                    CtxItem {
                        visible: root.ctxIsFolder
                        icon: "remove_done"
                        label: "Reset Section Progress"
                        onTriggered: Library.markFolderWatched(root.ctxPath, false)
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.divider }

                    CtxItem {
                        icon: "folder_open"
                        label: "Show in File Manager"
                        onTriggered: App.revealInFileManager(root.ctxPath)
                    }
                }
            }

            // Empty / Scanning state inside sidebar
            ColumnLayout {
                anchors.centerIn: parent
                width: parent.width - 40
                spacing: 8
                visible: treeView.count === 0

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: Library.scanning ? "progress_activity" : "video_library"
                    font.family: Theme.fontIcons
                    font.pixelSize: 28
                    color: Theme.textMuted
                    renderType: Text.NativeRendering
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    font.family: Theme.fontUi
                    color: Theme.textMuted
                    font.pixelSize: 11
                    lineHeight: 1.25
                    text: {
                        if (Library.scanning) return "Indexing library…";
                        if (Library.rootFolder === "") return "Open a course or video folder";
                        if (Library.searchQuery !== "" || Library.unwatchedOnly) return "No matching videos";
                        return Library.mp4Only
                            ? "No MP4 files found.\nSwitch filter above to “All”."
                            : "No video files found.";
                    }
                }
            }
        }
    }

    // Subtle hairline separator & resize handle
    Rectangle {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        width: 1
        color: Theme.divider
    }

    MouseArea {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        width: 5
        cursorShape: Qt.SizeHorCursor
        property real startX: 0
        property int startWidth: 308
        onPressed: function(mouse) {
            startX = mapToGlobal(mouse.x, 0).x;
            startWidth = Library.sidebarWidth;
        }
        onPositionChanged: function(mouse) {
            if (pressed) {
                const dx = mapToGlobal(mouse.x, 0).x - startX;
                Library.sidebarWidth = Math.round(startWidth + dx);
            }
        }
    }
}

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Effects
import QtQuick.Layouts
import QtCore

ApplicationWindow {
    id: window
    width: 1100
    height: 700
    minimumWidth: 800
    minimumHeight: 500
    visible: true
    title: "kute"
    color: theme.background
    flags: Qt.Window | Qt.FramelessWindowHint | Qt.WindowSystemMenuHint | Qt.WindowMinMaxButtonsHint

    property int currentPage: 0
    property bool settingsOpen: false
    property double lastSearchClose: 0
    property string activeRenderer: ""

    readonly property bool floatingSearchOpen: window.settingsOpen
        && nowPlayingOverlay
        && nowPlayingOverlay.currentTab === nowPlayingOverlay.tabSearch

    readonly property bool anyModalOpen: window.settingsOpen

    readonly property bool editAvailable: {
        if (currentPage === 0) {
            if (library.showOnlyLiked) return false
            if (library.sortField !== "custom") return false
            return library.filterArtist === ""
                && library.filterAlbum === ""
                && library.filterText === ""
        }
        if (currentPage === 3) return library.filterText === ""
        if (currentPage === 2 && browseView.currentTab === 0) return true
        return false
    }

    property alias albedoChibiEnabled: chibiSettings.albedoChibiEnabled

    Settings {
        id: chibiSettings
        category: "Appearance"
        property bool albedoChibiEnabled: false
    }

    function closeFloatingSearch() {
        if (!window.settingsOpen) return
        window.settingsOpen = false
        window.lastSearchClose = Date.now()
    }

    function openModal(tab) {
        closeFloatingSearch()

        if (trackListPage) {
            trackListPage.closeSort()
            trackListPage.closeAddMenu()
        }

        if (browseView) browseView.closePlaylistsDialogs()

        nowPlayingOverlay.currentTab = tab
        window.settingsOpen = true
    }

    function toggleSearch() {
        if (window.floatingSearchOpen) {
            window.settingsOpen = false
            window.lastSearchClose = Date.now()
        } else {
            if (Date.now() - window.lastSearchClose < 250) return

            if (trackListPage) {
                trackListPage.closeSort()
                trackListPage.closeAddMenu()
            }

            if (browseView) browseView.closePlaylistsDialogs()

            nowPlayingOverlay.currentTab = nowPlayingOverlay.tabSearch
            window.settingsOpen = true
        }
    }

    function toggleSettings() {
        if (settingsOpen && nowPlayingOverlay.currentTab === nowPlayingOverlay.tabSettings) {
            window.settingsOpen = false
        } else {
            openModal(nowPlayingOverlay.tabSettings)
        }
    }

    function toggleMetadata() {
        if (!library.hasCurrent) return

        if (settingsOpen && nowPlayingOverlay.currentTab === nowPlayingOverlay.tabTrack) {
            window.settingsOpen = false
        } else {
            openModal(nowPlayingOverlay.tabTrack)
        }
    }

    function toggleLyrics() {
        if (!library.hasCurrent) return

        if (settingsOpen && nowPlayingOverlay.currentTab === nowPlayingOverlay.tabLyrics) {
            window.settingsOpen = false
        } else {
            openModal(nowPlayingOverlay.tabLyrics)
        }
    }

    function handleCtrlS() {
        if (settingsOpen && nowPlayingOverlay.currentTab === nowPlayingOverlay.tabTrack)
            nowPlayingOverlay.performTrackSave()
    }

    function togglePlayPause() {
        library.togglePlayPause()
    }

    function openFolderDialog() {
        folderDialog.open()
    }

    function toggleInfoPanel() {
        library.infoPanelVisible = !library.infoPanelVisible
    }

    function refreshLibrary() {
        if (trackListPage) {
            trackListPage.triggerRefresh()
        } else {
            library.refreshLibrary()
        }
    }

    function toggleCurrentLike() {
        if (library.showOnlyLiked && library.isCurrentLiked() && trackListPage) {
            trackListPage.deleteCurrentLikedTrack()
        } else {
            library.toggleCurrentLike()
        }
    }

    function toggleEdit() {
        if (currentPage === 2 && browseView.currentTab !== 0) return

        if (currentPage === 0) {
            if (library.showOnlyLiked) return
            if (library.filterArtist !== "" || library.filterAlbum !== "") return
            if (library.filterText !== "") return

            if (library.sortField !== "custom")
                library.applySort("custom", true)
        } else if (currentPage === 3) {
            if (library.filterText !== "") return
        } else if (currentPage !== 2) {
            return
        }

        library.toggleEditMode()
    }

    function syncPlaybackContext() {
        if (library.activePlaylistId !== "") {
            library.setPlaybackContext("playlist")
        } else {
            library.setPlaybackContext("library")
        }

        if (library.editMode && !window.editAvailable)
            library.toggleEditMode()
    }

    function goToHome() {
        library.clearFilter()
        library.setActivePlaylist("")
        closeFloatingSearch()

        if (trackListPage) {
            trackListPage.closeSort()
            trackListPage.closeAddMenu()
        }

        if (browseView)
            browseView.closePlaylistsDialogs()

        library.setPlaybackContext("library")
        window.currentPage = 0
        navRail.currentIndex = 0
        Qt.callLater(window.syncPlaybackContext)
    }

    function goToArtists() {
        library.clearFilter()
        library.setActivePlaylist("")
        library.showOnlyLiked = false
        closeFloatingSearch()

        if (trackListPage) {
            trackListPage.closeSort()
            trackListPage.closeAddMenu()
        }

        if (browseView)
            browseView.closePlaylistsDialogs()

        library.setPlaybackContext("library")
        window.currentPage = 2
        navRail.currentIndex = 1
        Qt.callLater(window.syncPlaybackContext)
    }

    function prevTrack() {
        library.prev()
    }

    function nextTrack() {
        library.next()
    }

    function seekBackward() {
        if (!library.hasCurrent || library.duration <= 0) return
        library.seek(Math.max(0, library.position - 3000))
    }

    function seekForward() {
        if (!library.hasCurrent || library.duration <= 0) return
        library.seek(Math.min(library.duration, library.position + 3000))
    }

    function handleGlobalClick(gx, gy) {
    }

    function navigateToPlaylist(id, name, shouldScroll) {
        window.settingsOpen = false
        window.lastSearchClose = Date.now()
        library.clearFilter()
        library.setActivePlaylist(id)

        if (trackListPage) {
            trackListPage.closeSort()
            trackListPage.closeAddMenu()
        }

        if (browseView)
            browseView.closePlaylistsDialogs()

        window.currentPage = 3
        navRail.currentIndex = 1

        if (shouldScroll) {
            Qt.callLater(function() {
                if (playlistDetailPage)
                    playlistDetailPage.scrollToCurrent()
            })
        }

        Qt.callLater(window.syncPlaybackContext)
    }

    function navigateToArtist(name, shouldScroll) {
        window.settingsOpen = false
        window.lastSearchClose = Date.now()
        library.clearFilter()
        library.setActivePlaylist("")
        library.setFilterArtist(name)
        window.currentPage = 0
        navRail.currentIndex = 1

        if (shouldScroll)
            Qt.callLater(window.scrollToCurrentTrack)
    }

    function navigateToAlbum(name, shouldScroll) {
        window.settingsOpen = false
        window.lastSearchClose = Date.now()
        library.clearFilter()
        library.setActivePlaylist("")
        library.setFilterAlbum(name)
        window.currentPage = 0
        navRail.currentIndex = 1

        if (shouldScroll)
            Qt.callLater(window.scrollToCurrentTrack)
    }

    function navigateToAll(shouldScroll) {
        window.settingsOpen = false
        window.lastSearchClose = Date.now()
        library.clearFilter()
        library.setActivePlaylist("")
        window.currentPage = 0
        navRail.currentIndex = 0

        if (shouldScroll)
            Qt.callLater(window.scrollToCurrentTrack)
    }

    function scrollToCurrentTrack() {
        if (trackListPage)
            trackListPage.scrollToCurrent()
    }

    Connections {
        target: library

        function onFilterArtistChanged() {
            if (library.editMode && library.filterArtist !== "")
                library.toggleEditMode()
        }

        function onFilterAlbumChanged() {
            if (library.editMode && library.filterAlbum !== "")
                library.toggleEditMode()
        }

        function onFilterTextChanged() {
            if (library.editMode && library.filterText !== "")
                library.toggleEditMode()
        }

        function onShowOnlyLikedChanged() {
            if (library.editMode && library.showOnlyLiked)
                library.toggleEditMode()
        }

        function onSearchShouldClose() {
            window.closeFloatingSearch()
        }
    }

    FolderDialog {
        id: folderDialog
        title: "Select music folder"

        onAccepted: {
            library.loadFolder(selectedFolder.toString())
            window.goToHome()
        }
    }

    Item {
        id: mainContent
        anchors.fill: parent
        layer.enabled: window.settingsOpen

        layer.effect: MultiEffect {
            blurEnabled: true
            blur: 0.7
            blurMax: 64
        }

        Rectangle {
            anchors.fill: parent
            color: theme.background
        }

        RowLayout {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.leftMargin: theme.hideNavBar ? 16 : 86
            anchors.rightMargin: 16
            anchors.topMargin: theme.hideHeader ? 16 : 70
            anchors.bottomMargin: 88
            spacing: library.infoPanelVisible ? 10 : 0

            Behavior on spacing {
                NumberAnimation {
                    duration: 400
                    easing.type: Easing.OutCubic
                }
            }

            Behavior on anchors.leftMargin {
                NumberAnimation {
                    duration: 320
                    easing.type: Easing.OutCubic
                }
            }

            Behavior on anchors.topMargin {
                NumberAnimation {
                    duration: 320
                    easing.type: Easing.OutCubic
                }
            }

            Rectangle {
                id: mainContentPanel
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 16
                color: theme.surface
                border.color: Qt.rgba(theme.outline.r, theme.outline.g, theme.outline.b, 0.18)
                border.width: 1
                clip: true

                Item {
                    anchors.fill: parent
                    anchors.margins: 6
                    clip: true

                    TrackList {
                        id: trackListPage
                        anchors.fill: parent
                        visible: window.currentPage === 0
                        opacity: visible ? 1 : 0
                        x: visible ? 0 : -20

                        Behavior on opacity {
                            NumberAnimation {
                                duration: 260
                                easing.type: Easing.OutCubic
                            }
                        }

                        Behavior on x {
                            NumberAnimation {
                                duration: 320
                                easing.type: Easing.OutCubic
                            }
                        }

                        onBackRequested: {
                            window.currentPage = 2
                            navRail.currentIndex = 1
                            window.closeFloatingSearch()
                        }

                        onTrackActivated: window.closeFloatingSearch()
                    }

                    Browse {
                        id: browseView
                        anchors.fill: parent
                        visible: window.currentPage === 2
                        opacity: visible ? 1 : 0
                        x: visible ? 0 : -20

                        Behavior on opacity {
                            NumberAnimation {
                                duration: 260
                                easing.type: Easing.OutCubic
                            }
                        }

                        Behavior on x {
                            NumberAnimation {
                                duration: 320
                                easing.type: Easing.OutCubic
                            }
                        }

                        onArtistSelected: (name) => {
                            window.closeFloatingSearch()
                            library.clearFilter()
                            library.setActivePlaylist("")
                            library.setFilterArtist(name)
                            window.currentPage = 0
                            navRail.currentIndex = 1
                            Qt.callLater(window.scrollToCurrentTrack)
                        }

                        onAlbumSelected: (name) => {
                            window.closeFloatingSearch()
                            library.clearFilter()
                            library.setActivePlaylist("")
                            library.setFilterAlbum(name)
                            window.currentPage = 0
                            navRail.currentIndex = 1
                            Qt.callLater(window.scrollToCurrentTrack)
                        }

                        onPlaylistOpened: (id, name) => {
                            library.clearFilter()
                            library.setActivePlaylist(id)
                            window.closeFloatingSearch()

                            if (trackListPage) {
                                trackListPage.closeSort()
                                trackListPage.closeAddMenu()
                            }

                            window.currentPage = 3
                            navRail.currentIndex = 1
                            Qt.callLater(window.syncPlaybackContext)
                        }

                        onBrowseActivated: window.closeFloatingSearch()
                        onContextChanged: Qt.callLater(window.syncPlaybackContext)
                    }

                    Discover {
                        id: discoverPage
                        searchManager: musicSearch
                        anchors.fill: parent
                        visible: window.currentPage === 4
                        opacity: visible ? 1 : 0
                        x: visible ? 0 : -20

                        Behavior on opacity {
                            NumberAnimation {
                                duration: 260
                                easing.type: Easing.OutCubic
                            }
                        }

                        Behavior on x {
                            NumberAnimation {
                                duration: 320
                                easing.type: Easing.OutCubic
                            }
                        }
                    }

                    PlaylistDetail {
                        id: playlistDetailPage
                        anchors.fill: parent
                        visible: window.currentPage === 3
                        opacity: visible ? 1 : 0
                        x: visible ? 0 : -20

                        Behavior on opacity {
                            NumberAnimation {
                                duration: 260
                                easing.type: Easing.OutCubic
                            }
                        }

                        Behavior on x {
                            NumberAnimation {
                                duration: 320
                                easing.type: Easing.OutCubic
                            }
                        }

                        playlistId: library.activePlaylistId
                        playlistName: library.activePlaylistName

                        onBackRequested: {
                            library.setActivePlaylist("")
                            window.currentPage = 2
                            navRail.currentIndex = 1
                            Qt.callLater(window.syncPlaybackContext)
                        }

                        onPlaylistActivated: window.closeFloatingSearch()
                    }
                }
            }

            Item {
                id: infoSlot
                Layout.fillHeight: true
                Layout.preferredWidth: library.infoPanelVisible ? 260 : 0
                Layout.minimumWidth: 0
                clip: true

                Behavior on Layout.preferredWidth {
                    NumberAnimation {
                        duration: 400
                        easing.type: Easing.OutCubic
                    }
                }

                InfoPanel {
                    id: infoPanel
                    anchors.fill: parent
                    opacity: library.infoPanelVisible ? 1 : 0

                    Behavior on opacity {
                        NumberAnimation {
                            duration: 300
                            easing.type: Easing.OutCubic
                        }
                    }

                    onRequestFullscreen: fullscreenPlayer.show()
                }
            }
        }

        Rectangle {
            id: header
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            y: theme.hideHeader ? -44 : 16

            Behavior on y {
                NumberAnimation {
                    duration: 320
                    easing.type: Easing.OutCubic
                }
            }

            height: 44
            radius: 16
            color: theme.surface
            border.color: Qt.rgba(theme.outline.r, theme.outline.g, theme.outline.b, 0.18)
            border.width: 1

            MouseArea {
                anchors.fill: parent
                enabled: !theme.hideHeader
                onPressed: window.startSystemMove()
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 18
                anchors.rightMargin: 8
                spacing: 6
                enabled: !theme.hideHeader

                Text {
                    text: "kute"
                    color: theme.onSurface
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                    font.letterSpacing: 0.5
                }

                Text {
                    text: "· " + Qt.application.version
                    color: theme.outline
                    font.pixelSize: 10
                    font.letterSpacing: 1.0
                }

                Rectangle {
                    id: editBadge
                    Layout.leftMargin: 10
                    Layout.preferredWidth: library.editMode ? editBadgeText.implicitWidth + 20 : 0
                    Layout.preferredHeight: 20
                    radius: 10
                    color: theme.primary
                    clip: true
                    opacity: library.editMode ? 0.20 : 0

                    Behavior on Layout.preferredWidth {
                        NumberAnimation {
                            duration: 280
                            easing.type: Easing.OutCubic
                        }
                    }

                    Behavior on opacity {
                        NumberAnimation {
                            duration: 240
                            easing.type: Easing.OutCubic
                        }
                    }

                    Text {
                        id: editBadgeText
                        anchors.centerIn: parent
                        text: "EDIT MODE"
                        color: theme.primary
                        font.pixelSize: 9
                        font.weight: Font.Bold
                        font.letterSpacing: 1.2
                        x: library.editMode ? 0 : 30
                        opacity: library.editMode ? 1 : 0

                        Behavior on x {
                            NumberAnimation {
                                duration: 280
                                easing.type: Easing.OutCubic
                            }
                        }

                        Behavior on opacity {
                            NumberAnimation {
                                duration: 200
                                easing.type: Easing.OutCubic
                            }
                        }
                    }
                }

                Item {
                    Layout.fillWidth: true
                }

                Repeater {
                    model: [
                        { ic: "", hover: "#2a2a2e", act: "min" },
                        { ic: "", hover: "#2a2a2e", act: "max" },
                        { ic: "", hover: "#4a2a2e", act: "close" }
                    ]

                    delegate: Rectangle {
                        required property var modelData

                        width: 32
                        height: 32
                        radius: 10
                        color: hov.containsMouse ? modelData.hover : "transparent"

                        Behavior on color {
                            ColorAnimation { duration: 150 }
                        }

                        Icon {
                            anchors.centerIn: parent
                            glyph: modelData.ic
                            iconSize: 15
                            iconColor: theme.onSurface
                        }

                        scale: hov.pressed ? 0.9 : 1.0

                        Behavior on scale {
                            NumberAnimation {
                                duration: 150
                                easing.type: Easing.OutBack
                                easing.overshoot: 3.0
                            }
                        }

                        MouseArea {
                            id: hov
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor

                            onClicked: {
                                if (modelData.act === "min") {
                                    window.showMinimized()
                                } else if (modelData.act === "max") {
                                    window.visibility === Window.Maximized
                                        ? window.showNormal()
                                        : window.showMaximized()
                                } else {
                                    window.close()
                                }
                            }
                        }
                    }
                }
            }
        }

        NavBar {
            id: navRail
            x: theme.hideNavBar ? -60 : 16

            Behavior on x {
                NumberAnimation {
                    duration: 320
                    easing.type: Easing.OutCubic
                }
            }

            anchors.top: parent.top
            anchors.topMargin: theme.hideHeader ? 16 : 70
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 88
            width: 60
            enabled: !theme.hideNavBar

            Behavior on anchors.topMargin {
                NumberAnimation {
                    duration: 320
                    easing.type: Easing.OutCubic
                }
            }

            settingsOpen: window.settingsOpen
            searchOpen: window.floatingSearchOpen

            onInfoToggled: window.toggleInfoPanel()
            onSearchRequested: window.toggleSearch()
            onSettingsRequested: window.toggleSettings()
            onMetadataRequested: window.toggleMetadata()
            onLyricsRequested: window.toggleLyrics()

            onPageChanged: (page) => {
                library.clearFilter()
                library.setActivePlaylist("")

                if (page === 2)
                    library.showOnlyLiked = false

                window.closeFloatingSearch()

                if (trackListPage) {
                    trackListPage.closeSort()
                    trackListPage.closeAddMenu()
                }

                if (browseView)
                    browseView.closePlaylistsDialogs()

                window.currentPage = page
                Qt.callLater(window.syncPlaybackContext)
            }
        }
    }

    PlayerBar {
        id: bottomBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        anchors.bottomMargin: 16
        height: 62
        z: 500
        visible: !window.settingsOpen
        opacity: window.settingsOpen ? 0 : 1

        Behavior on opacity {
            NumberAnimation {
                duration: 200
                easing.type: Easing.OutCubic
            }
        }

        onCoverClicked: library.infoPanelVisible = !library.infoPanelVisible
        onLikeClicked: window.toggleCurrentLike()
    }

    Item {
        id: snowfallLayer
        anchors.fill: parent
        z: window.anyModalOpen ? 1001 : 501
        visible: library.snowEnabled && !fullscreenPlayer.opened

        property var flakes: []
        property var depthProfile: []
        property var clumps: []
        property var flakeBuckets: [[], [], [], [], [], []]

        property real barX: 0
        property real barY: 0
        property real barW: 0
        property real barH: 0

        property real lastTick: 0
        property real spawnAccumulator: 0
        property real releaseCooldown: 0

        readonly property real cellSize: 4
        readonly property real maxDepth: 10
        readonly property real barRadius: bottomBar.radius
        readonly property real spawnRate: Math.min(18, Math.max(12, barW / 65))
        readonly property var snowWeights: [
            0.10, 0.22, 0.38, 0.62, 0.86,
            1,
            0.86, 0.62, 0.38, 0.22, 0.10
        ]

        function resampleProfile(source, count) {
            const next = []

            for (let i = 0; i < count; ++i) {
                if (source.length < 2) {
                    next.push(0)
                    continue
                }

                const position = i / (count - 1) * (source.length - 1)
                const index = Math.floor(position)
                const fraction = position - index
                const a = source[Math.min(index, source.length - 1)]
                const b = source[Math.min(index + 1, source.length - 1)]

                next.push(a + (b - a) * fraction)
            }

            return next
        }

        function syncGeometry() {
            if (!bottomBar || bottomBar.width <= 0 || bottomBar.height <= 0)
                return

            const position = bottomBar.mapToItem(window.contentItem, 0, 0)
            const nextWidth = bottomBar.width
            const nextHeight = bottomBar.height
            const nextCount = Math.max(2, Math.ceil(nextWidth / cellSize) + 1)

            if (
                depthProfile.length !== nextCount
                || Math.abs(barW - nextWidth) > 0.1
            ) {
                depthProfile = resampleProfile(depthProfile, nextCount)
            }

            barX = position.x
            barY = position.y
            barW = nextWidth
            barH = nextHeight

            snowCanvas.requestPaint()
        }

        function clearSnow() {
            flakes.length = 0
            clumps.length = 0
            spawnAccumulator = 0
            releaseCooldown = 0

            for (let i = 0; i < flakeBuckets.length; ++i)
                flakeBuckets[i].length = 0

            const count = Math.max(2, Math.ceil(barW / cellSize) + 1)
            const next = []

            for (let i = 0; i < count; ++i)
                next.push(0)

            depthProfile = next
            lastTick = Date.now()

            snowCanvas.requestPaint()
        }

        function cornerOffset(localX) {
            const radius = Math.min(barRadius, barW / 2, barH / 2)
            const x = Math.max(0, Math.min(barW, localX))

            if (x < radius) {
                const distance = radius - x
                return radius - Math.sqrt(Math.max(0, radius * radius - distance * distance))
            }

            if (x > barW - radius) {
                const distance = x - (barW - radius)
                return radius - Math.sqrt(Math.max(0, radius * radius - distance * distance))
            }

            return 0
        }

        function groundAt(x) {
            return barY + cornerOffset(x - barX)
        }

        function profilePosition(x, profile) {
            if (profile.length < 2 || barW <= 0)
                return 0

            const localX = Math.max(0, Math.min(barW, x - barX))
            return localX / barW * (profile.length - 1)
        }

        function depthAt(x, profile) {
            if (profile.length < 2)
                return 0

            const position = profilePosition(x, profile)
            const index = Math.floor(position)
            const fraction = position - index
            const a = profile[Math.min(index, profile.length - 1)]
            const b = profile[Math.min(index + 1, profile.length - 1)]

            return a + (b - a) * fraction
        }

        function surfaceAt(x, profile) {
            return groundAt(x) - depthAt(x, profile)
        }

        function profileX(index, profile) {
            if (profile.length < 2)
                return barX

            return barX + index / (profile.length - 1) * barW
        }

        function addSnow(profile, x, amount) {
            if (profile.length < 2 || barW <= 0)
                return

            const center = Math.round(profilePosition(x, profile))

            for (let offset = -5; offset <= 5; ++offset) {
                const index = center + offset

                if (index < 0 || index >= profile.length)
                    continue

                profile[index] = Math.min(
                    maxDepth,
                    profile[index] + amount * snowWeights[offset + 5]
                )
            }
        }

        function findReleaseCenter(profile) {
            let bestCenter = -1
            let bestScore = -1
            let bestSupport = 0
            const supportRadius = 9
            const threshold = maxDepth - 0.01

            for (let i = 0; i < profile.length; ++i) {
                if (profile[i] < threshold)
                    continue

                let score = 0
                let support = 0

                const start = Math.max(0, i - supportRadius)
                const end = Math.min(profile.length - 1, i + supportRadius)

                for (let j = start; j <= end; ++j) {
                    score += profile[j]

                    if (profile[j] >= maxDepth * 0.24)
                        support++
                }

                if (
                    support >= 6
                    && (
                        score > bestScore
                        || (
                            Math.abs(score - bestScore) < 0.001
                            && Math.abs(i - (profile.length - 1) * 0.5)
                                < Math.abs(bestCenter - (profile.length - 1) * 0.5)
                        )
                    )
                ) {
                    bestCenter = i
                    bestScore = score
                    bestSupport = support
                }
            }

            return bestSupport >= 6 ? bestCenter : -1
        }

        function releaseClump(profile, center, output) {
            if (center < 0 || center >= profile.length)
                return false

            const radius = 9
            const start = Math.max(0, center - radius)
            const end = Math.min(profile.length - 1, center + radius)
            const count = end - start + 1

            if (count < 5)
                return false

            const centerX = profileX(center, profile)
            const depths = []
            const xOffsets = []
            const topOffsets = []
            const bottomOffsets = []

            for (let i = start; i <= end; ++i) {
                const previous = profile[Math.max(0, i - 1)]
                const current = profile[i]
                const next = profile[Math.min(profile.length - 1, i + 1)]

                depths.push((previous + current * 2 + next) * 0.25)
            }

            let minTop = Infinity
            let maxBottom = -Infinity
            let maxExtentX = 0
            let maxExtentY = 0

            for (let i = start; i <= end; ++i) {
                const localIndex = i - start
                const x = profileX(i, profile)
                const baseOffset = groundAt(x) - barY
                const depth = depths[localIndex]
                const distance = Math.abs(i - center) / radius
                const envelope = Math.pow(
                    Math.max(0, Math.cos(distance * Math.PI * 0.5)),
                    1.25
                )

                const available = Math.max(0, depth - 3.2)
                const removed = Math.min(
                    available,
                    (maxDepth - 3.2) * envelope
                )

                const remaining = Math.max(0, depth - removed)
                const top = baseOffset - depth
                const bottom = baseOffset - remaining
                const xOffset = x - centerX

                profile[i] = remaining

                xOffsets.push(xOffset)
                topOffsets.push(top)
                bottomOffsets.push(bottom)

                minTop = Math.min(minTop, top)
                maxBottom = Math.max(maxBottom, bottom)
                maxExtentX = Math.max(maxExtentX, Math.abs(xOffset))
                maxExtentY = Math.max(maxExtentY, Math.abs(top), Math.abs(bottom))
            }

            output.push({
                x: centerX,
                y: barY,
                xOffsets: xOffsets,
                topOffsets: topOffsets,
                bottomOffsets: bottomOffsets,
                top: minTop,
                bottom: maxBottom,
                boundsRadius: Math.sqrt(
                    maxExtentX * maxExtentX + maxExtentY * maxExtentY
                ),
                minX: xOffsets[0],
                maxX: xOffsets[count - 1],
                rotation: 0,
                rotationSpeed: (Math.random() - 0.5) * 0.024,
                vx: (Math.random() - 0.5) * 2,
                vy: 65,
                fallY: 0
            })

            return true
        }

        function spawnFlake(output) {
            const alphaBucket = Math.floor(Math.random() * 6)

            output.push({
                x: Math.random() * width,
                y: -8 - Math.random() * 18,
                radius: 0.8 + Math.random() * 0.8,
                alpha: 0.4 + alphaBucket * 0.1,
                alphaBucket: alphaBucket,
                speed: 34 + Math.random() * 17,
                drift: (Math.random() - 0.5) * 3.4,
                sway: 0.7 + Math.random() * 1.5,
                phase: Math.random() * Math.PI * 2,
                age: 0
            })
        }

        function advance() {
            const now = Date.now()

            if (lastTick === 0)
                lastTick = now

            const dt = Math.max(0.001, Math.min(0.2, (now - lastTick) / 1000))
            lastTick = now

            if (barW <= 0 || depthProfile.length < 2)
                syncGeometry()

            if (barW <= 0 || depthProfile.length < 2)
                return

            const profile = depthProfile
            const activeFlakes = flakes
            const activeClumps = clumps

            releaseCooldown = Math.max(0, releaseCooldown - dt)
            spawnAccumulator += dt * spawnRate

            while (spawnAccumulator >= 1) {
                spawnFlake(activeFlakes)
                spawnAccumulator -= 1
            }

            let clumpWrite = 0

            for (let i = 0; i < activeClumps.length; ++i) {
                const particle = activeClumps[i]

                particle.vy = Math.min(115, particle.vy + 20 * dt)
                particle.fallY += particle.vy * dt
                particle.x += particle.vx * dt
                particle.rotation += particle.rotationSpeed * dt

                const passedBottom = particle.y
                    + particle.fallY
                    - particle.boundsRadius > height + 2

                const passedSide = particle.x + particle.boundsRadius < -4
                    || particle.x - particle.boundsRadius > width + 4

                if (!passedBottom && !passedSide)
                    activeClumps[clumpWrite++] = particle
            }

            activeClumps.length = clumpWrite

            let flakeWrite = 0

            for (let i = 0; i < activeFlakes.length; ++i) {
                const particle = activeFlakes[i]

                particle.age += dt
                particle.x += (
                    particle.drift
                    + Math.sin(particle.age * 1.1 + particle.phase) * particle.sway
                ) * dt

                particle.y += particle.speed * dt

                if (
                    particle.x >= barX
                    && particle.x <= barX + barW
                    && particle.y + particle.radius >= surfaceAt(particle.x, profile)
                ) {
                    addSnow(profile, particle.x, 0.62 + particle.radius * 0.055)
                    continue
                }

                if (
                    particle.y < height + 12
                    && particle.x > -12
                    && particle.x < width + 12
                ) {
                    activeFlakes[flakeWrite++] = particle
                }
            }

            activeFlakes.length = flakeWrite

            if (releaseCooldown <= 0) {
                const center = findReleaseCenter(profile)

                if (center >= 0 && releaseClump(profile, center, activeClumps))
                    releaseCooldown = 0.85
            }

            if (visible)
                snowCanvas.requestPaint()
        }

        function drawSurface(ctx) {
            const source = depthProfile
            const count = source.length

            if (count < 2)
                return

            let totalDepth = 0
            let coveredCount = 0

            for (let i = 0; i < count; ++i) {
                if (source[i] > 0.015) {
                    totalDepth += source[i]
                    coveredCount++
                }
            }

            if (coveredCount === 0)
                return

            const alpha = Math.min(
                1,
                Math.max(0.025, totalDepth / coveredCount / 2.2)
            )

            const gradient = ctx.createLinearGradient(
                0,
                barY - maxDepth,
                0,
                barY + barRadius + 2
            )

            gradient.addColorStop(0, "#FFFFFF")
            gradient.addColorStop(0.55, "#F0F6FC")
            gradient.addColorStop(1, "#D5E3F0")

            ctx.globalAlpha = alpha
            ctx.fillStyle = gradient
            ctx.beginPath()

            let index = 0

            while (index < count) {
                while (index < count && source[index] <= 0.015)
                    index++

                if (index >= count)
                    break

                const start = Math.max(0, index - 1)
                let end = index

                while (end + 1 < count && source[end + 1] > 0.015)
                    end++

                const finish = Math.min(count - 1, end + 1)
                const firstX = profileX(start, source)
                const firstY = groundAt(firstX) - source[start]

                ctx.moveTo(firstX, firstY)

                let previousX = firstX
                let previousY = firstY

                for (let i = start + 1; i <= finish; ++i) {
                    const currentX = profileX(i, source)
                    const currentY = groundAt(currentX) - source[i]

                    ctx.quadraticCurveTo(
                        previousX,
                        previousY,
                        (previousX + currentX) * 0.5,
                        (previousY + currentY) * 0.5
                    )

                    previousX = currentX
                    previousY = currentY
                }

                const lastX = profileX(finish, source)
                const lastY = groundAt(lastX) - source[finish]

                ctx.lineTo(lastX, lastY)
                ctx.lineTo(lastX, groundAt(lastX) + 0.5)

                for (let i = finish; i >= start; --i) {
                    const x = profileX(i, source)
                    ctx.lineTo(x, groundAt(x) + 0.5)
                }

                ctx.closePath()
                index = finish + 1
            }

            ctx.fill()

            ctx.beginPath()
            index = 0

            while (index < count) {
                while (index < count && source[index] <= 0.015)
                    index++

                if (index >= count)
                    break

                const start = Math.max(0, index - 1)
                let end = index

                while (end + 1 < count && source[end + 1] > 0.015)
                    end++

                const finish = Math.min(count - 1, end + 1)
                const firstX = profileX(start, source)
                const firstY = groundAt(firstX) - source[start]

                ctx.moveTo(firstX, firstY)

                let previousX = firstX
                let previousY = firstY

                for (let i = start + 1; i <= finish; ++i) {
                    const currentX = profileX(i, source)
                    const currentY = groundAt(currentX) - source[i]

                    ctx.quadraticCurveTo(
                        previousX,
                        previousY,
                        (previousX + currentX) * 0.5,
                        (previousY + currentY) * 0.5
                    )

                    previousX = currentX
                    previousY = currentY
                }

                const lastX = profileX(finish, source)
                const lastY = groundAt(lastX) - source[finish]

                ctx.lineTo(lastX, lastY)
                index = finish + 1
            }

            ctx.strokeStyle = "rgba(255,255,255,0.92)"
            ctx.lineWidth = 1.1
            ctx.lineCap = "round"
            ctx.lineJoin = "round"
            ctx.stroke()
            ctx.globalAlpha = 1
        }

        function drawClump(ctx, particle) {
            const count = particle.xOffsets.length

            if (count < 2)
                return

            ctx.save()
            ctx.translate(particle.x, particle.y + particle.fallY)
            ctx.rotate(particle.rotation)

            ctx.beginPath()
            ctx.moveTo(particle.xOffsets[0], particle.topOffsets[0])

            for (let i = 1; i < count; ++i) {
                const previousX = particle.xOffsets[i - 1]
                const currentX = particle.xOffsets[i]
                const previousY = particle.topOffsets[i - 1]
                const currentY = particle.topOffsets[i]

                ctx.quadraticCurveTo(
                    previousX,
                    previousY,
                    (previousX + currentX) * 0.5,
                    (previousY + currentY) * 0.5
                )
            }

            ctx.lineTo(
                particle.xOffsets[count - 1],
                particle.bottomOffsets[count - 1]
            )

            for (let i = count - 2; i >= 0; --i) {
                const previousX = particle.xOffsets[i + 1]
                const currentX = particle.xOffsets[i]
                const previousY = particle.bottomOffsets[i + 1]
                const currentY = particle.bottomOffsets[i]

                ctx.quadraticCurveTo(
                    previousX,
                    previousY,
                    (previousX + currentX) * 0.5,
                    (previousY + currentY) * 0.5
                )
            }

            ctx.lineTo(particle.xOffsets[0], particle.bottomOffsets[0])
            ctx.closePath()

            const gradient = ctx.createLinearGradient(
                0,
                particle.top,
                0,
                particle.bottom
            )

            gradient.addColorStop(0, "#FFFFFF")
            gradient.addColorStop(0.55, "#F0F6FC")
            gradient.addColorStop(1, "#D5E3F0")

            ctx.fillStyle = gradient
            ctx.fill()
            ctx.strokeStyle = "rgba(255,255,255,0.88)"
            ctx.lineWidth = 0.8
            ctx.lineJoin = "round"
            ctx.stroke()
            ctx.restore()
        }

        Canvas {
            id: snowCanvas
            anchors.fill: parent
            visible: snowfallLayer.visible
            renderStrategy: Canvas.Threaded

            onPaint: {
                const ctx = getContext("2d")
                ctx.reset()

                snowfallLayer.drawSurface(ctx)

                const particles = snowfallLayer.flakes
                const buckets = snowfallLayer.flakeBuckets

                for (let i = 0; i < buckets.length; ++i)
                    buckets[i].length = 0

                for (let i = 0; i < particles.length; ++i) {
                    const particle = particles[i]
                    buckets[particle.alphaBucket].push(particle)
                }

                ctx.fillStyle = "#F5FAFF"

                for (let b = 0; b < buckets.length; ++b) {
                    const bucket = buckets[b]

                    if (bucket.length === 0)
                        continue

                    ctx.globalAlpha = 0.4 + b * 0.1
                    ctx.beginPath()

                    for (let i = 0; i < bucket.length; ++i) {
                        const particle = bucket[i]

                        ctx.moveTo(
                            particle.x + particle.radius,
                            particle.y
                        )

                        ctx.arc(
                            particle.x,
                            particle.y,
                            particle.radius,
                            0,
                            Math.PI * 2
                        )
                    }

                    ctx.fill()
                }

                ctx.globalAlpha = 1

                const clumps = snowfallLayer.clumps

                for (let i = 0; i < clumps.length; ++i)
                    snowfallLayer.drawClump(ctx, clumps[i])

                ctx.globalAlpha = 1
            }
        }

        Timer {
            interval: 16
            repeat: true
            running: snowfallLayer.visible
            onTriggered: snowfallLayer.advance()
        }

        Connections {
            target: library

            function onSnowEnabledChanged() {
                snowfallLayer.clearSnow()
            }
        }

        Connections {
            target: bottomBar

            function onXChanged() {
                snowfallLayer.syncGeometry()
            }

            function onYChanged() {
                snowfallLayer.syncGeometry()
            }

            function onWidthChanged() {
                snowfallLayer.syncGeometry()
            }

            function onHeightChanged() {
                snowfallLayer.syncGeometry()
            }
        }

        onVisibleChanged: {
            if (visible) {
                syncGeometry()
                lastTick = Date.now()
                snowCanvas.requestPaint()
            }
        }

        Component.onCompleted: {
            syncGeometry()
            lastTick = Date.now()
        }
    }

    Image {
        id: albedoChibi
        width: 70
        height: 70
        anchors.right: bottomBar.right
        anchors.rightMargin: 30
        anchors.bottom: bottomBar.top
        anchors.bottomMargin: -1
        source: Qt.resolvedUrl("../resources/albedo-chibi.png")
        fillMode: Image.PreserveAspectFit
        smooth: true
        mirror: true
        z: 1001
        visible: window.albedoChibiEnabled
    }

    FullscreenPlayer {
        id: fullscreenPlayer
        anchors.fill: parent
        z: 20000
    }

    Connections {
        target: window

        function onWidthChanged() {
            Qt.callLater(snowfallLayer.syncGeometry)
        }

        function onHeightChanged() {
            Qt.callLater(snowfallLayer.syncGeometry)
        }

        function onAnyModalOpenChanged() {
            if (window.anyModalOpen && trackListPage)
                trackListPage.closeSort()
        }
    }

    Shortcut {
        sequence: "Escape"
        enabled: !window.anyModalOpen
            && !fullscreenPlayer.opened
            && (
                library.filterArtist.length > 0
                || library.filterAlbum.length > 0
                || library.activePlaylistId !== ""
            )

        onActivated: {
            if (library.activePlaylistId !== "") {
                library.setActivePlaylist("")
                window.currentPage = 2
                navRail.currentIndex = 1
                Qt.callLater(window.syncPlaybackContext)
            } else if (
                library.filterArtist.length > 0
                || library.filterAlbum.length > 0
            ) {
                library.clearFilter()
                window.currentPage = 2
                navRail.currentIndex = 1
            }
        }
    }

    Shortcut {
        sequence: "Ctrl+3"

        onActivated: {
            window.closeFloatingSearch()
            window.currentPage = 4
            navRail.currentIndex = 2
            library.clearFilter()
            library.setActivePlaylist("")
            Qt.callLater(window.syncPlaybackContext)
        }
    }

    Shortcut {
        sequence: "Ctrl+R"
        onActivated: library.refreshLibrary()
    }

    Shortcut {
        sequence: "Ctrl+Left"
        enabled: !window.anyModalOpen
        onActivated: library.volume = Math.max(0, library.volume - 3)
    }

    Shortcut {
        sequence: "Ctrl+Right"
        enabled: !window.anyModalOpen
        onActivated: library.volume = Math.min(100, library.volume + 3)
    }

    ModalOverlay {
        id: nowPlayingOverlay
        anchors.fill: parent
        z: 1000
        open: window.settingsOpen

        onCloseRequested: window.settingsOpen = false
        onSaved: window.settingsOpen = false
        onFolderRequested: window.openFolderDialog()

        onSearchNavigateToPlaylist: (id, name, shouldScroll) =>
            window.navigateToPlaylist(id, name, shouldScroll)

        onSearchNavigateToArtist: (name, shouldScroll) =>
            window.navigateToArtist(name, shouldScroll)

        onSearchNavigateToAlbum: (name, shouldScroll) =>
            window.navigateToAlbum(name, shouldScroll)

        onSearchNavigateToAll: (shouldScroll) =>
            window.navigateToAll(shouldScroll)
    }

    MouseArea {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 6
        cursorShape: Qt.SizeVerCursor
        preventStealing: true
        onPressed: window.startSystemResize(Qt.TopEdge)
    }

    MouseArea {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 6
        cursorShape: Qt.SizeVerCursor
        preventStealing: true
        onPressed: window.startSystemResize(Qt.BottomEdge)
    }

    MouseArea {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 6
        cursorShape: Qt.SizeHorCursor
        preventStealing: true
        onPressed: window.startSystemResize(Qt.LeftEdge)
    }

    MouseArea {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 6
        cursorShape: Qt.SizeHorCursor
        preventStealing: true
        onPressed: window.startSystemResize(Qt.RightEdge)
    }

    MouseArea {
        anchors.left: parent.left
        anchors.top: parent.top
        width: 14
        height: 14
        cursorShape: Qt.SizeFDiagCursor
        preventStealing: true
        onPressed: window.startSystemResize(Qt.TopEdge | Qt.LeftEdge)
    }

    MouseArea {
        anchors.right: parent.right
        anchors.top: parent.top
        width: 14
        height: 14
        cursorShape: Qt.SizeBDiagCursor
        preventStealing: true
        onPressed: window.startSystemResize(Qt.TopEdge | Qt.RightEdge)
    }

    MouseArea {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        width: 14
        height: 14
        cursorShape: Qt.SizeBDiagCursor
        preventStealing: true
        onPressed: window.startSystemResize(Qt.BottomEdge | Qt.LeftEdge)
    }

    MouseArea {
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        width: 14
        height: 14
        cursorShape: Qt.SizeFDiagCursor
        preventStealing: true
        onPressed: window.startSystemResize(Qt.BottomEdge | Qt.RightEdge)
    }

    Item {
        id: focusDropper
        anchors.fill: parent
        z: 10000

        readonly property Item field: window.activeFocusItem
            && window.activeFocusItem.cursorPosition !== undefined
            ? window.activeFocusItem : null

        PointHandler {
            acceptedButtons: Qt.AllButtons

            onActiveChanged: {
                const f = focusDropper.field

                if (!active || !f)
                    return

                const p = f.mapFromItem(
                    null,
                    point.scenePosition.x,
                    point.scenePosition.y
                )

                if (!f.contains(p))
                    f.focus = false
            }
        }

        Connections {
            target: focusDropper.field
            ignoreUnknownSignals: true

            function onAccepted() {
                if (focusDropper.field)
                    focusDropper.field.focus = false
            }

            function onVisibleChanged() {
                if (focusDropper.field && !focusDropper.field.visible)
                    focusDropper.field.focus = false
            }
        }
    }
}
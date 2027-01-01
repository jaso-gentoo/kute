import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

FocusScope {
    id: overlay

    objectName: "modalOverlay"

    visible: open || opacity > 0.01
    opacity: open && activationReady ? 1 : 0
    enabled: visible
    z: open ? 21000 : 2000
    focus: open && activationReady

    property bool open: false
    property bool activationReady: true
    property int currentTab: 0

    readonly property int tabSettings: 0
    readonly property int tabSearch: 1
    readonly property int tabTrack: 2
    readonly property int tabLyrics: 3
    readonly property int tabChangelog: 4

    property alias trackSubTab: trackTab.subTab
    property alias trackTextIsLrc: trackTab.textIsLrc
    property alias lyricsIsLrc: lyricsTab.isLrcMode

    readonly property bool textFocused: {
        var w = Window.window
        if (!w)
            return false

        var it = w.activeFocusItem
        if (it === null)
            return false

        return typeof it.cursorPosition === "number"
    }

    signal closeRequested
    signal saved
    signal folderRequested
    signal searchNavigateToPlaylist(string id, string name, bool shouldScroll)
    signal searchNavigateToArtist(string name, bool shouldScroll)
    signal searchNavigateToAlbum(string name, bool shouldScroll)
    signal searchNavigateToAll(bool shouldScroll)

    function performTrackSave() {
        trackTab.performSave()
    }

    function lyricsRefresh() {
        lyricsTab.refresh()
    }

    function clearFocus() {
        var w = Window.window
        if (!w)
            return

        var it = w.activeFocusItem
        if (it && it.focus)
            it.focus = false

        overlay.forceActiveFocus()
    }

    function dropFocus() {
        var w = Window.window
        if (!w)
            return

        var it = w.activeFocusItem
        if (it && it.focus)
            it.focus = false
    }

    function findFullscreenIn(item) {
        if (!item)
            return null

        if (item.objectName === "fullscreenPlayer")
            return item

        var descendants = item.children

        if (!descendants)
            return null

        for (var i = 0; i < descendants.length; i++) {
            var found = findFullscreenIn(descendants[i])

            if (found)
                return found
        }

        return null
    }

    function closeFullscreenPlayer() {
        var w = Window.window

        if (!w || !w.contentItem)
            return false

        var fullscreen = findFullscreenIn(w.contentItem)

        if (!fullscreen)
            return false

        var wasVisible = fullscreen.opened || fullscreen.opacity > 0.01

        if (typeof fullscreen.cancelPendingShow === "function")
            fullscreen.cancelPendingShow()

        if (fullscreen.opened && typeof fullscreen.hide === "function")
            fullscreen.hide()

        return wasVisible
    }

    onOpenChanged: {
        if (open) {
            activationReady = true
            closeFullscreenPlayer()

            Qt.callLater(function() {
                if (overlay.open)
                    overlay.forceActiveFocus()
            })
        } else {
            activationReady = true
            dropFocus()
        }
    }

    Behavior on opacity {
        NumberAnimation {
            duration: 240
            easing.type: Easing.OutCubic
        }
    }

    HoverHandler {
        blocking: true
    }

    WheelHandler {
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        blocking: true

        onWheel: event => {
            event.accepted = true
        }
    }

    Shortcut {
        sequence: "Escape"
        enabled: overlay.open && overlay.activationReady && !trackTab.trimDialogOpen
        onActivated: overlay.closeRequested()
    }

    Connections {
        target: trackTab

        function onTrimDialogOpenChanged() {
            if (trackTab.trimDialogOpen) {
                Qt.callLater(function() {
                    overlay.forceActiveFocus()
                })
            }
        }
    }

    Keys.onPressed: event => {
        if (!overlay.open || !overlay.activationReady)
            return

        if (overlay.textFocused)
            return

        if (event.key === Qt.Key_Space) {
            library.togglePlayPause()
            event.accepted = true
        } else if (event.key === Qt.Key_Up) {
            library.prev()
            event.accepted = true
        } else if (event.key === Qt.Key_Down) {
            library.next()
            event.accepted = true
        } else if (event.key === Qt.Key_Left) {
            if (library.hasCurrent && library.duration > 0)
                library.seek(Math.max(0, library.position - 3000))

            event.accepted = true
        } else if (event.key === Qt.Key_Right) {
            if (library.hasCurrent && library.duration > 0)
                library.seek(Math.min(library.duration, library.position + 3000))

            event.accepted = true
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(
            theme.background.r,
            theme.background.g,
            theme.background.b,
            0.55
        )

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons

            onPressed: event => {
                event.accepted = true
            }

            onClicked: overlay.clearFocus()

            onWheel: event => {
                event.accepted = true
            }
        }
    }

    Item {
        id: contentArea

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        anchors.topMargin: 20
        anchors.bottomMargin: 88

        Sidebar {
            id: sidebar

            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom

            currentTab: overlay.currentTab
            trackSubTab: overlay.trackSubTab
            trackTextIsLrc: overlay.trackTextIsLrc
            lyricsIsLrc: overlay.lyricsIsLrc

            onTabRequested: tab => overlay.currentTab = tab
            onTrackSubTabRequested: sub => overlay.trackSubTab = sub

            onTrackTextIsLrcRequested: lrc => {
                if (overlay.trackTextIsLrc !== lrc)
                    overlay.trackTextIsLrc = lrc
            }

            onLyricsIsLrcRequested: lrc => {
                if (overlay.lyricsIsLrc !== lrc)
                    overlay.lyricsIsLrc = lrc
            }

            onCloseRequested: overlay.closeRequested()
        }

        Rectangle {
            id: rightPanel

            anchors.left: sidebar.right
            anchors.leftMargin: 16
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            radius: 20
            color: theme.surface
            border.color: Qt.rgba(
                theme.outline.r,
                theme.outline.g,
                theme.outline.b,
                0.15
            )
            border.width: 1

            MouseArea {
                anchors.fill: parent
                z: -1
                onClicked: overlay.clearFocus()
            }

            Item {
                anchors.fill: parent
                anchors.margins: 12
                clip: true

                SettingsView {
                    anchors.fill: parent
                    isActive: overlay.open && overlay.activationReady
                        && overlay.currentTab === overlay.tabSettings

                    onFolderRequested: {
                        overlay.closeRequested()
                        overlay.folderRequested()
                    }
                }

                SearchView {
                    anchors.fill: parent
                    isActive: overlay.open && overlay.activationReady
                        && overlay.currentTab === overlay.tabSearch

                    onNavigateToPlaylist: (id, name, shouldScroll) =>
                        overlay.searchNavigateToPlaylist(id, name, shouldScroll)

                    onNavigateToArtist: (name, shouldScroll) =>
                        overlay.searchNavigateToArtist(name, shouldScroll)

                    onNavigateToAlbum: (name, shouldScroll) =>
                        overlay.searchNavigateToAlbum(name, shouldScroll)

                    onNavigateToAll: shouldScroll =>
                        overlay.searchNavigateToAll(shouldScroll)
                }

                MetadataView {
                    id: trackTab

                    anchors.fill: parent
                    isActive: overlay.open && overlay.activationReady
                        && overlay.currentTab === overlay.tabTrack

                    onCloseRequested: overlay.closeRequested()
                    onSaved: overlay.saved()
                }

                LyricsView {
                    id: lyricsTab

                    anchors.fill: parent
                    isActive: overlay.open && overlay.activationReady
                        && overlay.currentTab === overlay.tabLyrics
                }

                ChangelogView {
                    anchors.fill: parent
                    isActive: overlay.open && overlay.activationReady
                        && overlay.currentTab === overlay.tabChangelog
                }
            }
        }
    }

    PlayerBar {
        id: modalPlayerBar

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        anchors.bottomMargin: 16
        height: 62
        z: 50

        onCoverClicked: library.infoPanelVisible = !library.infoPanelVisible
    }
}
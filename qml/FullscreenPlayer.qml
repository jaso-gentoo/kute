import QtQuick
import QtQuick.Effects
import QtQuick.Layouts

Item {
    id: root

    objectName: "fullscreenPlayer"

    property bool opened: false
    property bool pendingShow: false
    property var lrcLines: []
    property int activeIndex: -1
    property real lrcOffset: 0
    property string backgroundSource: ""
    property bool userScrolling: false
    property bool keepLyricsAtBeginning: false

    property string displayedTitle: ""
    property string displayedArtist: ""
    property real trackTextOpacity: 1
    property real lyricsTextOpacity: 1

    property string backgroundASource: ""
    property string backgroundBSource: ""
    property string backgroundAReadySource: ""
    property string backgroundBReadySource: ""
    property bool backgroundAActive: true
    property bool backgroundInitialized: false
    property bool backgroundCrossfadePending: false
    property bool backgroundFadeRunning: false
    property bool pendingBackgroundIsB: false
    property string pendingBackgroundSource: ""
    property real backgroundAOpacity: 0
    property real backgroundBOpacity: 0

    property string coverASource: ""
    property string coverBSource: ""
    property string coverAReadySource: ""
    property string coverBReadySource: ""
    property bool coverAActive: true
    property bool coverInitialized: false
    property bool coverCrossfadePending: false
    property bool coverFadeRunning: false
    property bool pendingCoverIsB: false
    property string pendingCoverSource: ""
    property real coverAOpacity: 0
    property real coverBOpacity: 0

    readonly property real lyricFontSize: Math.max(23, Math.min(50, lyricsPane.width * 0.045))
    readonly property real titleFontSize: Math.max(20, Math.min(28, root.width * 0.023))
    readonly property real artistFontSize: Math.max(14, Math.min(18, root.width * 0.015))
    readonly property string coverSource: library.currentCover !== ""
        ? library.toFileUrl(library.currentCover) + "?v=" + library.coverVersion
        : ""

    anchors.fill: parent
    z: 20000
    visible: opacity > 0.01
    opacity: opened ? 1 : 0
    enabled: opened
    focus: opened
    clip: true

    Behavior on opacity {
        NumberAnimation {
            duration: 180
            easing.type: Easing.OutCubic
        }
    }

    Behavior on trackTextOpacity {
        NumberAnimation {
            duration: 160
            easing.type: Easing.OutCubic
        }
    }

    Behavior on lyricsTextOpacity {
        NumberAnimation {
            duration: 160
            easing.type: Easing.OutCubic
        }
    }

    function findModalIn(item) {
        if (!item)
            return null

        if (item.objectName === "modalOverlay")
            return item

        const descendants = item.children

        if (!descendants)
            return null

        for (let i = 0; i < descendants.length; i++) {
            const found = findModalIn(descendants[i])

            if (found)
                return found
        }

        return null
    }

    function findModal() {
        const w = Window.window

        if (!w || !w.contentItem)
            return null

        return findModalIn(w.contentItem)
    }

    function closeModal() {
        const modal = findModal()

        if (!modal)
            return false

        const shouldClose = modal.open || modal.opacity > 0.01

        if (modal.open) {
            const w = Window.window

            if (w && typeof w.settingsOpen === "boolean")
                w.settingsOpen = false
            else
                modal.open = false
        }

        return shouldClose
    }

    function cancelPendingShow() {
        pendingShow = false
    }

    function syncTrackText() {
        displayedTitle = library.hasCurrent ? library.currentTitle : "—"
        displayedArtist = library.hasCurrent ? library.currentArtist : ""
    }

    function openNow() {
        pendingShow = false

        if (!library.hasCurrent)
            return

        trackTextUpdate.stop()
        syncTrackText()
        trackTextOpacity = 1
        lyricsTextOpacity = 1
        opened = true
        progressBar.animateProgress = false
        refreshLyrics(false)
        updateBackground()
        updateCover()
        syncProgress()

        Qt.callLater(function() {
            progressBar.animateProgress = true

            if (root.opened) {
                root.forceActiveFocus()
                root.centerActive(true)
            }
        })
    }

    function show() {
        if (!library.hasCurrent)
            return

        if (pendingShow || opened)
            return

        pendingShow = true
        closeModal()
        openNow()
    }

    function hide() {
        cancelPendingShow()
        opened = false
        userScrolling = false
        keepLyricsAtBeginning = false
        trackTextUpdate.stop()
        visualSourceRefresh.stop()
        trackTextOpacity = 1
        lyricsTextOpacity = 1
        wheelRelease.stop()
        wheelAnim.stop()
        lyricsScroll.stop()
        coverFadeToA.stop()
        coverFadeToB.stop()
        backgroundFadeToA.stop()
        backgroundFadeToB.stop()
        coverFadeRunning = false
        backgroundFadeRunning = false
    }

    function toggle() {
        if (opened || pendingShow)
            hide()
        else
            show()
    }

    Timer {
        id: trackTextUpdate

        interval: 160
        repeat: false

        onTriggered: {
            if (!root.opened)
                return

            root.syncTrackText()
            root.refreshLyrics(true)
            root.syncProgress()

            root.trackTextOpacity = 1
            root.lyricsTextOpacity = 1
        }
    }

    Timer {
        id: visualSourceRefresh

        interval: 180
        repeat: false

        onTriggered: {
            root.updateBackground()
            root.updateCover()
        }
    }

    function scheduleVisualSourceRefresh() {
        visualSourceRefresh.restart()
    }

    function updateBackground() {
        const nextSource = coverSource

        backgroundSource = nextSource

        if (nextSource === "") {
            backgroundFadeToA.stop()
            backgroundFadeToB.stop()

            backgroundASource = ""
            backgroundBSource = ""
            backgroundAReadySource = ""
            backgroundBReadySource = ""
            backgroundAOpacity = 0
            backgroundBOpacity = 0
            backgroundAActive = true
            backgroundInitialized = false
            backgroundCrossfadePending = false
            backgroundFadeRunning = false
            pendingBackgroundSource = ""
            return
        }

        if (!opened || !backgroundInitialized) {
            backgroundFadeToA.stop()
            backgroundFadeToB.stop()

            backgroundASource = nextSource
            backgroundBSource = nextSource
            backgroundAActive = true
            backgroundAOpacity = 1
            backgroundBOpacity = 0
            backgroundInitialized = true
            backgroundCrossfadePending = false
            backgroundFadeRunning = false
            pendingBackgroundSource = ""
            return
        }

        if (backgroundAActive && backgroundASource === nextSource) {
            backgroundFadeToA.stop()
            backgroundFadeToB.stop()
            backgroundAOpacity = 1
            backgroundBOpacity = 0
            backgroundCrossfadePending = false
            backgroundFadeRunning = false
            pendingBackgroundSource = ""
            return
        }

        if (!backgroundAActive && backgroundBSource === nextSource) {
            backgroundFadeToA.stop()
            backgroundFadeToB.stop()
            backgroundAOpacity = 0
            backgroundBOpacity = 1
            backgroundCrossfadePending = false
            backgroundFadeRunning = false
            pendingBackgroundSource = ""
            return
        }

        if (backgroundCrossfadePending && pendingBackgroundSource === nextSource)
            return

        backgroundFadeToA.stop()
        backgroundFadeToB.stop()

        if (backgroundCrossfadePending || backgroundFadeRunning) {
            backgroundAOpacity = 0
            backgroundBOpacity = 0
            backgroundASource = nextSource
            backgroundBSource = nextSource
            backgroundAActive = true
            pendingBackgroundIsB = false
        } else if (backgroundAActive) {
            backgroundAOpacity = 1
            backgroundBOpacity = 0
            backgroundBSource = nextSource
            pendingBackgroundIsB = true
        } else {
            backgroundAOpacity = 0
            backgroundBOpacity = 1
            backgroundASource = nextSource
            pendingBackgroundIsB = false
        }

        backgroundFadeRunning = false
        backgroundCrossfadePending = true
        pendingBackgroundSource = nextSource

        Qt.callLater(function() {
            if (!root.backgroundCrossfadePending)
                return

            if (root.pendingBackgroundIsB) {
                if (root.backgroundBReadySource === root.pendingBackgroundSource)
                    root.backgroundLayerReady(true)
            } else {
                if (root.backgroundAReadySource === root.pendingBackgroundSource)
                    root.backgroundLayerReady(false)
            }
        })
    }

    function backgroundLayerReady(isB) {
        if (!backgroundCrossfadePending || !opened || backgroundFadeRunning)
            return

        if (pendingBackgroundIsB !== isB)
            return

        const readySource = isB ? backgroundBReadySource : backgroundAReadySource

        if (readySource !== pendingBackgroundSource || readySource === "")
            return

        backgroundFadeRunning = true

        if (isB)
            backgroundFadeToB.restart()
        else
            backgroundFadeToA.restart()
    }

    ParallelAnimation {
        id: backgroundFadeToB

        NumberAnimation {
            target: root
            property: "backgroundAOpacity"
            to: 0
            duration: 420
            easing.type: Easing.OutCubic
        }

        NumberAnimation {
            target: root
            property: "backgroundBOpacity"
            to: 1
            duration: 420
            easing.type: Easing.OutCubic
        }

        onFinished: {
            root.backgroundAActive = false
            root.backgroundAOpacity = 0
            root.backgroundBOpacity = 1
            root.backgroundFadeRunning = false
            root.backgroundCrossfadePending = false
            root.pendingBackgroundSource = ""
        }
    }

    ParallelAnimation {
        id: backgroundFadeToA

        NumberAnimation {
            target: root
            property: "backgroundBOpacity"
            to: 0
            duration: 420
            easing.type: Easing.OutCubic
        }

        NumberAnimation {
            target: root
            property: "backgroundAOpacity"
            to: 1
            duration: 420
            easing.type: Easing.OutCubic
        }

        onFinished: {
            root.backgroundAActive = true
            root.backgroundAOpacity = 1
            root.backgroundBOpacity = 0
            root.backgroundFadeRunning = false
            root.backgroundCrossfadePending = false
            root.pendingBackgroundSource = ""
        }
    }

    function updateCover() {
        const nextSource = coverSource

        if (nextSource === "") {
            coverFadeToA.stop()
            coverFadeToB.stop()

            coverASource = ""
            coverBSource = ""
            coverAReadySource = ""
            coverBReadySource = ""
            coverAOpacity = 0
            coverBOpacity = 0
            coverAActive = true
            coverInitialized = false
            coverCrossfadePending = false
            coverFadeRunning = false
            pendingCoverSource = ""
            return
        }

        if (!opened || !coverInitialized) {
            coverFadeToA.stop()
            coverFadeToB.stop()

            coverASource = nextSource
            coverBSource = nextSource
            coverAActive = true
            coverAOpacity = 1
            coverBOpacity = 0
            coverInitialized = true
            coverCrossfadePending = false
            coverFadeRunning = false
            pendingCoverSource = ""
            return
        }

        if (coverAActive && coverASource === nextSource) {
            coverFadeToA.stop()
            coverFadeToB.stop()
            coverAOpacity = 1
            coverBOpacity = 0
            coverCrossfadePending = false
            coverFadeRunning = false
            pendingCoverSource = ""
            return
        }

        if (!coverAActive && coverBSource === nextSource) {
            coverFadeToA.stop()
            coverFadeToB.stop()
            coverAOpacity = 0
            coverBOpacity = 1
            coverCrossfadePending = false
            coverFadeRunning = false
            pendingCoverSource = ""
            return
        }

        if (coverCrossfadePending && pendingCoverSource === nextSource)
            return

        coverFadeToA.stop()
        coverFadeToB.stop()

        if (coverCrossfadePending || coverFadeRunning) {
            coverAOpacity = 0
            coverBOpacity = 0
            coverASource = nextSource
            coverBSource = nextSource
            coverAActive = true
            pendingCoverIsB = false
        } else if (coverAActive) {
            coverAOpacity = 1
            coverBOpacity = 0
            coverBSource = nextSource
            pendingCoverIsB = true
        } else {
            coverAOpacity = 0
            coverBOpacity = 1
            coverASource = nextSource
            pendingCoverIsB = false
        }

        coverFadeRunning = false
        coverCrossfadePending = true
        pendingCoverSource = nextSource

        Qt.callLater(function() {
            if (!root.coverCrossfadePending)
                return

            if (root.pendingCoverIsB) {
                if (root.coverBReadySource === root.pendingCoverSource)
                    root.coverLayerReady(true)
            } else {
                if (root.coverAReadySource === root.pendingCoverSource)
                    root.coverLayerReady(false)
            }
        })
    }

    function coverLayerReady(isB) {
        if (!coverCrossfadePending || !opened || coverFadeRunning)
            return

        if (pendingCoverIsB !== isB)
            return

        const readySource = isB ? coverBReadySource : coverAReadySource

        if (readySource !== pendingCoverSource || readySource === "")
            return

        coverFadeRunning = true

        if (isB)
            coverFadeToB.restart()
        else
            coverFadeToA.restart()
    }

    ParallelAnimation {
        id: coverFadeToB

        NumberAnimation {
            target: root
            property: "coverAOpacity"
            to: 0
            duration: 320
            easing.type: Easing.OutCubic
        }

        NumberAnimation {
            target: root
            property: "coverBOpacity"
            to: 1
            duration: 320
            easing.type: Easing.OutCubic
        }

        onFinished: {
            root.coverAActive = false
            root.coverAOpacity = 0
            root.coverBOpacity = 1
            root.coverFadeRunning = false
            root.coverCrossfadePending = false
            root.pendingCoverSource = ""
        }
    }

    ParallelAnimation {
        id: coverFadeToA

        NumberAnimation {
            target: root
            property: "coverBOpacity"
            to: 0
            duration: 320
            easing.type: Easing.OutCubic
        }

        NumberAnimation {
            target: root
            property: "coverAOpacity"
            to: 1
            duration: 320
            easing.type: Easing.OutCubic
        }

        onFinished: {
            root.coverAActive = true
            root.coverAOpacity = 1
            root.coverBOpacity = 0
            root.coverFadeRunning = false
            root.coverCrossfadePending = false
            root.pendingCoverSource = ""
        }
    }

    function parseLrc(raw) {
        const lines = String(raw || "").split("\n")
        const result = []
        const expression = /\[(\d{2,}):(\d{2})[.:](\d{2,3})\]/g

        for (let i = 0; i < lines.length; i++) {
            const line = lines[i]
            const text = line.replace(/\[\d{2,}:\d{2}[.:]\d{2,3}\]/g, "").trim()

            if (!text.length)
                continue

            let match

            while ((match = expression.exec(line)) !== null) {
                const minutes = Number(match[1])
                const seconds = Number(match[2])
                const milliseconds = Number(match[3].padEnd(3, "0"))

                result.push({
                    time: minutes * 60 + seconds + milliseconds / 1000,
                    text: text
                })
            }

            expression.lastIndex = 0
        }

        result.sort((a, b) => a.time - b.time)
        return result
    }

    function refreshLyrics(resetToBeginning) {
        if (!library.hasCurrent || library.currentIndex < 0) {
            lrcLines = []
            activeIndex = -1
            keepLyricsAtBeginning = false
            return
        }

        if (resetToBeginning) {
            userScrolling = false
            wheelRelease.stop()
            wheelAnim.stop()
            lyricsScroll.stop()
        }

        const raw = library.loadTrackText(library.currentIndex, true)

        lrcLines = parseLrc(raw == null ? "" : String(raw))
        lrcOffset = library.getLrcOffset(library.currentIndex)
        activeIndex = -1
        keepLyricsAtBeginning = resetToBeginning === true

        updateActive(true)

        if (resetToBeginning) {
            Qt.callLater(function() {
                if (root.opened && root.keepLyricsAtBeginning)
                    lyricsList.positionViewAtBeginning()
            })
        }
    }

    function updateActive(force) {
        if (!opened || !lrcLines.length || !library.hasCurrent)
            return

        if (!force && !library.isPlaying)
            return

        const time = library.position / 1000 + lrcOffset
        let index = -1

        for (let i = 0; i < lrcLines.length; i++) {
            if (lrcLines[i].time <= time)
                index = i
            else
                break
        }

        if (index !== activeIndex) {
            activeIndex = index

            if (keepLyricsAtBeginning && index <= 0)
                return

            if (index > 0)
                keepLyricsAtBeginning = false

            Qt.callLater(function() {
                if (root.opened && !root.userScrolling)
                    root.centerActive(false)
            })
        }
    }

    function centerActive(instant) {
        if (activeIndex < 0 || userScrolling)
            return

        const item = lyricsList.itemAtIndex(activeIndex)

        if (!item) {
            lyricsList.positionViewAtIndex(activeIndex, ListView.Contain)

            Qt.callLater(function() {
                if (root.opened && !root.userScrolling)
                    root.centerActive(instant)
            })

            return
        }

        const target = item.y - lyricsList.height / 2 + item.height / 2
        const minY = lyricsList.originY
        const maxY = Math.max(
            minY,
            lyricsList.originY + lyricsList.contentHeight - lyricsList.height
        )
        const clamped = Math.max(minY, Math.min(maxY, target))

        lyricsScroll.stop()
        wheelAnim.stop()

        if (instant) {
            lyricsList.contentY = clamped
            return
        }

        lyricsScroll.from = lyricsList.contentY
        lyricsScroll.to = clamped
        lyricsScroll.duration = 400
        lyricsScroll.start()
    }

    function seekProgress(x, width) {
        if (library.duration <= 0 || width <= 0)
            return

        library.seek(
            Math.round(library.duration * Math.max(0, Math.min(1, x / width)))
        )
    }

    function setVolumeAt(x, width) {
        if (width <= 0)
            return

        library.volume = Math.round(
            Math.max(0, Math.min(1, x / width)) * 100
        )
    }

    function syncProgress() {
        progressBar.progress = library.duration > 0
            ? Math.max(0, Math.min(1, library.position / library.duration))
            : 0
    }

    Shortcut {
        sequence: "Ctrl+G"
        context: Qt.ApplicationShortcut
        enabled: true
        onActivated: root.toggle()
    }

    Shortcut {
        sequence: "Escape"
        context: Qt.ApplicationShortcut
        enabled: root.opened
        onActivated: root.hide()
    }

    Rectangle {
        anchors.fill: parent
        color: theme.background
    }

    Image {
        id: backgroundImageA

        anchors.fill: parent
        source: root.backgroundASource
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        cache: true
        smooth: true
        mipmap: true
        sourceSize.width: 2560
        sourceSize.height: 2560
        visible: false

        onSourceChanged: root.backgroundAReadySource = ""

        onStatusChanged: {
            if (status === Image.Ready) {
                root.backgroundAReadySource = String(source)
                root.backgroundLayerReady(false)
            } else {
                root.backgroundAReadySource = ""
            }
        }
    }

    Image {
        id: backgroundImageB

        anchors.fill: parent
        source: root.backgroundBSource
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        cache: true
        smooth: true
        mipmap: true
        sourceSize.width: 2560
        sourceSize.height: 2560
        visible: false

        onSourceChanged: root.backgroundBReadySource = ""

        onStatusChanged: {
            if (status === Image.Ready) {
                root.backgroundBReadySource = String(source)
                root.backgroundLayerReady(true)
            } else {
                root.backgroundBReadySource = ""
            }
        }
    }

    MultiEffect {
        anchors.fill: parent
        source: backgroundImageA
        blurEnabled: true
        blur: 1.0
        blurMax: 64
        autoPaddingEnabled: false
        opacity: root.backgroundAOpacity
        visible: backgroundImageA.status === Image.Ready
    }

    MultiEffect {
        anchors.fill: parent
        source: backgroundImageB
        blurEnabled: true
        blur: 1.0
        blurMax: 64
        autoPaddingEnabled: false
        opacity: root.backgroundBOpacity
        visible: backgroundImageB.status === Image.Ready
    }

    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(
            theme.background.r,
            theme.background.g,
            theme.background.b,
            0.58
        )
    }

    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0, 0, 0, 0.12)
    }

    MouseArea {
        anchors.fill: parent
        anchors.leftMargin: 86
        acceptedButtons: Qt.AllButtons
        hoverEnabled: true
        preventStealing: true
        cursorShape: Qt.ArrowCursor

        onPressed: mouse => {
            mouse.accepted = true
        }

        onWheel: wheel => {
            wheel.accepted = true
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Math.min(90, Math.max(18, root.width * 0.045))
        anchors.rightMargin: Math.max(16, root.width * 0.018)
        anchors.topMargin: Math.max(14, root.height * 0.025)
        anchors.bottomMargin: Math.max(16, root.height * 0.028)
        spacing: Math.max(12, Math.min(38, root.width * 0.025))

        Item {
            id: leftPane

            property real targetWidth: Math.min(
                460,
                Math.max(170, root.width * (root.width < 900 ? 0.42 : 0.32))
            )

            property real animatedWidth: targetWidth

            Layout.preferredWidth: animatedWidth
            Layout.minimumWidth: Math.min(170, root.width * 0.4)
            Layout.maximumWidth: 460
            Layout.fillHeight: true

            Behavior on animatedWidth {
                NumberAnimation {
                    duration: 220
                    easing.type: Easing.OutCubic
                }
            }

            Item {
                id: trackContent

                anchors.fill: parent

                ColumnLayout {
                    anchors.centerIn: parent
                    width: parent.width
                    spacing: Math.max(6, Math.min(16, root.height * 0.016))

                    Item {
                        id: coverWrap

                        property real targetCoverSize: Math.min(
                            leftPane.width,
                            Math.max(190, Math.min(460, root.height * 0.44))
                        )

                        property real animatedCoverSize: targetCoverSize

                        readonly property real coverSize: animatedCoverSize
                        readonly property real controlSize: Math.max(
                            52,
                            Math.min(68, coverSize * 0.16)
                        )

                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: coverSize
                        Layout.preferredHeight: coverSize

                        Behavior on animatedCoverSize {
                            NumberAnimation {
                                duration: 220
                                easing.type: Easing.OutCubic
                            }
                        }

                        Rectangle {
                            anchors.fill: parent
                            radius: 20
                            color: theme.surfaceVariant
                        }

                        Image {
                            id: coverImageA

                            anchors.fill: parent
                            source: root.coverASource
                            sourceSize.width: 1200
                            sourceSize.height: 1200
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            cache: true
                            smooth: true
                            visible: false

                            onSourceChanged: root.coverAReadySource = ""

                            onStatusChanged: {
                                if (status === Image.Ready) {
                                    root.coverAReadySource = String(source)
                                    root.coverLayerReady(false)
                                } else {
                                    root.coverAReadySource = ""
                                }
                            }
                        }

                        Image {
                            id: coverImageB

                            anchors.fill: parent
                            source: root.coverBSource
                            sourceSize.width: 1200
                            sourceSize.height: 1200
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            cache: true
                            smooth: true
                            visible: false

                            onSourceChanged: root.coverBReadySource = ""

                            onStatusChanged: {
                                if (status === Image.Ready) {
                                    root.coverBReadySource = String(source)
                                    root.coverLayerReady(true)
                                } else {
                                    root.coverBReadySource = ""
                                }
                            }
                        }

                        Item {
                            id: coverMask

                            anchors.fill: parent
                            visible: false
                            layer.enabled: true

                            Rectangle {
                                anchors.fill: parent
                                radius: 20
                                color: "white"
                            }
                        }

                        MultiEffect {
                            anchors.fill: parent
                            source: coverImageA
                            maskEnabled: true
                            maskSource: coverMask
                            opacity: root.coverAOpacity
                            visible: coverImageA.status === Image.Ready
                        }

                        MultiEffect {
                            anchors.fill: parent
                            source: coverImageB
                            maskEnabled: true
                            maskSource: coverMask
                            opacity: root.coverBOpacity
                            visible: coverImageB.status === Image.Ready
                        }

                        HoverHandler {
                            id: coverHover
                        }

                        Rectangle {
                            anchors.fill: parent
                            radius: 20
                            color: Qt.rgba(
                                theme.background.r,
                                theme.background.g,
                                theme.background.b,
                                0.48
                            )
                            opacity: coverHover.hovered ? 1 : 0

                            Behavior on opacity {
                                NumberAnimation {
                                    duration: 220
                                    easing.type: Easing.OutCubic
                                }
                            }
                        }

                        Row {
                            anchors.centerIn: parent
                            height: coverWrap.controlSize
                            spacing: 12
                            opacity: coverHover.hovered ? 1 : 0
                            scale: coverHover.hovered ? 1 : 0.9
                            enabled: coverHover.hovered

                            Behavior on opacity {
                                NumberAnimation {
                                    duration: 220
                                    easing.type: Easing.OutCubic
                                }
                            }

                            Behavior on scale {
                                NumberAnimation {
                                    duration: 300
                                    easing.type: Easing.OutCubic
                                }
                            }

                            Item {
                                width: coverWrap.controlSize
                                height: coverWrap.controlSize

                                Rectangle {
                                    anchors.centerIn: parent
                                    width: parent.width - 10
                                    height: parent.height - 10
                                    radius: width / 2
                                    color: previousButtonMouse.containsMouse
                                        ? theme.surfaceVariant
                                        : Qt.rgba(
                                            theme.surfaceVariant.r,
                                            theme.surfaceVariant.g,
                                            theme.surfaceVariant.b,
                                            0.72
                                        )
                                    scale: previousButtonMouse.pressed
                                        ? 0.9
                                        : previousButtonMouse.containsMouse
                                            ? 1.06
                                            : 1

                                    Behavior on color {
                                        ColorAnimation {
                                            duration: 180
                                        }
                                    }

                                    Behavior on scale {
                                        NumberAnimation {
                                            duration: 180
                                            easing.type: Easing.OutCubic
                                        }
                                    }

                                    Icon {
                                        anchors.centerIn: parent
                                        glyph: ""
                                        iconSize: Math.max(19, coverWrap.controlSize * 0.34)
                                        iconColor: theme.onSurface
                                    }
                                }

                                MouseArea {
                                    id: previousButtonMouse

                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: library.prev()
                                }
                            }

                            Item {
                                width: coverWrap.controlSize
                                height: coverWrap.controlSize

                                Rectangle {
                                    anchors.centerIn: parent
                                    width: parent.width
                                    height: parent.height
                                    radius: 17
                                    color: theme.primary
                                    scale: playButtonMouse.pressed
                                        ? 0.92
                                        : playButtonMouse.containsMouse
                                            ? 1.05
                                            : 1

                                    Behavior on scale {
                                        NumberAnimation {
                                            duration: 180
                                            easing.type: Easing.OutCubic
                                        }
                                    }

                                    Icon {
                                        anchors.centerIn: parent
                                        glyph: library.isPlaying ? "" : ""
                                        iconSize: Math.max(22, coverWrap.controlSize * 0.38)
                                        iconColor: theme.background
                                    }
                                }

                                MouseArea {
                                    id: playButtonMouse

                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: library.togglePlayPause()
                                }
                            }

                            Item {
                                width: coverWrap.controlSize
                                height: coverWrap.controlSize

                                Rectangle {
                                    anchors.centerIn: parent
                                    width: parent.width - 10
                                    height: parent.height - 10
                                    radius: width / 2
                                    color: nextButtonMouse.containsMouse
                                        ? theme.surfaceVariant
                                        : Qt.rgba(
                                            theme.surfaceVariant.r,
                                            theme.surfaceVariant.g,
                                            theme.surfaceVariant.b,
                                            0.72
                                        )
                                    scale: nextButtonMouse.pressed
                                        ? 0.9
                                        : nextButtonMouse.containsMouse
                                            ? 1.06
                                            : 1

                                    Behavior on color {
                                        ColorAnimation {
                                            duration: 180
                                        }
                                    }

                                    Behavior on scale {
                                        NumberAnimation {
                                            duration: 180
                                            easing.type: Easing.OutCubic
                                        }
                                    }

                                    Icon {
                                        anchors.centerIn: parent
                                        glyph: ""
                                        iconSize: Math.max(19, coverWrap.controlSize * 0.34)
                                        iconColor: theme.onSurface
                                    }
                                }

                                MouseArea {
                                    id: nextButtonMouse

                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: library.next()
                                }
                            }
                        }

                        Rectangle {
                            anchors.fill: parent
                            radius: 20
                            color: "transparent"
                            border.width: 1
                            border.color: Qt.rgba(
                                theme.outline.r,
                                theme.outline.g,
                                theme.outline.b,
                                0.22
                            )
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 5

                        Text {
                            id: titleText

                            Layout.fillWidth: true
                            Layout.preferredHeight: root.titleFontSize * 2.45
                            Layout.minimumHeight: root.titleFontSize * 2.45
                            Layout.maximumHeight: root.titleFontSize * 2.45

                            text: root.displayedTitle
                            color: theme.onBackground
                            opacity: root.trackTextOpacity
                            font.pixelSize: root.titleFontSize
                            font.weight: Font.DemiBold
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                            maximumLineCount: 2
                            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                            elide: Text.ElideRight
                            clip: true

                            Behavior on font.pixelSize {
                                NumberAnimation {
                                    duration: 280
                                    easing.type: Easing.OutCubic
                                }
                            }
                        }

                        Text {
                            id: artistText

                            Layout.fillWidth: true
                            Layout.preferredHeight: root.artistFontSize * 1.5
                            Layout.minimumHeight: root.artistFontSize * 1.5
                            Layout.maximumHeight: root.artistFontSize * 1.5

                            text: root.displayedArtist
                            color: theme.onBackground
                            opacity: 0.62 * root.trackTextOpacity
                            font.pixelSize: root.artistFontSize
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                            elide: Text.ElideRight

                            Behavior on font.pixelSize {
                                NumberAnimation {
                                    duration: 280
                                    easing.type: Easing.OutCubic
                                }
                            }
                        }
                    }

                    Item {
                        id: progressArea

                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: coverWrap.coverSize
                        Layout.preferredHeight: 40

                        Canvas {
                            id: progressBar

                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            height: 22

                            property real progress: 0
                            property real wavePhase: 0
                            property real lineW: 3
                            property real maxAmp: 3
                            property real phH: 12
                            property real phW: 4
                            property bool hovering: progressMouse.containsMouse || progressMouse.pressed
                            property bool animateProgress: true
                            property string lastPath: ""

                            Behavior on progress {
                                enabled: progressBar.animateProgress

                                NumberAnimation {
                                    duration: 220
                                    easing.type: Easing.OutCubic
                                }
                            }

                            onProgressChanged: requestPaint()
                            onWavePhaseChanged: requestPaint()
                            onWidthChanged: requestPaint()
                            onHeightChanged: requestPaint()
                            onLineWChanged: requestPaint()
                            onMaxAmpChanged: requestPaint()
                            onPhHChanged: requestPaint()
                            onPhWChanged: requestPaint()

                            onHoveringChanged: {
                                lineWAnim.to = hovering ? 4 : 3
                                maxAmpAnim.to = hovering ? 4 : 3
                                phHAnim.to = hovering ? 16 : 12
                                phWAnim.to = hovering ? 6 : 4

                                lineWAnim.restart()
                                maxAmpAnim.restart()
                                phHAnim.restart()
                                phWAnim.restart()
                            }

                            NumberAnimation {
                                id: lineWAnim
                                target: progressBar
                                property: "lineW"
                                duration: 180
                                easing.type: Easing.OutCubic
                            }

                            NumberAnimation {
                                id: maxAmpAnim
                                target: progressBar
                                property: "maxAmp"
                                duration: 180
                                easing.type: Easing.OutCubic
                            }

                            NumberAnimation {
                                id: phHAnim
                                target: progressBar
                                property: "phH"
                                duration: 180
                                easing.type: Easing.OutCubic
                            }

                            NumberAnimation {
                                id: phWAnim
                                target: progressBar
                                property: "phW"
                                duration: 180
                                easing.type: Easing.OutCubic
                            }

                            Timer {
                                interval: 50
                                running: root.opened && library.isPlaying
                                repeat: true

                                onTriggered: {
                                    progressBar.wavePhase += 0.12
                                    progressBar.requestPaint()
                                }
                            }

                            onPaint: {
                                const ctx = getContext("2d")
                                ctx.reset()

                                const cy = height / 2
                                const waveLen = 30
                                const endX = width * progress
                                const gap = 8
                                const r = lineW / 2

                                const grayStart = Math.min(width - r, endX + gap)

                                if (grayStart < width - r - 1) {
                                    ctx.beginPath()
                                    ctx.strokeStyle = Qt.rgba(
                                        theme.surfaceVariant.r,
                                        theme.surfaceVariant.g,
                                        theme.surfaceVariant.b,
                                        0.45
                                    )
                                    ctx.lineWidth = lineW
                                    ctx.lineCap = "round"
                                    ctx.moveTo(grayStart, cy)
                                    ctx.lineTo(width - r, cy)
                                    ctx.stroke()
                                }

                                const waveEndX = Math.max(r, endX - gap)

                                if (waveEndX > r + 1) {
                                    const steps = Math.max(
                                        30,
                                        Math.floor((waveEndX - r) / 2)
                                    )

                                    ctx.beginPath()
                                    ctx.strokeStyle = theme.primary
                                    ctx.lineWidth = lineW
                                    ctx.lineCap = "round"

                                    for (let i = 0; i <= steps; i++) {
                                        const t = i / steps
                                        const x = r + t * (waveEndX - r)
                                        const taper = Math.min(1, (waveEndX - x) / 20)
                                        const wave = Math.sin(
                                            x / waveLen * Math.PI * 2 + wavePhase
                                        ) * maxAmp * taper
                                        const y = cy + wave

                                        if (i === 0)
                                            ctx.moveTo(x, y)
                                        else
                                            ctx.lineTo(x, y)
                                    }

                                    ctx.stroke()
                                } else {
                                    ctx.beginPath()
                                    ctx.fillStyle = theme.primary
                                    ctx.arc(r, cy, r, 0, Math.PI * 2)
                                    ctx.fill()
                                }

                                if (progress > 0) {
                                    let phX = endX - phW / 2

                                    if (phX < 0)
                                        phX = 0

                                    if (phX + phW > width)
                                        phX = width - phW

                                    const phY = cy - phH / 2
                                    const phR = phW / 2

                                    ctx.beginPath()
                                    ctx.fillStyle = theme.primary
                                    ctx.moveTo(phX + phR, phY)
                                    ctx.lineTo(phX + phW - phR, phY)
                                    ctx.arcTo(
                                        phX + phW,
                                        phY,
                                        phX + phW,
                                        phY + phR,
                                        phR
                                    )
                                    ctx.lineTo(
                                        phX + phW,
                                        phY + phH - phR
                                    )
                                    ctx.arcTo(
                                        phX + phW,
                                        phY + phH,
                                        phX + phW - phR,
                                        phY + phH,
                                        phR
                                    )
                                    ctx.lineTo(phX + phR, phY + phH)
                                    ctx.arcTo(
                                        phX,
                                        phY + phH,
                                        phX,
                                        phY + phH - phR,
                                        phR
                                    )
                                    ctx.lineTo(phX, phY + phR)
                                    ctx.arcTo(
                                        phX,
                                        phY,
                                        phX + phR,
                                        phY,
                                        phR
                                    )
                                    ctx.closePath()
                                    ctx.fill()
                                }
                            }

                            MouseArea {
                                id: progressMouse

                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor

                                onPressed: mouse => root.seekProgress(mouse.x, width)

                                onPositionChanged: mouse => {
                                    if (pressed)
                                        root.seekProgress(mouse.x, width)
                                }
                            }

                            Connections {
                                target: library

                                function onPositionChanged() {
                                    root.syncProgress()
                                }

                                function onDurationChanged() {
                                    root.syncProgress()
                                }

                                function onCurrentChanged() {
                                    if (library.currentFilePath === progressBar.lastPath)
                                        return

                                    progressBar.lastPath = library.currentFilePath
                                    progressBar.animateProgress = false
                                    progressBar.progress = 0

                                    Qt.callLater(function() {
                                        progressBar.animateProgress = true
                                    })
                                }
                            }

                            Component.onCompleted: {
                                lastPath = library.currentFilePath
                                animateProgress = false
                                root.syncProgress()

                                Qt.callLater(function() {
                                    animateProgress = true
                                })
                            }
                        }

                        RowLayout {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            height: 14

                            Text {
                                text: library.formatDuration(library.position)
                                color: theme.onBackground
                                opacity: 0.58
                                font.pixelSize: Math.max(11, Math.min(13, root.width * 0.011))
                                font.family: "monospace"

                                Behavior on font.pixelSize {
                                    NumberAnimation {
                                        duration: 220
                                        easing.type: Easing.OutCubic
                                    }
                                }
                            }

                            Item {
                                Layout.fillWidth: true
                            }

                            Text {
                                text: library.formatDuration(library.duration)
                                color: theme.onBackground
                                opacity: 0.58
                                font.pixelSize: Math.max(11, Math.min(13, root.width * 0.011))
                                font.family: "monospace"

                                Behavior on font.pixelSize {
                                    NumberAnimation {
                                        duration: 220
                                        easing.type: Easing.OutCubic
                                    }
                                }
                            }
                        }
                    }

                    RowLayout {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: coverWrap.coverSize
                        spacing: 10

                        Item {
                            Layout.preferredWidth: 22
                            Layout.preferredHeight: 22

                            Icon {
                                anchors.centerIn: parent
                                glyph: library.volume === 0 ? "" : ""
                                iconSize: 20
                                iconColor: theme.onBackground
                                opacity: 0.7
                            }
                        }

                        Item {
                            id: volumeArea

                            Layout.fillWidth: true
                            Layout.preferredHeight: 26

                            readonly property real volumeValue: Math.max(
                                0,
                                Math.min(1, library.volume / 100)
                            )

                            property real displayedVolume: volumeValue
                            property bool dragging: false
                            property bool hovering: volumeHover.hovered || volumeMouse.pressed

                            function setFromPointer(x) {
                                if (width <= 0)
                                    return

                                const value = Math.max(0, Math.min(1, x / width))
                                displayedVolume = value
                                root.setVolumeAt(x, width)
                            }

                            onVolumeValueChanged: {
                                if (!dragging)
                                    displayedVolume = volumeValue
                            }

                            Behavior on displayedVolume {
                                enabled: !volumeArea.dragging

                                NumberAnimation {
                                    duration: 180
                                    easing.type: Easing.OutCubic
                                }
                            }

                            Rectangle {
                                id: volumeTrack

                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                height: 3
                                radius: 2
                                color: Qt.rgba(
                                    theme.onBackground.r,
                                    theme.onBackground.g,
                                    theme.onBackground.b,
                                    0.24
                                )

                                Rectangle {
                                    id: volumeFill

                                    width: parent.width * volumeArea.displayedVolume
                                    height: parent.height
                                    radius: parent.radius
                                    color: theme.primary
                                }
                            }

                            Rectangle {
                                width: 10
                                height: 10
                                radius: 5
                                color: theme.primary
                                x: volumeTrack.width * volumeArea.displayedVolume - width / 2
                                y: volumeTrack.y + volumeTrack.height / 2 - height / 2
                                opacity: volumeArea.hovering ? 1 : 0
                                scale: volumeArea.hovering ? 1 : 0.65

                                Behavior on opacity {
                                    NumberAnimation {
                                        duration: 160
                                        easing.type: Easing.OutCubic
                                    }
                                }

                                Behavior on scale {
                                    NumberAnimation {
                                        duration: 160
                                        easing.type: Easing.OutCubic
                                    }
                                }
                            }

                            HoverHandler {
                                id: volumeHover
                                cursorShape: Qt.PointingHandCursor
                            }

                            MouseArea {
                                id: volumeMouse

                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor

                                onPressed: mouse => {
                                    volumeArea.dragging = true
                                    volumeArea.setFromPointer(mouse.x)
                                }

                                onPositionChanged: mouse => {
                                    if (pressed)
                                        volumeArea.setFromPointer(mouse.x)
                                }

                                onReleased: {
                                    volumeArea.dragging = false
                                    volumeArea.displayedVolume = volumeArea.volumeValue
                                }

                                onCanceled: {
                                    volumeArea.dragging = false
                                    volumeArea.displayedVolume = volumeArea.volumeValue
                                }
                            }
                        }

                        Text {
                            text: Math.round(library.volume) + "%"
                            color: theme.onBackground
                            opacity: 0.58
                            font.pixelSize: 11
                            font.family: "monospace"
                        }
                    }
                }
            }
        }

        Item {
            id: lyricsPane

            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumWidth: 0
            clip: true

            ListView {
                id: lyricsList

                anchors.fill: parent
                model: root.lrcLines
                visible: root.lrcLines.length > 0
                opacity: root.lyricsTextOpacity
                clip: true
                spacing: Math.max(4, Math.min(12, height * 0.012))
                topMargin: 18
                bottomMargin: height * 0.44
                boundsBehavior: Flickable.DragOverBounds
                boundsMovement: Flickable.StopAtBounds
                flickDeceleration: 500
                maximumFlickVelocity: 8000
                cacheBuffer: 1400
                reuseItems: true

                NumberAnimation {
                    id: lyricsScroll

                    target: lyricsList
                    property: "contentY"
                    duration: 400
                    easing.type: Easing.OutCubic
                }

                NumberAnimation {
                    id: wheelAnim

                    target: lyricsList
                    property: "contentY"
                    duration: 260
                    easing.type: Easing.OutCubic
                }

                Timer {
                    id: wheelRelease

                    interval: 1200
                    repeat: false

                    onTriggered: {
                        root.userScrolling = false
                        root.centerActive(false)
                    }
                }

                delegate: Item {
                    required property var modelData
                    required property int index

                    width: lyricsList.width
                    height: Math.max(
                        lyricText.implicitHeight + 24,
                        root.lyricFontSize * 1.25
                    )

                    Behavior on height {
                        NumberAnimation {
                            duration: 300
                            easing.type: Easing.OutCubic
                        }
                    }

                    Text {
                        id: lyricText

                        anchors.centerIn: parent
                        width: Math.max(0, parent.width - 24)
                        text: modelData.text
                        color: index === root.activeIndex
                            ? theme.primary
                            : theme.onBackground

                        opacity: root.activeIndex < 0
                            ? 0.6
                            : index === root.activeIndex
                                ? 1
                                : Math.abs(index - root.activeIndex) === 1
                                    ? 0.68
                                    : Math.abs(index - root.activeIndex) === 2
                                        ? 0.4
                                        : 0.23

                        font.pixelSize: root.lyricFontSize * (
                            index === root.activeIndex ? 1 : 0.78
                        )
                        font.weight: index === root.activeIndex
                            ? Font.DemiBold
                            : Font.Medium

                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                        lineHeightMode: Text.ProportionalHeight
                        lineHeight: 1.18
                        renderType: Text.QtRendering

                        Behavior on font.pixelSize {
                            NumberAnimation {
                                duration: 280
                                easing.type: Easing.OutCubic
                            }
                        }

                        Behavior on color {
                            ColorAnimation {
                                duration: 300
                            }
                        }

                        Behavior on opacity {
                            NumberAnimation {
                                duration: 300
                                easing.type: Easing.OutCubic
                            }
                        }
                    }
                }

                WheelHandler {
                    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                    blocking: true

                    onWheel: event => {
                        let dy = 0

                        if (Math.abs(event.pixelDelta.y) > 0)
                            dy = event.pixelDelta.y * 3.5
                        else
                            dy = (event.angleDelta.y / 120.0) * 140

                        const maxY = Math.max(
                            0,
                            lyricsList.originY + lyricsList.contentHeight - lyricsList.height
                        )
                        const minY = lyricsList.originY

                        if (lyricsList.contentY > maxY)
                            lyricsList.contentY = maxY

                        if (lyricsList.contentY < minY)
                            lyricsList.contentY = minY

                        const currentTarget = wheelAnim.running
                            ? wheelAnim.to
                            : lyricsList.contentY

                        let target = currentTarget - dy

                        if (target > maxY)
                            target = maxY

                        if (target < minY)
                            target = minY

                        if (Math.abs(target - lyricsList.contentY) < 0.5) {
                            event.accepted = true
                            return
                        }

                        root.userScrolling = true
                        root.keepLyricsAtBeginning = false
                        wheelRelease.restart()
                        lyricsScroll.stop()
                        wheelAnim.stop()
                        wheelAnim.from = lyricsList.contentY
                        wheelAnim.to = target
                        wheelAnim.duration = Math.min(
                            550,
                            Math.max(
                                240,
                                Math.abs(target - lyricsList.contentY) * 1.2
                            )
                        )
                        wheelAnim.start()

                        event.accepted = true
                    }
                }
            }

            Text {
                anchors.centerIn: parent
                visible: root.lrcLines.length === 0
                opacity: 0.5 * root.lyricsTextOpacity
                text: "No lyrics :("
                color: theme.onBackground
                font.pixelSize: 17
            }
        }
    }

    Connections {
        target: library

        function onCurrentChanged() {
            root.scheduleVisualSourceRefresh()

            progressBar.animateProgress = false
            progressBar.progress = 0

            Qt.callLater(function() {
                progressBar.animateProgress = true
            })

            if (root.opened) {
                root.trackTextOpacity = 0
                root.lyricsTextOpacity = 0
                trackTextUpdate.restart()
            } else {
                trackTextUpdate.stop()
                root.syncTrackText()
                root.trackTextOpacity = 1
                root.lyricsTextOpacity = 1
                root.refreshLyrics(true)
            }

            root.syncProgress()
        }

        function onCoverVersionChanged() {
            root.scheduleVisualSourceRefresh()
        }

        function onPositionChanged() {
            if (root.opened && library.isPlaying)
                root.updateActive()

            root.syncProgress()
        }

        function onDurationChanged() {
            root.syncProgress()
        }

        function onOffsetRevisionChanged() {
            if (!root.opened || library.currentIndex < 0)
                return

            root.lrcOffset = library.getLrcOffset(library.currentIndex)
            root.updateActive(true)
        }
    }

    Component.onCompleted: {
        syncTrackText()
        updateBackground()
        updateCover()
        syncProgress()
    }

    onCoverSourceChanged: {
        scheduleVisualSourceRefresh()
    }
}
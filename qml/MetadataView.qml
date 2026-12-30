import QtCore
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Effects
import QtQuick.Layouts

FocusScope {
    id: tab

    readonly property bool trimDialogOpen: trimDialog.isOpen

    property bool isActive: false
    visible: opacity > 0.01
    opacity: isActive ? 1 : 0
    enabled: isActive
    Behavior on opacity { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }

    property int subTab: 0
    property bool textIsLrc: true
    property string statusText: ""
    property string newCoverPath: ""
    property int newCoverVersion: 0
    property string tagContent: ""
    property string lrcContent: ""

    property bool removeCoverRequested: false
    property bool savingInProgress: false
    property bool deleteConfirmOpen: false
    property bool cropDialogOpen: false
    property bool cropProcessing: false
    property int cropRequestId: 0
    property string cropSourcePath: ""
    property real cropZoom: 1
    property real cropOffsetX: 0
    property real cropOffsetY: 0

    signal closeRequested
    signal saved

    component FieldGroup: Rectangle {
        id: fgRoot

        property string label: ""
        property string placeholder: ""
        property alias text: fgField.text
        property alias input: fgField
        property bool readOnly: false

        Layout.fillWidth: true
        Layout.preferredHeight: 44
        radius: 10
        color: Qt.rgba(theme.onBackground.r, theme.onBackground.g, theme.onBackground.b, 0.04)
        border.color: fgField.activeFocus
            ? theme.primary
            : Qt.rgba(theme.outline.r, theme.outline.g, theme.outline.b, 0.15)
        border.width: 1
        Behavior on border.color { ColorAnimation { duration: 180 } }

        HoverHandler { cursorShape: Qt.IBeamCursor }

        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.IBeamCursor
            acceptedButtons: Qt.NoButton
            onPressed: fgField.forceActiveFocus()
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            anchors.topMargin: 4
            anchors.bottomMargin: 4
            spacing: 0

            Text {
                text: fgRoot.label
                color: theme.outline
                font.pixelSize: 10
                font.weight: Font.Medium
                font.letterSpacing: 0.6
            }

            TextInput {
                id: fgField

                Layout.fillWidth: true
                Layout.fillHeight: true
                verticalAlignment: TextInput.AlignVCenter
                color: theme.onBackground
                font.pixelSize: 13
                selectByMouse: true
                clip: true
                selectionColor: theme.primary
                selectedTextColor: theme.background
                readOnly: fgRoot.readOnly
                cursorVisible: activeFocus

                cursorDelegate: Rectangle {
                    width: 2
                    color: theme.primary
                    visible: fgField.cursorVisible
                }

                onTextChanged: {
                    if (!activeFocus)
                        cursorPosition = 0
                }

                Text {
                    anchors.fill: parent
                    verticalAlignment: Text.AlignVCenter
                    text: fgRoot.placeholder
                    color: theme.outline
                    opacity: 0.5
                    font.pixelSize: 13
                    visible: fgField.text.length === 0 && !fgField.activeFocus
                    enabled: false
                }
            }
        }
    }

    function discardNewCover() {
        if (newCoverPath !== "")
            library.discardSquareCover(newCoverPath)

        newCoverPath = ""
    }

    function openCrop(path) {
        cropRequestId++
        cropProcessing = false
        cropSourcePath = path
        cropZoom = 1
        cropOffsetX = 0
        cropOffsetY = 0
        removeCoverRequested = false
        statusText = ""
        cropDialogOpen = true

        Qt.callLater(function() {
            if (tab.cropDialogOpen)
                cropKeyHandler.forceActiveFocus()
        })
    }

    function resetCropView() {
        if (cropImage.status !== Image.Ready
                || cropImage.implicitWidth <= 0
                || cropImage.implicitHeight <= 0
                || cropViewport.width <= 0
                || cropViewport.height <= 0)
            return

        cropZoom = 1

        const imageWidth = cropImage.implicitWidth * cropImage.baseScale
        const imageHeight = cropImage.implicitHeight * cropImage.baseScale

        cropOffsetX = (cropViewport.width - imageWidth) / 2
        cropOffsetY = (cropViewport.height - imageHeight) / 2

        clampCropOffsets()
    }

    function clampCropOffsets() {
        if (cropImage.status !== Image.Ready)
            return

        cropOffsetX = Math.max(
            cropViewport.width - cropImage.width,
            Math.min(0, cropOffsetX)
        )

        cropOffsetY = Math.max(
            cropViewport.height - cropImage.height,
            Math.min(0, cropOffsetY)
        )
    }

    function closeCrop() {
        cropRequestId++
        cropProcessing = false
        cropDialogOpen = false
        cropSourcePath = ""
    }

    function applyCrop() {
        if (!cropDialogOpen
                || cropProcessing
                || cropImage.status !== Image.Ready
                || cropImage.implicitWidth <= 0
                || cropImage.implicitHeight <= 0
                || cropImage.width <= 0
                || cropImage.height <= 0)
            return

        const scale = cropImage.width / cropImage.implicitWidth

        if (scale <= 0)
            return

        const cropSize = cropViewport.width / scale
        const left = -cropImage.x / scale
        const top = -cropImage.y / scale

        cropProcessing = true
        cropRequestId++

        library.createSquareCoverAsync(
            cropSourcePath,
            left,
            top,
            cropSize,
            cropRequestId
        )
    }

    Rectangle {
        id: deleteScrim

        parent: tab.Window.window ? tab.Window.window.contentItem : tab
        anchors.fill: parent
        color: Qt.rgba(0, 0, 0, 0.5)
        visible: opacity > 0.01
        opacity: tab.deleteConfirmOpen ? 1 : 0
        z: 30000

        Behavior on opacity {
            NumberAnimation { duration: 180; easing.type: Easing.OutCubic }
        }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            hoverEnabled: true
            preventStealing: true
            onClicked: tab.deleteConfirmOpen = false
        }

        WheelHandler {
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            blocking: true
            onWheel: (event) => { event.accepted = true }
        }
    }

    Rectangle {
        id: deletePanel

        parent: tab.Window.window ? tab.Window.window.contentItem : tab
        anchors.centerIn: parent
        width: 340
        implicitHeight: deleteContent.implicitHeight
        height: implicitHeight
        radius: 14
        color: theme.surface
        border.color: Qt.rgba(theme.outline.r, theme.outline.g, theme.outline.b, 0.20)
        border.width: 1
        z: 30001
        visible: opacity > 0.01
        enabled: tab.deleteConfirmOpen
        opacity: tab.deleteConfirmOpen ? 1 : 0
        scale: tab.deleteConfirmOpen ? 1.0 : 0.94

        Behavior on opacity {
            NumberAnimation { duration: 180; easing.type: Easing.OutCubic }
        }

        Behavior on scale {
            NumberAnimation {
                duration: 220
                easing.type: Easing.OutBack
                easing.overshoot: 1.4
            }
        }

        Keys.priority: Keys.BeforeItem

        Keys.onPressed: (event) => {
            if (event.key === Qt.Key_Escape) {
                tab.deleteConfirmOpen = false
                event.accepted = true
            }
        }

        ColumnLayout {
            id: deleteContent
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            spacing: 0

            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 44
                Layout.leftMargin: 16
                Layout.rightMargin: 16

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "Delete track"
                    color: theme.onBackground
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: theme.outline
                opacity: 0.15
            }

            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 48
                Layout.leftMargin: 16
                Layout.rightMargin: 16

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width
                    text: "Are you sure you want to permanently delete this audio file?"
                    color: theme.outline
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 38
                Layout.leftMargin: 12
                Layout.rightMargin: 12
                Layout.bottomMargin: 12
                spacing: 6

                Item { Layout.fillWidth: true }

                Rectangle {
                    Layout.preferredWidth: deleteCancelTxt.implicitWidth + 22
                    Layout.preferredHeight: 30
                    radius: 8
                    color: deleteCancelHov.containsMouse
                        ? Qt.rgba(theme.onBackground.r, theme.onBackground.g, theme.onBackground.b, 0.10)
                        : "transparent"

                    Behavior on color {
                        ColorAnimation { duration: 150 }
                    }

                    Text {
                        id: deleteCancelTxt
                        anchors.centerIn: parent
                        text: "Cancel"
                        color: theme.onBackground
                        font.pixelSize: 12
                        font.weight: Font.Medium
                    }

                    MouseArea {
                        id: deleteCancelHov
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: tab.deleteConfirmOpen = false
                    }
                }

                Rectangle {
                    Layout.preferredWidth: deleteConfirmTxt.implicitWidth + 22
                    Layout.preferredHeight: 30
                    radius: 8
                    color: deleteConfirmHov.pressed
                        ? Qt.rgba(0.75, 0.22, 0.17, 0.35)
                        : (deleteConfirmHov.containsMouse
                            ? Qt.rgba(0.75, 0.22, 0.17, 0.28)
                            : Qt.rgba(0.75, 0.22, 0.17, 0.18))

                    Behavior on color {
                        ColorAnimation { duration: 150 }
                    }

                    Text {
                        id: deleteConfirmTxt
                        anchors.centerIn: parent
                        text: "Delete"
                        color: theme.onBackground
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        id: deleteConfirmHov
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor

                        onClicked: {
                            tab.deleteConfirmOpen = false
                            tab.savingInProgress = true
                            const ok = library.deleteCurrentTrackFile()
                            tab.savingInProgress = false

                            if (ok) {
                                tab.closeRequested()
                            } else {
                                tab.statusText = "Could not delete file"
                            }
                        }
                    }
                }
            }
        }
    }

    Item {
        id: cropLayer

        parent: tab.Window.window ? tab.Window.window.contentItem : tab
        anchors.fill: parent
        z: 30002
        visible: tab.cropDialogOpen || opacity > 0.01
        opacity: tab.cropDialogOpen ? 1 : 0
        enabled: tab.cropDialogOpen

        Behavior on opacity {
            NumberAnimation {
                duration: 220
                easing.type: Easing.OutCubic
            }
        }

        Rectangle {
            anchors.fill: parent
            color: Qt.rgba(0, 0, 0, 0.58)
        }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            hoverEnabled: true
            preventStealing: true
            onClicked: tab.closeCrop()
        }

        Item {
            id: cropKeyHandler

            anchors.fill: parent
            z: 1
            focus: tab.cropDialogOpen
            opacity: 0.001

            Keys.priority: Keys.BeforeItem

            Keys.onShortcutOverride: (event) => {
                const isCropSave = event.key === Qt.Key_S
                    && (event.modifiers & Qt.ControlModifier)

                if (event.key === Qt.Key_Escape || isCropSave)
                    event.accepted = true
            }

            Keys.onPressed: (event) => {
                if (event.key === Qt.Key_Escape) {
                    tab.closeCrop()
                    event.accepted = true
                    return
                }

                if (event.key === Qt.Key_S
                        && (event.modifiers & Qt.ControlModifier)) {
                    tab.applyCrop()
                    event.accepted = true
                }
            }
        }

        Rectangle {
            id: cropPanel

            anchors.centerIn: parent
            width: Math.min(364, parent.width - 24)
            height: Math.min(426, parent.height - 24)
            radius: 16
            color: theme.surface
            border.color: Qt.rgba(theme.outline.r, theme.outline.g, theme.outline.b, 0.20)
            border.width: 1
            z: 2
            opacity: tab.cropDialogOpen ? 1 : 0
            scale: tab.cropDialogOpen ? 1 : 0.94
            enabled: tab.cropDialogOpen

            Behavior on opacity {
                NumberAnimation {
                    duration: 180
                    easing.type: Easing.OutCubic
                }
            }

            Behavior on scale {
                NumberAnimation {
                    duration: 240
                    easing.type: Easing.OutBack
                    easing.overshoot: 1.35
                }
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 18
                spacing: 12

                Text {
                    Layout.fillWidth: true
                    text: "Adjust cover"
                    color: theme.onBackground
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                }

                Rectangle {
                    id: cropViewport

                    property real side: Math.max(
                        100,
                        Math.min(300, cropPanel.width - 40, cropPanel.height - 140)
                    )

                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: side
                    Layout.preferredHeight: side
                    radius: 8
                    color: "#101010"
                    clip: true

                    Image {
                        id: cropImage

                        readonly property real baseScale: implicitWidth > 0 && implicitHeight > 0
                            ? Math.max(
                                cropViewport.width / implicitWidth,
                                cropViewport.height / implicitHeight
                            )
                            : 1

                        x: tab.cropOffsetX
                        y: tab.cropOffsetY
                        width: implicitWidth * baseScale * tab.cropZoom
                        height: implicitHeight * baseScale * tab.cropZoom

                        source: tab.cropSourcePath !== ""
                            ? library.toFileUrl(tab.cropSourcePath)
                            : ""

                        fillMode: Image.Stretch
                        asynchronous: true
                        cache: false
                        smooth: true

                        onStatusChanged: {
                            if (status === Image.Ready)
                                Qt.callLater(tab.resetCropView)
                        }
                    }

                    MouseArea {
                        id: cropDragArea

                        anchors.fill: parent
                        acceptedButtons: Qt.LeftButton
                        hoverEnabled: true
                        preventStealing: true
                        cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor

                        property real lastX: 0
                        property real lastY: 0

                        onPressed: (mouse) => {
                            lastX = mouse.x
                            lastY = mouse.y
                        }

                        onPositionChanged: (mouse) => {
                            if (!pressed)
                                return

                            tab.cropOffsetX += mouse.x - lastX
                            tab.cropOffsetY += mouse.y - lastY

                            lastX = mouse.x
                            lastY = mouse.y

                            tab.clampCropOffsets()
                        }
                    }

                    WheelHandler {
                        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                        blocking: true

                        onWheel: (event) => {
                            if (cropImage.status !== Image.Ready
                                    || cropImage.width <= 0
                                    || cropImage.height <= 0) {
                                event.accepted = true
                                return
                            }

                            const direction = event.angleDelta.y !== 0
                                ? event.angleDelta.y
                                : event.pixelDelta.y

                            if (direction === 0) {
                                event.accepted = true
                                return
                            }

                            const factor = direction > 0 ? 1.12 : 1 / 1.12
                            const nextZoom = Math.max(
                                1,
                                Math.min(5, tab.cropZoom * factor)
                            )

                            const centerX = cropViewport.width / 2
                            const centerY = cropViewport.height / 2

                            const sourceX = (centerX - cropImage.x) / cropImage.width
                            const sourceY = (centerY - cropImage.y) / cropImage.height

                            const nextWidth = cropImage.implicitWidth
                                * cropImage.baseScale
                                * nextZoom

                            const nextHeight = cropImage.implicitHeight
                                * cropImage.baseScale
                                * nextZoom

                            tab.cropZoom = nextZoom
                            tab.cropOffsetX = centerX - sourceX * nextWidth
                            tab.cropOffsetY = centerY - sourceY * nextHeight

                            tab.clampCropOffsets()
                            event.accepted = true
                        }
                    }

                    Rectangle {
                        anchors.fill: parent
                        color: "transparent"
                        border.color: Qt.rgba(1, 1, 1, 0.8)
                        border.width: 1
                        radius: 8
                        z: 3
                        visible: cropImage.status === Image.Ready
                    }

                    Text {
                        anchors.centerIn: parent
                        text: cropImage.status === Image.Loading
                            ? "Loading image..."
                            : cropImage.status === Image.Error
                                ? "Could not load image"
                                : ""
                        color: "white"
                        font.pixelSize: 12
                        visible: cropImage.status !== Image.Ready
                        z: 4
                    }
                }

                Text {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 18
                    text: "Drag to position · Scroll to zoom"
                    color: theme.outline
                    font.pixelSize: 11
                    horizontalAlignment: Text.AlignHCenter
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 34
                    spacing: 8

                    Item {
                        Layout.fillWidth: true
                    }

                    Rectangle {
                        Layout.preferredWidth: cropCancelText.implicitWidth + 28
                        Layout.preferredHeight: 32
                        radius: 9
                        color: cropCancelHover.containsMouse
                            ? Qt.rgba(theme.onBackground.r, theme.onBackground.g, theme.onBackground.b, 0.12)
                            : Qt.rgba(theme.onBackground.r, theme.onBackground.g, theme.onBackground.b, 0.05)

                        Text {
                            id: cropCancelText
                            anchors.centerIn: parent
                            text: "Cancel"
                            color: theme.onBackground
                            font.pixelSize: 12
                            font.weight: Font.Medium
                        }

                        MouseArea {
                            id: cropCancelHover
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: tab.closeCrop()
                        }
                    }

                    Rectangle {
                        Layout.preferredWidth: cropApplyText.implicitWidth + 28
                        Layout.preferredHeight: 32
                        radius: 9
                        color: theme.primary
                        opacity: cropImage.status === Image.Ready && !tab.cropProcessing
                            ? 1
                            : 0.45

                        Text {
                            id: cropApplyText
                            anchors.centerIn: parent
                            text: tab.cropProcessing ? "Applying..." : "Apply"
                            color: theme.background
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                        }

                        MouseArea {
                            anchors.fill: parent
                            enabled: cropImage.status === Image.Ready && !tab.cropProcessing
                            cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                            onClicked: tab.applyCrop()
                        }
                    }
                }
            }
        }
    }

    onIsActiveChanged: {
        if (isActive) {
            refresh()
        } else {
            deleteConfirmOpen = false
            trimDialog.close()
            closeCrop()
            discardNewCover()

            var w = tab.Window.window
            if (w) {
                var it = w.activeFocusItem
                if (it && it.focus)
                    it.focus = false
            }
        }
    }

    function handleTrimKey(key, modifiers) {
        if (!trimDialog.isOpen)
            return false

        if (modifiers & Qt.ControlModifier) {
            if (key === Qt.Key_Left) {
                library.volume = Math.max(0, library.volume - 3)
                return true
            }

            if (key === Qt.Key_Right) {
                library.volume = Math.min(100, library.volume + 3)
                return true
            }

            if (key === Qt.Key_S) {
                trimDialog.save()
                return true
            }
        }

        if (key === Qt.Key_Escape) {
            trimDialog.close()
            return true
        }

        if (key === Qt.Key_Space) {
            trimDialog.togglePlay()
            return true
        }

        if (key === Qt.Key_Left) {
            trimDialog.seek(trimDialog.cursorMs - 3000)
            return true
        }

        if (key === Qt.Key_Right) {
            trimDialog.seek(trimDialog.cursorMs + 3000)
            return true
        }

        if (key === Qt.Key_Up || key === Qt.Key_Down)
            return true

        return false
    }

    function computeStatusText() {
        if (tab.statusText.length > 0)
            return tab.statusText

        if (tab.subTab !== 1)
            return ""

        return tab.textIsLrc
            ? "Saves to ~/.config/kute/txts/"
            : "Saves to track tag"
    }

    function refresh() {
        closeCrop()
        discardNewCover()
        removeCoverRequested = false

        titleField.text = library.currentTitle
        artistField.text = library.currentArtist
        albumField.text = library.currentAlbum

        const __fp = library.currentFilePath || ""
        const __fi = __fp.lastIndexOf("/")
        fileNameField.text = __fi >= 0 ? __fp.substring(__fi + 1) : __fp

        const newTag = String(library.loadTrackText(library.currentIndex, false) ?? "")
        const newLrc = String(library.loadTrackText(library.currentIndex, true) ?? "")

        if (tagArea.text !== newTag) {
            tagArea.text = newTag
            tagFlick.contentY = 0
        }

        if (lrcArea.text !== newLrc) {
            lrcArea.text = newLrc
            lrcFlick.contentY = 0
        }

        tagContent = newTag
        lrcContent = newLrc
        statusText = ""
    }

    function downloadLrc() {
        if (library.currentIndex < 0)
            return

        const url = "https://lrclib.net/api/get?track_name="
            + encodeURIComponent(library.currentTitle)
            + "&artist_name=" + encodeURIComponent(library.currentArtist)

        statusText = "Loading..."

        const xhr = new XMLHttpRequest()
        xhr.open("GET", url)

        xhr.onreadystatechange = function() {
            if (xhr.readyState !== XMLHttpRequest.DONE)
                return

            if (xhr.status === 200) {
                try {
                    const data = JSON.parse(xhr.responseText)

                    if (data.syncedLyrics) {
                        lrcContent = data.syncedLyrics
                        lrcArea.text = lrcContent
                        lrcFlick.contentY = 0
                        statusText = "LRC loaded"
                    } else if (data.plainLyrics) {
                        tagContent = data.plainLyrics
                        tagArea.text = tagContent
                        tagFlick.contentY = 0
                        statusText = "Only plain text available"
                    } else {
                        statusText = "Not found"
                    }
                } catch (e) {
                    statusText = "Parse error"
                }
            } else if (xhr.status === 404) {
                statusText = "Not found on lrclib.net"
            } else {
                statusText = "Error " + xhr.status
            }
        }

        xhr.send()
    }

    function performSave() {
        if (trimDialog.isOpen) {
            trimDialog.save()
            return
        }

        if (cropDialogOpen) {
            if (!cropProcessing)
                applyCrop()
            return
        }

        if (library.currentIndex < 0) {
            tab.closeRequested()
            return
        }

        let ok = false

        if (subTab === 0) {
            savingInProgress = true

            const wantRemove = removeCoverRequested
                && newCoverPath === ""
                && library.currentCover !== ""

            if (wantRemove)
                library.removeCurrentCover()

            ok = library.saveMetadata(
                library.currentIndex,
                titleField.text,
                artistField.text,
                albumField.text,
                newCoverPath,
                fileNameField.text
            )

            savingInProgress = false
        } else {
            const lrc = String(lrcArea.text ?? "")
            const tag = String(tagArea.text ?? "")

            lrcContent = lrc
            tagContent = tag

            const okLrc = library.saveTrackText(library.currentIndex, lrc, true)
            const okTag = library.saveTrackText(library.currentIndex, tag, false)

            ok = okLrc && okTag
        }

        if (ok)
            tab.saved()
        else
            tab.closeRequested()
    }

    Connections {
        target: library

        function onSquareCoverCreated(requestId, resultPath) {
            if (requestId !== tab.cropRequestId || !tab.cropDialogOpen) {
                if (resultPath !== "")
                    library.discardSquareCover(resultPath)
                return
            }

            tab.cropProcessing = false

            if (resultPath === "") {
                tab.statusText = "Could not crop image"
                return
            }

            tab.discardNewCover()
            tab.newCoverPath = resultPath
            tab.newCoverVersion++
            tab.removeCoverRequested = false
            tab.closeCrop()
            tab.statusText = ""
        }

        function onCurrentChanged() {
            if (tab.isActive && !tab.savingInProgress)
                tab.refresh()
        }
    }

    TrimDialog {
        id: trimDialog
        parent: tab.Window.window ? tab.Window.window.contentItem : tab
        anchors.fill: parent
        returnFocusItem: tab
        z: 30003
    }

    FileDialog {
        id: coverDialog
        title: "Select cover image"
        currentFolder: StandardPaths.writableLocation(StandardPaths.HomeLocation)
        nameFilters: ["Images (*.jpg *.jpeg *.png *.webp)"]

        onAccepted: {
            let p = selectedFile.toString()

            if (p.startsWith("file://"))
                p = p.substring(7)

            tab.openCrop(p)
        }
    }

    FileDialog {
        id: saveCoverDialog
        title: "Save cover image"
        currentFolder: StandardPaths.writableLocation(StandardPaths.HomeLocation)
        fileMode: FileDialog.SaveFile
        defaultSuffix: "jpg"
        nameFilters: ["JPEG (*.jpg *.jpeg)", "PNG (*.png)", "WebP (*.webp)"]

        readonly property string suggestedName: {
            const s = String(library.currentTitle || "cover")
            return s.replace(/[\/:*?"<>|]/g, "_") + ".jpg"
        }

        onVisibleChanged: {
            if (visible)
                currentFile = suggestedName
        }

        onAccepted: {
            let p = selectedFile.toString()

            if (p.startsWith("file://"))
                p = p.substring(7)

            library.saveCoverTo(p)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            Flickable {
                id: metaFlick

                anchors.fill: parent
                visible: true
                enabled: tab.subTab === 0
                opacity: tab.subTab === 0 ? 1 : 0
                x: tab.subTab === 0 ? 0 : -24

                Behavior on opacity {
                    NumberAnimation { duration: 220; easing.type: Easing.OutCubic }
                }

                Behavior on x {
                    NumberAnimation { duration: 260; easing.type: Easing.OutCubic }
                }

                contentWidth: width
                contentHeight: Math.max(metaFlick.height, metaRow.implicitHeight + compactFileRow.height + 12)
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                flickDeceleration: 300
                maximumFlickVelocity: 8000

                TapHandler {
                    onTapped: {
                        const w = tab.Window.window

                        if (w && w.activeFocusItem)
                            w.activeFocusItem.focus = false
                    }
                }

                RowLayout {
                    id: metaRow

                    x: 24
                    y: 0
                    width: metaFlick.width - 48
                    spacing: 24

                    ColumnLayout {
                        Layout.preferredWidth: 140
                        Layout.alignment: Qt.AlignTop
                        spacing: 8

                        Item {
                            Layout.preferredWidth: 140
                            Layout.preferredHeight: 140

                            Rectangle {
                                anchors.fill: parent
                                radius: 14
                                color: theme.surfaceVariant
                            }

                            Icon {
                                anchors.centerIn: parent
                                glyph: "\ue405"
                                iconSize: 36
                                iconColor: theme.outline
                                visible: coverPreview.status !== Image.Ready
                            }

                            Image {
                                id: coverPreview

                                readonly property real dpr: Screen.devicePixelRatio > 0
                                    ? Screen.devicePixelRatio : 1
                                readonly property int decodeSize: Math.ceil(140 * dpr)

                                anchors.fill: parent

                                source: {
                                    if (tab.newCoverPath !== "")
                                        return library.toFileUrl(tab.newCoverPath) + "?v=" + tab.newCoverVersion

                                    if (library.currentCover !== "")
                                        return library.toFileUrl(library.currentCover) + "?v=" + library.coverVersion

                                    return ""
                                }

                                sourceSize.width: decodeSize
                                sourceSize.height: decodeSize
                                fillMode: Image.PreserveAspectCrop
                                asynchronous: true
                                cache: true
                                smooth: true
                                visible: false
                            }

                            Item {
                                id: previewMask

                                anchors.fill: parent
                                visible: false
                                layer.enabled: true

                                Rectangle {
                                    anchors.fill: parent
                                    radius: 14
                                    color: "white"
                                }
                            }

                            MultiEffect {
                                anchors.fill: parent
                                source: coverPreview
                                maskEnabled: true
                                maskSource: previewMask
                                visible: coverPreview.status === Image.Ready
                            }

                            Rectangle {
                                anchors.fill: parent
                                radius: 14
                                color: "#000"
                                opacity: tab.removeCoverRequested ? 0.55 : 0
                                visible: opacity > 0

                                Behavior on opacity {
                                    NumberAnimation { duration: 200 }
                                }

                                ColumnLayout {
                                    anchors.centerIn: parent
                                    spacing: 4

                                    Icon {
                                        Layout.alignment: Qt.AlignHCenter
                                        glyph: "\ue872"
                                        iconSize: 28
                                        iconColor: "white"
                                    }

                                    Text {
                                        Layout.alignment: Qt.AlignHCenter
                                        text: "Will be removed"
                                        color: "white"
                                        font.pixelSize: 10
                                        font.weight: Font.Medium
                                    }
                                }
                            }
                        }

                        Row {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.preferredHeight: 32
                            spacing: 5

                            Rectangle {
                                id: replaceCoverBtn

                                width: 42
                                height: 32
                                radius: 9
                                color: replaceCoverHov.containsMouse
                                    ? Qt.rgba(theme.primary.r, theme.primary.g, theme.primary.b, 0.22)
                                    : Qt.rgba(theme.onBackground.r, theme.onBackground.g, theme.onBackground.b, 0.06)

                                Behavior on color {
                                    ColorAnimation { duration: 180 }
                                }

                                Icon {
                                    anchors.centerIn: parent
                                    glyph: "\ue3f4"
                                    iconSize: 16
                                    iconColor: theme.onBackground
                                }

                                MouseArea {
                                    id: replaceCoverHov

                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: coverDialog.open()
                                }
                            }

                            Rectangle {
                                id: saveCoverBtn

                                readonly property bool btnActive: library.hasCurrent
                                    && (library.currentCover !== "" || tab.newCoverPath !== "")

                                width: 42
                                height: 32
                                radius: 9
                                color: (saveCoverHov.containsMouse && btnActive)
                                    ? Qt.rgba(theme.primary.r, theme.primary.g, theme.primary.b, 0.22)
                                    : Qt.rgba(theme.onBackground.r, theme.onBackground.g, theme.onBackground.b, 0.06)

                                Behavior on color {
                                    ColorAnimation { duration: 180 }
                                }

                                opacity: btnActive ? 1.0 : 0.45

                                Icon {
                                    anchors.centerIn: parent
                                    glyph: "\ue2c4"
                                    iconSize: 16
                                    iconColor: theme.onBackground
                                }

                                MouseArea {
                                    id: saveCoverHov

                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: saveCoverBtn.btnActive ? Qt.PointingHandCursor : Qt.ArrowCursor
                                    enabled: saveCoverBtn.btnActive
                                    onClicked: saveCoverDialog.open()
                                }
                            }

                            Rectangle {
                                id: removeCoverBtn

                                readonly property bool btnActive: library.hasCurrent
                                    && tab.newCoverPath === ""
                                    && (library.currentCover !== "" || tab.removeCoverRequested)

                                readonly property bool confirming: tab.removeCoverRequested

                                width: 42
                                height: 32
                                radius: 9

                                color: (removeCoverHov.containsMouse && removeCoverBtn.btnActive)
                                    ? (removeCoverBtn.confirming
                                        ? Qt.rgba(theme.primary.r, theme.primary.g, theme.primary.b, 0.22)
                                        : Qt.rgba(0.75, 0.22, 0.17, 0.85))
                                    : (removeCoverBtn.confirming
                                        ? Qt.rgba(0.75, 0.22, 0.17, 0.25)
                                        : Qt.rgba(theme.onBackground.r, theme.onBackground.g, theme.onBackground.b, 0.06))

                                Behavior on color {
                                    ColorAnimation { duration: 180 }
                                }

                                opacity: removeCoverBtn.btnActive ? 1.0 : 0.45

                                Icon {
                                    anchors.centerIn: parent
                                    glyph: removeCoverBtn.confirming ? "\ue8f4" : "\ue92e"
                                    iconSize: 16

                                    iconColor: (removeCoverHov.containsMouse && removeCoverBtn.btnActive && !removeCoverBtn.confirming)
                                        ? "white" : theme.onBackground

                                    Behavior on iconColor {
                                        ColorAnimation { duration: 180 }
                                    }
                                }

                                MouseArea {
                                    id: removeCoverHov

                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: removeCoverBtn.btnActive ? Qt.PointingHandCursor : Qt.ArrowCursor
                                    enabled: removeCoverBtn.btnActive

                                    onClicked: {
                                        const nextRequested = !tab.removeCoverRequested

                                        if (nextRequested)
                                            tab.discardNewCover()

                                        tab.removeCoverRequested = nextRequested
                                    }
                                }
                            }
                        }

                        Rectangle {
                            id: trimTrackBtn

                            Layout.preferredWidth: 140
                            Layout.preferredHeight: 32
                            Layout.alignment: Qt.AlignHCenter
                            radius: 9

                            readonly property bool btnActive: library.hasCurrent

                            color: trimTrackHov.containsMouse && btnActive
                                ? Qt.rgba(theme.primary.r, theme.primary.g, theme.primary.b, 0.22)
                                : Qt.rgba(theme.onBackground.r, theme.onBackground.g, theme.onBackground.b, 0.06)
                            opacity: btnActive ? 1 : 0.45
                            scale: trimTrackHov.pressed ? 0.95 : (trimTrackHov.containsMouse ? 1.03 : 1)

                            Behavior on color { ColorAnimation { duration: 180 } }
                            Behavior on scale {
                                NumberAnimation { duration: 180; easing.type: Easing.OutBack }
                            }

                            Row {
                                anchors.centerIn: parent
                                spacing: 7

                                Icon {
                                    anchors.verticalCenter: parent.verticalCenter
                                    glyph: "\ue14e"
                                    iconSize: 15
                                    iconColor: theme.onBackground
                                    rotation: trimTrackHov.containsMouse ? -20 : 0

                                    Behavior on rotation {
                                        NumberAnimation { duration: 220; easing.type: Easing.OutBack }
                                    }
                                }

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: "Trim track"
                                    color: theme.onBackground
                                    font.pixelSize: 11
                                    font.weight: Font.Medium
                                }
                            }

                            MouseArea {
                                id: trimTrackHov

                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: trimTrackBtn.btnActive ? Qt.PointingHandCursor : Qt.ArrowCursor
                                enabled: trimTrackBtn.btnActive
                                onClicked: trimDialog.show(library.currentFilePath)
                            }
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        spacing: 12

                        FieldGroup {
                            id: titleField
                            label: "Title"
                            placeholder: "Track title"
                        }

                        FieldGroup {
                            id: artistField
                            label: "Artist"
                            placeholder: "Artist"
                        }

                        FieldGroup {
                            id: albumField
                            label: "Album"
                            placeholder: "Album"
                        }

                        FieldGroup {
                            id: fileNameField
                            label: "File name"
                            placeholder: "—"
                        }
                    }
                }

                Rectangle {
                    id: compactFileRow

                    anchors.top: metaRow.bottom
                    anchors.topMargin: 12
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.leftMargin: 24
                    anchors.rightMargin: 24
                    height: fileCol.implicitHeight + 20
                    radius: 8
                    color: Qt.rgba(theme.onBackground.r, theme.onBackground.g, theme.onBackground.b, 0.04)
                    border.color: Qt.rgba(theme.outline.r, theme.outline.g, theme.outline.b, 0.15)
                    border.width: 1

                    ColumnLayout {
                        id: fileCol

                        x: 12
                        y: 10
                        width: parent.width - 24
                        spacing: 6

                        GridLayout {
                            Layout.fillWidth: true
                            columns: 6
                            columnSpacing: 8
                            rowSpacing: 4

                            Text { text: "Format"; color: theme.outline; font.pixelSize: 10 }
                            Text { Layout.fillWidth: true; text: library.currentFormat || "—"; color: theme.onSurface; font.pixelSize: 10; font.family: "monospace" }
                            Text { text: "Bitrate"; color: theme.outline; font.pixelSize: 10 }
                            Text { Layout.fillWidth: true; text: library.currentBitrate > 0 ? library.currentBitrate + " kbps" : "—"; color: theme.onSurface; font.pixelSize: 10; font.family: "monospace" }
                            Text { text: "Sample rate"; color: theme.outline; font.pixelSize: 10 }
                            Text { Layout.fillWidth: true; text: library.formatSampleRate(library.currentSampleRate); color: theme.onSurface; font.pixelSize: 10; font.family: "monospace" }

                            Text { text: "Size"; color: theme.outline; font.pixelSize: 10 }
                            Text { Layout.fillWidth: true; text: library.formatFileSize(library.currentFileSize); color: theme.onSurface; font.pixelSize: 10; font.family: "monospace" }
                            Text { text: "Channels"; color: theme.outline; font.pixelSize: 10 }
                            Text { Layout.fillWidth: true; text: library.currentChannels > 0 ? (library.currentChannels === 1 ? "1 (mono)" : library.currentChannels + " (stereo)") : "—"; color: theme.onSurface; font.pixelSize: 10; font.family: "monospace" }
                            Text { text: "Duration"; color: theme.outline; font.pixelSize: 10 }
                            Text { Layout.fillWidth: true; text: library.formatDuration(library.currentTrackDuration); color: theme.onSurface; font.pixelSize: 10; font.family: "monospace" }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: theme.outline
                            opacity: 0.15
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            Text {
                                text: "Path"
                                color: theme.outline
                                font.pixelSize: 10
                            }

                            Text {
                                Layout.fillWidth: true
                                text: library.currentFilePath || "—"
                                color: theme.onSurface
                                font.pixelSize: 9
                                font.family: "monospace"
                                opacity: 0.8
                                elide: Text.ElideMiddle
                            }
                        }
                    }
                }
            }

            Item {
                id: textPage

                anchors.fill: parent
                visible: true
                enabled: tab.subTab === 1
                opacity: tab.subTab === 1 ? 1 : 0
                x: tab.subTab === 1 ? 0 : 24

                Behavior on opacity {
                    NumberAnimation { duration: 220; easing.type: Easing.OutCubic }
                }

                Behavior on x {
                    NumberAnimation { duration: 260; easing.type: Easing.OutCubic }
                }

                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 8
                    radius: 12

                    color: Qt.rgba(
                        theme.onBackground.r,
                        theme.onBackground.g,
                        theme.onBackground.b,
                        (lrcArea.activeFocus || tagArea.activeFocus) ? 0.06 : 0.03
                    )

                    border.color: (lrcArea.activeFocus || tagArea.activeFocus)
                        ? theme.primary
                        : Qt.rgba(theme.outline.r, theme.outline.g, theme.outline.b, 0.10)

                    border.width: 1

                    Behavior on color {
                        ColorAnimation { duration: 200 }
                    }

                    Behavior on border.color {
                        ColorAnimation { duration: 200 }
                    }

                    Flickable {
                        id: lrcFlick

                        anchors.fill: parent
                        anchors.margins: 14
                        contentWidth: width
                        contentHeight: lrcArea.implicitHeight
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds
                        flickDeceleration: 300
                        maximumFlickVelocity: 8000
                        enabled: tab.textIsLrc
                        visible: opacity > 0.01
                        opacity: tab.textIsLrc ? 1 : 0
                        x: tab.textIsLrc ? 0 : -16

                        Behavior on opacity {
                            NumberAnimation { duration: 220; easing.type: Easing.OutCubic }
                        }

                        Behavior on x {
                            NumberAnimation { duration: 260; easing.type: Easing.OutCubic }
                        }

                        NumberAnimation {
                            id: lrcWheelAnim
                            target: lrcFlick
                            property: "contentY"
                            duration: 260
                            easing.type: Easing.OutCubic
                        }

                        WheelHandler {
                            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                            blocking: true

                            onWheel: (event) => {
                                const maxY = Math.max(0, lrcFlick.contentHeight - lrcFlick.height)
                                let dy = 0

                                if (Math.abs(event.pixelDelta.y) > 0)
                                    dy = event.pixelDelta.y * 3.5
                                else
                                    dy = (event.angleDelta.y / 120.0) * 140

                                const currentTarget = lrcWheelAnim.running
                                    ? lrcWheelAnim.to
                                    : lrcFlick.contentY

                                const target = Math.max(0, Math.min(maxY, currentTarget - dy))

                                lrcWheelAnim.stop()
                                lrcWheelAnim.from = lrcFlick.contentY
                                lrcWheelAnim.to = target
                                lrcWheelAnim.duration = Math.min(
                                    550,
                                    Math.max(240, Math.abs(target - lrcFlick.contentY) * 1.2)
                                )
                                lrcWheelAnim.start()
                                event.accepted = true
                            }
                        }

                        TapHandler {
                            onTapped: {
                                const w = tab.Window.window

                                if (w && w.activeFocusItem)
                                    w.activeFocusItem.focus = false
                            }
                        }

                        TextEdit {
                            id: lrcArea

                            width: lrcFlick.width
                            color: theme.onBackground
                            font.pixelSize: 17
                            wrapMode: TextEdit.Wrap
                            selectByMouse: true
                            selectionColor: theme.primary
                            selectedTextColor: theme.background
                            textFormat: TextEdit.PlainText
                            horizontalAlignment: TextEdit.AlignHCenter

                            HoverHandler {
                                cursorShape: Qt.IBeamCursor
                            }
                        }
                    }

                    Flickable {
                        id: tagFlick

                        anchors.fill: parent
                        anchors.margins: 14
                        contentWidth: width
                        contentHeight: tagArea.implicitHeight
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds
                        flickDeceleration: 300
                        maximumFlickVelocity: 8000
                        enabled: !tab.textIsLrc
                        visible: opacity > 0.01
                        opacity: tab.textIsLrc ? 0 : 1
                        x: tab.textIsLrc ? 16 : 0

                        Behavior on opacity {
                            NumberAnimation { duration: 220; easing.type: Easing.OutCubic }
                        }

                        Behavior on x {
                            NumberAnimation { duration: 260; easing.type: Easing.OutCubic }
                        }

                        NumberAnimation {
                            id: tagWheelAnim
                            target: tagFlick
                            property: "contentY"
                            duration: 260
                            easing.type: Easing.OutCubic
                        }

                        WheelHandler {
                            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                            blocking: true

                            onWheel: (event) => {
                                const maxY = Math.max(0, tagFlick.contentHeight - tagFlick.height)
                                let dy = 0

                                if (Math.abs(event.pixelDelta.y) > 0)
                                    dy = event.pixelDelta.y * 3.5
                                else
                                    dy = (event.angleDelta.y / 120.0) * 140

                                const currentTarget = tagWheelAnim.running
                                    ? tagWheelAnim.to
                                    : tagFlick.contentY

                                const target = Math.max(0, Math.min(maxY, currentTarget - dy))

                                tagWheelAnim.stop()
                                tagWheelAnim.from = tagFlick.contentY
                                tagWheelAnim.to = target
                                tagWheelAnim.duration = Math.min(
                                    550,
                                    Math.max(240, Math.abs(target - tagFlick.contentY) * 1.2)
                                )
                                tagWheelAnim.start()
                                event.accepted = true
                            }
                        }

                        TapHandler {
                            onTapped: {
                                const w = tab.Window.window

                                if (w && w.activeFocusItem)
                                    w.activeFocusItem.focus = false
                            }
                        }

                        TextEdit {
                            id: tagArea

                            width: tagFlick.width
                            color: theme.onBackground
                            font.pixelSize: 17
                            wrapMode: TextEdit.Wrap
                            selectByMouse: true
                            selectionColor: theme.primary
                            selectedTextColor: theme.background
                            textFormat: TextEdit.PlainText
                            horizontalAlignment: TextEdit.AlignHCenter

                            HoverHandler {
                                cursorShape: Qt.IBeamCursor
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent

                        text: (tab.textIsLrc && lrcArea.text.length === 0)
                            || (!tab.textIsLrc && tagArea.text.length === 0)
                            ? "No lyrics found" : ""

                        color: theme.outline
                        opacity: 0.4
                        font.pixelSize: 13
                        visible: text.length > 0
                    }
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 56

            Rectangle {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: theme.outline
                opacity: 0.15
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 24
                anchors.rightMargin: 24
                spacing: 8

                Rectangle {
                    id: deleteTrackBtn

                    Layout.preferredWidth: tab.subTab === 0 ? deleteTrackText.implicitWidth + 28 : 0
                    Layout.preferredHeight: 32
                    Layout.alignment: Qt.AlignVCenter
                    radius: 10
                    clip: true

                    Behavior on Layout.preferredWidth {
                        NumberAnimation {
                            duration: 240
                            easing.type: Easing.OutCubic
                        }
                    }

                    Behavior on opacity {
                        NumberAnimation { duration: 200 }
                    }

                    readonly property bool btnActive: library.hasCurrent

                    color: deleteTrackHov.containsMouse
                        ? Qt.rgba(0.75, 0.22, 0.17, 0.17)
                        : Qt.rgba(0.75, 0.22, 0.17, 0.07)

                    opacity: tab.subTab !== 0 ? 0 : (btnActive ? 1 : 0.45)

                    Behavior on color {
                        ColorAnimation { duration: 180 }
                    }

                    Text {
                        id: deleteTrackText
                        anchors.centerIn: parent
                        text: "Delete"
                        color: theme.onBackground
                        font.pixelSize: 12
                        font.weight: Font.Medium
                    }

                    MouseArea {
                        id: deleteTrackHov

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: deleteTrackBtn.btnActive
                            ? Qt.PointingHandCursor
                            : Qt.ArrowCursor
                        enabled: deleteTrackBtn.btnActive
                        onClicked: tab.deleteConfirmOpen = true
                    }
                }

                Rectangle {
                    id: dlFooterBtn

                    readonly property bool active: tab.subTab === 1 && tab.textIsLrc
                    property real dlW: active ? 30 : 0

                    Behavior on dlW {
                        NumberAnimation { duration: 240; easing.type: Easing.OutCubic }
                    }

                    Layout.preferredWidth: dlW
                    Layout.preferredHeight: 30
                    Layout.alignment: Qt.AlignVCenter
                    clip: true
                    radius: 8
                    opacity: active ? 1 : 0

                    Behavior on opacity {
                        NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
                    }

                    color: dlFooterHov.containsMouse
                        ? Qt.rgba(theme.primary.r, theme.primary.g, theme.primary.b, 0.24)
                        : Qt.rgba(theme.primary.r, theme.primary.g, theme.primary.b, 0.12)

                    Behavior on color {
                        ColorAnimation { duration: 200 }
                    }

                    Icon {
                        anchors.centerIn: parent
                        glyph: ""
                        iconSize: 14
                        iconColor: theme.primary
                    }

                    MouseArea {
                        id: dlFooterHov

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: tab.downloadLrc()
                    }
                }

                Text {
                    id: footerStatusText

                    property string displayed: tab.computeStatusText()

                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignVCenter
                    text: displayed
                    color: theme.outline
                    font.pixelSize: 10
                    elide: Text.ElideRight
                    opacity: 1

                    Connections {
                        target: tab

                        function onTextIsLrcChanged() {
                            footerFadeAnim.restart()
                        }

                        function onStatusTextChanged() {
                            footerStatusText.displayed = tab.computeStatusText()
                        }

                        function onSubTabChanged() {
                            footerStatusText.displayed = tab.computeStatusText()
                        }
                    }

                    SequentialAnimation {
                        id: footerFadeAnim

                        NumberAnimation {
                            target: footerStatusText
                            property: "opacity"
                            to: 0
                            duration: 100
                            easing.type: Easing.OutCubic
                        }

                        ScriptAction {
                            script: footerStatusText.displayed = tab.computeStatusText()
                        }

                        NumberAnimation {
                            target: footerStatusText
                            property: "opacity"
                            to: 1
                            duration: 160
                            easing.type: Easing.OutCubic
                        }
                    }
                }

                Rectangle {
                    Layout.preferredHeight: 32
                    Layout.preferredWidth: cancelTxt.implicitWidth + 28
                    Layout.alignment: Qt.AlignVCenter
                    radius: 10

                    color: cancelHov.containsMouse
                        ? Qt.rgba(theme.onBackground.r, theme.onBackground.g, theme.onBackground.b, 0.12)
                        : Qt.rgba(theme.onBackground.r, theme.onBackground.g, theme.onBackground.b, 0.05)

                    Behavior on color {
                        ColorAnimation { duration: 150 }
                    }

                    Text {
                        id: cancelTxt

                        anchors.centerIn: parent
                        text: "Cancel"
                        color: theme.onBackground
                        font.pixelSize: 12
                        font.weight: Font.Medium
                    }

                    MouseArea {
                        id: cancelHov

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            tab.closeCrop()
                            tab.discardNewCover()
                            tab.closeRequested()
                        }
                    }
                }

                Rectangle {
                    Layout.preferredHeight: 32
                    Layout.preferredWidth: saveTxt.implicitWidth + 28
                    Layout.alignment: Qt.AlignVCenter
                    radius: 10
                    color: theme.primary
                    opacity: saveHov.containsMouse ? 1.0 : 0.92

                    Behavior on opacity {
                        NumberAnimation { duration: 150 }
                    }

                    Text {
                        id: saveTxt

                        anchors.centerIn: parent
                        text: "Save"
                        color: theme.background
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        id: saveHov

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: tab.performSave()
                    }
                }
            }
        }
    }
}
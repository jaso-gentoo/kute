import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Effects
import QtQuick.Layouts
import QtQuick.Dialogs
import QtCore

Item {
    id: root

    required property var searchManager
    property string query: ""

    function runSearch() {
        if (query.trim().length > 0) {
            resultsView.contentY = 0
            searchManager.search(query)
        }
    }

    function clearSearchFocus() {
        searchField.focus = false
    }

    FileDialog {
        id: coverFileDialog
        title: "Save cover"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "jpg"
        nameFilters: ["JPEG (*.jpg *.jpeg)", "PNG (*.png)"]
        currentFolder: StandardPaths.writableLocation(StandardPaths.PicturesLocation)

        property string trackId: ""
        property string trackThumb: ""
        property string suggestedName: "cover.jpg"

        onVisibleChanged: if (visible) currentFile = suggestedName

        onAccepted: searchManager.downloadCover(
            trackId, trackThumb, "", selectedFile.toString())
    }

    function maybeLoadMore() {
        if (!searchManager.hasMoreResults ||
            searchManager.searching ||
            searchManager.downloading ||
            searchManager.results.count === 0)
            return

        const remaining = resultsView.contentHeight -
                          resultsView.contentY -
                          resultsView.height

        if (remaining <= 300)
            searchManager.loadMoreResults()
    }

    Connections {
        target: searchManager

        function onPreviewReady(path, title, artist, thumbnail, durationMs) {
            library.playExternalTrack(path, title, artist, thumbnail, durationMs)
        }

        function onPreviewStopRequested() {
            if (library.isPlaying)
                library.togglePlayPause()
        }

        function onDownloadFinished(path) {
            if (library.folder.length > 0) {
                library.refreshLibrary()
            } else {
                const separator = Math.max(
                    path.lastIndexOf("/"),
                    path.lastIndexOf("\\")
                )

                if (separator > 0)
                    library.loadFolder(path.substring(0, separator))
            }
        }
    }

    Connections {
        target: searchManager.results

        function onCountChanged() {
            Qt.callLater(root.maybeLoadMore)
        }
    }

    Connections {
        target: library

        function onCurrentChanged() {
            if (searchManager.previewing &&
                library.currentFilePath !== searchManager.previewingPath) {
                searchManager.clearPreviewState()
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        anchors.topMargin: 12
        anchors.bottomMargin: 4
        spacing: 9

        RowLayout {
            Layout.fillWidth: true
            spacing: 9

            Icon {
                glyph: ""
                iconSize: 19
                iconColor: theme.primary
                filled: true
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1

                Text {
                    text: "Discover"
                    color: theme.onSurface
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                }

                Text {
                    text: "Search and preview music"
                    color: theme.outline
                    font.pixelSize: 10
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 7

            Rectangle {
                id: searchBox

                Layout.fillWidth: true
                Layout.preferredHeight: 36
                radius: 9
                color: theme.surfaceVariant

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 8
                    spacing: 7

                    Icon {
                        glyph: ""
                        iconSize: 16
                        iconColor: theme.outline
                    }

                    TextField {
                        id: searchField

                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        text: root.query
                        placeholderText: "Songs, artists..."
                        color: theme.onSurface
                        placeholderTextColor: theme.outline
                        font.pixelSize: 11
                        selectByMouse: true
                        background: Item {}

                        onTextChanged: root.query = text
                        onAccepted: {
                            root.runSearch()
                            root.clearSearchFocus()
                        }
                        selectionColor: theme.primary
                        selectedTextColor: theme.background
                    }
                }

                Rectangle {
                    anchors.fill: parent
                    radius: 9
                    color: "transparent"
                    border.width: 1
                    border.color: theme.primary
                    opacity: searchField.activeFocus ? 1 : 0

                    Behavior on opacity {
                        NumberAnimation {
                            duration: 160
                            easing.type: Easing.OutCubic
                        }
                    }
                }
            }

            Button {
                id: searchButton

                Layout.preferredWidth: 76
                Layout.preferredHeight: 36

                enabled: root.query.trim().length > 0 &&
                         !searchManager.searching &&
                         !searchManager.downloading

                onClicked: {
                    root.clearSearchFocus()
                    root.runSearch()
                }

                background: Rectangle {
                    radius: 9

                    color: !searchButton.enabled
                        ? theme.surfaceVariant
                        : searchButton.down
                            ? Qt.darker(theme.primary, 1.12)
                            : searchButton.hovered
                                ? Qt.lighter(theme.primary, 1.08)
                                : theme.primary

                    border.width: searchButton.enabled ? 0 : 1
                    border.color: Qt.rgba(
                        theme.outline.r,
                        theme.outline.g,
                        theme.outline.b,
                        0.2
                    )

                    Behavior on color {
                        ColorAnimation {
                            duration: 150
                            easing.type: Easing.OutCubic
                        }
                    }
                }

                HoverHandler {
                    cursorShape: searchButton.enabled
                        ? Qt.PointingHandCursor
                        : Qt.ArrowCursor
                }

                contentItem: Text {
                    text: "Search"
                    color: searchButton.enabled
                        ? theme.background
                        : theme.outline
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 11
            color: "transparent"
            border.width: 1
            border.color: Qt.rgba(
                theme.outline.r,
                theme.outline.g,
                theme.outline.b,
                0.13
            )
            clip: true

            ColumnLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                anchors.topMargin: 8
                anchors.bottomMargin: 4
                spacing: 5

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Text {
                        text: searchManager.results.count > 0
                            ? "Results"
                            : "Discover"

                        color: theme.onSurface
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                    }

                    Item {
                        Layout.fillWidth: true
                    }

                    Text {
                        text: searchManager.status
                        color: theme.outline
                        font.pixelSize: 9
                        elide: Text.ElideRight
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: searchManager.searching ? 4 : 0
                    radius: 2
                    color: theme.surfaceVariant
                    clip: true
                    opacity: searchManager.searching ? 1 : 0

                    Behavior on Layout.preferredHeight {
                        NumberAnimation {
                            duration: 180
                            easing.type: Easing.OutCubic
                        }
                    }

                    Behavior on opacity {
                        NumberAnimation {
                            duration: 180
                        }
                    }

                    Rectangle {
                        id: searchIndicator

                        width: parent.width * 0.2
                        height: parent.height
                        radius: 2
                        color: theme.primary

                        NumberAnimation {
                            target: searchIndicator
                            property: "x"
                            from: -searchIndicator.width
                            to: searchIndicator.parent.width
                            duration: 950
                            loops: Animation.Infinite
                            running: searchManager.searching
                        }
                    }
                }

                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: searchManager.downloading ? 4 : 0
                    clip: true
                    opacity: searchManager.downloading ? 1 : 0

                    Behavior on Layout.preferredHeight {
                        NumberAnimation {
                            duration: 180
                            easing.type: Easing.OutCubic
                        }
                    }

                    Behavior on opacity {
                        NumberAnimation {
                            duration: 180
                        }
                    }

                    Rectangle {
                        anchors.fill: parent
                        radius: 2
                        color: theme.surfaceVariant
                    }

                    Rectangle {
                        width: parent.width * searchManager.downloadProgress / 100
                        height: parent.height
                        radius: 2
                        color: theme.primary

                        Behavior on width {
                            NumberAnimation {
                                duration: 180
                                easing.type: Easing.OutCubic
                            }
                        }
                    }
                }

                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: searchManager.error.length > 0
                        ? Math.min(errorText.implicitHeight, 110)
                        : 0
                    clip: true
                    opacity: searchManager.error.length > 0 ? 1 : 0

                    Behavior on Layout.preferredHeight {
                        NumberAnimation {
                            duration: 180
                            easing.type: Easing.OutCubic
                        }
                    }

                    Behavior on opacity {
                        NumberAnimation {
                            duration: 180
                            easing.type: Easing.OutCubic
                        }
                    }

                    Text {
                        id: errorText

                        width: parent.width
                        text: searchManager.error
                        color: theme.primary
                        font.pixelSize: 10
                        wrapMode: Text.Wrap
                    }
                }

                Item {
                    id: resultsArea

                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true

                    Column {
                        id: emptyState

                        anchors.centerIn: parent
                        spacing: 5

                        opacity: searchManager.results.count === 0 &&
                                 !searchManager.searching ? 1 : 0

                        visible: opacity > 0.01

                        Behavior on opacity {
                            NumberAnimation {
                                duration: 200
                                easing.type: Easing.OutCubic
                            }
                        }

                        Icon {
                            anchors.horizontalCenter: parent.horizontalCenter
                            glyph: ""
                            iconSize: 25
                            iconColor: theme.outline
                        }

                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "Search for music"
                            color: theme.onSurface
                            font.pixelSize: 11
                            font.weight: Font.Medium
                        }

                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "Results will appear here"
                            color: theme.outline
                            font.pixelSize: 9
                        }
                    }

                    ListView {
                        id: resultsView

                        anchors.fill: parent

                        model: searchManager.results
                        clip: true
                        spacing: 2
                        boundsBehavior: Flickable.StopAtBounds
                        cacheBuffer: 180

                        opacity: searchManager.results.count > 0 ? 1 : 0
                        visible: opacity > 0.01 || searchManager.results.count > 0

                        onContentYChanged: Qt.callLater(root.maybeLoadMore)
                        onContentHeightChanged: Qt.callLater(root.maybeLoadMore)
                        onAtYEndChanged: {
                            if (atYEnd)
                                Qt.callLater(root.maybeLoadMore)
                        }
                        onMovementEnded: Qt.callLater(root.maybeLoadMore)

                        Behavior on opacity {
                            NumberAnimation {
                                duration: 220
                                easing.type: Easing.OutCubic
                            }
                        }

                        NumberAnimation {
                            id: resultsWheel

                            target: resultsView
                            property: "contentY"
                            duration: 260
                            easing.type: Easing.OutCubic
                        }

                        WheelHandler {
                            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                            blocking: true

                            onWheel: function(event) {
                                const delta = event.pixelDelta.y !== 0
                                    ? event.pixelDelta.y * 3.5
                                    : (event.angleDelta.y / 120.0) * 140

                                if (delta === 0)
                                    return

                                const minY = resultsView.originY
                                const maxY = Math.max(
                                    minY,
                                    resultsView.originY +
                                    resultsView.contentHeight -
                                    resultsView.height
                                )

                                const currentTarget = resultsWheel.running
                                    ? resultsWheel.to
                                    : resultsView.contentY

                                const target = Math.max(
                                    minY,
                                    Math.min(maxY, currentTarget - delta)
                                )

                                resultsWheel.stop()
                                resultsWheel.from = resultsView.contentY
                                resultsWheel.to = target
                                resultsWheel.duration = Math.min(
                                    550,
                                    Math.max(
                                        240,
                                        Math.abs(target - resultsView.contentY) * 1.2
                                    )
                                )
                                resultsWheel.start()

                                event.accepted = true
                            }
                        }

                        delegate: Rectangle {
                            id: resultItem

                            required property string identifier
                            required property string title
                            required property string creator
                            required property int duration
                            required property string thumbnail

                            readonly property bool isCurrent:
                                searchManager.previewingUrl === identifier

                            width: resultsView.width - resultsScrollBar.width
                            height: 45
                            radius: 7
                            color: "transparent"

                            Rectangle {
                                id: rowBg

                                anchors.fill: parent
                                anchors.margins: 2
                                radius: 7

                                color: resultItem.isCurrent
                                    ? theme.primary
                                    : (rowMouse.containsMouse ? theme.onSurface : "transparent")

                                opacity: resultItem.isCurrent
                                    ? 0.14
                                    : (rowMouse.containsMouse ? 0.055 : 0)

                                Behavior on opacity {
                                    NumberAnimation {
                                        duration: 180
                                        easing.type: Easing.OutCubic
                                    }
                                }

                                Behavior on color {
                                    ColorAnimation {
                                        duration: 180
                                    }
                                }
                            }

                            Rectangle {
                                anchors.left: rowBg.left
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.leftMargin: 2
                                width: 3
                                height: resultItem.isCurrent ? 16 : 0
                                radius: 2
                                color: theme.primary

                                Behavior on height {
                                    NumberAnimation {
                                        duration: 280
                                        easing.type: Easing.OutBack
                                        easing.overshoot: 2.0
                                    }
                                }
                            }

                            MouseArea {
                                id: rowMouse

                                anchors.fill: parent
                                z: 0

                                hoverEnabled: true
                                acceptedButtons: Qt.LeftButton
                                cursorShape: Qt.PointingHandCursor

                                onClicked: {
                                    root.clearSearchFocus()
                                    searchManager.preview(resultItem.identifier)
                                }
                            }

                            RowLayout {
                                anchors.fill: rowBg
                                anchors.leftMargin: 10
                                anchors.rightMargin: 7
                                spacing: 7
                                z: 1

                                Item {
                                    id: coverContainer

                                    width: 35
                                    height: 35

                                    Rectangle {
                                        anchors.fill: parent
                                        radius: 6
                                        color: "#252525"
                                        clip: true

                                        Icon {
                                            anchors.centerIn: parent
                                            glyph: ""
                                            iconSize: 17
                                            iconColor: "#777777"
                                            visible: coverImage.status !== Image.Ready
                                        }

                                        Image {
                                            id: coverImage

                                            anchors.fill: parent
                                            source: resultItem.thumbnail
                                            fillMode: Image.PreserveAspectCrop
                                            asynchronous: true
                                            cache: true
                                            sourceSize.width: 320
                                            sourceSize.height: 180
                                            visible: status === Image.Ready

                                            layer.enabled: status === Image.Ready
                                            layer.effect: MultiEffect {
                                                maskEnabled: true
                                                maskSource: Rectangle {
                                                    width: coverImage.width
                                                    height: coverImage.height
                                                    radius: 6
                                                }
                                            }
                                        }
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2

                                    Text {
                                        id: resultTitle

                                        Layout.fillWidth: true

                                        text: resultItem.title
                                        color: resultItem.isCurrent
                                            ? theme.primary
                                            : theme.onSurface

                                        font.pixelSize: 10
                                        font.weight: resultItem.isCurrent
                                            ? Font.DemiBold
                                            : Font.Medium

                                        elide: Text.ElideRight
                                        transformOrigin: Item.Left
                                        scale: resultItem.isCurrent ? 1.08 : 1.0

                                        Behavior on color {
                                            ColorAnimation {
                                                duration: 220
                                            }
                                        }

                                        Behavior on scale {
                                            NumberAnimation {
                                                duration: 260
                                                easing.type: Easing.OutCubic
                                            }
                                        }
                                    }

                                    Text {
                                        Layout.fillWidth: true

                                        text: {
                                            const creatorName = resultItem.creator.trim()
                                            const trackDuration = Number(resultItem.duration || 0)

                                            if (trackDuration <= 0)
                                                return creatorName

                                            const minutes = Math.floor(trackDuration / 60)
                                            const seconds = Math.floor(trackDuration % 60)
                                                .toString().padStart(2, "0")

                                            return creatorName.length > 0
                                                ? creatorName + " · " + minutes + ":" + seconds
                                                : minutes + ":" + seconds
                                        }

                                        color: theme.outline
                                        font.pixelSize: 9
                                        elide: Text.ElideRight
                                    }
                                }

                                Rectangle {
                                    readonly property bool song: resultItem.identifier.startsWith("https://music.")

                                    Layout.preferredWidth: badge.implicitWidth + 12
                                    Layout.preferredHeight: 18
                                    radius: 6
                                    color: song
                                        ? Qt.rgba(theme.primary.r, theme.primary.g, theme.primary.b, 0.20)
                                        : Qt.rgba(theme.onBackground.r, theme.onBackground.g, theme.onBackground.b, 0.07)

                                    Text {
                                        id: badge
                                        anchors.centerIn: parent
                                        text: parent.song ? "Song" : "Video"
                                        color: parent.song ? theme.primary : theme.outline
                                        font.pixelSize: 9
                                        font.weight: Font.DemiBold
                                    }
                                }

                                Button {
                                    id: coverButton

                                    Layout.preferredWidth: 28
                                    Layout.preferredHeight: 28
                                    padding: 0

                                    onClicked: {
                                        root.clearSearchFocus()
                                        coverFileDialog.trackId = resultItem.identifier
                                        coverFileDialog.trackThumb = resultItem.thumbnail
                                        coverFileDialog.suggestedName =
                                            resultItem.title.replace(/[\\\/:*?"<>|]/g, "_") + ".jpg"
                                        coverFileDialog.open()
                                    }

                                    background: Rectangle {
                                        radius: 7
                                        color: coverButton.hovered || coverButton.down
                                            ? Qt.rgba(theme.primary.r, theme.primary.g, theme.primary.b, 0.14)
                                            : "transparent"

                                        Behavior on color { ColorAnimation { duration: 140 } }
                                    }

                                    HoverHandler { cursorShape: Qt.PointingHandCursor }

                                    contentItem: Item {
                                        Icon {
                                            anchors.centerIn: parent
                                            glyph: "\ue3f4"
                                            iconSize: 17
                                            iconColor: theme.primary
                                        }
                                    }
                                }

                                Button {
                                    id: downloadButton

                                    Layout.preferredWidth: 28
                                    Layout.preferredHeight: 28

                                    padding: 0
                                    leftPadding: 0
                                    rightPadding: 0
                                    topPadding: 0
                                    bottomPadding: 0

                                    enabled: !searchManager.downloading

                                    onClicked: {
                                        root.clearSearchFocus()
                                        searchManager.download(
                                            resultItem.identifier,
                                            resultItem.title,
                                            library.folder
                                        )
                                    }

                                    background: Rectangle {
                                        radius: 7

                                        color: downloadButton.hovered || downloadButton.down
                                            ? Qt.rgba(
                                                theme.primary.r,
                                                theme.primary.g,
                                                theme.primary.b,
                                                0.14
                                            )
                                            : "transparent"

                                        Behavior on color {
                                            ColorAnimation {
                                                duration: 140
                                            }
                                        }
                                    }

                                    HoverHandler {
                                        cursorShape: downloadButton.enabled
                                            ? Qt.PointingHandCursor
                                            : Qt.ArrowCursor
                                    }

                                    contentItem: Item {
                                        Icon {
                                            anchors.centerIn: parent
                                            glyph: ""
                                            iconSize: 17
                                            iconColor: downloadButton.enabled
                                                ? theme.primary
                                                : theme.outline
                                        }
                                    }
                                }
                            }
                        }

                        ScrollBar.vertical: ScrollBar {
                            id: resultsScrollBar

                            policy: ScrollBar.AlwaysOn
                            width: 10
                            interactive: true

                            onPressedChanged: {
                                if (pressed)
                                    resultsWheel.stop()
                            }

                            contentItem: Rectangle {
                                implicitWidth: 5
                                radius: 2.5
                                color: theme.outline
                                opacity: resultsScrollBar.pressed
                                    ? 0.8
                                    : resultsScrollBar.hovered
                                        ? 0.55
                                        : 0.3

                                Behavior on opacity {
                                    NumberAnimation {
                                        duration: 140
                                    }
                                }
                            }

                            background: Item {}
                        }
                    }
                }
            }
        }
    }
}
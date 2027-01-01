
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

FocusScope {
    id: view

    property bool isActive: false
    property string repositoryId: "1403144351"
    property string changelogUrl: ""
    property string installedVersion: Qt.application.version || "unknown"
    property string errorText: ""
    property bool loading: false
    property bool hasLoaded: false
    property var entries: []
    property string sourceName: "GitHub"
    property string sourceUrl: ""

    property int requestStartedAt: 0
    property bool requestHandled: false
    property bool pendingSuccess: false
    property string pendingResponse: ""
    property string pendingError: ""

    visible: opacity > 0.01
    opacity: isActive ? 1 : 0
    enabled: isActive

    Behavior on opacity {
        NumberAnimation {
            duration: 220
            easing.type: Easing.OutCubic
        }
    }

    function normalizeVersion(version) {
        return String(version || "")
            .trim()
            .replace(/^v/i, "")
            .toLowerCase()
    }

    readonly property bool installedVersionFound: {
        const target = normalizeVersion(installedVersion)

        if (!target)
            return false

        for (let i = 0; i < entries.length; ++i) {
            if (normalizeVersion(entries[i].version) === target)
                return true
        }

        return false
    }

    function markdownToHtml(value) {
        let result = String(value || "")

        result = result
            .replace(/&/g, "&amp;")
            .replace(/</g, "&lt;")
            .replace(/>/g, "&gt;")

        result = result.replace(/`([^`]+)`/g, "<tt>$1</tt>")
        result = result.replace(/\*\*(.+?)\*\*/g, "<b>$1</b>")
        result = result.replace(/\*([^*]+)\*/g, "<i>$1</i>")

        return result
    }

    function parseChangelog(source) {
        const lines = String(source).replace(/\r/g, "").split("\n")
        const parsed = []

        let current = null
        let currentGroup = null

        for (let i = 0; i < lines.length; ++i) {
            const line = lines[i]
            const heading = line.match(/^##\s+(v[^\s]+)(?:\s*[—–-]\s*(.*))?$/i)

            if (heading) {
                current = {
                    version: heading[1],
                    date: heading[2] || "",
                    notes: [],
                    groups: []
                }

                current.isCurrentBuild =
                    normalizeVersion(current.version) === normalizeVersion(installedVersion)

                parsed.push(current)
                currentGroup = null
                continue
            }

            if (!current)
                continue

            const groupHeading = line.match(/^###\s+(.+)$/)

            if (groupHeading) {
                currentGroup = {
                    title: groupHeading[1].trim(),
                    items: []
                }

                current.groups.push(currentGroup)
                continue
            }

            const bullet = line.match(/^([ \t]*)-\s+(.+)$/)

            if (bullet) {
                if (!currentGroup) {
                    currentGroup = {
                        title: "Updates",
                        items: []
                    }

                    current.groups.push(currentGroup)
                }

                const indentation = bullet[1].replace(/\t/g, "    ")
                const depth = Math.floor(indentation.length / 2)

                currentGroup.items.push({
                    text: bullet[2].trim(),
                    depth: depth
                })

                continue
            }

            const headingNote = line.match(/^#\s+(.+)$/)

            if (headingNote) {
                current.notes.push(headingNote[1].trim())
                currentGroup = null
                continue
            }

            const trimmed = line.trim()

            if (trimmed.length > 0) {
                current.notes.push(trimmed)
                currentGroup = null
            }
        }

        if (parsed.length === 0) {
            errorText = "No release entries could be read from CHANGELOG.md."
            hasLoaded = false
            return
        }

        entries = parsed
        hasLoaded = true
        errorText = ""
    }

    function finishRequest(success, response, message) {
        if (requestHandled)
            return

        requestHandled = true
        pendingSuccess = success
        pendingResponse = response
        pendingError = message

        const remaining = Math.max(
            0,
            450 - (Date.now() - requestStartedAt)
        )

        if (remaining > 0) {
            loadingFeedbackTimer.interval = remaining
            loadingFeedbackTimer.start()
        } else {
            completeRequest()
        }
    }

    function completeRequest() {
        loadingFeedbackTimer.stop()
        loading = false

        if (pendingSuccess) {
            parseChangelog(pendingResponse)
        } else {
            errorText = pendingError
            hasLoaded = false
        }

        pendingResponse = ""
    }

    function requestChangelogContent() {
        const request = new XMLHttpRequest()

        request.open("GET", changelogUrl)
        request.setRequestHeader("Accept", "application/vnd.github.raw+json")
        request.timeout = 20000

        request.onreadystatechange = function() {
            if (request.readyState !== XMLHttpRequest.DONE)
                return

            if (view.requestHandled)
                return

            const success = request.status >= 200 && request.status < 300

            const message = request.status > 0
                ? "GitHub returned HTTP " + request.status
                : "Could not connect to GitHub."

            view.finishRequest(
                success,
                request.responseText,
                message
            )
        }

        request.onerror = function() {
            view.finishRequest(
                false,
                "",
                "Could not connect to GitHub."
            )
        }

        request.ontimeout = function() {
            view.finishRequest(
                false,
                "",
                "The request timed out."
            )
        }

        request.send()
    }

    function loadRepositoryInfo() {
        const request = new XMLHttpRequest()

        request.open(
            "GET",
            "https://api.github.com/repositories/" + repositoryId
        )

        request.setRequestHeader(
            "Accept",
            "application/vnd.github+json"
        )

        request.timeout = 20000

        request.onreadystatechange = function() {
            if (request.readyState !== XMLHttpRequest.DONE)
                return

            if (view.requestHandled)
                return

            if (request.status < 200 || request.status >= 300) {
                view.finishRequest(
                    false,
                    "",
                    request.status > 0
                        ? "Could not resolve repository. GitHub returned HTTP " + request.status
                        : "Could not connect to GitHub."
                )
                return
            }

            try {
                const repository = JSON.parse(request.responseText)

                if (!repository.full_name || !repository.default_branch) {
                    view.finishRequest(
                        false,
                        "",
                        "GitHub returned incomplete repository information."
                    )
                    return
                }

                view.sourceName = repository.full_name
                view.sourceUrl = repository.html_url || ""

                view.changelogUrl =
                    "https://api.github.com/repos/" +
                    repository.full_name +
                    "/contents/CHANGELOG.md?ref=" +
                    encodeURIComponent(repository.default_branch)

                view.requestChangelogContent()
            } catch (error) {
                view.finishRequest(
                    false,
                    "",
                    "Could not read repository information."
                )
            }
        }

        request.onerror = function() {
            view.finishRequest(
                false,
                "",
                "Could not connect to GitHub."
            )
        }

        request.ontimeout = function() {
            view.finishRequest(
                false,
                "",
                "The repository request timed out."
            )
        }

        request.send()
    }

    function loadChangelog() {
        if (loading)
            return

        loading = true
        errorText = ""
        requestHandled = false
        pendingSuccess = false
        pendingResponse = ""
        pendingError = ""
        requestStartedAt = Date.now()

        loadRepositoryInfo()
    }

    Timer {
        id: loadingFeedbackTimer
        repeat: false
        onTriggered: view.completeRequest()
    }

    onIsActiveChanged: {
        if (isActive && !hasLoaded && !loading)
            loadChangelog()
    }

    Component.onCompleted: {
        if (isActive)
            loadChangelog()
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentWidth: width
        contentHeight: contentColumn.implicitHeight + 32
        clip: true
        boundsBehavior: Flickable.DragOverBounds
        boundsMovement: Flickable.StopAtBounds
        flickDeceleration: 500
        maximumFlickVelocity: 8000

        NumberAnimation {
            id: wheelAnim
            target: flick
            property: "contentY"
            duration: 260
            easing.type: Easing.OutCubic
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
                    flick.originY,
                    flick.originY + flick.contentHeight - flick.height
                )

                const minY = flick.originY

                if (flick.contentY > maxY)
                    flick.contentY = maxY

                if (flick.contentY < minY)
                    flick.contentY = minY

                const currentTarget = wheelAnim.running
                    ? wheelAnim.to
                    : flick.contentY

                let target = currentTarget - dy

                if (target > maxY)
                    target = maxY

                if (target < minY)
                    target = minY

                if (Math.abs(target - flick.contentY) < 0.5) {
                    event.accepted = true
                    return
                }

                wheelAnim.stop()
                wheelAnim.from = flick.contentY
                wheelAnim.to = target
                wheelAnim.duration = Math.min(
                    550,
                    Math.max(240, Math.abs(target - flick.contentY) * 1.2)
                )
                wheelAnim.start()

                event.accepted = true
            }
        }

        ScrollBar.vertical: ScrollBar {
            id: scrollBar
            policy: flick.contentHeight > flick.height + 1
                ? ScrollBar.AsNeeded
                : ScrollBar.AlwaysOff
            width: 10

            contentItem: Rectangle {
                implicitWidth: 5
                radius: 2.5
                color: theme.outline
                opacity: scrollBar.pressed
                    ? 0.8
                    : (scrollBar.hovered ? 0.55 : 0.3)

                Behavior on opacity {
                    NumberAnimation { duration: 150 }
                }
            }

            background: Item {}
        }

        ColumnLayout {
            id: contentColumn
            x: 14
            y: 12
            width: flick.width - 28
            spacing: 14

            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 34
                spacing: 10

                ColumnLayout {
                    spacing: 2

                    Text {
                        text: "Changelog"
                        color: theme.onBackground
                        font.pixelSize: 20
                        font.weight: Font.Bold
                    }

                    Text {
                        text: "Release history"
                        color: theme.outline
                        font.pixelSize: 11
                    }
                }

                Item {
                    Layout.fillWidth: true
                }

                Rectangle {
                    Layout.preferredWidth: 30
                    Layout.preferredHeight: 30
                    Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                    radius: 9

                    color: refreshHover.containsMouse
                        ? Qt.rgba(theme.primary.r, theme.primary.g, theme.primary.b, 0.18)
                        : Qt.rgba(theme.onBackground.r, theme.onBackground.g, theme.onBackground.b, 0.06)

                    Behavior on color {
                        ColorAnimation { duration: 150 }
                    }

                    Icon {
                        id: reloadIcon
                        anchors.centerIn: parent
                        glyph: "\ue5d5"
                        iconSize: 15
                        iconColor: theme.onBackground
                        rotation: 0
                    }

                    NumberAnimation {
                        id: reloadRotation
                        target: reloadIcon
                        property: "rotation"
                        from: reloadIcon.rotation
                        to: reloadIcon.rotation + 360
                        duration: 800
                        loops: Animation.Infinite
                    }

                    NumberAnimation {
                        id: reloadReturn
                        target: reloadIcon
                        property: "rotation"
                        duration: 800
                        easing.type: Easing.OutCubic
                        onFinished: reloadIcon.rotation = 0
                    }

                    Connections {
                        target: view

                        function onLoadingChanged() {
                            if (view.loading) {
                                reloadReturn.stop()

                                if (!reloadRotation.running) {
                                    reloadRotation.from = reloadIcon.rotation
                                    reloadRotation.to = reloadIcon.rotation + 360
                                    reloadRotation.start()
                                }
                            } else if (reloadRotation.running) {
                                reloadRotation.stop()

                                if (reloadIcon.rotation < 0.5) {
                                    reloadIcon.rotation = 0
                                } else {
                                    reloadReturn.from = reloadIcon.rotation
                                    reloadReturn.to = 360
                                    reloadReturn.duration = Math.max(
                                        100,
                                        800 * (360 - reloadIcon.rotation) / 360
                                    )
                                    reloadReturn.start()
                                }
                            }
                        }
                    }

                    scale: refreshHover.pressed ? 0.92 : 1

                    Behavior on scale {
                        NumberAnimation {
                            duration: 150
                            easing.type: Easing.OutBack
                        }
                    }

                    MouseArea {
                        id: refreshHover
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: view.loading
                            ? Qt.BusyCursor
                            : Qt.PointingHandCursor

                        onClicked: {
                            if (!view.loading)
                                view.loadChangelog()
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 62
                radius: 12

                color: Qt.rgba(
                    theme.primary.r,
                    theme.primary.g,
                    theme.primary.b,
                    0.09
                )

                border.width: 1
                border.color: Qt.rgba(
                    theme.primary.r,
                    theme.primary.g,
                    theme.primary.b,
                    0.16
                )

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 14
                    anchors.rightMargin: 14
                    spacing: 12

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        Text {
                            text: "Installed build"
                            color: theme.outline
                            font.pixelSize: 10
                            font.weight: Font.Medium
                        }

                        Text {
                            text: view.installedVersion
                            color: theme.onBackground
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                            font.family: "monospace"
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                    }

                    Rectangle {
                        Layout.preferredWidth: installedStatus.implicitWidth + 18
                        Layout.preferredHeight: 23
                        Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                        radius: 7

                        color: view.installedVersionFound
                            ? Qt.rgba(theme.primary.r, theme.primary.g, theme.primary.b, 0.18)
                            : Qt.rgba(theme.outline.r, theme.outline.g, theme.outline.b, 0.12)

                        Text {
                            id: installedStatus
                            anchors.centerIn: parent
                            text: view.installedVersionFound
                                ? "MATCHED"
                                : "UNMATCHED"
                            color: view.installedVersionFound
                                ? theme.primary
                                : theme.outline
                            font.pixelSize: 9
                            font.weight: Font.Bold
                            font.letterSpacing: 0.7
                        }
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 12
                visible: view.loading && view.entries.length === 0

                Text {
                    Layout.fillWidth: true
                    text: "Loading changelog..."
                    color: theme.outline
                    font.pixelSize: 12
                    horizontalAlignment: Text.AlignHCenter
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: errorColumn.implicitHeight + 24
                visible: view.errorText.length > 0
                radius: 12

                color: Qt.rgba(
                    theme.outline.r,
                    theme.outline.g,
                    theme.outline.b,
                    0.07
                )

                ColumnLayout {
                    id: errorColumn
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 12
                    spacing: 8

                    Text {
                        Layout.fillWidth: true
                        text: view.errorText
                        color: theme.onBackground
                        font.pixelSize: 12
                        wrapMode: Text.Wrap
                    }

                    Rectangle {
                        Layout.preferredWidth: retryText.implicitWidth + 24
                        Layout.preferredHeight: 30
                        radius: 8

                        color: retryHover.containsMouse
                            ? Qt.rgba(theme.primary.r, theme.primary.g, theme.primary.b, 0.22)
                            : Qt.rgba(theme.primary.r, theme.primary.g, theme.primary.b, 0.12)

                        Text {
                            id: retryText
                            anchors.centerIn: parent
                            text: "Try again"
                            color: theme.primary
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                        }

                        MouseArea {
                            id: retryHover
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: view.loadChangelog()
                        }
                    }
                }
            }

            Repeater {
                model: view.entries

                delegate: Rectangle {
                    id: releaseCard
                    required property var modelData

                    Layout.fillWidth: true
                    implicitHeight: releaseContent.implicitHeight + 26
                    radius: 13

                    color: releaseCard.modelData.isCurrentBuild
                        ? Qt.rgba(theme.primary.r, theme.primary.g, theme.primary.b, 0.07)
                        : Qt.rgba(theme.onBackground.r, theme.onBackground.g, theme.onBackground.b, 0.035)

                    border.width: releaseCard.modelData.isCurrentBuild ? 1 : 0.7

                    border.color: releaseCard.modelData.isCurrentBuild
                        ? Qt.rgba(theme.primary.r, theme.primary.g, theme.primary.b, 0.38)
                        : Qt.rgba(theme.outline.r, theme.outline.g, theme.outline.b, 0.12)

                    ColumnLayout {
                        id: releaseContent
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 13
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            Text {
                                Layout.fillWidth: true
                                text: releaseCard.modelData.version
                                color: releaseCard.modelData.isCurrentBuild
                                    ? theme.primary
                                    : theme.onBackground
                                font.pixelSize: 15
                                font.weight: Font.Bold
                                font.family: "monospace"
                            }

                            Rectangle {
                                visible: releaseCard.modelData.isCurrentBuild
                                Layout.preferredWidth: currentBuildLabel.implicitWidth + 14
                                Layout.preferredHeight: 21
                                radius: 6

                                color: Qt.rgba(
                                    theme.primary.r,
                                    theme.primary.g,
                                    theme.primary.b,
                                    0.18
                                )

                                Text {
                                    id: currentBuildLabel
                                    anchors.centerIn: parent
                                    text: "CURRENT BUILD"
                                    color: theme.primary
                                    font.pixelSize: 8
                                    font.weight: Font.Bold
                                    font.letterSpacing: 0.6
                                }
                            }
                        }

                        Text {
                            visible: releaseCard.modelData.date.length > 0
                            text: releaseCard.modelData.date
                            color: theme.outline
                            font.pixelSize: 10
                            font.family: "monospace"
                        }

                        Repeater {
                            model: releaseCard.modelData.notes

                            delegate: Text {
                                required property string modelData

                                Layout.fillWidth: true
                                text: view.markdownToHtml(modelData)
                                textFormat: Text.RichText
                                color: theme.onBackground
                                font.pixelSize: 11
                                wrapMode: Text.Wrap
                            }
                        }

                        Repeater {
                            model: releaseCard.modelData.groups

                            delegate: ColumnLayout {
                                required property var modelData

                                Layout.fillWidth: true
                                spacing: 5

                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.title.toUpperCase()
                                    color: theme.primary
                                    font.pixelSize: 9
                                    font.weight: Font.Bold
                                    font.letterSpacing: 1.1
                                }

                                Repeater {
                                    model: modelData.items

                                    delegate: RowLayout {
                                        required property var modelData

                                        Layout.fillWidth: true
                                        Layout.leftMargin: Math.min(modelData.depth * 16, 64)
                                        spacing: 8

                                        Rectangle {
                                            Layout.preferredWidth: Math.max(
                                                3,
                                                5 - Math.min(modelData.depth, 2)
                                            )
                                            Layout.preferredHeight: Math.max(
                                                3,
                                                5 - Math.min(modelData.depth, 2)
                                            )
                                            Layout.alignment: Qt.AlignTop
                                            Layout.topMargin: 6
                                            radius: 3

                                            color: modelData.depth === 0
                                                ? theme.primary
                                                : theme.outline
                                        }

                                        Text {
                                            Layout.fillWidth: true
                                            text: view.markdownToHtml(modelData.text)
                                            textFormat: Text.RichText
                                            color: theme.onBackground
                                            font.pixelSize: 11
                                            wrapMode: Text.Wrap
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                visible: view.hasLoaded && view.entries.length > 0
                text: "Source: " + view.sourceName
                color: theme.outline
                font.pixelSize: 10
                horizontalAlignment: Text.AlignHCenter
                opacity: 0.7
            }
        }
    }
}

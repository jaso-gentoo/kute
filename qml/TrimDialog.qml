import QtQuick
import QtQuick.Layouts
import QtMultimedia

Item {
    id: trimRoot

    property bool isOpen: false
    property bool busy: false
    property bool loading: false
    property string path: ""
    property string message: ""
    property var peaks: []
    property real length: 0
    property real startMs: 0
    property real endMs: 0
    property real cursorMs: 0
    readonly property int bars: 90
    readonly property real minSelection: 500
    readonly property bool ready: !loading && length > 0
    readonly property bool canSave: ready && !busy && endMs - startMs >= minSelection
        && (startMs > 0 || endMs < length)

    z: 20002
    visible: isOpen || opacity > 0.01
    opacity: isOpen ? 1 : 0
    enabled: isOpen

    Behavior on opacity { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }

    function show(filePath) {
        path = filePath
        message = ""
        busy = false
        loading = true
        peaks = []
        length = 0
        startMs = 0
        endMs = 0
        cursorMs = 0
        if (library.isPlaying)
            library.togglePlayPause()
        player.source = library.toFileUrl(filePath)
        library.loadWaveform(filePath, bars)
        isOpen = true
        Qt.callLater(function() { keys.forceActiveFocus() })
    }

    function close() {
        if (busy)
            return
        isOpen = false
        player.stop()
        player.source = ""
    }

    function format(ms) {
        const total = Math.round(ms / 100)
        const minutes = Math.floor(total / 600)
        const seconds = ((total % 600) / 10).toFixed(1).padStart(4, "0")
        return minutes + ":" + seconds
    }

    function setStart(ms) {
        startMs = Math.max(0, Math.min(ms, endMs - minSelection))
        seek(startMs)
    }

    function setEnd(ms) {
        endMs = Math.min(length, Math.max(ms, startMs + minSelection))
        if (!player.playing)
            seek(Math.max(startMs, endMs - 2000))
    }

    function seek(ms) {
        cursorMs = ms
        player.position = ms
    }

    function togglePlay() {
        if (!ready || busy)
            return
        if (player.playing) {
            player.pause()
            return
        }
        if (cursorMs < startMs || cursorMs >= endMs - 100)
            cursorMs = startMs
        player.position = cursorMs
        player.play()
    }

    function save() {
        if (!canSave)
            return
        message = ""
        busy = true
        player.stop()
        library.trimTrack(path, Math.round(startMs), Math.round(endMs))
    }

    MediaPlayer {
        id: player
        audioOutput: AudioOutput {}

        onPositionChanged: {
            if (!playing)
                return
            trimRoot.cursorMs = position
            if (position >= trimRoot.endMs) {
                position = trimRoot.startMs
                trimRoot.cursorMs = trimRoot.startMs
            }
        }
    }

    Connections {
        target: library

        function onWaveformReady(filePath, result, durationMs) {
            if (!trimRoot.isOpen || filePath !== trimRoot.path)
                return
            trimRoot.loading = false
            if (durationMs <= 0) {
                trimRoot.message = "Could not read this file"
                return
            }
            trimRoot.peaks = result
            trimRoot.length = durationMs
            trimRoot.endMs = durationMs
        }

        function onTrimFinished(ok, error) {
            if (!trimRoot.busy)
                return
            trimRoot.busy = false
            if (ok)
                trimRoot.close()
            else
                trimRoot.message = error
        }
    }

    component Pill: Rectangle {
        id: pill

        property string label: ""
        property bool accent: false
        signal clicked

        implicitWidth: pillText.implicitWidth + 28
        implicitHeight: 32
        radius: 9
        opacity: enabled ? 1 : 0.45
        color: accent
            ? theme.primary
            : pillArea.containsMouse
                ? Qt.rgba(theme.primary.r, theme.primary.g, theme.primary.b, 0.22)
                : Qt.rgba(theme.onBackground.r, theme.onBackground.g, theme.onBackground.b, 0.06)
        scale: pillArea.pressed ? 0.94 : (pillArea.containsMouse ? 1.04 : 1)

        Behavior on color { ColorAnimation { duration: 180 } }
        Behavior on opacity { NumberAnimation { duration: 180 } }
        Behavior on scale { NumberAnimation { duration: 180; easing.type: Easing.OutBack } }

        Text {
            id: pillText
            anchors.centerIn: parent
            text: pill.label
            color: pill.accent ? theme.background : theme.onBackground
            font.pixelSize: 12
            font.weight: Font.DemiBold
        }

        MouseArea {
            id: pillArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: pill.clicked()
        }
    }

    component Handle: Item {
        id: handle

        property real ms: 0
        signal moved(real newMs)

        width: 18
        height: wave.height
        x: trimRoot.length > 0 ? ms / trimRoot.length * wave.width - width / 2 : -width / 2
        z: 5

        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 2
            height: parent.height
            color: theme.primary
        }

        Rectangle {
            anchors.centerIn: parent
            width: handleArea.pressed ? 14 : 10
            height: handleArea.containsMouse || handleArea.pressed ? 40 : 30
            radius: width / 2
            color: theme.primary

            Behavior on width { NumberAnimation { duration: 140; easing.type: Easing.OutBack } }
            Behavior on height { NumberAnimation { duration: 180; easing.type: Easing.OutBack } }
        }

        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.top
            anchors.bottomMargin: 4
            width: bubble.implicitWidth + 12
            height: 18
            radius: 6
            color: theme.primary
            opacity: handleArea.pressed ? 1 : 0
            scale: handleArea.pressed ? 1 : 0.6

            Behavior on opacity { NumberAnimation { duration: 140 } }
            Behavior on scale { NumberAnimation { duration: 180; easing.type: Easing.OutBack } }

            Text {
                id: bubble
                anchors.centerIn: parent
                text: trimRoot.format(handle.ms)
                color: theme.background
                font.pixelSize: 10
                font.weight: Font.DemiBold
            }
        }

        MouseArea {
            id: handleArea
            anchors.fill: parent
            hoverEnabled: true
            preventStealing: true
            cursorShape: Qt.SizeHorCursor
            onPositionChanged: (mouse) => {
                if (!pressed || trimRoot.length <= 0)
                    return
                const point = mapToItem(wave, mouse.x, mouse.y)
                handle.moved(point.x / wave.width * trimRoot.length)
            }
        }
    }

    component Stepper: ColumnLayout {
        id: stepper

        property string title: ""
        property real ms: 0
        signal step(real delta)
        Layout.fillWidth: false

        spacing: 4

        Text {
            Layout.alignment: Qt.AlignHCenter
            text: stepper.title
            color: theme.outline
            font.pixelSize: 10
        }

        RowLayout {
            spacing: 6

            Pill { label: "−"; implicitWidth: 28; implicitHeight: 28; onClicked: stepper.step(-100) }

            Text {
                Layout.preferredWidth: 52
                horizontalAlignment: Text.AlignHCenter
                text: trimRoot.format(stepper.ms)
                color: theme.onBackground
                font.pixelSize: 13
                font.family: "monospace"
            }

            Pill { label: "+"; implicitWidth: 28; implicitHeight: 28; onClicked: stepper.step(100) }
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
        onClicked: trimRoot.close()
        onWheel: (wheel) => wheel.accepted = true
    }

    Item {
        id: keys
        focus: trimRoot.isOpen

        Keys.onShortcutOverride: (event) => {
            if (event.key === Qt.Key_Escape || event.key === Qt.Key_Space
                    || (event.key === Qt.Key_S && (event.modifiers & Qt.ControlModifier)))
                event.accepted = true
        }

        Keys.onPressed: (event) => {
            if (event.key === Qt.Key_Escape)
                trimRoot.close()
            else if (event.key === Qt.Key_Space)
                trimRoot.togglePlay()
            else if (event.key === Qt.Key_S && (event.modifiers & Qt.ControlModifier))
                trimRoot.save()
            else
                return
            event.accepted = true
        }
    }

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(440, parent.width - 24)
        height: content.implicitHeight + 36
        radius: 16
        color: theme.surface
        border.color: Qt.rgba(theme.outline.r, theme.outline.g, theme.outline.b, 0.20)
        scale: trimRoot.isOpen ? 1 : 0.94

        Behavior on scale {
            NumberAnimation { duration: 240; easing.type: Easing.OutBack; easing.overshoot: 1.35 }
        }

        MouseArea {
            anchors.fill: parent
            onClicked: keys.forceActiveFocus()
        }

        ColumnLayout {
            id: content
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 18
            spacing: 12

            Text {
                text: "Trim track"
                color: theme.onBackground
                font.pixelSize: 15
                font.weight: Font.DemiBold
            }

            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 110
                Layout.topMargin: 16
                Layout.leftMargin: 8
                Layout.rightMargin: 8

                Item {
                    id: wave
                    anchors.fill: parent

                    Rectangle {
                        x: trimRoot.length > 0 ? trimRoot.startMs / trimRoot.length * wave.width : 0
                        width: trimRoot.length > 0
                            ? (trimRoot.endMs - trimRoot.startMs) / trimRoot.length * wave.width : 0
                        height: parent.height
                        radius: 6
                        color: Qt.rgba(theme.primary.r, theme.primary.g, theme.primary.b, 0.12)
                    }

                    MouseArea {
                        anchors.fill: parent
                        preventStealing: true
                        cursorShape: Qt.PointingHandCursor
                        function jump(x) {
                            if (trimRoot.ready)
                                trimRoot.seek(Math.max(trimRoot.startMs,
                                    Math.min(trimRoot.endMs, x / wave.width * trimRoot.length)))
                        }
                        onPressed: (mouse) => jump(mouse.x)
                        onPositionChanged: (mouse) => { if (pressed) jump(mouse.x) }
                    }

                    Repeater {
                        model: trimRoot.bars

                        Rectangle {
                            id: bar
                            required property int index
                            readonly property real at: (index + 0.5) / trimRoot.bars * trimRoot.length
                            readonly property bool selected: at >= trimRoot.startMs && at <= trimRoot.endMs
                            readonly property bool played: selected && at <= trimRoot.cursorMs
                            property real pulse: 0.12

                            x: index * wave.width / trimRoot.bars
                            width: Math.max(1, wave.width / trimRoot.bars - 2)
                            anchors.verticalCenter: parent.verticalCenter
                            height: Math.max(3, wave.height * 0.92 * (trimRoot.loading
                                ? pulse
                                : ((trimRoot.peaks && trimRoot.peaks[index]) || 0)))
                            radius: width / 2
                            color: !selected
                                ? Qt.rgba(theme.outline.r, theme.outline.g, theme.outline.b, 0.30)
                                : played
                                    ? theme.primary
                                    : Qt.rgba(theme.primary.r, theme.primary.g, theme.primary.b, 0.55)

                            Behavior on height {
                                enabled: !trimRoot.loading
                                NumberAnimation {
                                    duration: 260 + bar.index * 4
                                    easing.type: Easing.OutBack
                                }
                            }
                            Behavior on color { ColorAnimation { duration: 140 } }

                            SequentialAnimation on pulse {
                                running: trimRoot.loading && trimRoot.isOpen
                                loops: Animation.Infinite
                                PauseAnimation { duration: bar.index * 9 }
                                NumberAnimation { to: 0.55; duration: 300; easing.type: Easing.InOutSine }
                                NumberAnimation { to: 0.12; duration: 300; easing.type: Easing.InOutSine }
                                PauseAnimation { duration: (trimRoot.bars - bar.index) * 9 }
                            }
                        }
                    }

                    Rectangle {
                        visible: trimRoot.ready
                        x: trimRoot.length > 0 ? trimRoot.cursorMs / trimRoot.length * wave.width - 1 : 0
                        width: 2
                        height: parent.height
                        color: theme.onBackground
                        opacity: player.playing ? 1 : 0.5
                        z: 4
                    }

                    Handle {
                        visible: trimRoot.ready
                        ms: trimRoot.startMs
                        onMoved: (newMs) => trimRoot.setStart(newMs)
                    }

                    Handle {
                        visible: trimRoot.ready
                        ms: trimRoot.endMs
                        onMoved: (newMs) => trimRoot.setEnd(newMs)
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true

                Stepper {
                    title: "Start"
                    ms: trimRoot.startMs
                    onStep: (delta) => trimRoot.setStart(trimRoot.startMs + delta)
                }

                Item { Layout.fillWidth: true }

                ColumnLayout {
                    Layout.fillWidth: false
                    spacing: 4

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "Length"
                        color: theme.outline
                        font.pixelSize: 10
                    }

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredHeight: 28
                        verticalAlignment: Text.AlignVCenter
                        text: trimRoot.format(trimRoot.endMs - trimRoot.startMs)
                        color: theme.primary
                        font.pixelSize: 15
                        font.weight: Font.DemiBold
                    }
                }

                Item { Layout.fillWidth: true }

                Stepper {
                    title: "End"
                    ms: trimRoot.endMs
                    onStep: (delta) => trimRoot.setEnd(trimRoot.endMs + delta)
                }
            }

            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                maximumLineCount: 4
                elide: Text.ElideRight
                text: trimRoot.message.length > 0 ? trimRoot.message
                    : "Drag the handles · Space to play · Saves a copy"
                color: theme.outline
                font.pixelSize: 11
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Pill {
                    label: player.playing ? "Pause" : "Play"
                    enabled: trimRoot.ready && !trimRoot.busy
                    onClicked: trimRoot.togglePlay()
                }

                Item { Layout.fillWidth: true }

                Pill {
                    label: "Cancel"
                    enabled: !trimRoot.busy
                    onClicked: trimRoot.close()
                }

                Pill {
                    label: trimRoot.busy ? "Saving..." : "Save copy"
                    accent: true
                    enabled: trimRoot.canSave
                    onClicked: trimRoot.save()
                }
            }
        }
    }
}

import "../.." as Skin
import "../../Deck" as DeckComponent
import "." as Booth
import Mixxx 1.0 as Mixxx
import Mixxx.Controls 1.0 as MixxxControls
import QtQuick
import QtQuick.Shapes

// The deck display of the booth skin, in the style of the lower half of a
// booth player screen: the title bar, the deck number, the remaining time,
// the tempo, the BPM and the overview of the whole track. The transport and
// the hot cues are left to the controller; touching the display only
// changes what it shows (remaining/elapsed time), the tempo settings
// (master tempo, sync, leader) and opens the beatgrid panel (BPM).
Rectangle {
    id: root

    required property string group
    required property int deckNumber
    // Only the title bar and the overview, while browsing the library
    property bool slim: false

    readonly property var deckPlayer: Mixxx.PlayerManager.getPlayer(group)
    readonly property var currentTrack: deckPlayer?.currentTrack
    readonly property bool loaded: trackLoadedControl.value > 0
    readonly property bool playing: playControl.value > 0
    readonly property bool leader: syncLeaderControl.value > 0
    // [AI-GENERATED] TrackTime::DisplayMode, 0 is ELAPSED. Set by MY SETTINGS. [AI-GENERATED]
    property bool showElapsed: Mixxx.Config.controlPositionDisplay === 0
    // [AI-GENERATED] The end of the track is near: the overview and the bar below
    // it blink in the last 30 seconds, faster in the last 15 [AI-GENERATED]
    readonly property real remainingSeconds: durationControl.value * (1 - Math.max(0, Math.min(1, positionControl.value)))
    readonly property bool nearEnd: root.loaded && root.playing && repeatControl.value <= 0 && durationControl.value > 0 && root.remainingSeconds < 30
    property bool blinkedOff: false
    readonly property real seconds: {
        const position = Math.max(0, Math.min(1, positionControl.value)) * durationControl.value;
        return root.showElapsed ? position : durationControl.value - position;
    }
    // Text sizes follow the panel size
    readonly property real unit: Math.max(9, Math.min(height / 11, width / (root.slim ? 30 : 36)))

    function pad(number, digits) {
        return ("000" + number).slice(-digits);
    }

    color: "#000000"
    border.color: root.playing ? "#d8dadd" : "#2a2c30"
    border.width: 1

    onNearEndChanged: root.blinkedOff = false

    Timer {
        interval: root.remainingSeconds < 15 ? 200 : 500
        repeat: true
        running: root.nearEnd

        onTriggered: root.blinkedOff = !root.blinkedOff
    }

    Mixxx.ControlProxy {
        id: trackLoadedControl

        group: root.group
        key: "track_loaded"
    }
    Mixxx.ControlProxy {
        id: keyControl

        group: root.group
        key: "visual_key"
    }
    Mixxx.ControlProxy {
        id: playControl

        group: root.group
        key: "play"
    }
    Mixxx.ControlProxy {
        id: durationControl

        group: root.group
        key: "duration"
    }
    Mixxx.ControlProxy {
        id: positionControl

        group: root.group
        key: "playposition"
        // Changes with every audio buffer; this is enough for the screen
        updateInterval: 100
    }
    Mixxx.ControlProxy {
        id: bpmControl

        group: root.group
        key: "bpm"
    }
    Mixxx.ControlProxy {
        id: rateControl

        group: root.group
        key: "rate"
    }
    Mixxx.ControlProxy {
        id: rateRangeControl

        group: root.group
        key: "rateRange"
    }
    Mixxx.ControlProxy {
        id: syncControl

        group: root.group
        key: "sync_enabled"
    }
    Mixxx.ControlProxy {
        id: syncLeaderControl

        group: root.group
        key: "sync_leader"
    }
    Mixxx.ControlProxy {
        id: quantizeControl

        group: root.group
        key: "quantize"
    }
    Mixxx.ControlProxy {
        id: repeatControl

        group: root.group
        key: "repeat"
    }
    Mixxx.ControlProxy {
        id: keylockControl

        group: root.group
        key: "keylock"
    }

    // A small grey caption, like "REMAIN" or "TEMPO"
    component Caption: Text {
        color: "#9a9ea6"
        font.pixelSize: Math.round(root.unit * 0.95)
    }
    // A small outlined switch, where a player has A.HOT CUE / AUTO CUE
    component Chip: Rectangle {
        id: chip

        required property string label
        property bool on: false
        // [AI-GENERATED] The red of QUANTIZE [AI-GENERATED]
        property color onColor: "#f84417"
        signal clicked
        signal pressAndHold

        border.color: on ? onColor : "#8a8d93"
        border.width: 1
        color: "transparent"
        height: (chips.parent.height - chips.y - chips.spacing) / 2
        width: Math.round(root.unit * 5.9)

        Text {
            anchors.fill: parent
            anchors.leftMargin: 5
            anchors.rightMargin: 5
            color: chip.on ? chip.onColor : "#d8dadd"
            fontSizeMode: Text.HorizontalFit
            font.pixelSize: Math.round(root.unit * 0.78)
            horizontalAlignment: Text.AlignHCenter
            minimumPixelSize: 7
            text: chip.label
            verticalAlignment: Text.AlignVCenter
        }
        MouseArea {
            anchors.fill: parent
            anchors.margins: -3
            onClicked: chip.clicked()
            onPressAndHold: chip.pressAndHold()
        }
    }

    // ---- Title bar ----
    Rectangle {
        id: titleBar

        anchors.left: parent.left
        anchors.leftMargin: 1
        anchors.right: parent.right
        anchors.rightMargin: 1
        anchors.top: parent.top
        anchors.topMargin: 1
        color: "#1c1e22"
        height: Math.round(root.unit * 2.3)

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            color: root.deckNumber === 1 ? "#1f6fd1" : "#e8650f"
            height: 2
        }
        // [AI-GENERATED DISCLAIMER START: Autonomously generated by an AI agent]
        // The deck number, between waves while the deck plays
        Rectangle {
            id: deckLabel

            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.topMargin: 2
            color: "#141518"
            // As wide as the column below, so both have the same center
            width: root.slim ? Math.round(root.unit * 4) : sideColumn.x + sideColumn.width + 3

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.verticalCenter: parent.top
                anchors.verticalCenterOffset: Math.round(parent.height * 0.22)
                color: "#e4e6e9"
                font.family: "Open Sans"
                font.pixelSize: Math.round(root.unit * 0.62)
                font.weight: Font.DemiBold
                text: qsTr("DECK")
            }
            Text {
                id: deckDigit

                anchors.horizontalCenter: parent.horizontalCenter
                anchors.verticalCenter: parent.top
                anchors.verticalCenterOffset: Math.round(parent.height * 0.68)
                color: "#ffffff"
                font.family: "Open Sans"
                font.pixelSize: Math.round(root.unit * 1.15)
                text: root.deckNumber
            }
            // Drawn once, only shown and hidden after that
            Canvas {
                anchors.centerIn: deckDigit
                height: Math.round(root.unit * 1.1)
                visible: root.playing
                width: Math.round(root.unit * 2.6)

                onPaint: {
                    const context = getContext("2d");
                    context.reset();
                    context.strokeStyle = "#f84417";
                    context.lineWidth = Math.max(1, root.unit * 0.1);
                    const radius = height * 0.85;
                    const angle = Math.asin(0.45 * height / radius);
                    for (const inset of [0, root.unit * 0.24]) {
                        const x = context.lineWidth + inset + radius;
                        context.beginPath();
                        context.arc(x, height / 2, radius, Math.PI - angle, Math.PI + angle);
                        context.stroke();
                        context.beginPath();
                        context.arc(width - x, height / 2, radius, -angle, angle);
                        context.stroke();
                    }
                }
            }
        }
        // [AI-GENERATED DISCLAIMER END: Autonomously generated by an AI agent]
        // [AI-GENERATED DISCLAIMER START: Autonomously generated by an AI agent]
        // Vinyl control (see Skin.VinylDeckState), lit in the color of the
        // timecode signal
        Skin.VinylDeckState {
            id: vinyl

            group: root.group
        }
        Chip {
            id: vinylChip

            anchors.right: keyLabel.left
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            visible: vinyl.shown
            label: "VINYL " + vinyl.modeName
            on: vinyl.on
            onColor: vinyl.statusColor
            onClicked: vinyl.toggle()
            onPressAndHold: vinyl.nextMode()
        }
        // [AI-GENERATED DISCLAIMER END: Autonomously generated by an AI agent]
        Text {
            anchors.left: deckLabel.right
            anchors.leftMargin: 10
            anchors.right: vinylChip.visible ? vinylChip.left : keyLabel.left
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            color: "#ffffff"
            elide: Text.ElideRight
            font.family: "Open Sans"
            font.pixelSize: Math.round(root.unit * 1.2)
            text: root.loaded && root.currentTrack ? "♪  " + root.currentTrack.title : ""
        }
        Text {
            id: keyLabel

            anchors.right: parent.right
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            color: "#ffffff"
            font.pixelSize: Math.round(root.unit * 1.3)
            // [AI-GENERATED] The key as played, in the Lancelot (Camelot) notation (3), e.g. "8A" [AI-GENERATED]
            text: root.loaded ? Mixxx.KeyUtils.keyToString(keyControl.value, 3) : ""
        }
    }

    // ---- Remaining time, tempo and BPM ----
    Item {
        id: info

        anchors.left: sideColumn.right
        anchors.leftMargin: 4
        anchors.right: parent.right
        anchors.rightMargin: 4
        anchors.top: titleBar.bottom
        anchors.topMargin: Math.round(root.unit * 0.5)
        // [AI-GENERATED] As on a player: REMAIN, TEMPO and BPM on one line at the
        // top; SYNC, the times, the pitch and the BPM box end on one line [AI-GENERATED]
        readonly property real captionCenter: bpmHeader.y + bpmHeader.height / 2

        height: Math.round(root.unit * 4)
        visible: !root.slim

        Column {
            id: chips

            anchors.left: parent.left
            // [AI-GENERATED] Close together, from the top of the letters of REMAIN [AI-GENERATED]
            y: Math.round(info.captionCenter - remainText.font.pixelSize * 0.36)
            spacing: Math.round(root.unit * 0.45)

            Chip {
                label: qsTr("MASTER TEMPO")
                on: keylockControl.value > 0
                onClicked: keylockControl.value = keylockControl.value > 0 ? 0 : 1
            }
            // A long press makes this deck the leader (MASTER)
            Chip {
                label: "SYNC"
                on: syncControl.value > 0
                onColor: "#2f9bff"
                onClicked: syncControl.value = syncControl.value > 0 ? 0 : 1
                onPressAndHold: syncLeaderControl.value = root.leader ? 0 : 1
            }
        }

        // Tap: remaining or elapsed time
        Item {
            id: time

            anchors.bottom: parent.bottom
            anchors.left: chips.right
            anchors.leftMargin: Math.round(root.unit * 0.6)
            anchors.right: tempo.left
            anchors.rightMargin: 6
            anchors.top: parent.top

            Row {
                anchors.left: parent.left
                spacing: 3
                y: Math.round(info.captionCenter - height / 2)

                Caption {
                    id: remainText

                    color: root.showElapsed ? "#5c6068" : "#d8dadd"
                    text: "• " + qsTr("REMAIN")
                }
                Caption {
                    text: "/"
                }
                Caption {
                    color: root.showElapsed ? "#d8dadd" : "#5c6068"
                    text: qsTr("TIME")
                }
            }
            Row {
                id: timeDigits

                // Shrinks to fit narrow panels instead of running out
                readonly property real fit: Math.min(1, time.width / Math.max(1, implicitWidth))

                anchors.left: parent.left
                // The digits stand on the line of the lower edge of SYNC
                y: parent.height - minutesSeconds.baselineOffset

                transform: Scale {
                    origin.y: minutesSeconds.baselineOffset
                    xScale: timeDigits.fit
                    yScale: timeDigits.fit
                }

                Text {
                    id: minutesSeconds

                    color: root.loaded ? "#ffffff" : "#5c6068"
                    font.pixelSize: Math.round(root.unit * 3.7)
                    text: {
                        const total = Math.floor(Math.max(0, root.seconds));
                        return root.pad(Math.floor(total / 60), 2) + ":" + root.pad(total % 60, 2);
                    }
                }
                Text {
                    anchors.baseline: minutesSeconds.baseline
                    color: minutesSeconds.color
                    font.pixelSize: Math.round(root.unit * 1.6)
                    text: "." + root.pad(Math.floor((Math.max(0, root.seconds) % 1) * 1000), 3)
                }
            }
            MouseArea {
                anchors.fill: parent
                onClicked: root.showElapsed = !root.showElapsed
            }
        }

        // Tempo: range and pitch
        Item {
            id: tempo

            anchors.bottom: parent.bottom
            anchors.right: bpmBox.left
            anchors.rightMargin: Math.round(root.unit * 0.8)
            anchors.top: parent.top
            width: Math.round(root.unit * 6.2)

            Caption {
                anchors.left: parent.left
                color: "#d8dadd"
                text: qsTr("TEMPO")
                y: Math.round(info.captionCenter - height / 2)
            }
            Rectangle {
                anchors.right: parent.right
                anchors.top: parent.top
                color: "#e8501a"
                height: Math.round(2 * info.captionCenter)
                width: rangeText.implicitWidth + 8

                Text {
                    id: rangeText

                    anchors.centerIn: parent
                    color: "#ffffff"
                    font.pixelSize: Math.round(root.unit * 0.95)
                    text: Math.round(rateRangeControl.value * 100) + "%"
                }
            }
            Row {
                id: pitch

                // Shrinks to stay clear of the times, e.g. "+10.00%"
                readonly property real fit: Math.min(1, tempo.width / Math.max(1, implicitWidth))

                anchors.right: parent.right
                y: parent.height - pitchText.baselineOffset

                transform: Scale {
                    origin.x: pitch.width
                    origin.y: pitchText.baselineOffset
                    xScale: pitch.fit
                    yScale: pitch.fit
                }

                Text {
                    id: pitchText

                    color: root.loaded ? "#d8dadd" : "#5c6068"
                    font.pixelSize: Math.round(root.unit * 1.9)
                    text: {
                        const percent = rateControl.value * rateRangeControl.value * 100;
                        return (percent >= 0.005 ? "+" : "") + percent.toFixed(2);
                    }
                }
                Text {
                    anchors.baseline: pitchText.baseline
                    color: pitchText.color
                    font.pixelSize: Math.round(root.unit * 1.3)
                    text: "%"
                }
            }
        }

        // BPM, with MASTER for the sync leader. Tap: beatgrid panel
        Rectangle {
            id: bpmBox

            anchors.bottom: parent.bottom
            anchors.right: parent.right
            anchors.top: parent.top
            border.color: root.leader ? "#ff6a13" : "#d8dadd"
            border.width: 1
            color: "transparent"
            width: Math.max(Math.round(root.unit * 6.2), bpmCaption.implicitWidth + masterText.implicitWidth + 12)

            Row {
                id: bpmHeader

                anchors.left: parent.left
                anchors.leftMargin: 1
                anchors.top: parent.top
                anchors.topMargin: 1

                Caption {
                    id: bpmCaption

                    color: "#ffffff"
                    font.bold: true
                    font.family: "Open Sans"
                    font.pixelSize: masterText.font.pixelSize
                    leftPadding: 5
                    rightPadding: 5
                    text: "BPM"
                }
                Rectangle {
                    color: "#ff6a13"
                    height: bpmCaption.implicitHeight
                    visible: root.leader
                    width: Math.max(masterText.implicitWidth + 8, bpmBox.width - bpmCaption.implicitWidth - 2)

                    Text {
                        id: masterText

                        anchors.centerIn: parent
                        color: "#000000"
                        font.bold: true
                        font.family: "Open Sans"
                        font.pixelSize: Math.round(root.unit * 0.8)
                        text: qsTr("MASTER")
                    }
                }
            }
            // [AI-GENERATED] The digits, 0.714 of the font size high, are centered
            // in the room below the header [AI-GENERATED]
            Row {
                readonly property real headerBottom: bpmHeader.y + bpmHeader.height

                anchors.right: parent.right
                anchors.rightMargin: Math.round(root.unit * 0.55)
                y: Math.round((headerBottom + bpmBox.height + bpmWhole.font.pixelSize * 0.714) / 2 - bpmWhole.baselineOffset)

                Text {
                    id: bpmWhole

                    color: root.leader ? "#ff6a13" : (root.loaded ? "#ffffff" : "#5c6068")
                    font.family: "Open Sans"
                    font.letterSpacing: -0.5
                    font.pixelSize: Math.round(root.unit * 2.25)
                    text: root.loaded ? Math.floor(bpmControl.value) : "--"
                }
                Text {
                    anchors.baseline: bpmWhole.baseline
                    color: bpmWhole.color
                    font.family: "Open Sans"
                    font.pixelSize: Math.round(root.unit * 1.3)
                    text: root.loaded ? "." + Math.floor((bpmControl.value % 1) * 10) : ".-"
                }
            }
            MouseArea {
                anchors.fill: parent
                onClicked: beatgridPopup.open()
            }
            DeckComponent.BeatgridPopup {
                id: beatgridPopup

                group: root.group
            }
        }
    }

    // [AI-GENERATED DISCLAIMER START: Autonomously generated by an AI agent]
    // ---- Cover, track number, repeat and quantize, left of the times ----
    // The cover is as high as the BPM box. The five lines of text below end
    // with the bar of the sections, spaced as on a player.
    Item {
        id: sideColumn

        // The height of the capitals and digits of Open Sans, in font sizes
        readonly property real capHeight: 0.714
        readonly property int labelSize: Math.round(root.unit * 0.62)
        readonly property int valueSize: Math.round(root.unit * 1.3)
        readonly property real labelHeight: labelSize * capHeight
        readonly property real valueHeight: valueSize * capHeight
        readonly property real textTop: cover.y + cover.height + Math.round(root.unit * 0.55)
        // SINGLE is closer to the track number than to QUANTIZE
        readonly property real gap: Math.max(1, (sectionBar.y + sectionBar.height - y - textTop - 3 * labelHeight - 2 * valueHeight) / 6)
        readonly property real trackBaseline: textTop + labelHeight
        readonly property real trackValueBaseline: trackBaseline + gap + valueHeight
        readonly property real repeatBaseline: trackValueBaseline + 1.3 * gap + labelHeight
        readonly property real quantizeBaseline: repeatBaseline + 2.7 * gap + labelHeight
        readonly property real quantizeValueBaseline: quantizeBaseline + gap + valueHeight

        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.leftMargin: 4
        anchors.top: titleBar.bottom
        anchors.topMargin: Math.round(root.unit * 0.5)
        visible: !root.slim
        width: visible ? Math.round(root.unit * 5.2) : 0

        Rectangle {
            id: cover

            readonly property int size: Math.floor(Math.max(0, Math.min(parent.width - 4, info.height)))

            anchors.horizontalCenter: parent.horizontalCenter
            border.color: "#3a3d44"
            border.width: 1
            color: "#17181b"
            height: size
            width: size

            Text {
                anchors.centerIn: parent
                color: "#5c6068"
                font.pixelSize: Math.round(cover.size * 0.5)
                text: "♪"
                visible: coverImage.status !== Image.Ready
            }
            Image {
                id: coverImage

                anchors.fill: parent
                anchors.margins: 1
                asynchronous: true
                fillMode: Image.PreserveAspectCrop
                source: (root.loaded && root.currentTrack?.coverArtUrl) || ""
                // One size for all the views, so changing them doesn't load it again
                sourceSize.height: 320
                sourceSize.width: 320
            }
        }
        SideText {
            lineY: parent.trackBaseline
            color: "#d8dadd"
            text: qsTr("TRACK")
        }
        SideText {
            lineY: parent.trackValueBaseline
            color: root.loaded ? "#ffffff" : "#5c6068"
            font.pixelSize: parent.valueSize
            // The number in the tags of the file
            text: (root.loaded && root.currentTrack && root.currentTrack.trackNumber) ? root.pad(root.currentTrack.trackNumber, Math.max(2, String(root.currentTrack.trackNumber).length)) : "--"
        }
        // Tap: play the track once or over and over
        SideText {
            lineY: parent.repeatBaseline
            color: repeatControl.value > 0 ? "#ff6a13" : "#d8dadd"
            text: repeatControl.value > 0 ? qsTr("REPEAT") : qsTr("SINGLE")

            MouseArea {
                anchors.fill: parent
                anchors.margins: -4
                onClicked: repeatControl.value = repeatControl.value > 0 ? 0 : 1
            }
        }
        SideText {
            id: quantizeText

            lineY: parent.quantizeBaseline
            color: quantizeControl.value > 0 ? "#f84417" : "#5c6068"
            text: qsTr("QUANTIZE")
        }
        SideText {
            id: quantizeValue

            lineY: parent.quantizeValueBaseline
            color: quantizeText.color
            font.pixelSize: parent.valueSize
            text: quantizeControl.value > 0 ? "1" : "-"
        }
        // Tap: quantize on or off
        MouseArea {
            anchors.bottom: quantizeValue.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: quantizeText.top
            onClicked: quantizeControl.value = quantizeControl.value > 0 ? 0 : 1
        }
    }
    // A centered line of the column on the left, placed by its baseline
    component SideText: Text {
        required property real lineY

        anchors.horizontalCenter: parent.horizontalCenter
        font.family: "Open Sans"
        font.hintingPreference: Font.PreferNoHinting
        font.pixelSize: sideColumn.labelSize
        y: lineY - baselineOffset
    }

    // The section of the track with its buttons, without the cells that
    // count the bars: BoothPhaseMeter.qml shows the beats
    DeckComponent.TrackSenseBar {
        id: trackSenseBar

        anchors.left: sideColumn.right
        anchors.leftMargin: 4
        anchors.right: parent.right
        anchors.rightMargin: 4
        anchors.top: info.bottom
        // [AI-GENERATED] Room below the times [AI-GENERATED]
        anchors.topMargin: Math.round(root.unit * 0.55)
        compact: true
        group: root.group
        showPhraseMeter: false
        visible: !root.slim && root.loaded
    }

    // ---- Overview of the whole track, with its cue points ----
    Booth.BoothCueMarkers {
        id: cueMarkers

        readonly property bool shown: root.height >= 80

        anchors.left: overview.left
        anchors.right: overview.right
        anchors.top: trackSenseBar.visible ? trackSenseBar.bottom : (root.slim ? titleBar.bottom : info.bottom)
        anchors.topMargin: 3
        group: root.group
        height: shown ? 13 : 0
        opacity: shown ? 1 : 0
    }
    MixxxControls.WaveformOverview {
        id: overview

        anchors.bottom: root.slim ? sectionBar.top : progressBar.top
        anchors.bottomMargin: root.slim ? 1 : 3
        anchors.left: sideColumn.right
        anchors.leftMargin: 4
        anchors.right: parent.right
        anchors.rightMargin: 4
        anchors.top: cueMarkers.bottom
        anchors.topMargin: 1
        group: root.group
        // Drawn below, higher than the overview
        playPositionMarkerColor: "transparent"
        // As high as there is room
        normalized: true
        opacity: root.nearEnd && root.blinkedOff ? 0.15 : 1
        // In the RGB colors of the waveform palette, standing on the bar below
        renderer: Mixxx.WaveformOverview.Renderer.RGB
        showCues: !cueMarkers.shown
        // In the bar below
        showSections: false
        stereo: false
    }
    // [AI-GENERATED] The part of the overview that was played is darker, except
    // when all of it blinks near the end [AI-GENERATED]
    Rectangle {
        anchors.bottom: overview.bottom
        anchors.left: overview.left
        anchors.top: overview.top
        color: "#000000"
        opacity: 0.5
        visible: root.loaded && !root.nearEnd
        width: Math.round(overview.width * Math.max(0, Math.min(1, markerControl.value)))
    }
    // The play position, over the cue points, the overview and the sections.
    // A thin red line, like on the players. The thin black edges keep it visible on a
    // waveform of the same color.
    Rectangle {
        id: playMarker

        anchors.bottom: sectionBar.bottom
        anchors.top: cueMarkers.top
        color: "#000000"
        visible: root.loaded
        width: 3
        x: overview.x + Math.round(overview.width * Math.max(0, Math.min(1, markerControl.value))) - 1.5
        z: 1

        Rectangle {
            anchors.fill: parent
            anchors.leftMargin: 0.5
            anchors.rightMargin: 0.5
            color: "#ff0000"
        }
        Mixxx.ControlProxy {
            id: markerControl

            group: root.group
            key: "playposition"
            // Changes with every audio buffer; this is enough for the screen
            updateInterval: 33
        }
    }
    // The main cue point: an orange triangle below the overview
    Shape {
        id: cueTriangle

        readonly property real fraction: cueSamplesControl.value > 0 ? cuePointControl.value / cueSamplesControl.value : -1

        anchors.bottom: sectionBar.top
        height: root.slim ? 7 : 10
        preferredRendererType: Shape.CurveRenderer
        visible: root.loaded && fraction >= 0 && fraction <= 1
        width: root.slim ? 10 : 12
        x: overview.x + Math.round(overview.width * fraction) - width / 2
        z: 2

        ShapePath {
            fillColor: "#ff9f2e"
            startX: cueTriangle.width / 2
            startY: 0
            strokeColor: "transparent"

            PathLine {
                x: cueTriangle.width
                y: cueTriangle.height
            }
            PathLine {
                x: 0
                y: cueTriangle.height
            }
        }
        Mixxx.ControlProxy {
            id: cuePointControl

            group: root.group
            key: "cue_point"
        }
        Mixxx.ControlProxy {
            id: cueSamplesControl

            group: root.group
            key: "track_samples"
        }
    }
    // Played (grey) and still to play (white), the other way around with the
    // elapsed time
    Rectangle {
        id: progressBar

        anchors.bottom: sectionBar.top
        // As much black above and below as the bar is high
        anchors.bottomMargin: 3
        anchors.left: overview.left
        anchors.right: overview.right
        color: root.loaded ? (root.showElapsed && !root.nearEnd ? "#5c6068" : "#ffffff") : "#2a2c30"
        height: 3
        opacity: root.nearEnd && root.blinkedOff ? 0.15 : 1
        visible: !root.slim

        Rectangle {
            color: root.showElapsed ? "#ffffff" : "#5c6068"
            height: parent.height
            // [AI-GENERATED] The whole bar blinks: little of it is left near the end [AI-GENERATED]
            visible: root.loaded && !root.nearEnd
            width: Math.round(parent.width * Math.max(0, Math.min(1, positionControl.value)))
        }
    }
    // The sections of the track, tap to jump to one
    Item {
        id: sectionBar

        anchors.bottom: parent.bottom
        anchors.bottomMargin: root.slim ? 3 : 8
        anchors.left: overview.left
        anchors.right: overview.right
        height: root.slim ? 11 : 14

        Rectangle {
            anchors.fill: parent
            color: sectionRepeater.count > 0 ? "#000000" : "#141518"
        }
        Mixxx.ControlProxy {
            id: fileBpmControl

            group: root.group
            key: "file_bpm"
        }
        FontMetrics {
            id: sectionMetrics

            font.family: "Roboto"
            font.pixelSize: root.slim ? 8 : 9
        }
        Repeater {
            id: sectionRepeater

            model: root.loaded && root.deckPlayer && root.deckPlayer.hasTrackSense ? root.deckPlayer.trackSections : []

            Rectangle {
                required property var modelData

                color: modelData.color
                height: sectionBar.height
                // Up to the next section, with a thin black line between them
                width: Math.max(1, Math.round(modelData.endFraction * sectionBar.width) - x - 0.75)
                x: Math.round(modelData.startFraction * sectionBar.width)

                // The name with the length in beats, in the format of rekordbox:
                // on the left, and cut off where there is no room
                Text {
                    readonly property string name: ({
                            "BREAKDOWN": "BREAK",
                            "BUILDUP": "UP"
                        })[modelData.label.toUpperCase()] ?? modelData.label.toUpperCase()
                    // In whole bars
                    readonly property int beats: 4 * Math.round((modelData.endSeconds - modelData.startSeconds) * fileBpmControl.value / 240)
                    readonly property real room: parent.width - x - 1

                    anchors.verticalCenter: parent.verticalCenter
                    color: "#ffffff"
                    font: sectionMetrics.font
                    text: {
                        const fits = text => sectionMetrics.advanceWidth(text) <= room;
                        const whole = (beats > 0 ? [name + " " + beats, name] : [name]).find(fits);
                        if (whole) {
                            return whole;
                        }
                        for (let length = name.length - 1; length >= 2; --length) {
                            if (fits(name.slice(0, length) + "\u2026")) {
                                return name.slice(0, length) + "\u2026";
                            }
                        }
                        return [name.slice(0, 2), name.slice(0, 1)].find(fits) ?? "";
                    }
                    x: root.slim ? 2 : 2.5
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: root.deckPlayer.jumpToSection(modelData.index)
                }
            }
        }
    }
    // [AI-GENERATED DISCLAIMER END: Autonomously generated by an AI agent]
}

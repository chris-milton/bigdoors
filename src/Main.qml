import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import BigDoors

ApplicationWindow {
    id: win
    width: 1280
    height: 800
    minimumWidth: 900
    minimumHeight: 600
    visible: true
    title: "Big Doors"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property color muted: theme.colors.muted || Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.6)

    // The arrow keys are the stagehand's hands on the rope: held, they haul;
    // let go, the rope runs free. Both held pull against each other.
    property bool rightHeld: false
    property bool leftHeld: false
    function updateHaul() { backend.haul = (rightHeld ? 1 : 0) - (leftHeld ? 1 : 0) }
    onActiveChanged: if (!active) { rightHeld = false; leftHeld = false; updateHaul() }

    // What can stand behind the doors, by the backend's keys. A binding
    // that calls qsTr, so the names follow a change of language.
    readonly property var prizeNames: ({
        mystery: qsTr("A mystery prize"),
        host: qsTr("The host"),
        car: qsTr("A new car"),
        dinette: qsTr("A dinette set"),
        lounge: qsTr("A living room suite"),
        trip: qsTr("A trip to the tropics"),
        empty: qsTr("Nothing at all")
    })

    // The simulation works in SI; the window shows Imperial units.
    readonly property real feet: 3.28084
    readonly property real inches: 39.3701
    readonly property real pounds: 2.20462       // per kilogram
    readonly property real poundsForce: 0.224809 // per newton
    readonly property real footPounds: 0.737562  // per joule

    function number(value, decimals) {
        // Reading translator.language re-renders numbers when the language
        // changes.
        return translator.language !== null ? Number(value).toLocaleString(Qt.locale(), 'f', decimals) : ""
    }

    Shortcut { sequence: "?"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Q"; onActivated: Qt.quit() }
    Shortcut { sequence: "Space"; onActivated: backend.paused = !backend.paused }
    Shortcut { sequence: "T"; onActivated: backend.slowMotion = !backend.slowMotion }
    Shortcut { sequence: "R"; onActivated: backend.reset() }
    Shortcut { sequence: "Up"; onActivated: backend.setPanels(backend.panels + 1) }
    Shortcut { sequence: "Down"; onActivated: backend.setPanels(backend.panels - 1) }
    Shortcut { sequence: "W"; onActivated: backend.setWeight(backend.weight + 0.1) }
    Shortcut { sequence: "Shift+W"; onActivated: backend.setWeight(backend.weight - 0.1) }
    Shortcut { sequence: "F"; onActivated: backend.setFriction(backend.friction + 0.25) }
    Shortcut { sequence: "Shift+F"; onActivated: backend.setFriction(backend.friction - 0.25) }
    Shortcut { sequence: "S"; onActivated: backend.setStrength(backend.strength + 0.1) }
    Shortcut { sequence: "Shift+S"; onActivated: backend.setStrength(backend.strength - 0.1) }
    Shortcut { sequence: "P"; onActivated: backend.stepPrize(1) }
    Shortcut { sequence: "Shift+P"; onActivated: backend.stepPrize(-1) }
    Shortcut { sequence: "B"; onActivated: backend.setBounce(backend.bounce + 0.25) }
    Shortcut { sequence: "Shift+B"; onActivated: backend.setBounce(backend.bounce - 0.25) }

    // Right-to-left languages mirror the panel layout; the stage itself
    // stays as the audience sees it.
    Item {
        id: keys
        objectName: "keys"
        anchors.fill: parent
        focus: true
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        Keys.onPressed: (event) => {
            if (event.isAutoRepeat)
                return
            if (event.key === Qt.Key_Right) { win.rightHeld = true; win.updateHaul(); event.accepted = true }
            else if (event.key === Qt.Key_Left) { win.leftHeld = true; win.updateHaul(); event.accepted = true }
        }
        Keys.onReleased: (event) => {
            if (event.isAutoRepeat)
                return
            if (event.key === Qt.Key_Right) { win.rightHeld = false; win.updateHaul(); event.accepted = true }
            else if (event.key === Qt.Key_Left) { win.leftHeld = false; win.updateHaul(); event.accepted = true }
        }

        RowLayout {
            anchors.fill: parent
            spacing: 0

            // The stage, and the plan of the tracks under it.
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                DoorView {
                    objectName: "front"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    LayoutMirroring.enabled: false
                    source: backend
                    accent: theme.accent
                    foreground: theme.foreground
                    background: theme.background
                    colors: theme.colors

                    Label {
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.top: parent.top
                        anchors.topMargin: 10
                        visible: backend.paused || backend.slowMotion
                        text: backend.paused ? qsTr("Paused") : qsTr("Slow motion")
                        color: theme.accent
                        font.bold: true
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: theme.colors.selection || win.muted
                }

                Label {
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    Layout.leftMargin: 16
                    text: qsTr("From above: the rope loop, a track for each panel, the proscenium wall")
                    color: win.muted
                    font.pixelSize: 12
                    elide: Text.ElideRight
                }

                DoorView {
                    objectName: "plan"
                    Layout.fillWidth: true
                    Layout.preferredHeight: 60 + 22 * backend.panels
                    LayoutMirroring.enabled: false
                    plan: true
                    source: backend
                    accent: theme.accent
                    foreground: theme.foreground
                    background: theme.background
                    colors: theme.colors
                }

                Label {
                    Layout.fillWidth: true
                    Layout.margins: 10
                    horizontalAlignment: Text.AlignHCenter
                    text: qsTr("Hold → to haul the doors open, ← to haul them shut. Let go and they coast.")
                    color: win.muted
                    elide: Text.ElideRight
                }
            }

            Rectangle {
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                color: theme.colors.selection || win.muted
            }

            // The readings and the settings.
            Flickable {
                Layout.preferredWidth: 340
                Layout.fillHeight: true
                contentHeight: side.implicitHeight + 32
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                ColumnLayout {
                    id: side
                    x: 20
                    y: 16
                    width: parent.width - 40
                    spacing: 6

                    Label {
                        objectName: "status"
                        Layout.fillWidth: true
                        text: backend.paused ? qsTr("Paused")
                            : backend.haul > 0 ? qsTr("Hauling open")
                            : backend.haul < 0 ? qsTr("Hauling shut")
                            : backend.moving > 0 ? qsTr("Coasting")
                            : backend.openFraction > 0.995 ? qsTr("Open")
                            : backend.openFraction < 0.005 ? qsTr("Shut")
                            : qsTr("Standing part open")
                        font.pixelSize: 24
                        font.bold: true
                        color: backend.haul !== 0 ? theme.accent : theme.foreground
                        elide: Text.ElideRight
                    }

                    // How far open, as a bar.
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 8
                        Layout.bottomMargin: 8
                        radius: Math.min(4, theme.radius)
                        color: theme.colors.selection || win.muted
                        Rectangle {
                            width: parent.width * Math.min(1, backend.openFraction)
                            height: parent.height
                            radius: parent.radius
                            color: theme.accent
                        }
                    }

                    Reading { label: qsTr("Open"); value: qsTr("%1 %").arg(win.number(100 * backend.openFraction, 0)) }
                    Reading { label: qsTr("Clear width"); value: qsTr("%1 ft").arg(win.number(backend.clearWidth * win.feet, 1)) }
                    Reading { label: qsTr("Lead panel speed"); value: qsTr("%1 ft/s").arg(win.number(Math.abs(backend.leadSpeed) * win.feet, 1)) }
                    Reading { label: qsTr("Rope speed"); value: qsTr("%1 ft/s").arg(win.number(Math.abs(backend.ropeSpeed) * win.feet, 1)) }
                    Reading { label: qsTr("Stagehand's pull"); value: qsTr("%1 lbf").arg(win.number(Math.abs(backend.pull) * win.poundsForce, 0)) }
                    Reading { label: qsTr("Rope tension at the clamps"); value: qsTr("%1 lbf").arg(win.number(Math.abs(backend.tension) * win.poundsForce, 0)) }
                    Reading { label: qsTr("Energy in motion"); value: qsTr("%1 ft·lbf").arg(win.number(backend.energy * win.footPounds, 0)) }
                    Reading { label: qsTr("Panels moving"); value: win.number(backend.moving, 0) }
                    Reading { objectName: "strikes"; label: qsTr("Strikes"); value: win.number(backend.strikes, 0) }

                    RowLayout {
                        Layout.topMargin: 16
                        Layout.fillWidth: true
                        Label {
                            Layout.fillWidth: true
                            text: qsTr("Behind the doors")
                            font.bold: true
                            color: theme.accent
                            elide: Text.ElideRight
                        }
                        Label {
                            text: "P, Shift+P"
                            color: win.muted
                            font.pixelSize: 11
                        }
                    }

                    // The menu never takes the keyboard, so the arrow keys
                    // stay on the rope.
                    ComboBox {
                        id: prizeMenu
                        objectName: "prizeMenu"
                        Layout.fillWidth: true
                        implicitHeight: 44
                        focusPolicy: Qt.NoFocus
                        Material.roundedScale: theme.radius
                        model: backend.prizes
                        currentIndex: backend.prizes.indexOf(backend.prize)
                        displayText: win.prizeNames[backend.prize] || ""
                        onActivated: (index) => backend.prize = backend.prizes[index]
                        // Drawn plainly, like the help: the style's own
                        // background leans on a shadow effect that not every
                        // graphics stack draws.
                        popup.background: Rectangle {
                            color: theme.background
                            border.color: theme.colors.selection || win.muted
                            radius: Math.min(4, theme.radius)
                        }
                        delegate: MenuItem {
                            required property string modelData
                            required property int index
                            width: ListView.view.width
                            text: win.prizeNames[modelData] || ""
                            highlighted: prizeMenu.highlightedIndex === index
                        }
                    }
                    Connections {
                        target: prizeMenu.popup
                        function onClosed() { keys.forceActiveFocus() }
                    }

                    Label {
                        Layout.topMargin: 16
                        text: qsTr("The doors")
                        font.bold: true
                        color: theme.accent
                    }

                    SettingSlider {
                        objectName: "panelsSlider"
                        label: qsTr("Panels each side")
                        value: backend.panels
                        from: backend.minPanels
                        to: backend.maxPanels
                        stepSize: 1
                        shown: win.number(backend.panels, 0)
                        hint: qsTr("↑ ↓ (rehangs the doors shut)")
                        onMoved: (v) => backend.setPanels(Math.round(v))
                    }
                    SettingSlider {
                        label: qsTr("Panel weight")
                        value: backend.weight
                        from: 0.3
                        to: 3
                        shown: qsTr("%1 lb").arg(win.number(backend.panelMass * win.pounds, 0))
                        hint: "W, Shift+W"
                        onMoved: (v) => backend.setWeight(v)
                    }
                    SettingSlider {
                        label: qsTr("Track friction")
                        value: backend.friction
                        from: 0.1
                        to: 5
                        shown: qsTr("×%1").arg(win.number(backend.friction, 2))
                        hint: "F, Shift+F"
                        onMoved: (v) => backend.setFriction(v)
                    }
                    SettingSlider {
                        label: qsTr("Stagehand's strength")
                        value: backend.strength
                        from: 0.2
                        to: 3
                        shown: qsTr("%1 lbf").arg(win.number(220 * backend.strength * win.poundsForce, 0))
                        hint: "S, Shift+S"
                        onMoved: (v) => backend.setStrength(v)
                    }
                    SettingSlider {
                        label: qsTr("Bumper bounce")
                        value: backend.bounce
                        from: 0
                        to: 2.5
                        shown: win.number(Math.min(0.9, 0.35 * backend.bounce), 2)
                        hint: "B, Shift+B"
                        onMoved: (v) => backend.setBounce(v)
                    }

                    Label {
                        Layout.topMargin: 12
                        Layout.fillWidth: true
                        text: qsTr("%1 × %2 ft panels each side, overlapping %3 in. Press ? for the keys.")
                            .arg(win.number(backend.panels, 0))
                            .arg(win.number(backend.panelWidth * win.feet, 1))
                            .arg(win.number(0.12 * win.inches, 1))
                        wrapMode: Text.Wrap
                        color: win.muted
                        font.pixelSize: 12
                    }
                }
            }
        }
    }

    component Reading: RowLayout {
        property string label
        property string value
        Layout.fillWidth: true
        spacing: 12
        Label {
            Layout.fillWidth: true
            text: parent.label
            color: win.muted
            elide: Text.ElideRight
        }
        Label {
            text: parent.value
            font.bold: true
            font.features: { "tnum": 1 }
        }
    }

    component SettingSlider: ColumnLayout {
        id: setting
        property string label
        property string shown
        property string hint
        property real value
        property real from
        property real to
        property real stepSize: 0
        signal moved(real value)
        Layout.fillWidth: true
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: setting.label
                elide: Text.ElideRight
            }
            Label {
                text: setting.shown
                font.bold: true
            }
        }
        Slider {
            Layout.fillWidth: true
            implicitHeight: 32
            from: setting.from
            to: setting.to
            stepSize: setting.stepSize
            snapMode: setting.stepSize > 0 ? Slider.SnapAlways : Slider.NoSnap
            value: setting.value
            focusPolicy: Qt.NoFocus
            onMoved: setting.moved(value)
        }
        Label {
            text: setting.hint
            color: win.muted
            font.pixelSize: 11
        }
    }

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        onClosed: keys.forceActiveFocus()
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection || win.muted
            radius: theme.radius
        }

        ColumnLayout {
            spacing: 8
            // A popup is not an Item and doesn't inherit the window's
            // mirroring, so its content opts in.
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Repeater {
                model: [
                    { keys: "→", action: qsTr("Hold to haul the doors open") },
                    { keys: "←", action: qsTr("Hold to haul the doors shut") },
                    { keys: "↑ ↓", action: qsTr("More or fewer panels each side") },
                    { keys: "W", action: qsTr("Heavier panels (Shift: lighter)") },
                    { keys: "F", action: qsTr("More track friction (Shift: less)") },
                    { keys: "S", action: qsTr("A stronger stagehand (Shift: weaker)") },
                    { keys: "B", action: qsTr("Livelier bumpers (Shift: deader)") },
                    { keys: "P", action: qsTr("Change what's behind the doors (Shift: back)") },
                    { keys: "R", action: qsTr("Shut the doors at once") },
                    { keys: "Space", action: qsTr("Pause or carry on") },
                    { keys: "T", action: qsTr("Slow motion") },
                    { keys: "?", action: qsTr("Show or hide the shortcuts") },
                    { keys: "Q", action: qsTr("Quit") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24

                    Label {
                        Layout.preferredWidth: 64
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                    }
                    Label { text: modelData.action }
                }
            }
        }
    }
}

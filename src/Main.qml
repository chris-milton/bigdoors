import QtQuick
import QtQuick.Controls
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1280
    height: 800
    minimumWidth: 900
    minimumHeight: 600
    visible: true
    title: "Big Doors"
    color: Appearance.window
    palette.accent: Appearance.accent

    menuBar: MenuBar {
        Menu {
            title: "&File"
            Action { text: "E&xit"; onTriggered: win.close() }
        }
        Menu {
            title: "&Doors"
            Action { text: "&Pause"; shortcut: "Space"; checkable: true; checked: backend.paused; onTriggered: backend.paused = checked }
            Action { text: "S&low Motion"; shortcut: "T"; checkable: true; checked: backend.slowMotion; onTriggered: backend.slowMotion = checked }
            MenuSeparator {}
            Action { text: "&Shut the Doors"; shortcut: "R"; onTriggered: backend.reset() }
        }
        Menu {
            title: "&Help"
            Action { text: "&Keyboard Shortcuts"; shortcut: "F1"; onTriggered: help.opened ? help.close() : help.open() }
            MenuSeparator {}
            Action { text: "&About Big Doors"; onTriggered: about.open() }
        }
    }

    // Opens where it was last closed, at the same size, maximized if it was.
    WindowState { window: win }

    // The doors step once for every frame the screen shows, timed by its
    // refresh rather than a clock of their own, so each frame moves them by
    // the same amount at 60 Hz, 70 Hz or 144 Hz alike.
    FrameAnimation {
        running: backend.running
        onTriggered: backend.frame(frameTime)
    }

    AboutDialog {
        id: about
        appName: win.title
        description: "A physics simulation of telescoping stage doors that part at the center, hauled open and shut by hand on a rope."
        onClosed: keys.forceActiveFocus()
    }

    readonly property color muted: Appearance.textSecondary

    // The arrow keys are the stagehand's hands on the rope: held, they haul;
    // let go, the rope runs free. Both held pull against each other.
    property bool rightHeld: false
    property bool leftHeld: false
    function updateHaul() { backend.haul = (rightHeld ? 1 : 0) - (leftHeld ? 1 : 0) }
    onActiveChanged: if (!active) { rightHeld = false; leftHeld = false; updateHaul() }

    // What can stand behind the doors, by the backend's keys.
    readonly property var prizeNames: ({
        mystery: "A mystery prize",
        host: "The host",
        car: "A new car",
        dinette: "A dinette set",
        lounge: "A living room suite",
        trip: "A trip to the tropics",
        empty: "Nothing at all"
    })

    // The simulation works in SI; the window shows Imperial units.
    readonly property real feet: 3.28084
    readonly property real inches: 39.3701
    readonly property real pounds: 2.20462       // per kilogram
    readonly property real poundsForce: 0.224809 // per newton
    readonly property real footPounds: 0.737562  // per joule

    function number(value, decimals) {
        return Number(value).toLocaleString(Qt.locale(), 'f', decimals)
    }

    Shortcut { sequence: "?"; onActivated: help.opened ? help.close() : help.open() }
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

    Item {
        id: keys
        objectName: "keys"
        anchors.fill: parent
        focus: true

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
                    source: backend
                    accent: Appearance.accent
                    foreground: Appearance.text
                    background: Appearance.window
                    red: Appearance.red
                    yellow: Appearance.yellow
                    blue: Appearance.blue

                    Label {
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.top: parent.top
                        anchors.topMargin: 10
                        visible: backend.paused || backend.slowMotion
                        text: backend.paused ? "Paused" : "Slow motion"
                        color: Appearance.accent
                        font.bold: true
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: Appearance.stroke
                }

                Label {
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    Layout.leftMargin: 16
                    text: "From above: the rope loop, a track for each panel, the proscenium wall"
                    color: win.muted
                    font.pixelSize: 12
                    elide: Text.ElideRight
                }

                DoorView {
                    objectName: "plan"
                    Layout.fillWidth: true
                    Layout.preferredHeight: 60 + 22 * backend.panels
                    plan: true
                    source: backend
                    accent: Appearance.accent
                    foreground: Appearance.text
                    background: Appearance.window
                    red: Appearance.red
                    yellow: Appearance.yellow
                    blue: Appearance.blue
                }

                Label {
                    Layout.fillWidth: true
                    Layout.margins: 10
                    horizontalAlignment: Text.AlignHCenter
                    text: "Hold → to haul the doors open, ← to haul them shut. Let go and they coast."
                    color: win.muted
                    elide: Text.ElideRight
                }
            }

            Rectangle {
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                color: Appearance.stroke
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
                        text: backend.paused ? "Paused"
                            : backend.haul > 0 ? "Hauling open"
                            : backend.haul < 0 ? "Hauling shut"
                            : backend.moving > 0 ? "Coasting"
                            : backend.openFraction > 0.995 ? "Open"
                            : backend.openFraction < 0.005 ? "Shut"
                            : "Standing part open"
                        font.pixelSize: 24
                        font.bold: true
                        color: backend.haul !== 0 ? Appearance.accent : Appearance.text
                        elide: Text.ElideRight
                    }

                    // How far open, as a bar.
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 8
                        Layout.bottomMargin: 8
                        radius: Math.min(4, Appearance.cornerRadius)
                        color: Appearance.stroke
                        Rectangle {
                            width: parent.width * Math.min(1, backend.openFraction)
                            height: parent.height
                            radius: parent.radius
                            color: Appearance.accent
                        }
                    }

                    Reading { label: "Open"; value: "%1 %".arg(win.number(100 * backend.openFraction, 0)) }
                    Reading { label: "Clear width"; value: "%1 ft".arg(win.number(backend.clearWidth * win.feet, 1)) }
                    Reading { label: "Lead panel speed"; value: "%1 ft/s".arg(win.number(Math.abs(backend.leadSpeed) * win.feet, 1)) }
                    Reading { label: "Rope speed"; value: "%1 ft/s".arg(win.number(Math.abs(backend.ropeSpeed) * win.feet, 1)) }
                    Reading { label: "Stagehand's pull"; value: "%1 lbf".arg(win.number(Math.abs(backend.pull) * win.poundsForce, 0)) }
                    Reading { label: "Rope tension at the clamps"; value: "%1 lbf".arg(win.number(Math.abs(backend.tension) * win.poundsForce, 0)) }
                    Reading { label: "Energy in motion"; value: "%1 ft·lbf".arg(win.number(backend.energy * win.footPounds, 0)) }
                    Reading { label: "Panels moving"; value: win.number(backend.moving, 0) }
                    Reading { objectName: "strikes"; label: "Strikes"; value: win.number(backend.strikes, 0) }

                    RowLayout {
                        Layout.topMargin: 16
                        Layout.fillWidth: true
                        Label {
                            Layout.fillWidth: true
                            text: "Behind the doors"
                            font.bold: true
                            color: Appearance.accent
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
                        model: backend.prizes
                        currentIndex: backend.prizes.indexOf(backend.prize)
                        displayText: win.prizeNames[backend.prize] || ""
                        onActivated: (index) => backend.prize = backend.prizes[index]
                        // Drawn plainly, like the help: the style's own
                        // background leans on a shadow effect that not every
                        // graphics stack draws.
                        popup.background: Rectangle {
                            color: Appearance.window
                            border.color: Appearance.stroke
                            radius: Math.min(4, Appearance.cornerRadius)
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
                        text: "The doors"
                        font.bold: true
                        color: Appearance.accent
                    }

                    SettingSlider {
                        objectName: "panelsSlider"
                        label: "Panels each side"
                        value: backend.panels
                        from: backend.minPanels
                        to: backend.maxPanels
                        stepSize: 1
                        shown: win.number(backend.panels, 0)
                        hint: "↑ ↓ (rehangs the doors shut)"
                        onMoved: (v) => backend.setPanels(Math.round(v))
                    }
                    SettingSlider {
                        label: "Panel weight"
                        value: backend.weight
                        from: 0.3
                        to: 3
                        shown: "%1 lb".arg(win.number(backend.panelMass * win.pounds, 0))
                        hint: "W, Shift+W"
                        onMoved: (v) => backend.setWeight(v)
                    }
                    SettingSlider {
                        label: "Track friction"
                        value: backend.friction
                        from: 0.1
                        to: 5
                        shown: "×%1".arg(win.number(backend.friction, 2))
                        hint: "F, Shift+F"
                        onMoved: (v) => backend.setFriction(v)
                    }
                    SettingSlider {
                        label: "Stagehand's strength"
                        value: backend.strength
                        from: 0.2
                        to: 3
                        shown: "%1 lbf".arg(win.number(220 * backend.strength * win.poundsForce, 0))
                        hint: "S, Shift+S"
                        onMoved: (v) => backend.setStrength(v)
                    }
                    SettingSlider {
                        label: "Bumper bounce"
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
                        text: "%1 × %2 ft panels each side, overlapping %3 in. Press F1 for the keys."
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

    Dialog {
        id: help
        objectName: "help"
        title: "Keyboard Shortcuts"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        standardButtons: Dialog.Close
        onClosed: keys.forceActiveFocus()

        ColumnLayout {
            spacing: 8

            Repeater {
                model: [
                    { keys: "→", action: "Hold to haul the doors open" },
                    { keys: "←", action: "Hold to haul the doors shut" },
                    { keys: "↑ ↓", action: "More or fewer panels each side" },
                    { keys: "W", action: "Heavier panels (Shift: lighter)" },
                    { keys: "F", action: "More track friction (Shift: less)" },
                    { keys: "S", action: "A stronger stagehand (Shift: weaker)" },
                    { keys: "B", action: "Livelier bumpers (Shift: deader)" },
                    { keys: "P", action: "Change what's behind the doors (Shift: back)" },
                    { keys: "R", action: "Shut the doors at once" },
                    { keys: "Space", action: "Pause or resume" },
                    { keys: "T", action: "Slow motion" },
                    { keys: "F1, ?", action: "Show or hide the shortcuts" },
                    { keys: "Alt+F4", action: "Exit" }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24

                    Label {
                        Layout.preferredWidth: 64
                        text: modelData.keys
                        color: Appearance.accent
                        font.bold: true
                    }
                    Label { text: modelData.action }
                }
            }
        }
    }
}

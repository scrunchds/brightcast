import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Window
import "components"

ApplicationWindow {
    id: window
    width: 1440
    height: 900
    visible: true
    title: "Pro Cam Studio"
    color: theme.bgColor
    Material.theme: Material.Dark
    Material.accent: theme.accent

    property bool helpVisible: false
    property bool fullscreenPreview: false

    function trText(s) { translator.language; return translator.t(s) }
    function ptzValue(axis, key, fallback) {
        var axisState = backend.ptzState[axis]
        return axisState && axisState[key] !== undefined ? axisState[key] : fallback
    }

    function setZoomValue(value) {
        backend.setPTZZoom(value)
    }

    function cameraMenuLabel(id, value) {
        if (id === "power_line_frequency")
            return ["Disabled", "50 Hz", "60 Hz"][value] ?? ("Value " + value)
        if (id === "auto_exposure")
            return ["Manual Mode", "Manual Priority", "Aperture Priority", "Auto Exposure"][value] ?? ("Value " + value)
        return "Value " + value
    }


    Shortcut { sequences: ["?"]; context: Qt.ApplicationShortcut; onActivated: helpVisible = !helpVisible }
    Shortcut { sequence: "Q"; context: Qt.ApplicationShortcut; onActivated: recordingGuard.open() }
    Shortcut { sequence: "Space"; context: Qt.ApplicationShortcut; onActivated: backend.recording ? backend.stopRecording() : recordDialog.open() }
    Shortcut { sequences: [StandardKey.Undo]; context: Qt.ApplicationShortcut; onActivated: backend.scenes.undo() }
    Shortcut { sequence: "Ctrl+Shift+Z"; context: Qt.ApplicationShortcut; onActivated: backend.scenes.redo() }
    Shortcut { sequence: "F"; context: Qt.ApplicationShortcut; onActivated: fullscreenPreview = !fullscreenPreview }
    Shortcut { sequence: "1"; context: Qt.ApplicationShortcut; onActivated: backend.switchScene(backend.scenes.sceneIdAt(0)) }
    Shortcut { sequence: "2"; context: Qt.ApplicationShortcut; onActivated: backend.switchScene(backend.scenes.sceneIdAt(1)) }
    Shortcut { sequence: "3"; context: Qt.ApplicationShortcut; onActivated: backend.switchScene(backend.scenes.sceneIdAt(2)) }
    Shortcut { sequence: "4"; context: Qt.ApplicationShortcut; onActivated: backend.switchScene(backend.scenes.sceneIdAt(3)) }
    Shortcut { sequence: "5"; context: Qt.ApplicationShortcut; onActivated: backend.switchScene(backend.scenes.sceneIdAt(4)) }
    Shortcut { sequence: "6"; context: Qt.ApplicationShortcut; onActivated: backend.switchScene(backend.scenes.sceneIdAt(5)) }
    Shortcut { sequence: "7"; context: Qt.ApplicationShortcut; onActivated: backend.switchScene(backend.scenes.sceneIdAt(6)) }
    Shortcut { sequence: "8"; context: Qt.ApplicationShortcut; onActivated: backend.switchScene(backend.scenes.sceneIdAt(7)) }
    Shortcut { sequence: "9"; context: Qt.ApplicationShortcut; onActivated: backend.switchScene(backend.scenes.sceneIdAt(8)) }

    header: ToolBar {
        RowLayout {
            anchors.fill: parent
            Label { text: trText("Pro Cam Studio"); font.pixelSize: 18; font.bold: true; Layout.leftMargin: 12 }
            Label { text: backend.status; elide: Text.ElideRight; color: "#bbbbbb"; Layout.fillWidth: true }
            Button { text: backend.recording ? trText("Stop Recording") : trText("Record"); onClicked: backend.recording ? backend.stopRecording() : recordDialog.open() }
            Button {
                text: backend.screenRecording ? trText("Stop Screen Rec") : trText("Record Screen")
                onClicked: backend.screenRecording ? backend.stopScreenRecording() : backend.startScreenRecording("")
            }
            Button {
                text: backend.virtualCameraActive ? trText("Virtual Cam On") : trText("Virtual Cam")
                checkable: true
                checked: backend.virtualCameraActive
                enabled: backend.virtualCameraAvailable && !backend.privateMode
                onClicked: backend.setVirtualCamera(checked)
            }
            Button { text: backend.streaming ? trText("Stop Stream") : trText("Stream"); onClicked: backend.streaming ? backend.stopStream() : streamDialog.open() }
            Button {
                text: backend.privateMode ? trText("Private Mode On") : trText("Private Mode")
                checkable: true
                checked: backend.privateMode
                onClicked: backend.setPrivateMode(checked)
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 12
        visible: !fullscreenPreview

        Rectangle {
            Layout.preferredWidth: 270
            Layout.fillHeight: true
            radius: theme.radius
            color: Qt.rgba(1,1,1,0.05)
            border.color: Qt.rgba(1,1,1,0.08)
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                Label { text: trText("Scenes"); font.bold: true }
                ListView {
                    id: sceneList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    model: backend.scenes
                    clip: true
                    delegate: SceneItem {
                        width: sceneList.width
                        name: model.name
                        selected: model.id === backend.currentScene
                        onChoose: backend.switchScene(model.id)
                        onRemove: backend.removeScene(model.id)
                    }
                }
                Button { text: trText("Add Scene"); Layout.fillWidth: true; onClicked: backend.addScene(trText("New Scene")) }
                Label { text: trText("Devices"); font.bold: true }
                DeviceComboBox { Layout.fillWidth: true; label: trText("Video"); model: backend.videoDevices; currentText: backend.currentVideoDevice; onActivatedText: backend.currentVideoDevice = activatedText }
                DeviceComboBox { Layout.fillWidth: true; label: trText("Resolution"); model: backend.cameraFormats; currentText: backend.currentFormat; onActivatedText: backend.currentFormat = activatedText }
                DeviceComboBox { Layout.fillWidth: true; label: trText("Audio"); model: backend.audioDevices; currentText: backend.currentAudioDevice; onActivatedText: backend.currentAudioDevice = activatedText }
                Button { text: trText("Start Preview"); Layout.fillWidth: true; onClicked: backend.startPreview() }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: theme.radius
            color: "black"
            clip: true
            Image {
                id: preview
                anchors.fill: parent
                source: backend.previewFrame
                cache: false
                fillMode: Image.PreserveAspectFit
            }
            AITrackingOverlay { anchors.fill: parent; result: backend.trackingResult; sourceSize: Qt.size(preview.paintedWidth, preview.paintedHeight) }
            MouseArea {
                anchors.fill: parent
                visible: backend.focusArea !== "off"
                cursorShape: backend.focusArea === "custom" ? Qt.CrossHackCursor : Qt.ArrowCursor
                onClicked: {
                    if (backend.focusArea !== "custom")
                        return
                    // Map the click inside the aspect-fit image back to
                    // normalized frame coordinates before handing it off.
                    var ox = (parent.width - preview.paintedWidth) / 2
                    var oy = (parent.height - preview.paintedHeight) / 2
                    var nx = (mouse.x - ox) / preview.paintedWidth
                    var ny = (mouse.y - oy) / preview.paintedHeight
                    if (nx < 0 || nx > 1 || ny < 0 || ny > 1)
                        return
                    backend.setFocusPoint(nx, ny)
                }
            }
        }

        Rectangle {
            Layout.preferredWidth: 330
            Layout.fillHeight: true
            radius: theme.radius
            color: Qt.rgba(1,1,1,0.05)
            border.color: Qt.rgba(1,1,1,0.08)
            Flickable {
                anchors.fill: parent
                contentHeight: controls.implicitHeight + 24
                clip: true
                ColumnLayout {
                    id: controls
                    width: parent.width - 24
                    x: 12
                    y: 12
                    spacing: 12
                    Label { text: trText("AI Tracking"); font.bold: true }
                    ComboBox {
                        id: aiMode
                        objectName: "aiMode"
                        Layout.fillWidth: true
                        model: [trText("Off"), trText("Face Auto-Frame"), trText("Body Auto-Frame"), trText("Gesture Control")]
                        currentIndex: backend.aiTrackingMode
                        onActivated: backend.setAITracking(currentIndex)
                    }
                    Label {
                        text: backend.aiTrackingMode === 3
                              ? (backend.gestureTrackingActive ? trText("Gesture tracking active") : trText("Gesture tracking paused"))
                              : trText("Open-palm gesture toggles tracking in Gesture Control mode")
                        color: "#bbbbbb"
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                    Label {
                        text: backend.privateMode ? trText("Private mode is blocking camera and microphone") : trText("Private mode releases camera and microphone instantly")
                        color: backend.privateMode ? theme.accent : "#bbbbbb"
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                    Label {
                        text: backend.cameraDevice.nativeAvailable
                              ? trText("Native camera control: tracking, privacy, and gesture handled by the camera hardware")
                              : trText("Using software tracking (no native camera control detected)")
                        color: backend.cameraDevice.nativeAvailable ? "#bbbbbb" : theme.accent
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                    Label { text: trText("PTZ Controls"); font.bold: true }
                    Label {
                        text: backend.ptzState.available ? trText("Pan, tilt, and zoom are available for this camera") : trText("This camera does not expose PTZ controls")
                        color: backend.ptzState.available ? "#bbbbbb" : theme.accent
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                    GridLayout {
                        columns: 3
                        Layout.fillWidth: true
                        enabled: backend.ptzState.available && !backend.privateMode
                        Item { Layout.fillWidth: true }
                        Button { text: "↑"; Layout.fillWidth: true; onClicked: backend.adjustPTZ(0, ptzValue("tilt", "step", 3600) * 10, 0) }
                        Item { Layout.fillWidth: true }
                        Button { text: "←"; Layout.fillWidth: true; onClicked: backend.adjustPTZ(-ptzValue("pan", "step", 3600) * 10, 0, 0) }
                        Button { text: trText("Reset"); Layout.fillWidth: true; onClicked: backend.resetPTZ() }
                        Button { text: "→"; Layout.fillWidth: true; onClicked: backend.adjustPTZ(ptzValue("pan", "step", 3600) * 10, 0, 0) }
                        Item { Layout.fillWidth: true }
                        Button { text: "↓"; Layout.fillWidth: true; onClicked: backend.adjustPTZ(0, -ptzValue("tilt", "step", 3600) * 10, 0) }
                        Item { Layout.fillWidth: true }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        enabled: backend.ptzState.available && backend.ptzState.zoom && !backend.privateMode
                        Button {
                            text: trText("Zoom Out")
                            Layout.fillWidth: true
                            enabled: ptzValue("zoom", "value", 0) > ptzValue("zoom", "min", 0)
                            onClicked: backend.adjustPTZ(0, 0, -Math.max(1, ptzValue("zoom", "step", 1) * 5))
                        }
                        Button {
                            text: trText("Zoom In")
                            Layout.fillWidth: true
                            enabled: ptzValue("zoom", "value", 0) < ptzValue("zoom", "max", 0)
                            onClicked: backend.adjustPTZ(0, 0, Math.max(1, ptzValue("zoom", "step", 1) * 5))
                        }
                    }
                    Slider {
                        id: ptzZoomSlider
                        Layout.fillWidth: true
                        enabled: backend.ptzState.available && backend.ptzState.zoom && !backend.privateMode
                        from: ptzValue("zoom", "min", 0)
                        to: ptzValue("zoom", "max", 0)
                        stepSize: ptzValue("zoom", "step", 1)
                        value: ptzValue("zoom", "value", from)
                        live: false
                        onMoved: setZoomValue(Math.round(value))
                    }
                    Label {
                        text: backend.ptzState.zoom ? trText("Zoom") + ": " + ptzValue("zoom", "value", 0) + " / " + ptzValue("zoom", "max", 0) : trText("Zoom not available")
                        color: "#bbbbbb"
                        Layout.fillWidth: true
                    }
                    Label {
                        text: backend.zoomWarning
                        visible: backend.zoomWarning.length > 0
                        color: theme.accent
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                    Label { text: trText("Digital Zoom"); font.bold: true }
                    Slider {
                        Layout.fillWidth: true
                        from: 1.0
                        to: 1.5
                        stepSize: 0.05
                        value: backend.digitalZoom
                        live: false
                        onMoved: backend.setDigitalZoom(value)
                    }
                    Label { text: backend.digitalZoom.toFixed(2) + "×"; color: "#bbbbbb" }
                    RowLayout {
                        Layout.fillWidth: true
                        TextField { id: ptzPresetName; Layout.fillWidth: true; placeholderText: trText("Preset name") }
                        Button { text: trText("Save Preset"); enabled: backend.ptzState.available; onClicked: { backend.savePtzPreset(ptzPresetName.text); ptzPresetName.text = "" } }
                    }
                    Repeater {
                        model: backend.ptzPresets
                        RowLayout {
                            width: parent ? parent.width : 300
                            Button { text: modelData.name; Layout.fillWidth: true; onClicked: backend.recallPtzPreset(index) }
                            Button { text: trText("Remove"); onClicked: backend.removePtzPreset(index) }
                        }
                    }
                    Label { text: trText("Camera Controls"); font.bold: true }
                    Label {
                        text: backend.cameraControls.length > 0 ? trText("These settings drive the camera hardware directly") : trText("No camera controls exposed")
                        color: "#bbbbbb"
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                    Button { text: trText("Reset Camera Controls"); Layout.fillWidth: true; enabled: backend.cameraControls.length > 0 && !backend.privateMode; onClicked: backend.resetCameraControls() }
                    Repeater {
                        model: backend.cameraControls
                        delegate: ColumnLayout {
                            required property var modelData
                            readonly property var ctl: modelData
                            Layout.fillWidth: true
                            spacing: 2
                            Label {
                                text: (ctl.active ? "" : "○ ") + ctl.id + ": " + ctl.value
                                color: ctl.active ? "#bbbbbb" : "#666666"
                                font.pixelSize: 12
                            }
                            Slider {
                                visible: ctl.type === "int" && ctl.max > ctl.min
                                Layout.fillWidth: true
                                enabled: ctl.active && !backend.privateMode
                                from: ctl.min
                                to: ctl.max
                                stepSize: ctl.step
                                value: ctl.value
                                live: false
                                onMoved: backend.setCameraControl(ctl.id, Math.round(value))
                            }
                            CheckBox {
                                visible: ctl.type === "bool"
                                enabled: !backend.privateMode
                                checked: ctl.value === 1
                                text: trText("Enable")
                                onToggled: backend.setCameraControl(ctl.id, checked ? 1 : 0)
                            }
                            ComboBox {
                                visible: ctl.type === "menu" && ctl.max > ctl.min
                                Layout.fillWidth: true
                                enabled: ctl.active && !backend.privateMode
                                model: {
                                    var labels = []
                                    for (var v = ctl.min; v <= ctl.max; ++v)
                                        labels.push(cameraMenuLabel(ctl.id, v))
                                    return labels
                                }
                                currentIndex: Math.max(0, ctl.value - ctl.min)
                                onActivated: backend.setCameraControl(ctl.id, ctl.min + index)
                            }
                        }
                    }
                    Label { text: trText("Virtual Camera"); font.bold: true }
                    Label {
                        text: backend.virtualCameraAvailable ? trText("Feed the processed preview to the loopback device") : trText("v4l2loopback device not found")
                        color: "#bbbbbb"
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                    Button {
                        text: backend.virtualCameraActive ? trText("Stop Virtual Camera") : trText("Start Virtual Camera")
                        Layout.fillWidth: true
                        enabled: backend.virtualCameraAvailable && !backend.privateMode
                        onClicked: backend.setVirtualCamera(!backend.virtualCameraActive)
                    }
                    ComboBox {
                        Layout.fillWidth: true
                        model: ["1280x720", "1920x1080", "640x480", "960x540"]
                        currentIndex: ["1280x720", "1920x1080", "640x480", "960x540"].indexOf(backend.virtualCameraSize) >= 0 ? ["1280x720", "1920x1080", "640x480", "960x540"].indexOf(backend.virtualCameraSize) : 0
                        onActivated: backend.virtualCameraSize = currentText
                    }
                    Label { text: trText("Mic Processing"); font.bold: true }
                    Label {
                        text: trText("Applies to streaming audio")
                        color: "#bbbbbb"
                        font.pixelSize: 12
                    }
                    ComboBox {
                        Layout.fillWidth: true
                        textRole: "label"
                        valueRole: "value"
                        model: [
                            { label: trText("Original"), value: "original" },
                            { label: trText("Noise Cancel"), value: "noise-cancel" },
                            { label: trText("Voice Live"), value: "voice-live" }
                        ]
                        currentIndex: backend.micMode === "noise-cancel" ? 1 : backend.micMode === "voice-live" ? 2 : 0
                        onActivated: backend.micMode = currentValue
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        CheckBox { text: trText("Mute"); checked: backend.audioMuted; onToggled: backend.audioMuted = checked }
                        Slider {
                            Layout.fillWidth: true
                            from: 0.0; to: 1.0; value: backend.audioVolume
                            onMoved: backend.audioVolume = value
                            enabled: !backend.audioMuted
                        }
                    }
                    Label { text: trText("Focus Area"); font.bold: true }
                    RowLayout {
                        Layout.fillWidth: true
                        Repeater {
                            model: [
                                { label: trText("Off"), value: "off" },
                                { label: trText("Center"), value: "center" },
                                { label: trText("Custom"), value: "custom" }
                            ]
                            delegate: Button {
                                required property var modelData
                                text: modelData.label
                                checkable: true
                                checked: backend.focusArea === modelData.value
                                Layout.fillWidth: true
                                onClicked: backend.setFocusArea(modelData.value)
                            }
                        }
                    }
                    Label {
                        text: backend.focusArea === "custom" ? trText("Click the preview to set the focus region") : trText("Crops and re-centers the frame")
                        color: "#bbbbbb"
                        wrapMode: Text.Wrap
                        font.pixelSize: 12
                        Layout.fillWidth: true
                    }
                    Label { text: trText("Beauty / Skin Smoothing"); font.bold: true }
                    FilterControl { Layout.fillWidth: true; title: trText("Smooth"); from: 0.0; to: 1.0; value: 0.0; onChanged: backend.setFilter("smooth", {"amount": value}) }
                    FilterControl { Layout.fillWidth: true; title: trText("Whiteboard"); from: 0.0; to: 1.0; value: 0.0; onChanged: backend.setFilter("whiteboard", {"amount": value}) }
                    Label { text: trText("Watermark"); font.bold: true }
                    property string watermarkPath: ""
                    RowLayout {
                        Layout.fillWidth: true
                        Button {
                            text: trText("Import Logo")
                            onClicked: {
                                const p = filePicker.openFile(trText("Import Logo"), ["image/png", "image/jpeg", "application/octet-stream"])
                                if (p) {
                                    watermarkPath = p
                                    backend.setFilter("watermark", {"path": p, "corner": ["bottom-right", "bottom-left", "top-right", "top-left"][watermarkCorner.currentIndex]})
                                }
                            }
                        }
                        ComboBox {
                            id: watermarkCorner
                            model: [trText("Bottom right"), trText("Bottom left"), trText("Top right"), trText("Top left")]
                            onActivated: if (watermarkPath)
                                backend.setFilter("watermark", {"path": watermarkPath, "corner": ["bottom-right", "bottom-left", "top-right", "top-left"][currentIndex]})
                        }
                    }
                    FilterControl { Layout.fillWidth: true; title: trText("Brightness"); from: -80; to: 80; value: 0; onChanged: backend.setFilter("brightness", {"amount": value}) }
                    FilterControl { Layout.fillWidth: true; title: trText("Contrast"); from: 0.2; to: 2.0; value: 1.0; onChanged: backend.setFilter("contrast", {"amount": value}) }
                    FilterControl { Layout.fillWidth: true; title: trText("Saturation"); from: 0.0; to: 2.0; value: 1.0; onChanged: backend.setFilter("saturation", {"amount": value}) }
                    Button { text: trText("Import LUT"); Layout.fillWidth: true; onClicked: backend.setLUT(filePicker.openFile(trText("Import LUT"), ["application/octet-stream"])) }
                    Label { text: trText("Recording"); font.bold: true }
                    Button { text: trText("Recording Settings"); Layout.fillWidth: true; onClicked: recordDialog.open() }
                    Label { text: trText("Streaming"); font.bold: true }
                    Button { text: trText("Stream Settings"); Layout.fillWidth: true; onClicked: streamDialog.open() }
                    Button { text: trText("Settings"); Layout.fillWidth: true; onClicked: settingsDialog.open() }
                }
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        visible: fullscreenPreview
        color: "black"
        Image { anchors.fill: parent; source: backend.previewFrame; cache: false; fillMode: Image.PreserveAspectFit }
        AITrackingOverlay { anchors.fill: parent; result: backend.trackingResult }
        Button { anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 12; text: trText("Exit Fullscreen"); onClicked: fullscreenPreview = false }
    }

    HelpOverlay { visible: helpVisible; anchors.fill: parent; onClose: helpVisible = false }
    StreamDialog { id: streamDialog }
    RecordDialog { id: recordDialog }
    SettingsDialog { id: settingsDialog }

    Dialog {
        id: recordingGuard
        title: trText("Quit Pro Cam Studio?")
        modal: true
        standardButtons: Dialog.Yes | Dialog.No
        Label { text: backend.recording ? trText("Recording is active. Stop and quit?") : trText("Quit Pro Cam Studio?") }
        onAccepted: Qt.quit()
    }
}

# Pro Cam Studio — User Manual

## Overview

Pro Cam Studio is a webcam studio for Omarchy with multi-device capture, scene switching, filters, recording, streaming, and local AI tracking. This manual walks through each feature and how to use it.

## Launching

From the source tree:

```sh
./bin/build
./build/procamstudio open
```

From an installed package, use the `procamstudio` desktop entry (Super+Space → "Pro Cam Studio").

## Main Window

The main window is split into three sections:

- **Left** — device pickers and scene list.
- **Center** — live preview with optional tracking overlay.
- **Right** — filters, LUT, PTZ controls, AI tracking, and record/stream controls.

## Devices

1. Open the **Video** combo box to select from `/dev/video*` inputs. Cameras with pan/tilt/zoom controls are labeled `(PTZ camera)`.
2. Open the **Audio** combo box to select from PulseAudio/PipeWire inputs.
3. Selecting a device applies it immediately and refreshes the PTZ and camera control panels.

## Scenes

1. Click **Add Scene** to create a new scene.
2. Double-click a scene name to rename it.
3. Select a scene to apply its video source, audio source, filters, LUT, and transform.
4. Use `1`–`9` to switch scenes without the mouse.
5. `Ctrl+Z` / `Ctrl+Shift+Z` undo and redo scene edits.

## Filters and LUTs

1. Choose a filter in the right panel — brightness, contrast, saturation, sharpen, blur, chroma key, or LUT.
2. Adjust its parameters (sliders, color pickers) — the preview updates live.
3. Load a `.cube` LUT file with the LUT picker. Use the portal file picker to save/export scenes and recordings.

## Recording

1. Press `Space` to start/stop recording, or use the **Record** button.
2. The recording guard (`Q` shortcut) stops recording before quitting.
3. Output defaults to `procamstudio-recording.mp4` in the current directory; change it in the **Record** dialog.
4. Configure codec (H.264), quality, and resolution in the same dialog.

## Streaming

1. Open the **Stream** dialog.
2. Choose a preset (Twitch, YouTube, or Custom) and enter the RTMP URL and key.
3. Set bitrate and resolution.
4. Press **Start Stream** to push the stream through `FFmpeg`. Press **Stop Stream** to end it.

## PTZ Controls

For cameras with pan/tilt/zoom controls:

1. Use the **Pan/Tilt/Zoom** sliders or arrow buttons.
2. Use **Reset** to restore the camera's defaults.
3. **Save Preset** stores the current pan/tilt/zoom and digital zoom; **Load Preset** restores it.
4. Digital zoom (up to 1.5x) is applied automatically when hardware zoom is unavailable at the current resolution — a warning label tells you which is active.

## Native Camera Control (EMEET PIXY)

When an EMEET PIXY camera (USB ID `328f:00c0`) is connected and its HID node is accessible:

1. Tracking, privacy, gesture, and audio DSP modes are controlled by the camera hardware rather than the software tracker.
2. The status label shows "Native camera control: tracking, privacy, and gesture handled by the camera hardware".
3. PTZ presets, flip, focus metering, and jog/vector movement are available through the native control panel.
4. Grant the HID node access with `TAG+="uaccess"` in a udev rule if the camera is not detected.

## AI Tracking

1. Choose a mode in the **AI Tracking** panel — Off, Face, Body, or Gesture.
2. Configure confidence threshold and smoothing.
3. The tracking overlay draws a bounding box and landmarks on the preview.
4. Gesture mode supports an open-palm toggle to pause/resume tracking.
5. Models are loaded from `~/.local/share/procamstudio/models/` (`face.onnx`, `pose.onnx`, `gesture.onnx`). Place the files there and restart the app to pick them up.

## Screenshots

Press **Capture** in the right panel to save the current preview frame as a PNG.

## CLI

All CLI commands can be run headlessly (`QT_QPA_PLATFORM=offscreen` is set automatically):

```sh
procamstudio check --json
procamstudio record --output out.mp4 --duration 5 --json
procamstudio stream --url rtmp://localhost/live --key test --json
procamstudio render --input in.mp4 --output out.mp4 --json
procamstudio skill install --json
```

## Troubleshooting

- **No camera listed** — check `v4l2-ctl --list-devices` and make sure the camera is not in use by another process.
- **PTZ controls unavailable** — the camera must expose `pan_absolute`, `tilt_absolute`, or `zoom_absolute` V4L2 controls.
- **Hardware zoom unavailable** — the camera does not crop at the current resolution; digital zoom is applied instead.
- **Native camera control not detected** — the PIXY HID node needs `uaccess` permission; check `/dev/hidraw*` and the udev rule.
- **AI models not loading** — place `face.onnx`, `pose.onnx`, and `gesture.onnx` in `~/.local/share/procamstudio/models/` and restart.

## License

See `LICENSE` and the README's License section for usage terms.

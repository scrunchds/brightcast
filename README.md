# Pro Cam Studio

Pro Cam Studio is a hardware-agnostic webcam studio for Omarchy: multi-device preview, scenes, filters, recording, RTMP streaming, screenshots, Omarchy theme integration, and local subject tracking overlays.

## Features

- **Multi-device capture** — enumerate video inputs (`/dev/video*`) and audio inputs (PulseAudio/PipeWire) and switch between them at runtime.
- **Scene system** — create, rename, and reorder scenes; each scene stores a video source, audio source, filters, LUT, and transform.
- **Filters and LUTs** — brightness, contrast, saturation, sharpen, blur, chroma key, and color LUTs, all applied live on the preview.
- **Recording** — save to MP4 (H.264) via `QMediaRecorder` with configurable quality and resolution.
- **Streaming** — push an RTMP stream to any endpoint (Twitch, YouTube, custom) using `FFmpeg` underneath.
- **PTZ controls** — drive pan/tilt/zoom on motorized cameras via standard V4L2 (`v4l2-ctl`), with hardware zoom fallback and digital zoom.
- **Native camera control** — for EMEET PIXY (USB ID `328f:00c0`), the camera's own tracking, privacy, gesture, and audio DSP controls are exposed directly over HID (see `docs/pixy-protocol-notes.md`).
- **AI tracking** — local subject tracking with configurable modes (Off, Face, Body, Gesture) using `.onnx` models loaded from the runtime model directory.
- **Screenshots** — capture the current preview frame to PNG.
- **Omarchy theme integration** — reads `~/.local/state/omarchy/current/theme/colors.toml` and `hyprctl decoration:rounding` to match the desktop accent color and corner radius.
- **CLI** — `procamstudio check`, `record`, `stream`, `render`, and `skill install` are all drivable headlessly with `--json` output.

## Build

```sh
./bin/build
./build/procamstudio open
```

## Test

```sh
./bin/test
./build/procamstudio check --json
```

## Shortcuts

| Key | Action |
|---|---|
| `?` | Toggle help |
| `Q` | Quit, with recording guard |
| `Space` | Start/stop recording |
| `Ctrl+Z` / `Ctrl+Shift+Z` | Undo / redo scene edits |
| `1`–`9` | Switch scenes |
| `F` | Fullscreen preview |

## CLI

```sh
procamstudio check --json
procamstudio record --output out.mp4 --duration 5 --json
procamstudio stream --url rtmp://localhost/live --key test --json
procamstudio render --input in.mp4 --output out.mp4 --json
procamstudio skill install --json
```

## Packaging

```sh
./bin/install
```

## Architecture

- `src/` — Qt6 C++ core: backend, theme, scene, filter, PTZ, PIXY HID, AI tracker, portal file picker.
- `src/components/` — QML UI components.
- `src/i18n/` — English and Danish translation JSON.
- `docs/` — project documentation, including the PIXY protocol notes.
- `tests/` — Qt Test suite.
- `pkgbuild/` — Arch Linux PKGBUILD and desktop entry.

## Contributing

Contributions are welcome under the terms of the license. Please open an issue before large changes.

## License

Pro Cam Studio is source-available under the Pro Cam Studio License (see `LICENSE`):

- **Personal / non-commercial use** (private, educational, non-profit): free to use, modify, and redistribute with the license intact.
- **Commercial use** of any kind — company use, monetized content, products/services, paid or bundled redistribution — **requires a separate written agreement with the developer** before use. Contact: `KingdomProgram@proton.me`.

Third-party components (Qt, FFmpeg, wf-recorder) remain under their own licenses.

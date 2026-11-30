# Pro Cam Studio

Pro Cam Studio is a hardware-agnostic webcam studio for Omarchy: multi-device preview, scenes, filters, recording, RTMP streaming, screenshots, Omarchy theme integration, and local subject tracking overlays.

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

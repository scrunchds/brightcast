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

## License

Pro Cam Studio is source-available under the Pro Cam Studio License (see `LICENSE`):

- **Personal / non-commercial use** (private, educational, non-profit): free to use, modify, and redistribute with the license intact.
- **Commercial use** of any kind — company use, monetized content, products/services, paid or bundled redistribution — **requires a separate written agreement with the developer** before use. Contact: `KingdomProgram@proton.me`.

Third-party components (Qt, FFmpeg, wf-recorder) remain under their own licenses.

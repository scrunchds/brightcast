# PIXY camera control notes

Notes on the control surfaces of the EMEET PIXY camera (USB ID `328f:00c0`)
as observed on Linux. This file is an original summary written for Pro Cam
Studio; it contains only uncompiled protocol facts and our own observations.

## Attribution

The protocol facts summarized here were discovered and published by
independent community research projects. Pro Cam Studio implements its own
driver code against the protocol facts these projects documented; none of
their source code, documentation text, or binary material is included in
this repository.

- **rm1138** — public gist documenting the first decoded HID command set
  (tracking, privacy, gesture, audio mode) via UVC + HID split.
  https://gist.github.com/rm1138/ef132c3a39f3c1effabf6354e2eca965
- **Romonaga/PixyPilot** — Linux control panel; most complete public
  command catalog including PTZ presets, flip, focus metering, jog/vector
  movement. Repository has no open-source license; we cite its findings
  but do not redistribute its text or code.
  https://github.com/Romonaga/PixyPilot
- **RoseWaveStudio/PixyBar** — macOS menu-bar controller; documented
  degree-based PTZ motor commands and target-tracking modes.
  https://github.com/RoseWaveStudio/PixyBar
- **LarsArtmann/emeet-pixyd** — independent confirmation of the core
  tracking/privacy, gesture, and audio command families.
  https://github.com/LarsArtmann/emeet-pixyd
- **nick0413/Emeet_pixy_for_linux** — independent confirmation of the
  UVC/HID split.
  https://github.com/nick0413/Emeet_pixy_for_linux

If you are one of the authors above and want a change to how you are
credited, contact us at `KingdomProgram@proton.me`.

## What we found

Two control surfaces:

1. **UVC (standard)** — pan/tilt/zoom, focus, image adjustments, power-line
   (anti-flicker) frequency, and resolution changes all work through the
   standard kernel driver; no vendor protocol required.
2. **HID (proprietary)** — 32-byte reports, report ID `0x09`, framing
   `09 GG AA BB CC LL 00 LL ...` (group byte, command bytes, payload
   length repeated twice, then payload). Some responses set high bits in
   the group byte; mask with `0x1f` before matching.

Confirmed HID command groups (values in our own words):

- **Group 0x01** — tracking / privacy: `00` standard, `01` tracking,
  `02` privacy. Readback value `03` has been observed but is not reliably
  decoded; we treat it as unknown.
- **Group 0x02** — auto-privacy delay as a 32-bit little-endian seconds
  value. The automatic trigger condition is not confirmed; we do not
  expose it as a working feature.
- **Group 0x03** — PTZ preset slots 1–3 (save/load/query) and
  degree-based pan/tilt motor commands as little-endian float32.
- **Group 0x04** — gesture control on/off; flip toggles (horizontal,
  vertical, auto-rotate); focus/metering modes (center, face, selected
  area with X/Y coordinates in `00..7f`).
- **Group 0x05** — audio DSP mode: `01` noise-cancel, `02` live,
  `03` original.
- **Group 0x63** — PTZ jog and vector movement as little-endian float32
  deltas; a zero vector releases the motors.

A config report is followed by a separate commit report with a ~200 ms
gap for some groups. Reads and writes must be serialized: concurrent
hidraw requests can steal each other's responses.

## Known limitations

- The camera's second lens is metadata-only on Linux; not capturable.
- Hardware zoom silently does nothing at some resolutions (the driver
  accepts the write but the sensor does not crop); Pro Cam Studio falls
  back to digital zoom there.
- Native camera-side tracking visibly follows only while the video
  stream is open by some client.
- Full-body target-tracking mode is not confirmed on the Linux path.

## udev note

Grant the active local seat access to the PIXY HID node with
`TAG+="uaccess"`; do not rely on a `GROUP=` assignment, which depends on
distro-specific groups that may not exist.

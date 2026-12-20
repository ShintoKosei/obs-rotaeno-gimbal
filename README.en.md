# RotaGimbal

Real-time rotation stabilization and live blurred background filter for Rotaeno gameplay in OBS Studio.

[简体中文](README.md) · **English**

![RotaGimbal in OBS Studio](docs/preview.jpg)

RotaGimbal (`obs-rotaeno-gimbal`) reads the four Stream Encoding V2 corner markers directly from an OBS video source, counter-rotates the gameplay foreground on the GPU, renders a non-rotating blurred backdrop in canvas space, and supports both tablet and phone aspect ratios.

## Installation

Download a Windows x64 package from [**Releases**](../../releases). Builds target OBS Studio 33 (Direct3D 11, SDR) and are tested on OBS 33.0.3.

- **`RotaGimbal-*-Win64-Setup.exe`** — Standard installer. Close OBS before running; can be removed from Windows *Installed apps*.
- **`RotaGimbal-*-Win64.zip`** — Portable archive. Close OBS and copy the `obs-rotaeno-gimbal` folder into `%ProgramData%\obs-studio\plugins\` (standard install) or `plugins\` inside your portable OBS directory.
- **`RotaGimbal-*-source.zip`** — Source archive with tests and packaging scripts for the matching tag.

To upgrade from an earlier RotaGimbal release, close OBS and overwrite the existing plugin files. Existing filter settings are preserved. SHA-256 checksums are attached to each release (the installer executable is unsigned).

## Quick Start

1. In Rotaeno, enable **Streaming Mode** and turn on **Use Stream Encoding V2** ([official streaming guide](https://www.rotaeno.com/streaming)).
2. Capture the full landscape device screen with all four corners visible (for example, streaming over USB from Moblin into a Mobcam source).
3. Right-click the video source in OBS, open **Filters → Effect Filters**, and add **RotaGimbal**. Select the source in the main preview and press **Ctrl+F** to fit it to the canvas.

| Capture layout | Device type | Device bounds |
| --- | --- | --- |
| Native tablet (e.g. 1920 × 1440) | Tablet | Full input; optionally trim in-game top/bottom bars after marker decoding |
| Native phone (e.g. 2532 × 1170, 1920 × 1080) | Phone | Full input, keeping the landscape aspect ratio |
| Device centered inside a 16:9 frame | Tablet or Phone | Use *Detect black bars*, or pick *Fit by device resolution* and enter native dimensions |
| Off-center capture | Tablet or Phone | Crop external bars manually while keeping all four device corners |

*Auto* determines tablet vs. phone from the active screen aspect ratio; select *Tablet* manually for widescreen tablets if needed. If rotation tracking looks unstable, enable **Inspect markers** briefly to confirm the corner swatches change colors as you tilt the device, then turn it off before going live.

## Development

[Build & packaging](BUILD.md) · [Testing notes](TESTING.md) · [Changelog](CHANGELOG.md)

## Related Projects & Acknowledgments

Released under [GPL-3.0-or-later](LICENSE).

- [linnaea/obs-rotaeno-stablizer](https://github.com/linnaea/obs-rotaeno-stablizer) — Earlier Lua-based OBS stabilization filter for Rotaeno
- [paoda/rota-stabilizer](https://github.com/paoda/rota-stabilizer) — Desktop stabilizer whose backdrop and ring layout inspired RotaGimbal's visual styling
- [Rotaeno streaming guide](https://www.rotaeno.com/streaming) — Stream Encoding V2 corner-marker specification
- [Moblin](https://github.com/eerimoq/moblin) & [Mobcam](https://github.com/eerimoq/mobcam) — USB screen capture and OBS input for iOS / iPadOS

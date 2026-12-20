# N57 Monitor

Live engine monitor for the BMW E90 with the N57 3.0 diesel (245 hp) and a CIC HIGH head unit
(QNX 6.3, SH4). It runs as a native plugin of [CFW](https://github.com/josemalm32/cic-plugin-framework),
reads the DDE over the CIC's own diagnosis service and draws six pages on the iDrive screen.
No phone, laptop or cable is needed while driving.

<p align="center">
  <img src="docs/images/drive-1280.png" width="49%" alt="Drive page: RPM and boost gauges, estimated power and torque">
  <img src="docs/images/engine-1280.png" width="49%" alt="Engine page: manifold pressure, rail, air mass, injection and cylinder corrections">
  <img src="docs/images/dpf-active-1280.png" width="49%" alt="DPF page during an active regeneration">
  <img src="docs/images/charts-1280.png" width="49%" alt="Charts page: RPM, relative boost and oil temperature over a 5 minute window">
  <img src="docs/images/diagnosis-1280.png" width="49%" alt="Diagnosis page: read faults">
  <img src="docs/images/settings-1280.png" width="49%" alt="Settings page: units, CSV log, personal limits">
</p>

*Host renders of the real LVGL UI at 1280x480 with simulated DEMO data. They are not car readings.*

## Status (0.3.10)

| Area | State |
|---|---|
| UI, model, IPC, profile parser, CSV log | Implemented. Host tests and renders pass |
| SH4 build and package | Implemented. ELF and package checks pass |
| Transport: MOIP 06/F7, KWP2000 to the DDE | Identification (`1A 80`) answered in the car, 2026-12-20 |
| Live values (`2C 10`), fault list and detail | Implemented and checked against EdiabasLib on the PC. **Not yet read in the car** |
| Spanish and English UI | Implemented. Follows the CIC language. Live language switch **not yet tested in the car** |
| Stability, PDC/MENU focus hand-over | **Not yet tested in the car** |

A passing build, host test or emulation is never evidence of behaviour in the E90. See
[validation](docs/validation.md) for the full list.

## Using it in the CIC

1. Install the plugin from **Settings > CFW > Install and manage apps** (CFW 0.8.8 or later, framework ABI 4).
2. Open **Vehicle information > N57 Monitor**.
3. Turn the iDrive knob to change page. On the Diagnosis page the knob selects and scrolls; push
   left or right to leave that page.
4. On Diagnosis press **Read faults**, pick a code and press (or Back) to close the detail.
5. Leave with Back or Menu. The overlay is released and the native screen is restored.

The language follows RHMI model 238 (`mmi.language`): value 4 selects Spanish, anything else
English. Fault texts without a translation keep the original German from the PRG.

## What it needs

| Item | Notes |
|---|---|
| CFW | Framework ABI 4, key input, focus, logging and the graphics provider. 0.8.8 recommended |
| Engine ECU profile | A verified `dde.profile` in the plugin's data directory. Without it no engine value is read |
| Car | E90 N57 with DDE `D73N57B0`. Other variants need their own profile |

The generic ZIP ships **without** a profile and without the fault catalog. The private ZIP adds
`dde.profile` with the observed identity and the compiled fault tables for `D73N57B0`; do not
publish it. A valid profile in the data directory has priority over the one inside the app.
See [diagnosis](docs/diagnosis.md).

## How it works

<p align="center"><img src="docs/images/architecture.svg" width="90%" alt="Process diagram: HmiMain module, renderer, collector, MOIP service, DDE"></p>

The HMI module only supervises. A **collector** process owns the diagnosis session, a **renderer**
process owns LVGL and the overlay, and a tiny **restore** helper recovers the overlay if the
renderer dies. Details in [architecture](docs/architecture.md).

The DDE is reached through the CIC's MOIP service as diagnosis model `06/F7`; the JBE gateway forwards
that tester to PT-CAN. Reads use KWP2000: identification `1A 80`, live values `2C 10`, fault list
`18 02 FF FF`, fault detail `17`. Nothing that writes, clears or codes is ever sent.

## Documentation

| Document | Content |
|---|---|
| [Architecture](docs/architecture.md) | Processes, IPC protocol, lifecycle, scheduling, recovery |
| [Diagnosis](docs/diagnosis.md) | MOIP route, KWP jobs, profile format, generating a profile, DTC handling |
| [Building](docs/building.md) | Host tests, SH4 build, packages, verification |
| [Validation](docs/validation.md) | What was proven where, and what is still pending in the car |
| [Changelog](docs/CHANGELOG.md) | Versions 0.2 to 0.3.10 |

## Build and test

```powershell
$env:CFW_SDK_DIR = (Resolve-Path ../cic-plugin-framework/out/sdk).Path
python -m unittest discover -s tests
python tools/build.py --host-test
python tools/build.py --sh4
python tools/verify_package.py out/n57-monitor-0.3.10-cfw.zip
```

More options (private package, static LVGL source) in [building](docs/building.md). The build never
deploys to a USB stick or the car.

## Rules

This repository follows [AGENTS.md](AGENTS.md): CFW is a hard dependency and is not modified from
here, no firmware, PRG, keys or personal data go into Git, and no diagnostic request is sent without
an explicit read-only profile.

## License

The original software is available under the [PolyForm Noncommercial License 1.0.0](LICENSE.md).
You may use, modify and share it for noncommercial purposes under those terms.
For commercial use, including sales, paid installations and bundling with a paid product
or service, contact [josemalm32](https://github.com/josemalm32) for a separate license.

See [NOTICE.md](NOTICE.md) for the required attribution and third-party terms.

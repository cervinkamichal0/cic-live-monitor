# BMW CIC Live Monitor

**Live engine data on the original BMW CIC HIGH screen.** RPM, boost, power, temperatures, rail
pressure, DPF state, ignition and lambda, read straight from the engine ECU and shown full screen,
driven with the iDrive controller. No cable, no laptop, no adapter.

Runs as a [CFW](https://github.com/josemalm32/cic-plugin-framework) app on BMW E and F series cars with CIC HIGH.

![Driving page, gauges layout](docs/images/drive-gauges.png)

## Highlights

- **85 built-in engine profiles** for E and F series: diesel N47, N57, M57, B37/B47 and petrol N54, N55,
  N20, N63, S55, S63 and more. The ECU is identified automatically and the matching profile is loaded.
- **Four Driving layouts**: analogue gauges, digital with shift lights, level bars and a minimal view.
- **Lean rendering**: only what changes is redrawn, needles glide between samples.
- **Diesel and petrol pages**: DPF soot, ash and regeneration on diesels; ignition advance, lambda,
  throttle, wastegate and low-pressure fuel on petrol engines.
- **Charts** of any three signals over five minutes.
- **Fault codes** of the engine ECU with readable descriptions.
- **Personal alerts** for coolant, oil and boost, session peaks, CSV logging with export to USB.
- **Read-only by design**: the monitor never writes, codes or clears anything in the car.
- English and Spanish, following the CIC language.

## Driving layouts

Move the controller up or down on the Driving page to switch layouts. The choice is remembered.

| Gauges | Digital |
| --- | --- |
| ![Gauges layout](docs/images/drive-gauges.png) | ![Digital layout with shift lights](docs/images/drive-digital.png) |
| **Bars** | **Minimal** |
| ![Bars layout](docs/images/drive-bars.png) | ![Minimal layout](docs/images/drive-minimal.png) |

The shift lights fill green, yellow and red with engine speed. The RPM scale follows the engine: diesel
or petrol.

## Pages

| Engine (diesel) | Engine (petrol) |
| --- | --- |
| ![Diesel engine page](docs/images/engine.png) | ![Petrol engine page](docs/images/petrol-engine.png) |
| **DPF** | **Petrol** |
| ![DPF regeneration](docs/images/dpf.png) | ![Ignition, lambda, throttle, wastegate and fuel pressure](docs/images/petrol.png) |
| **Charts** | **Fault codes** |
| ![Five-minute history](docs/images/charts.png) | ![Engine fault codes](docs/images/faults.png) |
| **Settings** | **800 x 480 screens** |
| ![Monitor settings](docs/images/settings.png) | ![Gauges on an 800 x 480 CIC](docs/images/drive-gauges-800.png) |

Only the pages and values the ECU provides are shown. Diesel engines get the **DPF** page, petrol
engines the **Petrol** page in the same place. The whole screen is used for data: the ECU identity and
connection status live on the **Diagnostics** page, and a short status bar appears above the tabs only
for alerts.

## Engine coverage

| Family | ECUs | Values |
| --- | --- | --- |
| N57 diesel | D73N57 A0 to E0 | 24 to 26: boost, rail, injection, cylinder corrections, full DPF |
| N47 / B37 / B47 diesel | D70 to D75 | 24, full DPF |
| M57 / M47 diesel | DDE 5, DDE 6 | 9 to 17 |
| N54 / N53 petrol | MSD80, MSD81 | 16, incl. ignition, lambda per bank, wastegate, low-pressure fuel |
| N54 / N55 F series | MSD87, N55 | 11 to 12 |
| N20 / N13 / N63 / S55 / S63 | MEVD17, N63TU, S55, S63TU, MSD85 | 9 to 11 |
| N52 / N51 / N46 / N45 / S65 | MSV70/80/90, ME17, MEV17, MSS70 | 10 to 12 |

The full list is in the [ECU inventory](profiles/ef/inventario.csv) and the
[signal coverage](profiles/ef/coverage.json). Each [profile](profiles/ef) is a readable text file:
jobs, byte positions and scales. A profile placed in the app's data folder overrides the built-in one
for an exact ECU identity.

## Installation

1. Install CFW (framework ABI 4) on the CIC HIGH.
2. Extract the plugin ZIP to the root of the CFW USB stick, keeping the `plugins/n57-monitor/` folder.
3. Insert the stick with the CIC running and open **Settings > CFW > Install and manage apps**.
   Install **BMW CIC Live Monitor**.
4. Open **Vehicle information > BMW CIC Live Monitor**.

## iDrive controls

| Action | Control |
| --- | --- |
| Change page | Move left or right, or turn |
| Change the Driving layout | Move up or down on the Driving page |
| Browse values | Move up or down on the other pages |
| Open a value in detail (peak, source) | Press |
| Assign a value to a chart slot | In detail: left picks the slot, right assigns |
| Close a detail or exit | Back |

**Settings**: power in kW or PS, CSV logging, export logs to USB, reset session peaks, personal coolant,
oil and boost alerts, primary or secondary ECU on dual-controller engines, Driving layout.

## How it works

<p align="center"><img src="docs/images/moip-route.svg" width="90%" alt="Route from the monitor through the CIC diagnosis service to the engine ECU"></p>

The monitor uses the CIC's own diagnosis service to talk to the engine ECU over the car's buses, the
same route the CIC uses for its built-in vehicle checks. It reads only the values on screen, so the
visible page refreshes as fast as the ECU answers. Rendering runs in its own process with LVGL and
presents frames through the CFW graphics layer.

More detail:

- [Architecture](docs/architecture.md): processes, IPC, data model, rendering
- [Diagnosis and profiles](docs/diagnosis.md): route, jobs, profile format, generating profiles
- [Building and packaging](docs/building.md)
- [Changelog](docs/CHANGELOG.md)

## License

The original software is available under the [PolyForm Noncommercial License 1.0.0](LICENSE.md).
You may use, modify and share it for noncommercial purposes under those terms.
For commercial use, including sales, paid installations and bundling with a paid product
or service, contact [josemalm32](https://github.com/josemalm32) for a separate license.

See [NOTICE.md](NOTICE.md) for the required attribution and third-party terms.

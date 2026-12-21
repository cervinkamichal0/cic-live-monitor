# BMW CIC Live Monitor

The USB ZIP contains 90 separate `.profile` files in `plugins/n57-monitor/`. The 85 E/F definitions are also embedded. The extra D71N47A0 and MSV70 variants use a `candidate-` prefix to prevent filename collisions. External telemetry overrides still require an exact identity match.

Live engine data on the original BMW CIC HIGH display. The plugin runs inside
[CFW](https://github.com/josemalm32/cic-plugin-framework) and uses the iDrive controller.

![BMW CIC Live Monitor driving view](docs/images/drive-1280.png)

## Engine profiles

The monitor automatically selects from **85 built-in profiles** for BMW E and F series.
The ECU determines which gauges, pages and alerts appear. The DPF page is available
on diesel profiles with particulate filter data.

Browse the [85 individual E/F profiles](profiles/ef), [ECU inventory](profiles/ef/inventario.csv) and [signal coverage](profiles/ef/coverage.json). These are offline candidates, not vehicle-validated readings. The build uses [ef.inc](profiles/ef.inc). The [four extra variants](profiles/candidates) are for bench comparison only and are not loaded automatically. The [D73N57B0 override](profiles/candidates/dde.profile) includes the complete captured KWP 1A80 identification response and requires an exact ECU match. All published profiles use `verified 1` as a configuration flag. This flag does not certify vehicle testing.

| Petrol | Diesel |
| --- | --- |
| ![Petrol engine page](docs/images/petrol-1280.png) | ![Diesel engine page](docs/images/engine-1280.png) |
| **Charts** | **DPF regeneration** |
| ![Five-minute history](docs/images/charts-1280.png) | ![Active regeneration](docs/images/dpf-active-1280.png) |
| **Diagnostics** | **Settings** |
| ![Engine ECU](docs/images/diagnosis-1280.png) | ![Monitor settings](docs/images/settings-1280.png) |

## Installation

1. Install CFW with framework ABI 4 on CIC HIGH.
2. Extract the plugin ZIP to the root of the CFW USB drive, keeping the `plugins/n57-monitor/` folder.
3. On the CIC, open **Settings > CFW > Install and manage apps** and install **BMW CIC Live Monitor**.
4. Open **Vehicle information > BMW CIC Live Monitor**.

## Using iDrive

| Action | Control |
| --- | --- |
| Change pages | Move left or right |
| Browse signals | Move up or down |
| Open signal details | Press the controller |
| Choose a chart slot and assign a signal | Move left to select a slot, then right to assign |
| Select the other ECU on a dual-controller engine | Press the ECU row in Settings |
| Close a detail or exit | Press Back |

Settings include power units, temperature and boost alerts, session peaks, CSV logging
and USB export. The interface follows the CIC language and supports English and Spanish.

## Build and development

- [Build the SH4 plugin and generate screenshots](docs/building.md)
- [Engine profiles and diagnostic transport](docs/diagnosis.md)
- [Architecture](docs/architecture.md)
- [Changelog](docs/CHANGELOG.md)

## License

The original software is available under the [PolyForm Noncommercial License 1.0.0](LICENSE.md).
You may use, modify and share it for noncommercial purposes under those terms.
For commercial use, including sales, paid installations and bundling with a paid product
or service, contact [josemalm32](https://github.com/josemalm32) for a separate license.

See [NOTICE.md](NOTICE.md) for the required attribution and third-party terms.

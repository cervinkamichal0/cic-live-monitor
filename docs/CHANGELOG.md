# Changelog

The USB ZIP contains 90 separate `.profile` files in `plugins/n57-monitor/`. The 85 E/F definitions are also embedded. The extra D71N47A0 and MSV70 variants use a `candidate-` prefix to prevent filename collisions. External telemetry overrides still require an exact identity match.

The D73N57B0 dde.profile includes the original 1A80 response. Its measurement definitions were checked offline. Published profiles use `verified 1`. Built-ins require a matching ECU selector. External telemetry overrides still require the exact identity. The v1 identification probe has no telemetry jobs. Vehicle validation remains pending.

Versions are those of `N57_VERSION` in `include/n57/core.h`. An entry describes code changes, not car
validation: see [validation](validation.md).

## 0.4.0 - BMW CIC Live Monitor

- Enable 85 built-in E/F profiles with automatic KWP and UDS selection.
- Add primary and secondary ECU selection in Settings.
- Adapt gauges, alerts, charts and DPF navigation to the selected ECU.
- Keep the CFW identifier and settings directory for upgrades.

- Add a batch EdiabasLib bench and native replay checks for unverified engine profiles.
- Decode B8 length headers on the bench. Validate the single-measurement KWP F0
  definition sequence, response prefixes and width before accepting a profile.

## 0.3.11

- Identify primary DME and DDE variants using BMW Diagnostics in the private build.
- Select verified read profiles by ECU and full identity. Allow direct KWP 22 reads.
- Filter pages, cards, favorites and alerts by available signals. Support explicit DPF absence.
- Add an offline KWP candidate generator. Candidate files remain outside releases.

## 0.3.10: read only what is on screen
- The collector reads only the signals on screen (page cards, chart favorites, alert limits and derived inputs); it
  reads everything only while the CSV log is on. New `N57/1 PAGE <page> <mask>` message and `n57_needed()`.
- SDK pin moved to `398716a` (CFW 0.8.8 runtime plus the diag library changes); LVGL contract and SDK headers unchanged.

## 0.3.9: production package
- LVGL is linked statically into `n57-render`; shared LVGL/UI dependencies are rejected by the verifier.
- Removed reference screens, V850 and node checks, and identification tools from the ZIP.
- SDK pin moved to `590789d`; LVGL contract unchanged.

## 0.3.8: localisation
- Native menu, LVGL pages, states and common faults in Spanish and English.
- Language follows `mmi.language` and is synchronised as `LANG es|en` with READY and ALIVE.

## 0.3.7: D73N57B0 faults
- KWP fault list `18 02 FF FF`; detail `17` limited to the last listed index, with verified profile and
  identity. The answer must be `57 01` with the requested code.
- Regeneration shown in hexadecimal.

## 0.3.6 to 0.3.4
- 0.3.6: values survive lost MOIP replies; KWP fault prefix fixed. `BENCH_RAW` replays a car response through the PRG oracle.
- 0.3.5: the KWP profile also reads `MESSWERTETAB` entries: torque, injection, soot, ash, pedal and cylinder corrections.
- 0.3.4: `dde.profile` is also loaded from the app folder.

## 0.3.3: static LVGL
- The shared LVGL rendered white in the car while the CFW demo (static LVGL) worked. `--static-lvgl` links
  LVGL into the renderer.

## 0.3.2: late capabilities
- With CFW 0.8.6 `init` arrives with `caps=0` and the capabilities come later; the worker is now created
  the first time they are present.

## 0.3.1: minimal menu
- The menu is a single "Open N57 Monitor" row plus a status line. Demo and test entries removed.

## 0.3.0: DDE over MOIP
- Car logs showed MOIP 06/F4 reaches JBE, CAS and KOMBI but not the DDE; tester F7 or FA reaches the DDE,
  which speaks KWP.
- New `src/moip.c` and `n57_session_open_moip`; profile v3 generated from `D73N57B0` with `tools/kwp_catalog.py`.

## 0.2.x: UDS over HSFZ and Tester Assistant (superseded)
- 0.2.0 to 0.2.1: UI on shared CFW LVGL, `n57-restore`, SDK pins.
- 0.2.3: Tester Assistant (`F0`) carrier over local HSFZ; no HSFZ route to CAN existed.
- 0.2.4 to 0.2.6: spawn wrapper keeps the supervisor PID, IPC directory moved from `/tmp` to `data_dir`,
  `present_rect` dirty-box rendering for speed.
- 0.2.8: logging through CFW (`host->log`, `spawn_logged`).
- 0.2.9 to 0.2.17: car diagnosis builds, passive MOST/TDA capture and local MOIP check (all removed in 0.3.x).
- 0.2.13: `menu=VehicleInformation` in `plugin.ini`.

## 0.1: first implementation
- Model, calculations, navigation, scheduler and wire protocol; six LVGL pages; CFW native module with four
  SH4 binaries; EdiabasLib as a host reference for 26 signals with 224 native comparisons; independent review
  fixes (PID inheritance, atomic RPM/torque pair, callback revocation before shutdown).

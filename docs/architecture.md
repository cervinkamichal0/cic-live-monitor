# Architecture

<p align="center"><img src="images/architecture.svg" width="95%" alt="BMW CIC Live Monitor process diagram"></p>

## Boundaries

CFW loads `n57_monitor.so` through `cicfw_module_query` (module ABI 1). `plugin.ini` requires
framework ABI 4 and puts the entry in the **Vehicle information** section (`menu=VehicleInformation`).
Only CFW knows the BMW HMI and the GF/layer manager.

The module checks `struct_size`, the key and visibility capabilities, the graphics provider path, the
asynchronous return to the HMI and the persistent `data_dir` before it starts a view. It copies the
paths at start, so the worker never keeps a borrowed host pointer after shutdown.

Capabilities may arrive after `init` (CFW 0.8.6 and later deliver them when the first entry gets focus).
The worker and the host resources are taken the first time the capabilities are present, either in
`init` or when the user selects **Open BMW CIC Live Monitor**.

| Component | Process | Contains | Never contains |
|---|---|---|---|
| `n57_monitor.so` | HmiMain | menu row, key queue, supervisor thread | LVGL, diagnosis, sockets to the ECU |
| `n57-render` | child | LVGL 8.3.11 (static), the six pages, `dlopen` of `libcicfw-gfx.so` | diagnosis |
| `n57-collect` | child | profile, KWP jobs, MOIP transport, CSV log, DTC reading | graphics |
| `n57-restore` | on demand | overlay recovery through the provider | LVGL |

The renderer loads the public graphics library path lent by the host, queries `CicFwGfxV1` and presents
BGRA8888 frames. The library is never loaded inside HmiMain. There is no link with Android Auto.

## Lifecycle

- A worker starts and supervises the renderer and the collector. HMI callbacks only change state and
  queue input (queue of 32). Back always exits, even with a full queue, because navigation uses the
  same core in the module and in the renderer and does not wait for an IPC answer.
- Only keys accepted by the replica are applied to it. Every loss of focus increments a generation
  counter, so a quick loss and regain is still seen.
- Losing focus stops both children. Normal exit closes the provider. After a renderer crash the
  supervisor asks the provider to `restore` from another process and requests the return through the
  thread-safe SDK callback. It never frees layers owned by someone else.
- Both children receive the expected HmiMain PID and exit when their parent changes.
- Shutdown revokes the async callback under a mutex before the host loan ends. The worker can finish
  closing processes without calling the host again.
- The module is never `dlclose`d inside HmiMain.

## Session directory

Each session creates `<data_dir>/run-<pid>-<serial>/` with mode 0700. `/tmp` is not used: on the CIC
it is a link to `/dev/shmem` and does not behave like a normal directory. The base path is limited to
80 bytes so the endpoints fit `sockaddr_un`. A path that is too long or a failed `mkdir` aborts with an
explicit error before any child starts. On close only the endpoints and the directory of that session
are removed.

## IPC

Three Unix datagram sockets, non-blocking, ASCII messages under 192 bytes. No C struct, pointer or
borrowed Parcel crosses a process boundary.

| Endpoint | Direction | Carries |
|---|---|---|
| `super` | renderer to supervisor | READY, ALIVE, EXIT |
| `ui` | collector to renderer, module to renderer | samples and status; keys |
| `ctl` | renderer to collector | page and needed-signal mask, DTC read, CSV, export |

Protocol version `N57/1`:

```text
N57/1 S <signal_id> <value_base_units> <monotonic_ms_u32> <source>
N57/1 X <signal_id>
N57/1 P <rpm> <torque> <timestamp> <source>
N57/1 K <key> <steps> <pressed>
N57/1 T <status>
N57/1 I <identification_hex>
N57/1 PAGE <page> <needed_mask_hex>
N57/1 LANG <es|en>
N57/1 C <id> DTC
N57/1 C <id> LOG <0|1>
N57/1 C <id> EXPORT
N57/1 A <id>
N57/1 D <generation> <index> <count> <description>
```

- All processes use `CLOCK_MONOTONIC` with u32 subtraction, so wrap-around is safe.
- `DEMO` samples are rejected in real mode and vice versa. NaN, infinity, impossible ranges, long
  fields, embedded NUL and extra fields are rejected.
- `P` carries RPM and torque from the same ECU answer. Both values are validated before the model
  changes, so estimated power is always computed from one acquisition.
- Snapshots use a persistent cursor and repair values, metadata and results after `EAGAIN`.
- Commands are retried until `A` (ACK) and de-duplicated by id, so side effects such as export are not
  repeated. The visible page is re-announced periodically.

## Data model

28 signals (`enum N57Signal` in `include/n57/core.h`), each with a range and a time-to-live. A sample
is `VALID`, `MISSING` or `REJECTED`; a value older than its TTL is shown as unavailable. Relative boost
is absolute manifold pressure minus barometric pressure; estimated power derives from RPM and torque
with the same timestamp and source. History keeps 301 points (five minutes at 1 Hz) for the charts.

## Scheduling

The collector keeps one request in flight and **reads only what is on screen**. The renderer sends the page and a
mask of the signals it needs (`n57_needed`): the cards of the visible page, the three chart favorites, the signals
behind any personal alert limit that is set, and the inputs of derived values (boost needs manifold and barometric
pressure, power needs RPM and torque). Diagnosis and Settings request nothing. A job none of whose signals is needed
is skipped. With the CSV log on, every signal is read so the log is complete. Targets are
1 Hz for temperatures and one read every 5 s for DPF values; they are goals, not guarantees. One query
has a global 2 s deadline and at most 32 frames of 512 bytes. Repeated loss forces a re-identification
before the next job. A DTC read is exclusive: no other job runs while it is active.

## Failure behaviour

| Event | Result |
|---|---|
| Job rejected or link lost | All signals invalid, session closed, DDE identified again before the next job |
| Preparation step of a job fails | The read is not sent |
| Profile unverified or identity mismatch | No engine value is read; DTC disabled |
| Renderer crash | Supervisor restores the overlay and requests the HMI back |
| Collector exits or heartbeat lost (3 s once ready, 10 s before) | Supervisor stops the view with "service not responding; reopen". It never restarts from a stale snapshot |

## Dependency on CFW

Generic code and its tests live in `cic-plugin-framework`. This repository pins one revision of the
public SDK in `dependencies.lock.json` and holds no copy, submodule or patch of the framework. Without a
compatible CFW the app does not open. The build reads only the public headers.

CFW provides the graphics provider and the native runtime; **LVGL is linked statically into
`n57-render`**. The shared LVGL of earlier CFW versions rendered a white screen in the car, so
production builds reject any dynamic dependency on `libcicfw-lvgl8` or `libcicfw-ui`.

## Recovery

Leave with Back or Menu. The supervisor ends the children and the CFW provider removes its displayable.
If a rescue fails, the provider keeps its lock and receipt: do not delete those files blindly and do not
start another overlay. Keep the logs and follow the CFW recovery procedure. N57 changes nothing in flash
and nothing in Android Auto.

# Changelog

All notable changes to LionTask are documented here.
This project adheres to [Semantic Versioning](https://semver.org/).

## [1.1.0] - 2026-09-05

### Fixed
- **`Yield()` did not feed the watchdog.** It only ran the critical tasks, so in a
  sketch with no critical tasks it was a complete no-op. Code that called it from
  inside a long operation — a chunked network read, a scan over many files — got no
  watchdog feed at all, and replacing a direct `ESP.wdtFeed()` with `LionTask::Yield()`
  silently removed the protection. `Yield()` now feeds the watchdog on ESP8266 and
  hands the CPU to other tasks on ESP32, which is what its documented role implies.

### Added
- **ESP32 support** (`espressif32` / `esp32` added to the manifests). Nothing in the
  scheduler was ESP8266-specific; the two `ESP.wdtFeed()` calls were already guarded.
  On ESP32 real FreeRTOS tasks (LionRtosTask) are usually the better fit, but running
  this scheduler there is supported and deliberate: it is the safe way to port an
  ESP8266 codebase whose single-threaded assumptions (one shared network client,
  unguarded shared state) hold only while everything runs in one task.

## [1.0.0] - 2026-06-29

First public release (extracted and hardened from the in-tree LocalLibs/LionTask).

### Added
- Cooperative task scheduler: `LionTask` base plus `LionTimerTask`,
  `LionShortTimerTask`, `LionCrudeTimerTask`, `LionCriticalTask`, and
  `LionSimpleTask` (lambda task, ESP only).
- Compile-time deleted copy-ctor / copy-assignment (`LionTask` is non-copyable).
- Contract documented in the header and README (identity-by-pointer, lifetime,
  cooperation, single-task-per-loop scheduling).
- Library packaging: `library.properties`, `library.json`, `keywords.txt`,
  example sketch, 0BSD license.

### Changed
- `LionSimpleTask` now takes `std::function` instead of `nonstd::function`,
  removing the external `nonstd` dependency. The class is compiled out where
  `<functional>` is unavailable (classic AVR).
- The internal task registry now depends on the published `leva/LionArray`
  instead of an in-tree `Array.h`.
- Logging is portable across targets: ESP keeps `Serial.printf_P`; classic AVR
  (no `Serial.printf`) falls back to `Serial.print`.
- `GetDebugDump()` (returns `String`) is excluded on classic AVR to avoid heap
  fragmentation; use `DebugDump()` (prints to `Serial`) there.

### Fixed
- Destroying a *critical* task no longer leaves a dangling pointer in the
  critical-task list (use-after-free in `Loop()`/`Yield()`): the destructor now
  searches both lists. Previously only the regular-task list was searched.
- `GetDebugDump()` no longer overflows its 256-byte stack buffer when many tasks
  are registered: bounded `snprintf_P` replaces unbounded `sprintf_P`/`strcat_P`.
- Auto-generated task names use bounded `snprintf_P` instead of `sprintf_P`.

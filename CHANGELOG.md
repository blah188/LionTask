# Changelog

All notable changes to LionTask are documented here.
This project adheres to [Semantic Versioning](https://semver.org/).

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

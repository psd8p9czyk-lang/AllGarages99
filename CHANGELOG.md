# Changelog

## v1.0.1 — 2026-12-21

### Fixed
- **VISE 0.9 / changed item & price counts no longer disable the layout/price expansion.**
  v1.0.0 rejected the game's `items` / `prices` tables whenever their row counts were not exactly
  27114 / 26696. VISE 0.9 (ViceHook 0x0F00) or another garage/shop mod can add or remove rows, so
  `get_table()` returned false silently. The physical place list was still expanded through the
  build-places hook (`places expanded: 25 of 27 rows now have 99 spot points`), which made the game
  show 99 spots, but the layout/price/fit-lists were never expanded: new cars did not replace old
  ones, registration stayed locked, and the log never reached
  `all base garage layouts expanded to 99 spots`.
  The plugin now accepts any sane non-empty count and locates the three garage item rows by hash.
- Added a throttled diagnostic line while tables are not ready:
  `tables not ready: items(global=.. rows=.. count=.. nominal=..) prices(...)`.
  This makes a future count/offset mismatch visible instead of silently idling.
- Retry `apply_all()` at most once per second (or immediately when counts change) instead of logging
  four lines every 150 ms on a persistent failure.
  - Added a critical section around the places table swap and the build/free/exit hooks, so the 150 ms
    worker cannot race a chapter transition rebuild/free (suspected cause of the Chapter 5 crash).
  - The exit hook now also restores the original places pointer before the game frees it.

## v1.0.0 — 2026-12-18

- First public release.
- Expands every base garage to 99 spots.
- Includes one-click `Install.bat` / `Uninstall.bat` / `Check.bat` for Windows.
- No game files, images or assets in the repository.
- Verified: stored-capacity counter 9 → 695; registration unlocked and one vehicle registered successfully on VODKA 0.7.7 + VISE 0.6.0.

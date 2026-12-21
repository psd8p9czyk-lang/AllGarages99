# Changelog

## v1.0.2 — 2026-12-21

### Fixed
- **Vehicle registration crash `0xC0000005` at `larp-image+0x2B241A1` (read `0x6d7f7fffff`) right after `chunking garage id=0x6B73F22B with 103 spots`.**
  - Root cause: in `relay()`'s one/nearest branch, `self+8` was treated as a `float` and directly overwritten with `FLT_MAX`. The game's kIsNearest callback (`0x2B24190`) actually does `rax=[rcx+8]` — `self+8` is a **pointer to the nearest-distance float** — then `vmovss xmm1,[rax]`. Writing at `self+8` corrupted that pointer to `0x6d7f7fffff` and the game crashed reading it. This path is only used when the game searches for the nearest free spot (vehicle registration / claiming), not when loading a save or listing garages.
  - Fix: read the `float*` stored at `self+8` and write `FLT_MAX` / `-1.0f` through it (same as ViceGarage's `winNearest`), with SEH-guarded `write_float`.
  - Also restrict the one-spot nearest rule to our expanded garages (`total spots > kMost`), leaving vanilla small garages on the normal path.
  - Build: `AllGarages99.asi` 180,736 B, SHA256 `78EDA4070EE21CD1BC43B517279AB5CCF81558C47E99D07CAF36FEF37A3207CE`.
  - Installed and verified in VODKA 0.9.0 + user save; after startup expansion, a registration/search pass hit six 103-spot garages without a crash (old ASI crashed at the first one). Full report: `allgarages99/ISSUE-2-登记车辆崩溃-诊断与修复-20261221.md`.

## v1.0.1 — 2026-12-21

### Fixed
- **Chapter-5 / save-load crash `0x80000003` at `larp-image + 0x2B2258F` (reproduced with the
  reporter's `data.rar` and fixed).**
  - A/B test on the reporter save: without `AllGarages99.asi` the save loads and plays; with v1.0.1
    before this fix it crashes ~3–5 s after the load, with the same stack as the reporter's own
    `crashes.log` (`+0x2B2258F` ← `+0x2B24537` ← `+0x2F08A6A` ← `+0x2F072AA`).
  - Traced the crashing lookup to game function `0x2B243D0`, which calls `find place` for garage id
    `0x01C675FB` → place row 24 id `0xE8E19F36` (the "tower" place, vanilla 21 points = 6 spots + 15
    other points). Expanding that row to 114 points made the game's **unhooked** direct scan overflow
    its internal structure and hit the assertion in `0x2B224D0`. Skipping the places expansion (debug
    switch) or leaving just this tower row at 21 points makes the crash disappear.
  - Fix: the tower place row `0xE8E19F36` is now left at its original 21 points (its garage keeps its
    vanilla capacity); the other 24 rows still get 99 spot points. Rows that are not expanded now keep
    an owned copy of their point array instead of a pointer into the game's old table.
  - Added the `kIsNearest` (`0x2B24190`) callback special case from ViceGarage's published research
    (nearest-spot search sees one spot per 99-spot garage; reset distance → show spot → mark chosen),
    and a critical section around places swapping / build / free / exit hooks.
  - Verified end-to-end on the reporter save: VODKA 0.8.1 + VISE 0.9.0 (ViceHook 0x1100); log shows
    `places expanded: 24 of 27 rows now have 99 spot points`, `all base garage layouts expanded to
    99 spots (items=27114 prices=26696)`, no crash file, game reached gameplay (2075–2342 draws/frame)
    and stayed in-game for over a minute.
- **Changed `items` / `prices` row counts no longer silently disable layout/price expansion.**
  v1.0.0 rejected tables whose counts were not exactly 27114 / 26696. VISE 0.9 / ViceHook 0x0F00 or
  another shop/garage mod can change them, which produced the reporter's "99 spots shown but old car
  does not disappear / cannot register / no `all base ... expanded` line" state. `get_table()` now
  accepts any sane non-empty count and finds the three garage rows by item hash; retries are limited
  to once a second (or immediately when counts change). NOTE: in our test environment (VISE ViceHook
  0x1100) the reporter save still gave 27114 / 26696, so this branch is fixed by code inspection but
  the changed-count state itself was not reproduced locally.
- **Diagnostics:** while tables are not ready, a throttled line now prints the real state:
  `tables not ready: items(global=.. rows=.. count=.. nominal=27114) prices(...)`, so a future
  count/offset problem is visible instead of the log silently stopping at `places expanded`.
  The places log also records the tower exception and the two owned-copy rows.

### Known limitations
- The tower place row `0xE8E19F36` stays at vanilla size (6 spots / 21 points); its garage does not get
  99. All other 24 place rows with `slotid_vehicle_*` points are expanded to 99.
- The extra 99 spot points still reuse the first spot's coordinates, so many stored cars in one garage
  are displayed at the same position. This is the original v1.0.0 design, unchanged.
- Save fallback after uninstalling (extra spots' cars, "only 3 garages then all empty") was not
  re-tested; back up the save before upgrading/uninstalling.

## v1.0.0 — 2026-12-18

- First public release.
- Expands every base garage to 99 spots.
- Includes one-click `Install.bat` / `Uninstall.bat` / `Check.bat` for Windows.
- No game files, images or assets in the repository.
- Verified: stored-capacity counter 9 → 695; registration unlocked and one vehicle registered successfully on VODKA 0.7.7 + VISE 0.6.0.


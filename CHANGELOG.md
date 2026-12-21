# Changelog

## v1.0.4 — 2026-12-22

### Fixed — selecting the blank "我的载具" card crashed at `larp-image+0x22FA017`
- Root cause: with fewer than 2 personal cars, game script `gamemodes func_23B642` calls
  `_CONDITION_IS_ACTIVE(0xC95E7E5E)` at `0x23B9F2` / `0x23BF63`; while that condition is
  true it appends an `_isEmpty=1` placeholder card to the personal list. Moving the
  cursor onto that placeholder crashes in the phone event code at `0x22FA017`
  (bogus vector count `0x90D2AD7C`; signature of 3DM ISSUE-3).
- Fix: hook the condition evaluator `larp-image+0xFCE80` and return **false** for that
  single hash `0xC95E7E5E` (12-byte checksum `0x6856DA8D070B439E`); all other condition
  hashes go to the original.  With the condition false the game no longer appends the
  blank card: the list goes from real personal cars straight to 车库.
- Verified on the empty-card reproduction save (`new40-41`, 41 rows, D:\Vodka\data):
  opened 我的载具, no "空" card, moved around the list — no crash; user confirmed the
  problem is solved.  `crashes.log` mtime stayed 02:38:15 (pre-fix), game closed at
  02:45 without a new crash.
- Build: `AllGarages99.asi` 182,784 B, SHA256
  `01799B3D9F3E1ED961DC455FEB546957E8C11E7C01BA492CB1AEA19EF52C4D78`.
- Note: the fallback branch at `0x23BF87` can still add a blank card when there are
  **zero** personal cars at all; the reported case (1 personal car + 空卡) is fixed.

## v1.0.3 — 2026-12-22

### Added — the real 40-car ceiling is now 400
- **40 → 400 registered-car limit.**  The 40-car wall was not the stored-state array (the
  50→99 cap patch from v1.0.3-dev stays, now raised to 120) but the game's own pool for
  registered cars: at startup `larp-image+0x5D19040` reads the size-table entry named
  `0xC5CAFB2C` (=40) and builds the room (`g_base+0x7ED5610`, capacity at `+0xC`) from it.
  We hook that function, set the size entry to **400** before calling the original, and
  log `car room: 400 registered cars now, instead of 40 (size entry found)`.
  (Same mechanism ViceGarage 0.3.2 uses; discovered via its v0.3.2 source.)
- **No ViceGarage needed.**  The hook lives in AllGarages99 itself; with it the old
  experimental `_REMOVE_VEHICLE_CACHED_STATE` `ret` bypass was **removed**: the game's
  tracker now holds all stored cars, so nothing is trimmed after 3 seconds.
- **State caps raised 50 → 120** (`+0x4AA2CC1` `0x32→0x78`, `+0x4A98D57` / `+0x4ABDC74`
  `0x31→0x77`) so 99 cars + the empty placeholder state fit.

### Verified
- Save built with SaveGarage's add path: **41 rows** then **99 rows** (99 vehicles, 100
  records incl. the placeholder; 97 in garages + 2 in storage; Allander included).
- Load with the 400 hook: stored-state **count=100**, cap=141, **no drop** in the
  3-second reconciliation window (81/81 samples at count=100); garage layouts 24 of 27
  rows → 99 spot points (tower exception unchanged).
- Autosave after loading 99 rows: **vehicles=99, records=100, problem=None**
  (`v2128`, `v2129` with bypass; `v2131`, `v2132` on the clean build).
- Reload of the 99-row save → count=100 → autosave again 99 rows (recorded `v2130`).
- Reload of 41-row save also stable; autosave 41 rows.
- Final cleaned build (E9C2EF87, no ITEMCAP probes / no bypass code): 64/64 samples
  count=100, cap=141 → autosave **v2138 = 99 rows, records 100, problem=None**.
- Build: `AllGarages99.asi` **182,272 B**, SHA256
  `E9C2EF87723BD300F640585CBA239A9D3C4FF5B5A4F569C60B30EC83220C88C9`.
- Installed and verified in VODKA 0.9.0 + VISE 0.9, game build 1.0.2.1.

### Notes / warnings
- With more than 40 registered cars, **do not load the save without AllGarages99**:
  the vanilla game only has room for 40.
- The v1.0.2 registration probe crash fix (0x2B241A1) and the v1.0.1 tower exception
  are unchanged.
- This release covers the car-count / storage expansion; the unrelated empty-card
  0x22FA017 crash is not changed here.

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

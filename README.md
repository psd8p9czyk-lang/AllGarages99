# AllGarages99

> **v1.0.4（2026-12-22）修复“我的载具”空卡选中崩溃（0x22FA017）**：个人车不足 2 辆时，游戏脚本 `func_23B642` 会经条件 `0xC95E7E5E` 补一张 `_isEmpty=1` 的空卡；光标移到它上面就会在 `larp-image+0x22FA017` 闪退。v1.0.4 在条件求值器 `+0xFCE80` 上只把这个 hash 强制为 false → 不再补空卡（列表从个人车直接到“车库”）。实测：41 行档进入“我的载具”无空卡、上下移动不崩；用户确认已解决。详见 `CHANGELOG.md`。




> **v1.0.3（2026-12-22）40 → 400 已登记车辆上限**：把车库扩成 99 格后，车仍只能登记 40 辆——真正的 40 上限是游戏启动时建立的“已登记车辆池”（size 表项 `0xC5CAFB2C` = 40，由 `larp-image+0x5D19040` 读取，容量在 `room+0xC`）。v1.0.3 在启动时把它改成 **400**（hook `0x5D19040`，同 ViceGarage 0.3.2 的方法），并把 stored-state 的 50 上限提到 120。实测：SaveGarage 构造的 **41 行**和 **99 行**存档都能读入、不裁、自动保存保持 99 行；**不再需要 ViceGarage**，也去掉了实验性的 `_REMOVE_VEHICLE_CACHED_STATE` 绕过。详见 `CHANGELOG.md`。

> **v1.0.2（2026-12-21）登记车辆崩溃修复**：`relay()` 的 one/nearest 分支把 `self+8` 当成 float 直接写 `FLT_MAX`，实际它是指向最近距离的 `float*` 指针（游戏 `0x2B24190` 做 `rax=[rcx+8]; vmovss xmm1,[rax]`），导致指针变成 `0x6d7f7fffff`、登记车辆时 0xC0000005 崩溃。现在先解引用指针；并且只对扩展过的 99 车位车库使用 one-spot 最近规则。
一个给 **VODKA + VISE** 环境用的车位容量扩展插件：把基础车库的容量扩展成 **99 格**。

> **v1.0.1（2026-12-21）紧急修复**：① 用报告人的 `data.rar` 复现了第五章读档崩溃（`0x80000003 at +0x2B2258F`，与报告人 crashes.log 同栈），定位到 "tower" 场景（place id `0xE8E19F36`，由车库 id `0x01C675FB` 查找）被扩展成 114 个点后被游戏一个未 hook 的直接扫描函数扫崩；现在保留该行原版 21 个点（这座塔楼车库不扩到 99，其余 24 行照常 99），报告人存档已实测可正常进游戏且不崩。② 不再写死 `items/prices` 行数，修复升级 VISE 0.9 / 其他模组改变行数后"只显示 99 车位、旧车不消失、登记不了、日志没有 `all base garage layouts expanded to 99 spots`"的分支。详见 [CHANGELOG.md](CHANGELOG.md)。升级请完全退出游戏后覆盖 `AllGarages99.asi`。

> 本仓库只包含插件、安装脚本、文字说明和原创示意图，**不包含任何游戏文件、游戏截图或游戏资源**。
> 仅限离线单人环境使用；请遵守你所在地的法律与软件许可。

![AllGarages99 — every garage → 99 spots; up to 1000+ total](assets/banner.png)

## 它有什么效果

- **已登记车辆上限 40 → 400**（v1.0.3）：实测 99 辆车（99 行车辆 inventory + 100 records）可读入、自动保存并重读，3 秒裁剪不再发生
- 实测：SaveGarage 构造的 41 行与 99 行存档均可读、不裁、自动保存保持 99 行（`vehicles=99, problem=None`）
- 所有基础车库的容量 → **99 格**（不是只改某一个车库；**tower 场景车库除外**，它因游戏直接扫描限制保持原版，见 v1.0.1 说明）
- 原存档实测：车库总容量从 **9** 变成 **695**
- 登记界面原本显示“9/9 已存放”导致无法登记；安装后会变成 **9/695**，登记解锁
- **实测成功登记**了一辆车，并正常自动存档
- 没有菜单、没有热键、不需要配置；启动后约 1–2 秒自动生效

## 需要什么

| 需要 | 说明 |
| --- | --- |
| Windows 10 / 11 x64 | 本插件只提供 Windows x64 版本 |
| VODKA 启动器 | v1.0.1 已在 **0.8.1** 上实测；**0.9.0-rc.2** 已验证能加载（首次启动需补 shader）；0.7.7 是 v1.0.0 的验证环境 |
| VISE 0.6.0 或更高 | 需要它的 ViceHook 兼容桥；v1.0.1 已在 **VISE 0.9.0** 上实测。确认 runner 根目录里有 `vise_core.dll`，并且 `ViceHook.dll` 在根目录、`compat\` 或 `plugins\` 之一 |
| runner 有 `plugins\` 文件夹 | 插件就放在这里 |

本插件不包含 VISE 或 VODKA。如果你还没有安装 VISE，请先按 VISE 的说明装好它；没有 VISE 兼容桥时插件不会加载。

## 一键安装（推荐，不需要 AI、不需要命令行、不需要管理员）

1. **完全退出** VODKA 和游戏（不是最小化，而是退出）。
2. 在 GitHub 本仓库右侧打开 **Releases**，下载最新版本的 zip。
3. 把 zip **解压到任意普通文件夹**（不要直接在压缩包里双击运行）。
4. 双击 **`Install.bat`**。
   - 它会自动查找常见的 VODKA 安装位置（例如 `D:\Vodka`），也会识别正在运行的 VODKA 启动器位置。
   - 如果找到多个目录，会让你输入序号选择。
   - 如果找不到，会让你选择 runner 根目录（选那个里面有 `plugins`、`vise_core.dll`、`ViceHook.dll` 的文件夹）。
   - 也可以直接把 runner 文件夹拖到 `Install.bat` 上。
5. 看到绿色的“**安装成功！**”后，启动 VODKA、载入你的存档。
6. 等约 1–2 秒，打开 `<runner>\plugins\AllGarages99.log`，应能看到：
   ```
   places expanded: ... 99 spot points
   all base garage layouts expanded to 99 spots
   ```
   出现这两行就代表已经生效。
7. 打开登记/车库界面，看“已存放”的总数：原来是 9/9 的话，现在应该是 **9/695**；登记按钮会从锁定变成可用。

> 第一次使用前，建议先把存档文件夹复制一份做备份。

## 不想用安装脚本？手动安装

1. 关闭游戏。
2. 把 `AllGarages99.asi` 复制到：
   ```
   <runner>\plugins\AllGarages99.asi
   ```
3. 启动 VODKA、载入存档即可。不需要改任何配置文件。

如果 VODKA 安装在 `Program Files` 等受保护目录，复制文件时可能需要右键“以管理员身份运行”。

## 卸载 / 关闭

- 最简单：双击 **`Uninstall.bat`**，自动查找 runner 并把插件移到 `plugins\.disabled\`。
- 或手动：关闭游戏，把 `plugins\AllGarages99.asi` 改名成 `AllGarages99.asi.disabled`（或直接删掉）。
- 重启 VODKA 后容量恢复原版。
- 备注：`AllGarages99.log`、`.bak-时间` 备份文件可以手动删；不影响卸载。

## 检查是否生效

双击 **`Check.bat`**：它会找 runner、读日志，并直接告诉你“已生效 / 未加载 / 版本不匹配”。

也可以手动打开：
```
<runner>\plugins\AllGarages99.log
```

正常日志应该包含：
```
places expanded: 24 of 27 rows now have 99 spot points
all base garage layouts expanded to 99 spots
```
日志里还会有 `place row 24 id=0xE8E19F36 left at 21 points (...)`：这是有意不扩展的 tower 场景行（避免第五章读档崩溃）。
真正登记时还会出现：
```
chunking garage id=... with 103 spots
```

## 常见问题

**Q：双击 Install.bat 一闪而过 / 看不到字？**
A：请从解压后的文件夹里运行，不要从压缩包里直接运行。也可以打开 PowerShell，输入：
```powershell
powershell -ExecutionPolicy Bypass -File "你的解压目录\Install.ps1"
```

**Q：提示“检测到游戏正在运行”？**
A：这不是安装失败：先把游戏完全退出（不是最小化），再重新双击 `Install.bat`。

**Q：提示“没有检测到 VISE”或“没有检测到 ViceHook 兼容桥”？**
A：当前 runner 没有安装/没有加载 VISE，或 VISE 版本过旧。先装好 VISE 0.6.0+，并确认 `ViceHook.dll` 在 runner 根目录、`compat\` 或 `plugins\` 之一，再运行安装器。

**Q：安装成功但游戏里容量没变？**
A：
1. 先确认装好后**重启了 VODKA**，并载入了存档；
2. 双击 `Check.bat`，看日志里有没有 `places expanded`；
3. 如果日志有 `game code does not match`：说明当前游戏版本暂不支持，插件会自动关闭，请等待更新；
4. 确认 `AllGarages99.asi` 确实在 `<runner>\plugins\` 里。

**Q：会改我的存档/会覆盖别的 MOD 吗？**
A：插件不改存档文件，也不会修改其他插件。只在 `<runner>\plugins\` 新增 `AllGarages99.asi`，并在覆盖同名旧版时留一个 `.bak-时间` 备份。所有改动都在内存中进行。

**Q：之前装的旧版已经很卡/容量没变？**
A：重新运行一次 `Install.bat` 即可覆盖成最新版本；旧文件会被备份。

**Q：如何确认我安装的是新版？**
A：看日志里的 `places expanded: 24 of 27 rows now have 99 spot points` 和 `all base garage layouts expanded to 99 spots`。旧版没有这一行。

## 预览（原创示意图，不是游戏截图）



![Before: 1 car per garage. After: 99 spots. Test save 9 → 695 and registration unlocked](assets/gallery-1-before-after.png)

![One-click install: download, run Install.bat, play](assets/gallery-2-install.png)

![Tested: 99 spots each, 9 → 695 in our save, vehicle registered, existing saves work](assets/gallery-3-tested.png)

## 已知限制

- 99 个额外车位点是**复用该车库第一个车位的坐标**生成的。容量、登记、送车 App 按 99 工作；但进入停了很多车的车库时，多出来的车辆模型可能会叠在第一个车位附近。真实铺开 99 个互不重叠的站位需要每个车库各自的坐标，属于后续可改进项。
- 游戏自身的车辆列表最多列 40 辆；本插件把容量提到 695，但列表 UI 仍受它自己的限制。
- 这是 WIP（还在早期）：移除插件后，额外车位里的车会怎样未验证。**先备份存档**，重要车辆不要一次全停进新格子。
- 只适用于当前验证过的环境；游戏或启动器更新后，如果函数地址变化，插件会自动关闭并在日志里说明，不会强行修改。

## 文件清单

| 文件 | 用途 |
| --- | --- |
| `AllGarages99.asi` | 插件本体（复制到 `plugins\` 的就是它） |
| `Install.bat` / `Install.ps1` | 一键安装（自动找目录、备份旧版、复制、校验） |
| `Uninstall.bat` / `Uninstall.ps1` | 一键卸载（移到 `.disabled\`） |
| `Check.bat` / `Check.ps1` | 读日志并判断是否生效 |
| `Common.ps1` | 上面脚本共用的小工具 |
| `assets/` | 原创英文示意图：横幅、图标、3 张画廊图（不是游戏截图） |
| `README.md` | 本说明 |
| `LICENSE` | 本项目脚本/文档的开源许可（MIT） |
| `THIRD_PARTY_NOTICES.txt` | 第三方致谢与许可（MinHook、社区研究项目） |
| `.portwatch` | PortWatch 目录的仓库归属验证行 |

## English (short)

**AllGarages99** expands every base garage to **99 spots** for VODKA + VISE (ViceHook bridge). Verified on VODKA 0.7.7 + VISE 0.6.0.

**Install:** close the game, download the latest zip from **Releases**, extract it, and run `Install.bat`. It finds the runner automatically (or asks you to choose its root folder containing `plugins`, `vise_core.dll` and `ViceHook.dll`). After launching and loading a save, check `<runner>\plugins\AllGarages99.log` for `places expanded` and `all base garage layouts expanded to 99 spots`. `Check.bat` verifies the installation. `Uninstall.bat` disables it.

**Manual install:** copy `AllGarages99.asi` into `<runner>\plugins\`.

**Requirements:** Windows 10/11 x64, VODKA 0.7.7, VISE 0.6.0+ with its ViceHook bridge. This repository contains **no game files, no game screenshots and no game assets**; the graphics in `assets/` are original English illustrations. Offline single-player use only. Back up your save first.

**Known limitation:** the extra 99 spot points reuse the first spot's position; stored cars may overlap visually inside a garage, while capacity/registration/delivery work as 99. The in-game vehicle list still caps its display at 40 entries.

## PortWatch

This repository's PortWatch listing verification token:

portwatch-verify-qldmyg9c9dyi

## License / credits

- Installer, scripts and documentation: MIT — see `LICENSE`.
- Third-party components and research credits: see `THIRD_PARTY_NOTICES.txt`.
- This project is not affiliated with or endorsed by any game publisher or platform.


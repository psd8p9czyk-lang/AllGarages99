param(
    [string]$Path = '',
    [switch]$NoPause
)

$ErrorActionPreference = 'Stop'
$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
. (Join-Path $scriptDir 'Common.ps1')

try {
    Write-Head "AllGarages99 安装程序"

    $payload = Join-Path $scriptDir 'AllGarages99.asi'
    if (-not (Test-Path -LiteralPath $payload -PathType Leaf)) {
        Write-Host "安装包不完整：缺少 AllGarages99.asi。" -ForegroundColor Red
        Write-Host "请重新解压完整的 zip 后再运行 Install.bat。"
        exit 1
    }

    if (Test-GameRunning) {
        Write-Host "检测到游戏正在运行。" -ForegroundColor Yellow
        Write-Host "请先把游戏完全退出（不是最小化），然后再重新运行 Install.bat。"
        exit 1
    }

    $runner = Find-Runner $Path
    if (-not $runner) {
        Write-Host ""
        Write-Host "安装已取消：没有找到可用的 runner 目录。" -ForegroundColor Red
        Write-Host "确认 VODKA + VISE 已安装，并且 runner 根目录里有 plugins、vise_core.dll、ViceHook.dll。"
        exit 1
    }

    Write-Host ""
    Write-Host "runner：$runner" -ForegroundColor Gray
    $plugins = Join-Path $runner 'plugins'
    $target = Join-Path $plugins 'AllGarages99.asi'
    $log = Get-LogPath $runner

    if (Test-Path -LiteralPath $target -PathType Leaf) {
        $bak = "$target.bak-" + (Get-Date -Format 'yyyyMMdd-HHmmss')
        Copy-Item -LiteralPath $target -Destination $bak -Force
        Write-Host "已备份旧插件：$bak" -ForegroundColor Gray
    }

    Copy-Item -LiteralPath $payload -Destination $target -Force
    $h1 = (Get-FileHash -LiteralPath $payload -Algorithm SHA256).Hash
    $h2 = (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash
    if ($h1 -ne $h2) {
        Write-Host "复制后校验失败：文件内容不一致。请检查磁盘空间/权限后重试。" -ForegroundColor Red
        exit 1
    }

    Write-Host ""
    Write-Host "安装成功！" -ForegroundColor Green
    Write-Host "插件位置：$target"
    Write-Host "日志位置：$log"
    Write-Host ""
    Write-Host "下一步：" -ForegroundColor Cyan
    Write-Host "  1. 启动 VODKA，载入你的存档。"
    Write-Host "  2. 等 1–2 秒，打开上面的日志，应看到："
    Write-Host "       places expanded: ... 99 spot points"
    Write-Host "       all base garage layouts expanded to 99 spots"
    Write-Host "  3. 查看登记/车库界面的“已存放”总数（实测从 9 变成 695），登记应解锁。"
    Write-Host ""
    Write-Host "提示：第一次使用前建议先备份存档；完整说明和排错见 README.md。" -ForegroundColor Yellow
    Write-Host "安装器不会改动存档，也不会改动其他插件。"
    exit 0
}
catch {
    Write-Host ""
    Write-Host "安装出错：$($_.Exception.Message)" -ForegroundColor Red
    Write-Host "如果问题持续，请把这段文字和目录结构发到仓库 Issues。"
    exit 1
}

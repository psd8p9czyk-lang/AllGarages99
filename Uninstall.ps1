param(
    [string]$Path = '',
    [switch]$NoPause
)

$ErrorActionPreference = 'Stop'
$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
. (Join-Path $scriptDir 'Common.ps1')

try {
    Write-Head "AllGarages99 卸载程序"

    if (Test-GameRunning) {
        Write-Host "检测到游戏正在运行。" -ForegroundColor Yellow
        Write-Host "请先把游戏完全退出，然后再重新运行 Uninstall.bat。"
        exit 1
    }

    $runner = Find-Runner $Path
    if (-not $runner) {
        Write-Host "没有找到可用的 runner 目录，卸载无法继续。" -ForegroundColor Red
        exit 1
    }

    Write-Host "runner：$runner" -ForegroundColor Gray
    $plugins = Join-Path $runner 'plugins'
    $target = Join-Path $plugins 'AllGarages99.asi'
    if (-not (Test-Path -LiteralPath $target -PathType Leaf)) {
        Write-Host "没有找到 AllGarages99.asi，可能已经卸载过了。" -ForegroundColor Green
        exit 0
    }

    $disabled = Join-Path $plugins '.disabled'
    if (-not (Test-Path -LiteralPath $disabled -PathType Container)) {
        New-Item -ItemType Directory -Path $disabled -Force | Out-Null
    }
    $dest = Join-Path $disabled 'AllGarages99.asi.disabled'
    if (Test-Path -LiteralPath $dest -PathType Leaf) {
        $dest = Join-Path $disabled ('AllGarages99.asi.disabled-' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
    }
    Move-Item -LiteralPath $target -Destination $dest -Force

    Write-Host ""
    Write-Host "卸载完成：插件已移到 .disabled 文件夹。" -ForegroundColor Green
    Write-Host "位置：$dest"
    Write-Host "重启 VODKA 后恢复原版容量。"
    Write-Host ""
    Write-Host "日志和 .bak 备份仍留在 plugins 目录，可以手动删除；它们不会被加载。" -ForegroundColor Gray
    exit 0
}
catch {
    Write-Host ""
    Write-Host "卸载出错：$($_.Exception.Message)" -ForegroundColor Red
    Write-Host "请关闭游戏后重试；如果仍然失败，可手动把 plugins\AllGarages99.asi 改名。"
    exit 1
}

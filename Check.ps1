param(
    [string]$Path = '',
    [switch]$NoPause
)

$ErrorActionPreference = 'Stop'
$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
. (Join-Path $scriptDir 'Common.ps1')

try {
    Write-Head "AllGarages99 状态检查"

    $runner = Find-Runner $Path
    if (-not $runner) {
        Write-Host "没有找到可用的 runner 目录。" -ForegroundColor Red
        exit 1
    }
    Write-Host "runner：$runner" -ForegroundColor Gray
    $plugins = Join-Path $runner 'plugins'
    $target = Join-Path $plugins 'AllGarages99.asi'
    $log = Join-Path $plugins 'AllGarages99.log'

    if (Test-Path -LiteralPath $target -PathType Leaf) {
        $f = Get-Item -LiteralPath $target
        Write-Host "插件文件：已安装（$($f.Length) 字节，$($f.LastWriteTime.ToString('yyyy-MM-dd HH:mm:ss'))）" -ForegroundColor Green
    } else {
        Write-Host "插件文件：未安装（plugins 里没有 AllGarages99.asi）" -ForegroundColor Yellow
    }

    if (-not (Test-Path -LiteralPath $log -PathType Leaf)) {
        Write-Host "日志文件：不存在" -ForegroundColor Yellow
        Write-Host ""
        Write-Host "结论：没有找到运行日志，说明插件还没有被加载。" -ForegroundColor Yellow
        Write-Host "请确认："
        Write-Host "  1. 插件文件在 $plugins\AllGarages99.asi"
        Write-Host "  2. runner 有 VISE 0.6.0+ 且 ViceHook 兼容桥存在"
        Write-Host "  3. 安装后至少启动过一次游戏并载入了存档"
        Write-Host "  4. 安装后重启过 VODKA"
        exit 1
    }

    $f = Get-Item -LiteralPath $log
    Write-Host "日志文件：$log（$($f.Length) 字节，$($f.LastWriteTime.ToString('yyyy-MM-dd HH:mm:ss'))）" -ForegroundColor Gray
    Write-Host ""
    Write-Host "----- 日志最后 18 行 -----" -ForegroundColor DarkGray
    Get-Content -LiteralPath $log -Encoding UTF8 -Tail 18 -ErrorAction SilentlyContinue | ForEach-Object { Write-Host "  $_" }
    Write-Host "----------------------------" -ForegroundColor DarkGray
    Write-Host ""

    $all = (Get-Content -LiteralPath $log -Encoding UTF8 -ErrorAction SilentlyContinue) -join "`n"
    if ($all -match 'places expanded' -and $all -match 'all base garage layouts expanded to 99 spots') {
        Write-Host "结论：插件已生效！" -ForegroundColor Green
        Write-Host "日志里有 places expanded 和 all base garage layouts expanded to 99 spots。"
        Write-Host "如果车库界面容量还没变，请确认安装后重启过 VODKA 并重新载入了存档。"
        exit 0
    }
    if ($all -match 'game code does not match the supported build|hook checksum mismatch') {
        Write-Host "结论：当前版本不支持。" -ForegroundColor Red
        Write-Host "插件已自动关闭。请等待适配当前版本的更新。"
        exit 2
    }
    if ($all -match 'places expanded') {
        Write-Host "结论：车位点已扩展，但基础布局扩展还没有完成。" -ForegroundColor Yellow
        Write-Host "可能是加载还没完成，或发生了异常。请重启 VODKA 再试，并把上面的日志发到 Issues。"
        exit 2
    }
    Write-Host "结论：日志存在，但没看到成功标记。" -ForegroundColor Yellow
    Write-Host "请把上面的日志内容发到仓库 Issues，作者会帮你看。"
    exit 2
}
catch {
    Write-Host ""
    Write-Host "检查出错：$($_.Exception.Message)" -ForegroundColor Red
    exit 1
}

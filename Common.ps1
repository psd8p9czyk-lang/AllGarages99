# AllGarages99 installer helpers - Windows PowerShell 5.1+
$ErrorActionPreference = 'Stop'

function Write-Head([string]$Text) {
    Write-Host ""
    Write-Host "============================================================" -ForegroundColor DarkCyan
    Write-Host "  $Text" -ForegroundColor Cyan
    Write-Host "============================================================" -ForegroundColor DarkCyan
    Write-Host ""
}

function Normalize-RunnerPath([string]$p) {
    if ([string]::IsNullOrWhiteSpace($p)) { return $null }
    $p = $p.Trim().Trim('"').Trim("'")
    try {
        if (Test-Path -LiteralPath $p -PathType Leaf) { $p = Split-Path -Parent $p }
        if (-not (Test-Path -LiteralPath $p -PathType Container)) { return $null }
        $p = (Resolve-Path -LiteralPath $p).Path
        for ($i = 0; $i -lt 3; $i++) {
            $leaf = Split-Path -Leaf $p
            if ($leaf -ieq 'plugins' -or $leaf -ieq 'compat' -or $leaf -ieq '.disabled') {
                $p = Split-Path -Parent $p
                continue
            }
            break
        }
        return $p
    } catch { return $null }
}

function Get-RunnerCheck([string]$dir) {
    $r = @{ Ok = $false; HasPlugins = $false; HasVise = $false; HasBridge = $false; Reason = '' }
    if (-not $dir -or -not (Test-Path -LiteralPath $dir -PathType Container)) {
        $r.Reason = '目录不存在'
        return $r
    }
    $r.HasPlugins = Test-Path -LiteralPath (Join-Path $dir 'plugins') -PathType Container
    $r.HasVise = (Test-Path -LiteralPath (Join-Path $dir 'vise_core.dll') -PathType Leaf) -or `
                 (Test-Path -LiteralPath (Join-Path $dir 'plugins\vise-luau.asi') -PathType Leaf)
    $r.HasBridge = (Test-Path -LiteralPath (Join-Path $dir 'ViceHook.dll') -PathType Leaf) -or `
                   (Test-Path -LiteralPath (Join-Path $dir 'compat\ViceHook.dll') -PathType Leaf) -or `
                   (Test-Path -LiteralPath (Join-Path $dir 'plugins\ViceHook.dll') -PathType Leaf)
    if (-not $r.HasPlugins) { $r.Reason = '缺少 plugins 文件夹' }
    elseif (-not $r.HasVise) { $r.Reason = '没有检测到 VISE（vise_core.dll / vise-luau.asi）' }
    elseif (-not $r.HasBridge) { $r.Reason = '没有检测到 ViceHook 兼容桥（ViceHook.dll）；需要 VISE 0.6.0 或更高版本' }
    else { $r.Ok = $true }
    return $r
}

function Get-RunnerCandidates {
    $out = New-Object System.Collections.Generic.List[string]
    foreach ($pn in @('vodka', 'vodka-launcher')) {
        try {
            Get-Process -Name $pn -ErrorAction SilentlyContinue | ForEach-Object {
                if ($_.Path) {
                    $d = Split-Path -Parent $_.Path
                    if ($d) { $out.Add($d) }
                }
            }
        } catch {}
    }
    $roots = @(
        'D:\Vodka', 'C:\Vodka', 'E:\Vodka', 'F:\Vodka', 'G:\Vodka', 'H:\Vodka',
        (Join-Path $env:USERPROFILE 'Vodka'),
        (Join-Path $env:LOCALAPPDATA 'Vodka'),
        (Join-Path $env:LOCALAPPDATA 'Programs\Vodka'),
        (Join-Path $PSScriptRoot 'Vodka'),
        (Join-Path (Split-Path -Parent $PSScriptRoot) 'Vodka')
    )
    if ($env:ProgramFiles) { $roots += (Join-Path $env:ProgramFiles 'Vodka') }
    if (${env:ProgramFiles(x86)}) { $roots += (Join-Path ${env:ProgramFiles(x86)} 'Vodka') }
    foreach ($r in $roots) { if ($r) { $out.Add($r) } }

    $seen = @{}
    $valid = New-Object System.Collections.Generic.List[string]
    foreach ($raw in $out) {
        $d = Normalize-RunnerPath $raw
        if (-not $d) { continue }
        $key = $d.ToLowerInvariant()
        if ($seen.ContainsKey($key)) { continue }
        $seen[$key] = $true
        $c = Get-RunnerCheck $d
        if ($c.Ok) { $valid.Add($d) }
    }
    return $valid
}

function Select-RunnerFolder {
    Write-Host "自动查找没有找到可用的 runner 目录。" -ForegroundColor Yellow
    Write-Host "请选择 runner 的根目录（里面有 plugins 文件夹、vise_core.dll、ViceHook.dll）。"
    Write-Host ""
    try {
        Add-Type -AssemblyName System.Windows.Forms | Out-Null
        $dlg = New-Object System.Windows.Forms.FolderBrowserDialog
        $dlg.Description = "请选择 runner 根目录（包含 plugins 文件夹与 vise_core.dll）"
        $dlg.ShowNewFolderButton = $false
        if ($dlg.ShowDialog() -eq [System.Windows.Forms.DialogResult]::OK) { return $dlg.SelectedPath }
    } catch {}
    $p = Read-Host "也可以直接输入路径（例如 D:\Vodka），然后按回车"
    return $p
}

function Find-Runner([string]$StartingPath) {
    $candidates = @()
    if ($StartingPath) {
        $d = Normalize-RunnerPath $StartingPath
        if ($d) {
            $c = Get-RunnerCheck $d
            if ($c.Ok) { return $d }
            Write-Host "你提供的路径不可用：$($c.Reason)" -ForegroundColor Red
            Write-Host "路径：$d"
        } else {
            Write-Host "你提供的路径无效：$StartingPath" -ForegroundColor Red
        }
    } else {
        $candidates = @(Get-RunnerCandidates)
    }
    if ($candidates.Count -eq 1) {
        Write-Host "自动检测到 runner：$($candidates[0])" -ForegroundColor Green
        return $candidates[0]
    }
    if ($candidates.Count -gt 1) {
        Write-Host "发现多个可能的 runner 目录：" -ForegroundColor Yellow
        for ($i = 0; $i -lt $candidates.Count; $i++) { Write-Host "  [$($i + 1)] $($candidates[$i])" }
        $sel = Read-Host "输入序号（1-$($candidates.Count)），直接回车使用第 1 个"
        if ([string]::IsNullOrWhiteSpace($sel)) { return $candidates[0] }
        $n = 0
        if ([int]::TryParse($sel, [ref]$n) -and $n -ge 1 -and $n -le $candidates.Count) { return $candidates[$n - 1] }
        Write-Host "序号无效。" -ForegroundColor Red
        return $null
    }
    for ($try = 0; $try -lt 3; $try++) {
        $pick = Select-RunnerFolder
        if ([string]::IsNullOrWhiteSpace($pick)) { continue }
        $d = Normalize-RunnerPath $pick
        if (-not $d) { Write-Host "路径无效，请重试。" -ForegroundColor Red; continue }
        $c = Get-RunnerCheck $d
        if ($c.Ok) { return $d }
        Write-Host "这个目录不能用：$($c.Reason)" -ForegroundColor Red
    }
    return $null
}

function Get-LogPath([string]$runner) { return (Join-Path $runner 'plugins\AllGarages99.log') }

function Test-GameRunning {
    return [bool](Get-Process -Name 'vodka' -ErrorAction SilentlyContinue)
}

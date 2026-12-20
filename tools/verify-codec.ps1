# Exercise libobs on a known HEVC round trip. FFmpeg is a test dependency only.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$ObsRoot,
    [string]$FFmpeg = 'ffmpeg.exe',
    [string]$BuildDir = (Join-Path (Split-Path $PSScriptRoot -Parent) 'build'),
    [switch]$Nvidia,
    [switch]$Mobcam,
    [ValidateRange(0,36000)][int]$PerformanceFrames = 0,
    [switch]$KeepRaw
)
$ErrorActionPreference = 'Stop'
$runtime = (Resolve-Path -LiteralPath (Join-Path $ObsRoot 'bin\64bit')).Path
$exe = (Resolve-Path -LiteralPath (Join-Path $BuildDir 'Release\rota-test.exe')).Path
$plugins = (Resolve-Path -LiteralPath (Join-Path $BuildDir 'plugins')).Path
$ff = (Get-Command $FFmpeg -ErrorAction Stop).Source
$dir = Join-Path (Split-Path $plugins -Parent) ('codec-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $dir | Out-Null
$rgb = Join-Path $dir 'tablet.rgba'
$movie = Join-Path $dir 'tablet.mp4'
$video = Join-Path $dir 'tablet.nv12'
$prev = $env:PATH
function Invoke-SignalCommand {
    param([string]$Program, [string[]]$Arguments)
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Program failed with exit code $LASTEXITCODE" }
}
Push-Location $runtime
try {
    $env:PATH = $runtime + ';' + $prev
    Invoke-SignalCommand $exe @('--generate',$rgb,'120','5')
    $encoder = if ($Nvidia) { @('-c:v','hevc_nvenc','-preset','p4') } else { @('-c:v','libx265','-preset','veryfast') }
    $enc = @('-v','error','-n','-f','rawvideo','-pix_fmt','rgba','-s','1920x1440','-r','60','-i',$rgb,
        '-vf','scale=out_color_matrix=bt709:out_range=tv,format=yuv420p') + $encoder +
        @('-g','120','-bf','0','-b:v','12M','-maxrate','12M','-bufsize','12M','-colorspace','bt709',
        '-color_trc','bt709','-color_primaries','bt709','-color_range','tv','-tag:v','hvc1',$movie)
    Invoke-SignalCommand $ff $enc
    $dec = @('-v','error','-n')
    if ($Nvidia) { $dec += @('-hwaccel','cuda','-hwaccel_output_format','cuda') }
    $dec += @('-i',$movie)
    if ($Nvidia) { $dec += @('-vf','hwdownload,format=nv12') }
    $dec += @('-pix_fmt','nv12','-f','rawvideo',$video)
    Invoke-SignalCommand $ff $dec
    Invoke-SignalCommand $exe @($plugins,$dir,$video)
    if ($Mobcam) { Invoke-SignalCommand $exe @($plugins,$dir,'--mobcam',$video) }
    if ($PerformanceFrames -gt 0) {
        Invoke-SignalCommand $exe @($plugins,$dir,'--benchmark',$video,"$PerformanceFrames")
    }
    Write-Host "Test output: $dir"
} finally {
    $env:PATH = $prev
    Pop-Location
    if (-not $KeepRaw) {
        foreach ($generated in @($rgb,$video)) {
            if (Test-Path -LiteralPath $generated -PathType Leaf) { Remove-Item -LiteralPath $generated }
        }
    }
}

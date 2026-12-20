# Build from a normal PowerShell window. No elevation required.
[CmdletBinding()]
param(
  [string]$ObsRoot,
  [string]$ObsSource,
  [string]$BuildDir = (Join-Path $PSScriptRoot 'build'),
  [string]$Stage,
  [switch]$Tests,
  [switch]$BuildTests
)
$ErrorActionPreference = 'Stop'
function Invoke-CheckedProgram {
  param([string]$Program, [string[]]$Arguments)
  & $Program @Arguments
  if ($LASTEXITCODE -ne 0) { throw "$Program failed ($LASTEXITCODE)" }
}
if (-not $ObsRoot) {
  $uninstall = Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*','HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\*','HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\*' -ErrorAction SilentlyContinue |
    Where-Object { $_.DisplayName -eq 'OBS Studio' } | Select-Object -First 1
  if ($uninstall -and $uninstall.UninstallString) { $ObsRoot = Split-Path ($uninstall.UninstallString.Trim('"')) }
  if (-not $ObsRoot) { $ObsRoot = Join-Path $env:ProgramFiles 'obs-studio' }
}
$ObsRoot = (Resolve-Path -LiteralPath $ObsRoot).Path
$obsDll = Get-Item -LiteralPath (Join-Path $ObsRoot 'bin\64bit\obs.dll')
if ($obsDll.VersionInfo.FileMajorPart -lt 33) { throw 'This distribution targets OBS Studio 33+ (x64).' }
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = $null
$vsVer = $null
if (Test-Path -LiteralPath $vswhere) {
  $vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1
  $vsVer = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationVersion | Select-Object -First 1
}
$cmake = (Get-Command cmake.exe -ErrorAction SilentlyContinue).Source
if (-not $cmake -and $vs) {
  $cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
}
if (-not $cmake -or -not (Test-Path -LiteralPath $cmake)) { throw 'Install CMake 3.24+ and the Visual Studio 2022/2026 x64 C++ workload.' }
$generatorArgs = @()
if ($vsVer -match '^18\.') { $generatorArgs = @('-G','Visual Studio 18 2026') }
elseif ($vsVer -match '^17\.') { $generatorArgs = @('-G','Visual Studio 17 2022') }
$BuildDir = [System.IO.Path]::GetFullPath($BuildDir)
if (-not $Stage) { $Stage = Join-Path $BuildDir 'plugins' }
if (-not $ObsSource) {
  $ObsSource = Join-Path $BuildDir '_deps\obs-33.0.3'
  if (-not (Test-Path (Join-Path $ObsSource 'libobs\obs-module.h'))) {
    if (Test-Path -LiteralPath $ObsSource) { Remove-Item -LiteralPath $ObsSource -Recurse -Force }
    Invoke-CheckedProgram git @('clone','--filter=blob:none','--sparse','--depth','1','--branch','33.0.3','https://github.com/obsproject/obs-studio.git',$ObsSource)
    Invoke-CheckedProgram git @('-C',$ObsSource,'sparse-checkout','set','libobs','deps/w32-pthreads')
  }
  if ((& git -C $ObsSource rev-parse HEAD) -ne 'f2aa9ce69caa7239ef26660b5889de4f53d9880e') { throw 'Unexpected OBS checkout' }
}
$ObsSource = (Resolve-Path -LiteralPath $ObsSource).Path
$testsFlag = if ($Tests -or $BuildTests) { 'ON' } else { 'OFF' }
Invoke-CheckedProgram $cmake (@('-S',$PSScriptRoot,'-B',$BuildDir) + $generatorArgs + @('-A','x64',"-DOBS_SOURCE_DIR=$ObsSource","-DOBS_ROOT=$ObsRoot","-DROTA_BUILD_TESTS=$testsFlag"))
Invoke-CheckedProgram $cmake @('--build',$BuildDir,'--config','Release','--parallel')
Invoke-CheckedProgram $cmake @('--install',$BuildDir,'--config','Release','--prefix',$Stage)
if ($Tests) {
  $testExe = Join-Path $BuildDir 'Release\rota-test.exe'
  $dst = Join-Path $BuildDir 'test-output'
  New-Item -ItemType Directory -Force -Path $dst | Out-Null
  $Stage = (Resolve-Path -LiteralPath $Stage).Path
  $oldPath = $env:PATH
  Push-Location (Join-Path $ObsRoot 'bin\64bit')
  try {
    $env:PATH = (Get-Location).Path + ';' + $oldPath
    Invoke-CheckedProgram $testExe @($Stage,$dst)
  } finally {
    Pop-Location
    $env:PATH = $oldPath
  }
}

# SPDX-License-Identifier: GPL-3.0-or-later
[CmdletBinding()]
param(
    [string]$Stage,
    [string]$OutputDir,
    [string]$Iscc = 'ISCC.exe'
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
if (-not $Stage) { $Stage = Join-Path $repo 'build\plugins' }
if (-not $OutputDir) { $OutputDir = Join-Path $repo 'dist' }
$stagePath = (Resolve-Path -LiteralPath $Stage).Path
$moduleName = 'obs-rotaeno-gimbal'
$module = Join-Path $stagePath $moduleName
$dll = Get-Item -LiteralPath (Join-Path $module "$moduleName.dll")
$version = $dll.VersionInfo.FileVersion
$project = Get-Content -LiteralPath (Join-Path $repo 'CMakeLists.txt') -Raw
if ($project -notmatch 'project\(obs-rotaeno-gimbal VERSION (\d+\.\d+\.\d+) LANGUAGES CXX\)' -or $version -ne $Matches[1]) {
    throw "The staged DLL ($version) does not match the source version."
}
$output = [IO.Path]::GetFullPath($OutputDir)
[void][IO.Directory]::CreateDirectory($output)
$name = "RotaGimbal-$version"
$installer = Join-Path $output "$name-Win64-Setup.exe"
$portable = Join-Path $output "$name-Win64.zip"
$source = Join-Path $output "$name-source.zip"
$checksums = Join-Path $output "$name-SHA256SUMS.txt"
foreach ($file in @($installer, $portable, $source, $checksums)) {
    if (Test-Path -LiteralPath $file) { throw "Output already exists: $file" }
}

# Only these payload files are distributed, even if the staging directory
# contains files from an earlier local build.
$payload = @("$moduleName.dll", 'data\rota.effect', 'data\locale\en-US.ini', 'data\locale\zh-CN.ini')
foreach ($file in $payload) { Get-Item -LiteralPath (Join-Path $module $file) | Out-Null }
& $Iscc "/DStageDir=$stagePath" "/O$output" (Join-Path $repo 'package\setup.iss')
if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $installer -PathType Leaf)) {
    throw 'Installer build failed.'
}

Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::Open($portable, [IO.Compression.ZipArchiveMode]::Create)
try {
    foreach ($file in $payload) {
        [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
            $archive, (Join-Path $module $file), "$moduleName/$($file.Replace('\','/'))")
    }
    [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, (Join-Path $repo 'package\PORTABLE.md'), 'README.md')
    [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, (Join-Path $repo 'LICENSE'), 'LICENSE.txt')
} finally {
    $archive.Dispose()
}

$sourceItems = @('.github','.gitignore','.gitattributes','CMakeLists.txt','build.ps1','LICENSE','README.md','README.en.md',
                 'CHANGELOG.md','BUILD.md','TESTING.md','docs','data','package','src','tests','tools')
& tar.exe -a -cf $source -C $repo @sourceItems
if ($LASTEXITCODE -ne 0) { throw 'Source archive build failed.' }

$hashLines = foreach ($file in @($installer, $portable, $source)) {
    $hash = Get-FileHash -LiteralPath $file -Algorithm SHA256
    "$($hash.Hash.ToLowerInvariant())  $(Split-Path -Leaf $file)"
}
$hashLines | Set-Content -LiteralPath $checksums -Encoding ascii
Get-Item -LiteralPath $installer,$portable,$source,$checksums

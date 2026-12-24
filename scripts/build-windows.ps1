[CmdletBinding()]
param(
  [string]$BuildDirectory = 'build-windows',
  [switch]$Package,
  [switch]$BundleMemeSamples
)

$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$cmake = Get-Command cmake -ErrorAction SilentlyContinue
if ($cmake) {
  $cmakePath = $cmake.Source
} else {
  $cmakePath = (Get-ChildItem "$projectRoot/.tools/cmake-*/bin/cmake.exe" | Select-Object -First 1).FullName
}
if (!$cmakePath) { throw 'CMake 3.21 or newer is required.' }

$vswhere = "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe"
if (!(Test-Path $vswhere)) { throw 'Install Visual Studio C++ Build Tools and a Windows SDK.' }
$major = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationVersion
if (!$major) { throw 'Visual Studio C++ tools are required.' }
$generator = switch ($major.Split('.')[0]) {
  '16' { 'Visual Studio 16 2019' }
  '17' { 'Visual Studio 17 2022' }
  default { throw "Unsupported Visual Studio version $major" }
}
$buildPath = [IO.Path]::GetFullPath((Join-Path $projectRoot $BuildDirectory))
$arguments = @('-S', $projectRoot, '-B', $buildPath, '-G', $generator, '-A', 'x64', '-DIPLUG_DEPLOY_PLUGINS=OFF')
$arguments += if ($BundleMemeSamples) { '-DSOSORRY_BUNDLE_MEME_SAMPLES=ON' } else { '-DSOSORRY_BUNDLE_MEME_SAMPLES=OFF' }
if (Test-Path "$projectRoot/.tools/wil/CMakeLists.txt") {
  $arguments += "-DFETCHCONTENT_SOURCE_DIR_WIL=$projectRoot/.tools/wil"
}
& $cmakePath @arguments
if ($LASTEXITCODE) { throw 'CMake configure failed.' }
& $cmakePath --build $buildPath --config Release --parallel
if ($LASTEXITCODE) { throw 'Windows build failed.' }
& (Join-Path (Split-Path $cmakePath) 'ctest.exe') --test-dir $buildPath -C Release --output-on-failure
if ($LASTEXITCODE) { throw 'Windows tests failed.' }

if ($Package) {
  & "$PSScriptRoot/package-windows.ps1" -BuildDirectory $BuildDirectory
}

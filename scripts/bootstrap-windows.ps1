[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$iplug = Join-Path $root 'deps/iPlug2'
$revision = '04619fa22e87946e4a01a95dff5b0c7fb4d91f2b'

function Invoke-Git {
  & git @args
  if ($LASTEXITCODE) { throw "Git failed: $args" }
}
function Initialize-Repository([string]$Path, [string]$Url, [string]$Revision, [string]$Probe) {
  $ready = Join-Path $Path $Probe
  if (Test-Path -LiteralPath $ready) {
    if (!(Test-Path -LiteralPath (Join-Path $Path '.git'))) {
      Write-Host "Using existing dependency at $Path"
      return
    }
    $head = Invoke-Git -C $Path rev-parse HEAD
    if ($head -eq $Revision) { return }
    throw "Existing dependency at $Path is at $head, expected $Revision. Use a clean source directory to install pinned dependencies."
  }
  New-Item -ItemType Directory -Path $Path -Force | Out-Null
  $existing = @(Get-ChildItem -LiteralPath $Path -Force | Where-Object Name -ne '.git')
  if ($existing.Count -gt 0 -and
      ($existing.Count -ne 1 -or $existing[0].Name -ine 'readme.md' -and $existing[0].Name -ine 'readme.txt' -or
        !(Test-Path -LiteralPath (Join-Path $iplug '.git')))) {
    throw "Incomplete dependency at $Path contains local files. Use a clean source directory."
  }
  if ($existing.Count -eq 1) {
    $placeholder = [IO.Path]::GetFullPath($existing[0].FullName).Substring($iplug.Length + 1).Replace('\','/')
    $changes = Invoke-Git -C $iplug diff --name-only HEAD -- $placeholder
    Invoke-Git -C $iplug ls-files --error-unmatch -- $placeholder | Out-Null
    if ($changes) { throw "Dependency placeholder has local changes: $placeholder" }
  }
  Invoke-Git -C $Path init --quiet
  # A default remote is needed to resolve relative SDK submodule URLs.
  Invoke-Git -C $Path config remote.origin.url $Url
  Invoke-Git -C $Path fetch --quiet --depth 1 $Url $Revision
  # Only the upstream iPlug2 placeholder is allowed to be replaced here.
  if ($existing.Count -eq 1) {
    Invoke-Git -C $Path -c advice.detachedHead=false checkout --quiet --force --detach FETCH_HEAD
  } else {
    Invoke-Git -C $Path -c advice.detachedHead=false checkout --quiet --detach FETCH_HEAD
  }
  if (!(Test-Path -LiteralPath $ready)) { throw "Missing dependency file $ready" }
}

Initialize-Repository $iplug 'https://github.com/iPlug2/iPlug2.git' $revision 'iPlug2.cmake'
$sdk = Join-Path $iplug 'Dependencies/IPlug'
$vst = Join-Path $sdk 'VST3_SDK'
Initialize-Repository $vst 'https://github.com/steinbergmedia/vst3sdk.git' '3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96' 'LICENSE.txt'
if (!(Test-Path -LiteralPath (Join-Path $vst 'public.sdk/source/main/pluginfactory.cpp')) -or
    !(Test-Path -LiteralPath (Join-Path $vst 'base/source/fobject.h')) -or
    !(Test-Path -LiteralPath (Join-Path $vst 'pluginterfaces/vst/ivstcomponent.h'))) {
  # The immutable parent tree pins these three submodules.
  Invoke-Git -C $vst config remote.origin.url 'https://github.com/steinbergmedia/vst3sdk.git'
  Invoke-Git -C $vst submodule sync -- base pluginterfaces public.sdk
  Invoke-Git -C $vst submodule update --init --depth 1 base pluginterfaces public.sdk
}
Initialize-Repository (Join-Path $sdk 'CLAP_SDK') 'https://github.com/free-audio/clap.git' 'e0657772aac32bb40ab383d9bc2e342ee77aab6a' 'include/clap/clap.h'
Initialize-Repository (Join-Path $sdk 'CLAP_HELPERS') 'https://github.com/free-audio/clap-helpers.git' 'a380c978f429103e08afc1d17e9efbf3e3c96ee2' 'include/clap/helpers/plugin.hh'
$patch = Join-Path $PSScriptRoot 'patches/iplug2-windows.patch'
& git -C $iplug apply --ignore-space-change --reverse --check $patch 2>$null
if ($LASTEXITCODE) { Invoke-Git -C $iplug apply --ignore-space-change $patch }
Write-Host 'Windows dependencies are ready.'

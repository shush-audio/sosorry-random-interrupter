[CmdletBinding()]
param(
  [string]$BuildDirectory = 'build-windows',
  [string]$MakeNSIS = '',
  [switch]$Sign,
  [string]$CertificateThumbprint = $env:SOSORRY_SIGNING_THUMBPRINT,
  [switch]$MachineCertificateStore,
  [string]$TimestampUrl = 'http://timestamp.digicert.com',
  [string]$SignTool = ''
)

$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$outputDirectory = Join-Path $projectRoot "$BuildDirectory/out"
$dist = Join-Path $projectRoot 'dist'
$config = Get-Content "$projectRoot/config.h" -Raw
function Get-ProductSetting([string]$Name) {
  $match = [regex]::Match($config, "(?m)^#define $Name `"([^`"]+)`"")
  if (!$match.Success) { throw "Missing product setting $Name in config.h." }
  $match.Groups[1].Value
}
$version = Get-ProductSetting PLUG_VERSION_STR
$publisher = Get-ProductSetting PLUG_MFR
$author = Get-ProductSetting PLUG_AUTHOR
$copyright = Get-ProductSetting PLUG_COPYRIGHT_STR

if (!$MakeNSIS) {
  $compiler = Get-Command makensis -ErrorAction SilentlyContinue
  if ($compiler) { $MakeNSIS = $compiler.Source }
  else {
    $MakeNSIS = (Get-ChildItem "$projectRoot/.tools/nsis-*/Bin/makensis.exe" |
      Sort-Object { try { [version]($_.Directory.Parent.Name -replace '^nsis-','') } catch { [version]'0.0' } } -Descending |
      Select-Object -First 1).FullName
  }
}
if (!$MakeNSIS -or !(Test-Path -LiteralPath $MakeNSIS -PathType Leaf)) {
  throw 'Provide -MakeNSIS or put portable NSIS under .tools.'
}
$MakeNSIS = (Resolve-Path -LiteralPath $MakeNSIS).Path

$signArgs = @()
$verifyArgs = @('verify', '/pa', '/v', '/tw')
$nsisSignArgs = @()
if ($Sign) {
  if (!$CertificateThumbprint) { throw 'Signed packages require -CertificateThumbprint or SOSORRY_SIGNING_THUMBPRINT.' }
  $thumbprint = $CertificateThumbprint -replace '\s',''
  if ($thumbprint -notmatch '^[A-Fa-f0-9]{40}$') { throw 'Expected a 40-digit Windows code-signing certificate thumbprint.' }
  if ($TimestampUrl -notmatch '^https?://[A-Za-z0-9._:/-]+$') { throw 'Supply an HTTP(S) RFC 3161 timestamp URL.' }
  $store = if ($MachineCertificateStore) { 'LocalMachine' } else { 'CurrentUser' }
  $cert = Get-ChildItem "Cert:\$store\My" -CodeSigningCert | Where-Object Thumbprint -eq $thumbprint | Select-Object -First 1
  $now = Get-Date
  if (!$cert -or !$cert.HasPrivateKey -or $cert.NotBefore -gt $now -or $cert.NotAfter -le $now) {
    throw "No currently valid code-signing certificate with private key matched that thumbprint in Cert:\$store\My."
  }
  # Signed installers need NSIS support for signing the generated uninstaller.
  $nsisVersionText = & $MakeNSIS /VERSION
  $nsisVersion = [regex]::Match(($nsisVersionText -join ' '), '\d+\.\d+')
  if (!$nsisVersion.Success -or [version]$nsisVersion.Value -lt [version]'3.10') {
    throw "Signing requires NSIS 3.10 or newer. Supply -MakeNSIS pointing to a supported compiler."
  }
  if (!$SignTool) {
    $tool = Get-Command signtool.exe -ErrorAction SilentlyContinue
    if ($tool) { $SignTool = $tool.Source }
    else {
      $sdkBins = "${env:ProgramFiles(x86)}/Windows Kits/10/bin"
      $SignTool = (Get-ChildItem "$sdkBins/*/x64/signtool.exe" | Sort-Object { [version]$_.Directory.Parent.Name } -Descending | Select-Object -First 1).FullName
    }
  }
  if (!$SignTool -or !(Test-Path -LiteralPath $SignTool -PathType Leaf)) { throw 'Windows SDK SignTool was not found.' }
  $SignTool = (Resolve-Path -LiteralPath $SignTool).Path
  $storeFlag = if ($MachineCertificateStore) { '/sm' } else { '' }
  $signArgs = @('sign') + @($storeFlag | Where-Object { $_ }) + @('/sha1', $thumbprint, '/fd', 'SHA256', '/tr', $TimestampUrl, '/td', 'SHA256')
  $nsisSignArgs = @("/DSIGN_TOOL=$SignTool", "/DSIGN_STORE_FLAG=$storeFlag", "/DSIGN_THUMBPRINT=$thumbprint", "/DSIGN_TIMESTAMP=$TimestampUrl")
  Write-Host "Signing publisher: $($cert.Subject)"
} else {
  Write-Warning 'Building unsigned Windows test packages.'
}

function Invoke-ReleaseSignature([string]$File) {
  & $SignTool @signArgs $File
  if ($LASTEXITCODE) { throw "Signing failed for $File." }
  & $SignTool @verifyArgs $File
  if ($LASTEXITCODE) { throw "Authenticode verification failed for $File." }
}

# Keep generated files out of dist until every requested step succeeds.
$stage = Join-Path $projectRoot "$BuildDirectory/package-$([Guid]::NewGuid().ToString('N'))"
$payload = Join-Path $stage 'payload'
New-Item -ItemType Directory -Force -Path $payload, "$payload/SoSorry.vst3/Contents/x86_64-win", "$payload/licenses", $dist | Out-Null
$artifacts = [ordered]@{
  app = 'SoSorry.exe'
  vst3 = 'SoSorry.vst3/Contents/x86_64-win/SoSorry.vst3'
  clap = 'SoSorry.clap'
}

foreach ($file in $artifacts.Values) {
  if (!(Test-Path -LiteralPath "$outputDirectory/$file")) { throw "Missing artifact $file" }
  Copy-Item -LiteralPath "$outputDirectory/$file" -Destination "$payload/$file"
  if ($Sign) { Invoke-ReleaseSignature "$payload/$file" }
}

Copy-Item "$projectRoot/LICENSE" "$payload/licenses/SoSorry-MIT.txt"
Copy-Item "$projectRoot/deps/iPlug2/LICENSE.txt" "$payload/licenses/iPlug2.txt"
Copy-Item "$projectRoot/deps/iPlug2/Dependencies/IPlug/VST3_SDK/LICENSE.txt" "$payload/licenses/VST3-SDK.txt"
Copy-Item "$projectRoot/deps/iPlug2/Dependencies/IPlug/CLAP_SDK/LICENSE" "$payload/licenses/CLAP-SDK.txt"
Copy-Item "$projectRoot/deps/iPlug2/Dependencies/IPlug/CLAP_HELPERS/LICENSE" "$payload/licenses/CLAP-Helpers.txt"
Copy-Item "$projectRoot/resources/fonts/OFL-*.txt" "$payload/licenses"
Copy-Item "$projectRoot/resources/fonts/LICENSE-Roboto.txt" "$payload/licenses"
Copy-Item "$projectRoot/resources/THIRD-PARTY-NOTICES.txt" "$payload/licenses"

$prefix = "SoSorry-$version-windows-x64"
if (!$Sign) { $prefix += '-unsigned' }
$installer = Join-Path $stage "$prefix-setup.exe"
$nsis = @('/INPUTCHARSET', 'UTF8', "/DSOURCE_DIR=$projectRoot", "/DPAYLOAD_DIR=$payload", "/DOUTPUT_FILE=$installer",
          "/DVERSION=$version", "/DPUBLISHER=$publisher", "/DAUTHOR=$author", "/DCOPYRIGHT=$copyright")
& $MakeNSIS @nsis @nsisSignArgs "$PSScriptRoot/windows-installer.nsi"
if ($LASTEXITCODE) { throw 'Installer compilation failed.' }
if ($Sign) { Invoke-ReleaseSignature $installer }

$outputFiles = @($installer)
foreach ($format in $artifacts.Keys) {
  $item = if ($format -eq 'vst3') { 'SoSorry.vst3' } else { $artifacts[$format] }
  $archive = Join-Path $stage "$prefix-$format.zip"
  Compress-Archive -Path "$payload/$item", "$payload/licenses" -DestinationPath $archive
  $outputFiles += $archive
}

foreach ($file in $outputFiles) {
  $destination = Join-Path $dist (Split-Path $file -Leaf)
  Copy-Item -LiteralPath $file -Destination $destination -Force
  Get-Item -LiteralPath $destination
}
Write-Host "Packaging workspace: $stage"

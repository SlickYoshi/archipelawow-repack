# Installs ONLY into an explicitly selected, copied private WoW client. No server changes.
[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$Client,[Parameter(Mandatory=$true)][string]$Rom,[switch]$ConfirmTestCopy)
$ErrorActionPreference='Stop'
if (-not $ConfirmTestCopy) { throw 'Use a separate COPY of the WoW client, then pass -ConfirmTestCopy.' }
$root=(Resolve-Path -LiteralPath $Client).Path
$romPath=(Resolve-Path -LiteralPath $Rom).Path
$exe=Join-Path $root 'Wow.exe'
if ((Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash.ToLowerInvariant() -ne 'aa63a5750d60ef16746c686b3d5e26876d98953eab08b1c026cd0faf78e88cb8') { throw 'Wrong Wow.exe fingerprint. No files changed.' }
if ((Get-Item -LiteralPath $romPath).Length -ne 8388608 -or (Get-FileHash -LiteralPath $romPath -Algorithm SHA1).Hash.ToLowerInvariant() -ne '9bef1128717f958171a4afac3ed78ee2bb4e86ce') { throw 'Wrong US ROM. No files changed.' }
if (Get-Process -Name Wow -ErrorAction SilentlyContinue) { throw 'Close all WoW clients first.' }
$files=@('d3d9.dll','WarcraftXL.dll','MarioRuntime','Extensions\MarioWorldTest')
foreach ($f in $files) {
 if (!(Test-Path -LiteralPath (Join-Path $PSScriptRoot $f))) { throw "Build artifact missing $f" }
 if (Test-Path -LiteralPath (Join-Path $root $f)) { throw "Existing $f; refusing to overwrite another mod." }
}
$created=New-Object 'System.Collections.Generic.List[string]'
try {
 foreach ($f in $files) {
  $target=Join-Path $root $f
  $parent=Split-Path -Parent $target
  New-Item -ItemType Directory -Force -Path $parent | Out-Null
  $created.Add($target)
  Copy-Item -LiteralPath (Join-Path $PSScriptRoot $f) -Destination $target -Recurse
 }
 Copy-Item -LiteralPath $romPath -Destination (Join-Path $root 'MarioRuntime\baserom.us.z64')
 Write-Host 'Installed in test copy. Wow.exe unchanged. Use D3D9, enter world, stand still on flat open ground, Ctrl+F8.'
} catch {
 foreach ($f in $created) { if (Test-Path -LiteralPath $f) { Remove-Item -LiteralPath $f -Recurse -Force } }
 throw
}

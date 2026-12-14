# Upgrade an EXISTING v0.5.x client test copy. Does not touch the server or data files.
[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$Client,[switch]$ConfirmTestCopy)
$ErrorActionPreference='Stop'
if (-not $ConfirmTestCopy) {throw 'Select a separate test copy of your private WoW client and pass -ConfirmTestCopy.'}
if (Get-Process -Name Wow -ErrorAction SilentlyContinue) {throw 'Close all WoW clients first.'}
$root=(Resolve-Path -LiteralPath $Client).Path
$info=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'BuildInfo.json') -Raw | ConvertFrom-Json
if ($info.Version -ne '0.8.0') {throw 'Wrong artifact version; download Mario-Physics-Client-v0.8.0.'}
$exe=Join-Path $root 'Wow.exe'
if ((Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash.ToLowerInvariant() -ne 'aa63a5750d60ef16746c686b3d5e26876d98953eab08b1c026cd0faf78e88cb8') {throw 'Wrong Wow.exe; nothing changed.'}
$rom=Join-Path $root 'MarioRuntime\baserom.us.z64'
if ((Get-Item -LiteralPath $rom).Length -ne 8388608 -or (Get-FileHash -LiteralPath $rom -Algorithm SHA1).Hash.ToLowerInvariant() -ne '9bef1128717f958171a4afac3ed78ee2bb4e86ce') {throw 'Wrong ROM; nothing changed.'}
foreach($f in @('d3d9.dll','WarcraftXL.dll','MarioRuntime\sm64.dll','MarioRuntime\libmario_bridge.dll')){if(!(Test-Path -LiteralPath (Join-Path $root $f) -PathType Leaf)){throw "Missing existing framework/runtime $f; use existing v0.5.x client copy."}}
$files=@('Extensions\MarioWorldTest\MarioWorldTest.dll','MarioRuntime\libmario_client_host.dll')
foreach($f in $files){
 $source=Join-Path $PSScriptRoot $f; $dest=Join-Path $root $f
 if(!(Test-Path -LiteralPath $dest -PathType Leaf)){throw "Missing installed $f"}
 $entry=$info.Files.PSObject.Properties[$f.Replace('\','/')];if(!$entry){throw "Manifest missing $f"}
 if((Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash -ne $entry.Value){throw "Artifact hash mismatch: $f"}
}
$backup=Join-Path $root ('MarioBackups\before-v080-'+(Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
foreach($f in $files){$dest=Join-Path $backup $f;New-Item -ItemType Directory -Force -Path (Split-Path -Parent $dest)|Out-Null;Copy-Item -LiteralPath (Join-Path $root $f) -Destination $dest}
try{
 foreach($f in $files){Copy-Item -LiteralPath (Join-Path $PSScriptRoot $f) -Destination (Join-Path $root $f) -Force; if((Get-FileHash -LiteralPath (Join-Path $root $f) -Algorithm SHA256).Hash -ne $info.Files.PSObject.Properties[$f.Replace('\','/')].Value){throw "Installed hash mismatch: $f"}}
}catch{foreach($f in $files){Copy-Item -LiteralPath (Join-Path $backup $f) -Destination (Join-Path $root $f) -Force};throw}
Write-Host "Installed Mario Player Model 0.8.0 into $root"
Write-Host "Original DLL backups: $backup"
Write-Host 'Launch Wow.exe directly from this directory, equip Mario Fists. Expect wxl-core.log v800 and Renderer build=800. Ctrl+F8 restores the original character; F9 opens player-model panel.'

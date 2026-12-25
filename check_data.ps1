# check_data.ps1 - is output\data_daohui the package that passed its check?
#
# tools\package_daohui_data.py of rime-asus-zhuyin writes
# output\data_daohui.checked ("<sha256>  <relative path>" of every file) only
# when its --check found nothing wrong, and deletes it when it starts again.
# install.nsi packs output\data_daohui with wildcards, so without this a
# half-built package, or one that failed its check, would go into the
# installer. build_daohui.bat runs this before makensis.
#
# Exit code 0: every file is the listed one and there is no other file.
param([string]$Data = (Join-Path $PSScriptRoot 'output\data_daohui'))
$ErrorActionPreference = 'Stop'
$list = "$Data.checked"
$again = 'Run tools\package_daohui_data.py of rime-asus-zhuyin again.'
if (-not (Test-Path -LiteralPath $list)) {
  Write-Host "Error: $list missing: the data package did not pass its check. $again"
  exit 1
}
$want = @{}
foreach ($line in [IO.File]::ReadAllLines($list)) {
  if ($line -match '^([0-9a-f]{64})  (.+)$') { $want[$Matches[2]] = $Matches[1] }
}
if ($want.Count -eq 0) {
  Write-Host "Error: $list names no file. $again"
  exit 1
}
$root = (Resolve-Path -LiteralPath $Data).ProviderPath.TrimEnd('\') + '\'
$bad = @()
$seen = @{}
$sha = [Security.Cryptography.SHA256]::Create()
foreach ($file in [IO.Directory]::GetFiles($root, '*', 'AllDirectories')) {
  $name = $file.Substring($root.Length)
  $seen[$name] = $true
  if (-not $want.ContainsKey($name)) { $bad += "not checked: $name"; continue }
  $stream = [IO.File]::OpenRead($file)
  try { $hash = -join ($sha.ComputeHash($stream) | ForEach-Object { $_.ToString('x2') }) } finally { $stream.Close() }
  if ($hash -ne $want[$name]) { $bad += "changed since the check: $name" }
}
foreach ($name in $want.Keys) { if (-not $seen.ContainsKey($name)) { $bad += "missing: $name" } }
if ($bad) {
  $bad | Sort-Object | ForEach-Object { Write-Host "  $_" }
  Write-Host "Error: $Data is not the package that passed its check. $again"
  exit 1
}
Write-Host "Data package: $($seen.Count) files, as checked"
exit 0

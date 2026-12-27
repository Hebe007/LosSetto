# Packs the player's zip (GtaAcLink.zip) from finished parts. GitHub's build runs it; so can you, after building the
# GTA script (cmake, Release) and the track builder (PyInstaller, see .github/workflows/build.yml):
#   powershell -NoProfile -ExecutionPolicy Bypass -File installer\pack.ps1 -Surfacegen build\dist_py\surfacegen
param([string]$Asi = "build\gta\Release\GtaAcLink.asi", [string]$Surfacegen = "dist_py\surfacegen",
      [string]$Version = "", [string]$Out = "pkg")
$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"
$repo = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot "common.ps1")
function In-Repo($p) { if ([IO.Path]::IsPathRooted($p)) { return $p } else { return Join-Path $repo $p } }
$Asi = In-Repo $Asi
$Surfacegen = In-Repo $Surfacegen
$Out = In-Repo $Out
if (-not $Version) { $Version = "$(Get-Date -Format yyyy.MM.dd)-$(git -C $repo rev-parse --short=7 HEAD)" }

$p = Join-Path $Out "GtaAcLink"
$zip = Join-Path $Out "GtaAcLink.zip"
foreach ($old in @($p, $zip)) { if (Test-Path -LiteralPath $old) { Remove-Item -LiteralPath $old -Recurse -Force } }
foreach ($d in @("gta", "ac\GtaLink", "tools\surfacegen", "tools\gtaextract-src")) { New-Item -ItemType Directory -Force (Join-Path $p $d) | Out-Null }
foreach ($f in @("setup.bat", "setup.ps1", "common.ps1", "uninstall.bat", "uninstall.ps1", "tested_versions.txt", "README.txt")) {
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot $f) -Destination $p
}
Copy-Item -LiteralPath (Join-Path $repo "LICENSE") -Destination (Join-Path $p "LICENSE.txt")
Set-Content -LiteralPath (Join-Path $p "version.txt") -Value $Version
Copy-Item -LiteralPath $Asi -Destination (Join-Path $p "gta")
Copy-Item -LiteralPath (Join-Path $repo "gta\gta_link.ini") -Destination (Join-Path $p "gta")
Copy-Item (Join-Path $repo "csp\GtaLink\*") (Join-Path $p "ac\GtaLink") -Recurse
Copy-Item (Join-Path $Surfacegen "*") (Join-Path $p "tools\surfacegen") -Recurse
Copy-Item (Join-Path $repo "tools\gtaextract\*.cs"), (Join-Path $repo "tools\gtaextract\GtaExtract.csproj") (Join-Path $p "tools\gtaextract-src")

$missing = @(Missing-Parts $p)
if ($missing.Count -gt 0) { Write-Host "not packed, missing: $($missing -join ', ')"; exit 1 }
# never in the zip: CodeWalker (no licence to pass it on), ScriptHookV, anything made from Rockstar's files
$bad = @(Get-ChildItem -LiteralPath $p -Recurse -File | Where-Object { $_.Name -match '^(CodeWalker|GtaExtract\.(exe|dll)|ScriptHookV|dinput8|xinput1_4)|\.(kn5|gtac|npz|ybn|rpf)$' })
if ($bad.Count -gt 0) { Write-Host "not packed, must not be shipped: $($bad.Name -join ', ')"; exit 1 }
Compress-Archive -Path $p -DestinationPath $zip
Write-Host "packed $zip ($([int]((Get-Item $zip).Length / 1MB)) MB), version $Version"

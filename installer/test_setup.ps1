# Installs the real download (GtaAcLink.zip) on a pretend PC, twice, and uninstalls it. Fake games in a temporary
# folder: nothing of your own is touched. GitHub's build runs it on a fresh Windows:
#   powershell -NoProfile -ExecutionPolicy Bypass -File installer\test_setup.ps1 -Zip pkg\GtaAcLink.zip [-Reader]
# -Reader (minutes, 350 MB of downloads): also lets the setup fetch CodeWalker and .NET and build the collision reader.
# The fake GTA has no map, so the setup has to stop right after that, and say why. The track builder from the zip then
# makes a small track from the reader's own test data.
param([Parameter(Mandatory = $true)][string]$Zip, [switch]$Reader)
$ErrorActionPreference = "Stop"
$script:fail = 0
function Check($what, $ok) { if ($ok) { Write-Host "ok   $what" } else { Write-Host "FAIL $what"; $script:fail++ } }
# what .NET can leave in Windows itself: its folder on the user's search path, a certificate for web developers
function Windows-Leftovers {
    $path = (Get-Item "HKCU:\Environment").GetValue("Path", "", "DoNotExpandEnvironmentNames")
    $certs = @(Get-ChildItem Cert:\CurrentUser\My | ForEach-Object { $_.Thumbprint } | Sort-Object)
    return "$path | $($certs -join ' ')"
}
function Touch($p) { New-Item -ItemType Directory -Force (Split-Path $p) | Out-Null; Set-Content -LiteralPath $p -Value "x" }

$Zip = (Resolve-Path -LiteralPath $Zip).Path
$pc = Join-Path $env:TEMP ("lossetto pc " + [guid]::NewGuid().ToString("N").Substring(0, 8))
$oldPath = $env:Path
if (Test-Path "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\LosSetto") {
    Write-Host "Los Setto is installed on this PC: this test would take over its entry in Windows' app list. Not started."
    exit 1
}
try {
    $gta = Join-Path $pc "Epic Games [SSD]\GTAVEnhanced"; Touch (Join-Path $gta "GTA5_Enhanced.exe")
    $ac = Join-Path $pc "steamapps\common\assettocorsa"; Touch (Join-Path $ac "acs.exe")
    $local = Join-Path $pc "Users\Jan de Vries\AppData\Local"; $docs = Join-Path $pc "Users\Jan de Vries\Documents"
    foreach ($d in @($local, $docs)) { New-Item -ItemType Directory -Force $d | Out-Null }
    Touch (Join-Path $docs "GtaAcLink\settings.ini")
    $sid = [Security.Principal.WindowsIdentity]::GetCurrent().User.Value
    $down = Join-Path $pc "Downloads\GtaAcLink (1)"
    Expand-Archive -LiteralPath $Zip -DestinationPath $down
    $here = Join-Path $down "GtaAcLink"
    foreach ($f in Get-ChildItem -LiteralPath $here -Recurse -File) {  # what a browser leaves on a download
        Set-Content -LiteralPath $f.FullName -Stream Zone.Identifier -Value "[ZoneTransfer]`r`nZoneId=3"
    }
    # a PC without developer tools: only Windows itself on the path
    $env:Path = "$env:SystemRoot\system32;$env:SystemRoot;$env:SystemRoot\System32\WindowsPowerShell\v1.0"
    foreach ($v in @("DOTNET_ROOT", "NUGET_PACKAGES", "VSINSTALLDIR")) { Remove-Item "env:$v" -ErrorAction SilentlyContinue }

    # the way a double-click does it: through setup.bat, in cmd
    function Run-Bat($Name, $More) {
        $cmd = "`"`"$here\$Name`" -Yes -UserLocalAppData `"$local`" -UserDocuments `"$docs`" $More`""
        $p = Start-Process cmd.exe -ArgumentList "/d /c $cmd" -PassThru -NoNewWindow
        $null = $p.Handle
        $p.WaitForExit()
        return $p.ExitCode
    }
    $games = "-GtaDir `"$gta`" -AcDir `"$ac`""
    $log = Join-Path $local "GtaAcLink\setup_log.txt"

    Check "the setup finishes" ((Run-Bat "setup.bat" "$games -NoTrack") -eq 0)
    $said = Get-Content -LiteralPath $log -Raw
    Check "the GTA script is there" (Test-Path -LiteralPath (Join-Path $gta "GtaAcLink.asi"))
    Check "its settings file too" (Test-Path -LiteralPath (Join-Path $gta "gta_link.ini"))
    Check "the AC app is there" (Test-Path -LiteralPath (Join-Path $ac "apps\lua\GtaLink\GtaLink.lua"))
    Check "it says ScriptHookV is missing" ($said -match "TODO Copy ScriptHookV\.dll and xinput1_4\.dll into")
    Check "it says CSP is missing" ($said -match "TODO Install Custom Shaders Patch")
    Check "it says the track still has to be built" ($said -match "TODO Build the track")
    Check "the uninstaller is ready" (Test-Path -LiteralPath (Join-Path $local "GtaAcLink\uninstall.ps1"))
    Check "no 'came from the internet' mark left" (-not (Get-Item -LiteralPath (Join-Path $here "setup.ps1") -Stream Zone.Identifier -ErrorAction SilentlyContinue))
    Add-Content -LiteralPath (Join-Path $gta "gta_link.ini") -Value "; mine"
    # CSP is there now, and silences AC behind GTA
    New-Item -ItemType Directory -Force (Join-Path $ac "extension\config"), (Join-Path $docs "Assetto Corsa\cfg\extension") | Out-Null
    Set-Content -LiteralPath (Join-Path $ac "extension\config\data_manifest.ini") -Value "[VERSION]`r`nSHADERS_PATCH=0.2.11"
    Set-Content -LiteralPath (Join-Path $docs "Assetto Corsa\cfg\extension\general.ini") -Value "[AUDIO]`r`nQUIET_WHEN=BACKGROUND"
    Check "again, as an update" ((Run-Bat "setup.bat" "$games -NoTrack") -eq 0)
    $said = Get-Content -LiteralPath $log -Raw
    Check "it says CSP silences AC" ($said -match "OK Custom Shaders Patch 0\.2\.11" -and $said -match "TODO No car sound")
    Check "it kept the player's gta_link.ini" ((Get-Content -LiteralPath (Join-Path $gta "gta_link.ini") -Raw) -match "; mine")
    $sg = Join-Path $here "tools\surfacegen\surfacegen.exe"
    & $sg --help | Out-Null
    Check "the track builder starts" ($LASTEXITCODE -eq 0)

    if ($Reader) {
        $before = Windows-Leftovers
        $code = Run-Bat "setup.bat" $games
        $said = Get-Content -LiteralPath $log -Raw
        Check "the collision reader was built" ($said -match "OK GTA collision reader built")
        Check "a GTA without a map: the setup stops and says so" ($code -eq 1 -and $said -match "STOPPED reading GTA's collision failed")
        Check "the .NET SDK is gone again" (-not (Test-Path -LiteralPath (Join-Path $local "GtaAcLink\build_tmp")))
        Check "and left nothing in Windows (search path, certificates)" ((Windows-Leftovers) -eq $before)
        $gtac = Join-Path $pc "small.gtac"
        & (Join-Path $local "GtaAcLink\gtaextract\GtaExtract.exe") --self-test --out $gtac | Out-Null
        Check "the reader works" ($LASTEXITCODE -eq 0 -and (Test-Path -LiteralPath $gtac))
        $ErrorActionPreference = "Continue"
        & $sg --collision $gtac --out (Join-Path $pc "small\gta_ls") --layout lite --start "0,0,0,0" --step-height 0.4 --shared-corners --map-bounds none --keep-interiors 2>&1 | ForEach-Object { "$_" }
        $ErrorActionPreference = "Stop"
        Check "the track builder makes a track of it" ($LASTEXITCODE -eq 0 -and (Test-Path -LiteralPath (Join-Path $pc "small\gta_ls\gta_ls_lite.kn5")))
    }

    # without this record the uninstaller would look for the real games on this PC: never start it then
    $rec = Join-Path $local "GtaAcLink\install.json"
    $mine = $false
    if (Test-Path -LiteralPath $rec) {
        $r = Get-Content -LiteralPath $rec -Raw | ConvertFrom-Json
        $mine = ($r.GtaDir -eq $gta) -and ($r.AcDir -eq $ac)
    }
    if (-not $mine) { throw "the install record doesn't point at the pretend PC: not uninstalling anything" }
    $entry = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\LosSetto"
    Check "it's in Windows' app list" (Test-Path $entry)
    Check "the uninstaller finishes" ((Run-Bat "uninstall.bat" "") -eq 0)
    Check "and out of the app list" (-not (Test-Path $entry))
    Check "the GTA script is gone" (-not (Test-Path -LiteralPath (Join-Path $gta "GtaAcLink.asi")))
    Check "the AC app is gone" (-not (Test-Path -LiteralPath (Join-Path $ac "apps\lua\GtaLink")))
    Check "the work folder is gone" (-not (Test-Path -LiteralPath (Join-Path $local "GtaAcLink")))
    Check "the player's own files stay" (Test-Path -LiteralPath (Join-Path $docs "GtaAcLink\settings.ini"))
    Check "the games stay" ((Test-Path -LiteralPath (Join-Path $gta "GTA5_Enhanced.exe")) -and (Test-Path -LiteralPath (Join-Path $ac "acs.exe")))
} finally {
    $env:Path = $oldPath
    if (Test-Path -LiteralPath $pc) { Remove-Item -LiteralPath $pc -Recurse -Force -ErrorAction SilentlyContinue }
}
if ($script:fail) { Write-Host "$($script:fail) failed"; exit 1 }
Write-Host "the download installs and uninstalls"

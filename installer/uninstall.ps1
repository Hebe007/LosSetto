# Los Setto - uninstall. Started from Windows' app list (Settings > Apps > Los Setto) or uninstall.bat.
# Removes what the setup installed (the GTA script, the AC app, the AC track, the work folder) and asks before
# removing your own files (settings, routes, drift tracks, records). ScriptHookV and CSP stay.
# -Yes: no questions, no waiting for a key; your own files stay unless -RemoveData is given too.
param([switch]$KeepData, [switch]$RemoveData, [switch]$Yes, [string]$UserLocalAppData = "", [string]$UserDocuments = "", [string]$UserSid = "")
$ErrorActionPreference = "Stop"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
. (Join-Path $here "common.ps1")

function Wait-Key { if (-not $Yes) { Read-Host "  Press Enter to close" | Out-Null } }
trap {
    Write-Host "  UNINSTALL STOPPED: $($_.Exception.Message) (uninstall.ps1 line $($_.InvocationInfo.ScriptLineNumber))" -ForegroundColor Red
    Wait-Key
    exit 1
}
function Ask($question) {
    $a = Read-Host "$question [y/n]"
    return $a -match '^(y|yes|j|ja)$'
}

Write-Host ""
Write-Host "  Los Setto - uninstall" -ForegroundColor Cyan
Write-Host "  ====================="
Write-Host ""
$me = User-Paths $UserLocalAppData $UserDocuments $UserSid
$work = $me.Work
$docs = $me.Docs
$rec = Read-InstallRecord (Join-Path $work "install.json")
$GtaDir = $null; $AcDir = $null
if ($rec) { $GtaDir = $rec.GtaDir; $AcDir = $rec.AcDir }
if (-not (Is-Gta $GtaDir)) { $GtaDir = Find-Gta }
if (-not (Is-Ac $AcDir)) { $AcDir = Find-Ac }

foreach ($p in @("GTA5_Enhanced", "GTA5", "acs")) {
    if (Get-Process -Name $p -ErrorAction SilentlyContinue) {
        Write-Host "  Close $p.exe first (Windows locks the files while it runs), then run this again." -ForegroundColor Red
        Wait-Key
        exit 1
    }
}

# ---- admin rights, only if Windows protects the game folders ----
$dirs = @()
if ($GtaDir) { $dirs += $GtaDir }
if ($AcDir) { $dirs += (Join-Path $AcDir "apps\lua\GtaLink"); $dirs += (Track-Dir $AcDir) }
if (@($dirs | Where-Object { -not (Can-Write $_) }).Count -gt 0) {
    $admin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
        [Security.Principal.WindowsBuiltInRole]::Administrator)
    if (-not $admin) {
        Write-Host "  Asking for administrator rights (your game folders are protected). It goes on in a new window..."
        $argList = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", (Quote-Arg $MyInvocation.MyCommand.Path))
        if ($KeepData) { $argList += "-KeepData" }
        if ($RemoveData) { $argList += "-RemoveData" }
        if ($Yes) { $argList += "-Yes" }
        $argList += User-Args  # your folders and app list, whoever's password gives the admin rights
        try { $p = Start-Process powershell -Verb RunAs -ArgumentList $argList -PassThru -Wait }
        catch { throw "administrator rights are needed for your game folders: run it again and choose Yes" }
        exit $p.ExitCode
    }
}

$files = @(Mod-Files $GtaDir $AcDir $work $docs | Where-Object { Is-There $_.Path })
$mod = @($files | Where-Object { $_.Kind -eq "mod" })
$data = @($files | Where-Object { $_.Kind -eq "data" })
if ($mod.Count -eq 0 -and $data.Count -eq 0) {
    Write-Host "  Nothing of Los Setto found on this PC."
} else {
    Write-Host "  This removes:"
    foreach ($x in $mod) { Write-Host "    $($x.What): $($x.Path)" }
    Write-Host ""
    if (-not $Yes -and -not (Ask "  Remove Los Setto?")) { Write-Host "  Nothing removed."; Wait-Key; exit 0 }
    $keep = $true
    if ($RemoveData) { $keep = $false }
    elseif ($data.Count -gt 0 -and -not $KeepData -and -not $Yes) {
        Write-Host ""
        Write-Host "  Your own files: settings, race routes, drift tracks, best times and scores:"
        foreach ($x in $data) { Write-Host "    $($x.Path)" }
        $keep = -not (Ask "  Delete these too? (no keeps them for a later install)")
    }
    $gone = @(Remove-ModFiles $files $keep)
    $left = @($files | Where-Object { (Is-There $_.Path) -and -not ($_.Kind -eq "data" -and $keep) })
    foreach ($x in $files) {
        if ($x.Kind -eq "data" -and $keep) { continue }
        if (Is-There $x.Path) { Write-Host "  !   couldn't remove $($x.Path) (in use? remove it by hand)" -ForegroundColor Yellow }
    }
    Write-Host "  Removed $($gone.Count) item(s)." -ForegroundColor Green
    if ($keep -and $data.Count -gt 0) { Write-Host "  Your own files are kept in $docs" }
}
if ($AcDir -and (Is-There (Track-Dir $AcDir)) -and -not $left) {
    Write-Host "  Other layouts of the track that the setup didn't make stay in $(Track-Dir $AcDir)"
}
if ($left) {  # stays in Windows' app list, so it can be tried again
    Write-Host "  Not everything could be removed: restart the PC and uninstall again." -ForegroundColor Yellow
    Wait-Key
    exit 1
}
Unregister-App $me.AppList $AppKey
Write-Host ""
Write-Host "  ScriptHookV (in the GTA folder) and Custom Shaders Patch stay: other mods use them. Remove them yourself"
Write-Host "  if you don't need them any more."
Write-Host ""
Wait-Key
exit 0

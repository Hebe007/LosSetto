# Los Setto (GTA V x Assetto Corsa) - setup. Started by setup.bat (double-click it).
# Finds GTA V and Assetto Corsa, checks ScriptHookV and Custom Shaders Patch, installs the GTA script and the AC app,
# and builds the invisible AC track from your own GTA V's collision. Safe to run again (updates; keeps your settings).
# -Yes answers every question with yes and never waits for a key.
param([switch]$NoTrack, [switch]$RebuildTrack, [switch]$Yes, [string]$GtaDir = "", [string]$AcDir = "",
      [string]$UserLocalAppData = "", [string]$UserDocuments = "", [string]$UserSid = "")
$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"  # Windows PowerShell's progress bar makes downloads many times slower
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
. (Join-Path $here "common.ps1")
$me = User-Paths $UserLocalAppData $UserDocuments $UserSid  # yours, also with another account's admin rights
$work = $me.Work
New-Item -ItemType Directory -Force $work | Out-Null
$log = Join-Path $work "setup_log.txt"

function Log($msg) { try { Add-Content -LiteralPath $log -Value $msg -Encoding UTF8 } catch {} }
function Say($msg) { Write-Host $msg; Log $msg }
function Ok($msg) { Write-Host "  OK  $msg" -ForegroundColor Green; Log "OK $msg" }
function Warn($msg) { Write-Host "  !   $msg" -ForegroundColor Yellow; Log "WARNING $msg" }
function Wait-Key { if (-not $Yes) { Read-Host "  Press Enter to close" | Out-Null } }
function Stop-Setup($msg) {
    Write-Host ""
    Write-Host "  SETUP STOPPED: $msg" -ForegroundColor Red
    Log "STOPPED $msg"
    Write-Host "  (log: $log)"
    Wait-Key
    exit 1
}
function Ask($question) {
    if ($Yes) { Say "$question [y/n] y (-Yes)"; return $true }
    $a = Read-Host "$question [y/n]"
    Log "$question -> $a"
    return $a -match '^\s*(y|yes|j|ja)\s*$'
}
# Runs a program with its output in the log, and on screen (not with -Quiet, nor lines that match $Hide); its exit
# code is in $LASTEXITCODE
function Run-Logged([scriptblock]$Command, [switch]$Quiet, [string]$Hide = "") {
    $ErrorActionPreference = "Continue"  # a program's warnings must not stop the setup (only in this function)
    & $Command 2>&1 | ForEach-Object { if ($Quiet -or ($Hide -and "$_" -match $Hide)) { Log "$_" } else { Say "$_" } }
}
# Anything unexpected: say it and keep the window open, instead of a window that vanishes
trap { Stop-Setup "$($_.Exception.Message) (setup.ps1 line $($_.InvocationInfo.ScriptLineNumber))" }

Set-Content -LiteralPath $log -Value "Los Setto setup $(Get-Date)" -Encoding UTF8
$version = "dev"
$vf = Join-Path $here "version.txt"
if (Test-Path -LiteralPath $vf) { $version = (Get-Content -LiteralPath $vf -Raw).Trim() }
Write-Host ""
Write-Host "  Los Setto (GTA V x Assetto Corsa) - setup $version" -ForegroundColor Cyan
Write-Host "  ================================================"
Write-Host ""
Log "version $version, Windows $([Environment]::OSVersion.Version), PowerShell $($PSVersionTable.PSVersion), memory $(Memory-GB) GB"

$missing = @(Missing-Parts $here)
if ($missing.Count -gt 0) {
    Stop-Setup "this folder isn't complete ($($missing -join ', ')). Unzip the whole GtaAcLink.zip and run setup.bat in there; if a virus scanner took a file, restore it there"
}
if (-not [Environment]::Is64BitOperatingSystem) { Stop-Setup "a 64-bit Windows is needed" }
Get-ChildItem -LiteralPath $here -Recurse -File | Unblock-File -ErrorAction SilentlyContinue  # "came from the internet"

# ---- finding the games (Steam, Epic, Rockstar Games Launcher: common.ps1) ----
function Pick-Folder($title) {
    if ($Yes) { return $null }
    Add-Type -AssemblyName System.Windows.Forms
    $f = New-Object System.Windows.Forms.FolderBrowserDialog
    $f.Description = $title
    if ($f.ShowDialog() -eq [System.Windows.Forms.DialogResult]::OK) { return $f.SelectedPath }
    return $null
}

if (-not (Is-Gta $GtaDir)) { $GtaDir = Find-Gta }
if (-not (Is-Gta $GtaDir)) {
    Warn "GTA V not found automatically - choose its folder (the one with GTA5_Enhanced.exe)"
    $GtaDir = Pick-Folder "Choose your GTA V folder (the one with GTA5_Enhanced.exe)"
    if (-not (Is-Gta $GtaDir)) { Stop-Setup "no GTA V folder chosen" }
}
if (-not (Is-Ac $AcDir)) { $AcDir = Find-Ac }
if (-not (Is-Ac $AcDir)) {
    Warn "Assetto Corsa not found automatically - choose its folder (the one with acs.exe)"
    $AcDir = Pick-Folder "Choose your Assetto Corsa folder (the one with acs.exe)"
    if (-not (Is-Ac $AcDir)) { Stop-Setup "no Assetto Corsa folder chosen" }
}
$GtaDir = $GtaDir.TrimEnd('\')
$AcDir = $AcDir.TrimEnd('\')

foreach ($p in @("GTA5_Enhanced", "GTA5", "acs")) {
    if (Get-Process -Name $p -ErrorAction SilentlyContinue) { Stop-Setup "close $p.exe first (Windows locks the files while it runs), then run this setup again" }
}

# ---- admin rights, only if Windows protects the game folders ----
$app = Join-Path $AcDir "apps\lua\GtaLink"
if (-not ((Can-Write $GtaDir) -and (Can-Write $app) -and (Can-Write (Track-Dir $AcDir)))) {
    $admin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
        [Security.Principal.WindowsBuiltInRole]::Administrator)
    if ($admin) { Stop-Setup "Windows doesn't let the setup write to $GtaDir or $AcDir" }
    Write-Host "  Asking for administrator rights (your game folders are protected). The setup goes on in a new window..."
    $argList = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", (Quote-Arg $MyInvocation.MyCommand.Path),
                 "-GtaDir", (Quote-Arg $GtaDir), "-AcDir", (Quote-Arg $AcDir))
    if ($NoTrack) { $argList += "-NoTrack" }
    if ($RebuildTrack) { $argList += "-RebuildTrack" }
    if ($Yes) { $argList += "-Yes" }
    $argList += User-Args  # your folders and app list, whoever's password gives the admin rights
    try { $p = Start-Process powershell -Verb RunAs -ArgumentList $argList -PassThru -Wait }
    catch { Stop-Setup "the setup needs administrator rights for your game folders: run it again and choose Yes" }
    exit $p.ExitCode
}

$edition = Gta-Edition $GtaDir
$launcher = Gta-Launcher $GtaDir
Ok "GTA V: $GtaDir ($edition, $launcher)"
if ($edition -eq "Store") {
    Warn "This looks like the Microsoft Store / PC Game Pass GTA V. As far as we know ScriptHookV (which the mod needs)"
    Write-Host "      doesn't work with that version - the Steam, Epic or Rockstar Games Launcher one is needed."
    if (-not (Ask "      Continue anyway?")) { Stop-Setup "Microsoft Store / Game Pass GTA V" }
} elseif ($edition -eq "Legacy") {
    Warn "This is GTA V Legacy. The mod is made and tested for GTA V Enhanced: on Legacy the GTA dashboard's needle"
    Write-Host "      and the steering measuring (they read GTA's memory) may not work. Everything else should."
    if (-not (Ask "      Continue anyway?")) { Stop-Setup "GTA V Legacy" }
}
Ok "Assetto Corsa: $AcDir"

# ---- what the mod needs ----
$todo = @()  # what's left for the player to do; said again at the end
$loader = Asi-Loader $GtaDir $edition
$loaderFile = Loader-File $edition
if (-not (Has-ScriptHook $GtaDir) -or -not $loader) {
    $what = "ScriptHookV.dll"
    if (Has-ScriptHook $GtaDir) { $what = "$loaderFile (it loads the scripts)" }
    Warn "ScriptHookV isn't complete in the GTA folder: $what is missing. The mod can't start without it."
    Write-Host "      Get it from https://www.dev-c.com/gtav/scripthookv/ (the version for your GTA) and copy"
    Write-Host "      ScriptHookV.dll and $loaderFile into $GtaDir"
    if ($loaderFile -ne "dinput8.dll" -and (Test-Path -LiteralPath (Join-Path $GtaDir "dinput8.dll"))) {
        Write-Host "      The dinput8.dll that's there is for GTA V Legacy: GTA V Enhanced doesn't load it."
    }
    if (-not (Ask "      Continue and add it afterwards?")) { Stop-Setup "ScriptHookV missing" }
    $todo += "Copy ScriptHookV.dll and $loaderFile into $GtaDir (https://www.dev-c.com/gtav/scripthookv/)"
} else { Ok "ScriptHookV found (scripts loaded by $loader)" }
# the versions: GTA updates move things in its memory (the mod copes, see the in-game message) and need a new
# ScriptHookV each time
$exeName = "GTA5_Enhanced.exe"
if ($edition -eq "Legacy") { $exeName = "GTA5.exe" }
$gtaVersion = File-Version (Join-Path $GtaDir $exeName)
$shvVersion = File-Version (Join-Path $GtaDir "ScriptHookV.dll")
Ok "versions: GTA V $gtaVersion, ScriptHookV $shvVersion"
$tested = Newest-Tested (Join-Path $here "tested_versions.txt")
if ($tested -and $gtaVersion -and $edition -eq "Enhanced" -and (Compare-Version $gtaVersion $tested) -gt 0) {
    Warn "Your GTA V ($gtaVersion) is newer than the newest version Los Setto was tested on ($tested)."
    Write-Host "      It usually works; if the dashboard needle or the steering measuring act up, look for a Los Setto update."
}
$csp = Csp-Version $AcDir
if (-not $csp) {
    Warn "Custom Shaders Patch (CSP) doesn't seem to be installed in Assetto Corsa - the GTA Link app needs it."
    Write-Host "      Install it with Content Manager (Settings, Custom Shaders Patch) or from https://acstuff.club/patch/"
    if (-not (Ask "      Continue and add it afterwards?")) { Stop-Setup "CSP missing" }
    $todo += "Install Custom Shaders Patch: Content Manager, Settings, Custom Shaders Patch"
} else {
    Ok "Custom Shaders Patch $csp"
    try { $slow = @(Csp-Background $AcDir (Split-Path $me.Docs)) } catch { $slow = @(); Log "CSP's settings: $($_.Exception.Message)" }
    foreach ($s in $slow) { Warn $s; $todo += $s }
}

# ---- install ----
Copy-Item -LiteralPath (Join-Path $here "gta\GtaAcLink.asi") -Destination $GtaDir -Force
Ok "GTA script installed: $GtaDir\GtaAcLink.asi"
if (Test-Path -LiteralPath (Join-Path $GtaDir "gta_link.ini")) {
    Ok "kept your gta_link.ini (new settings use their defaults; the in-game F6 menu changes them)"
} else {
    Copy-Item -LiteralPath (Join-Path $here "gta\gta_link.ini") -Destination $GtaDir
    Ok "gta_link.ini installed"
}
New-Item -ItemType Directory -Force $app | Out-Null
foreach ($f in Get-ChildItem -LiteralPath (Join-Path $here "ac\GtaLink")) { Copy-Item -LiteralPath $f.FullName -Destination $app -Recurse -Force }
Ok "AC app installed: $app"

# ---- the uninstaller: in Windows' app list (Settings > Apps), and kept with the work folder ----
# Before the track: if that stops halfway, what's installed can still be removed (and running the setup again goes on)
function Register-Mod {
    foreach ($f in @("uninstall.ps1", "common.ps1")) { Copy-Item -LiteralPath (Join-Path $here $f) -Destination $work -Force }
    Write-InstallRecord (Join-Path $work "install.json") @{
        GtaDir = $GtaDir; AcDir = $AcDir; Edition = $edition; Launcher = $launcher; Version = $version
        GtaVersion = $gtaVersion; ScriptHookVVersion = $shvVersion; CspVersion = $csp
        Installed = (Get-Date).ToString("yyyy-MM-dd HH:mm")
    }
    $uninstall = "powershell.exe -NoProfile -ExecutionPolicy Bypass -File `"$(Join-Path $work 'uninstall.ps1')`""
    $size = Folder-SizeKB (@(Track-Paths $AcDir) + @($app, (Join-Path $GtaDir "GtaAcLink.asi"), $work))
    Register-App $me.AppList $AppKey "Los Setto (GTA V x Assetto Corsa)" $version "Los Setto" $uninstall $work $size
}
Register-Mod
Ok "uninstaller: Windows Settings > Apps > Los Setto (or uninstall.bat in this folder)"

# ---- the collision reader (GtaExtract), built here ----
# It uses CodeWalker (github.com/dexyfex/CodeWalker) to read GTA's files. CodeWalker's source has no licence that
# allows passing it on, so it isn't in this zip: the setup downloads it from its own GitHub page and builds the
# reader on this PC. The .NET SDK for that (Microsoft's, about 250 MB) goes into the work folder, not into Windows,
# and is deleted afterwards; the finished reader needs no .NET on the PC.
$CodeWalkerTested = "485d56bec00262ed7fa472261cce7bbc6202b96e"  # the version Los Setto was tested with
$CodeWalkerNewest = "refs/heads/master"
$readerDir = Join-Path $work "gtaextract"
$readerExe = Join-Path $readerDir "GtaExtract.exe"
$readerStamp = Join-Path $readerDir "los_setto_reader.txt"
$tmp = Join-Path $work "build_tmp"

# True when it worked. This and Build-Reader leave what went wrong in $script:why.
function Download($Url, $To) {
    [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
    for ($i = 1; $i -le 3; $i++) {
        try { Invoke-WebRequest $Url -OutFile $To -UseBasicParsing; return $true }
        catch { $err = $_.Exception.Message; Log "download $Url, try ${i}: $err"; Start-Sleep -Seconds 3 }
    }
    $script:why = "couldn't download $Url ($err). Check the internet connection and run this setup again"
    return $false
}

# Makes the reader with this version of CodeWalker; true when it's there and passed its self-test
function Build-Reader($CodeWalker) {
    $src = Join-Path $here "tools\gtaextract-src"
    $want = "$(Source-Hash $src) $CodeWalker"
    if ((Test-Path -LiteralPath $readerExe) -and (Test-Path -LiteralPath $readerStamp) -and
        (Get-Content -LiteralPath $readerStamp -Raw).Trim() -eq $want) {
        Ok "GTA collision reader ready"
        return $true
    }
    foreach ($d in @($tmp, $readerDir)) { if (Test-Path -LiteralPath $d) { Remove-Item -LiteralPath $d -Recurse -Force } }
    New-Item -ItemType Directory -Force $tmp | Out-Null

    Say "  Downloading CodeWalker's source from github.com/dexyfex/CodeWalker ..."
    $zip = Join-Path $tmp "codewalker.zip"
    if (-not (Download "https://github.com/dexyfex/CodeWalker/archive/$CodeWalker.zip" $zip)) { return $false }
    Expand-Archive -LiteralPath $zip -DestinationPath (Join-Path $tmp "cw") -Force
    $cwDir = @(Get-ChildItem -LiteralPath (Join-Path $tmp "cw") -Directory)[0].FullName
    if (-not (Test-Path -LiteralPath (Join-Path $cwDir "CodeWalker.Core"))) { $script:why = "CodeWalker's download didn't unpack as expected"; return $false }

    Say "  Downloading Microsoft's .NET SDK (about 250 MB, only for this step)..."
    $dotnetDir = Join-Path $tmp "dotnet"
    $getDotnet = Join-Path $tmp "dotnet-install.ps1"
    if (-not (Download "https://dot.net/v1/dotnet-install.ps1" $getDotnet)) { return $false }
    Run-Logged { & powershell -NoProfile -ExecutionPolicy Bypass -File $getDotnet -Channel 10.0 -InstallDir $dotnetDir -NoPath } -Quiet
    $dotnet = Join-Path $dotnetDir "dotnet.exe"
    if (-not (Test-Path -LiteralPath $dotnet)) { $script:why = "downloading the .NET SDK failed (see $log). Check the internet connection and run this setup again"; return $false }

    Say "  Building the GTA collision reader (a minute or two)..."
    # everything .NET makes stays in the temporary folder, and nothing of it keeps running afterwards
    $env:DOTNET_ROOT = $dotnetDir
    $env:DOTNET_CLI_HOME = $tmp
    $env:NUGET_PACKAGES = Join-Path $tmp "nuget"
    $env:DOTNET_CLI_TELEMETRY_OPTOUT = "1"
    $env:DOTNET_NOLOGO = "1"
    # its first start would put the temporary folder on the user's PATH and make a certificate for web developers
    $env:DOTNET_ADD_GLOBAL_TOOLS_TO_PATH = "0"
    $env:DOTNET_GENERATE_ASPNET_CERTIFICATE = "0"
    $env:MSBUILDDISABLENODEREUSE = "1"
    $proj = Join-Path $tmp "src"
    Copy-Item -LiteralPath $src -Destination $proj -Recurse
    Push-Location -LiteralPath $proj
    Run-Logged { & $dotnet publish GtaExtract.csproj -c Release -r win-x64 --self-contained true "-p:CodeWalkerDir=$cwDir" "-p:UseSharedCompilation=false" -o $readerDir --nologo -v q } -Quiet
    $code = $LASTEXITCODE
    Pop-Location
    if ($code -ne 0 -or -not (Test-Path -LiteralPath $readerExe)) { $script:why = "building the collision reader failed (see $log)"; return $false }
    Run-Logged { & $readerExe --self-test --out (Join-Path $tmp "selftest.gtac") } -Quiet
    if ($LASTEXITCODE -ne 0) { $script:why = "the collision reader's self-test failed (see $log)"; return $false }
    Set-Content -LiteralPath $readerStamp -Value $want
    Remove-Item -LiteralPath $tmp -Recurse -Force -ErrorAction SilentlyContinue
    Ok "GTA collision reader built"
    return $true
}

# Reads GTA's collision into $gtac; true when it worked
function Read-Collision {
    Remove-Item -LiteralPath $gtac -ErrorAction SilentlyContinue
    Run-Logged { & $readerExe --gta $GtaDir --out $gtac } -Hide "Scanning " | Out-Null
    return ($LASTEXITCODE -eq 0) -and (Test-Path -LiteralPath $gtac)
}

# ---- the track ----
$track = Track-Dir $AcDir
$state = Track-State $AcDir $gtaVersion
$build = $false
if ($NoTrack) {
    if ($state -eq "missing") { $todo += "Build the track: run setup.bat again (without -NoTrack)" }
} elseif ($state -eq "ok" -and -not $RebuildTrack) {
    Ok "the track is up to date: $track"
} else {
    Write-Host ""
    if ($RebuildTrack) { Say "  Next: building the AC track again from your GTA V files." }
    elseif ($state -eq "old") { Say "  Your AC track was made by an older Los Setto; the new one has better bridges and off-road ground." }
    elseif ($state -eq "gta") { Say "  GTA V was updated since your AC track was made; building it again takes over changes to the map." }
    else { Say "  Next: building the AC track from your GTA V files." }
    Write-Host "  It takes about $TrackMinutes minutes and a lot of the PC's memory: close other programs. GTA stays closed."
    $gb = Memory-GB
    if ($gb -and $gb -lt $TrackMemoryGB - 1) { 
        Warn "This PC has $gb GB of memory; building the track takes up to 21 GB. Windows uses the disk for the rest: it takes"
        Write-Host "      longer, and needs 15 GB more free space on C: and Windows' page file on (it is, unless you changed it)."
    }
    $build = Ask "  Build the track now?"
    if (-not $build -and $state -eq "missing") { $todo += "Build the track: run setup.bat again" }
}
if ($build) {
    # room for it: the track (a new one is written over the old one), the collision and the tools in the work folder
    $needs = @{}
    if ($state -eq "missing") { $needs[[IO.Path]::GetPathRoot($AcDir).ToUpper()] = $TrackDiskGB }
    $needs[[IO.Path]::GetPathRoot($work).ToUpper()] += $WorkDiskGB
    foreach ($d in $needs.Keys) {
        $free = Free-GB $d
        if ($null -ne $free -and $free -lt $needs[$d]) { Stop-Setup "not enough free space on ${d} $free GB free, about $($needs[$d]) GB needed. Make room and run this setup again" }
    }
    $gtac = Join-Path $work "gta_collision.gtac"
    $cw = $CodeWalkerTested
    $other = $CodeWalkerNewest
    if ($RebuildTrack) {  # after a GTA update: the newest CodeWalker first (a new GTA version sometimes needs one)
        $cw = $CodeWalkerNewest
        $other = $CodeWalkerTested
        Remove-Item -LiteralPath $readerStamp -ErrorAction SilentlyContinue
    }
    $script:why = ""
    $script:tried = $false
    $did = Read-WithEither @($cw, $other) {
        param($v)
        if ($script:tried) { Log "$script:why"; Warn "That didn't work with this version of CodeWalker; trying another one." }
        $script:tried = $true
        try { Build-Reader $v } catch { $script:why = "building the collision reader failed: $($_.Exception.Message)"; $false }
    } {
        Say ""
        Say "  [1/2] Reading GTA V's collision (a few minutes)..."
        Read-Collision
    }
    if ($did -ne "ok") {
        if ($did -eq "build") { Stop-Setup $script:why }
        else { Stop-Setup "reading GTA's collision failed (see the lines above). If GTA was just updated, CodeWalker may need an update first: try again in a few days with setup.bat -RebuildTrack" }
    }
    Say ""
    Say "  [2/2] Building the Assetto Corsa track (several minutes; it can be quiet for a while)..."
    Remove-Item -LiteralPath (Track-Stamp $AcDir) -ErrorAction SilentlyContinue  # stamped again when it's finished
    # "lite": every triangle, but each ground corner stored once - AC needs a fraction of the memory
    Run-Logged { & (Join-Path $here "tools\surfacegen\surfacegen.exe") --collision $gtac --out $track --layout $TrackLayout `
        --start "243.73,-948.15,28.87,158.99" --step-height 0.4 --shared-corners }
    if ($LASTEXITCODE -ne 0) { Stop-Setup "building the track failed (see the lines above). If they mention memory: close other programs and run this setup again" }
    Write-TrackStamp $AcDir $gtaVersion
    Ok "track built: $track"
    Remove-Item -LiteralPath $gtac -ErrorAction SilentlyContinue  # 2 GB; read from the game again when needed
    Register-Mod  # its size, now with the track
}

Write-Host ""
Write-Host "  DONE." -ForegroundColor Green
Log "DONE"
if ($todo.Count -gt 0) {
    Write-Host ""
    Write-Host "  Still to do before you can play:" -ForegroundColor Yellow
    foreach ($t in $todo) { Write-Host "   - $t" -ForegroundColor Yellow; Log "TODO $t" }
}
Write-Host ""
Write-Host "  Once: turn BattlEye off for GTA V, or no mod loads (story mode only; GTA Online needs it on again)."
Write-Host "    Rockstar Games Launcher: Settings, GTA V, BattlEye off"
Write-Host "    Steam (Properties, launch options) and Epic (Manage, additional command line arguments): -nobattleye"
Write-Host ""
Write-Host "  How to play:"
Write-Host "   1. In Content Manager: track 'gta_ls', layout '$TrackLayout', any car, Practice. Start it (windowed or borderless)."
Write-Host "      For fuel in GTA: Assists, fuel rate above 0. Damage can stay at 0."
Write-Host "   2. In AC, open the 'GTA Link' app (app bar on the right). It should say 'publishing'."
Write-Host "   3. Start GTA V story mode, get in a car or stand anywhere, press F8."
Write-Host "   F5 rewind  F6 settings  F7 diagnostics  F8 link  F9 reset  F10 police  F11 races and drift tracks"
Write-Host ""
Write-Host "  Your settings, routes and records: $($me.Docs)"
Write-Host "  Setup log: $log"
Write-Host ""
Wait-Key
exit 0

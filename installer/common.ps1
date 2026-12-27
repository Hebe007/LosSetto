# Los Setto - functions shared by setup.ps1 and uninstall.ps1 (and tested by test_installer.ps1).
# Finding the games (Steam, Epic, Rockstar Games Launcher), which GTA V it is, what the mod installs, the install
# record and the entry in Windows' app list. Windows PowerShell 5.1 (no newer syntax).

$AppKey = "LosSetto"                                              # Windows' app list entry
$AppListRoot = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall"

# A folder and a name in it. Unlike Join-Path it doesn't stop on a drive that isn't there (an unplugged disk Steam
# still knows, an old uninstall entry) or on characters a path can't have: Test-Path -LiteralPath then says no.
function Join-Safe([string]$Dir, [string]$Name) { return $Dir.TrimEnd('\', '/') + '\' + $Name }
# Does it exist? [ ] in a folder's name are just letters (Test-Path alone takes them for a pattern)
function Is-There([string]$Path) {
    if (-not $Path) { return $false }
    try { return [bool](Test-Path -LiteralPath $Path -ErrorAction Stop) } catch { return $false }
}
# A path as one argument of a new program: a \ just before the closing quote would swallow it (Documents on D:\)
function Quote-Arg([string]$Value) { return '"' + ($Value -replace '(\\+)$', '$1$1') + '"' }

# The player's own folders and app list, also when this runs with admin rights given by another account (a
# standard account: an admin types their password, and the elevated copy would see the admin's profile). The
# non-elevated start passes its own LOCALAPPDATA, Documents and account SID on (review 2 Dec).
function Me-Sid { return [Security.Principal.WindowsIdentity]::GetCurrent().User.Value }
function User-Paths($LocalAppData, $Documents, $Sid) {
    if (-not $LocalAppData) { $LocalAppData = $env:LOCALAPPDATA }
    if (-not $Documents) { $Documents = [Environment]::GetFolderPath('MyDocuments') }
    $root = $AppListRoot
    if ($Sid -and $Sid -ne (Me-Sid)) { $root = "Registry::HKEY_USERS\$Sid\Software\Microsoft\Windows\CurrentVersion\Uninstall" }
    return [pscustomobject]@{ Work = (Join-Safe $LocalAppData "GtaAcLink"); Docs = (Join-Safe $Documents "GtaAcLink"); AppList = $root }
}
# The arguments that hand the player's folders and SID on to the elevated copy
function User-Args {
    return @("-UserLocalAppData", (Quote-Arg $env:LOCALAPPDATA), "-UserDocuments", (Quote-Arg ([Environment]::GetFolderPath('MyDocuments'))),
             "-UserSid", (Me-Sid))
}

# The folders in Steam's libraryfolders.vdf (UTF-8, whatever this Windows' own letters are)
function Libraries-In($Vdf) {
    if (-not (Is-There $Vdf)) { return }
    foreach ($m in [regex]::Matches((Get-Content -LiteralPath $Vdf -Raw -Encoding UTF8), '"path"\s+"([^"]+)"')) { $m.Groups[1].Value -replace '\\\\', '\' }
}
# The GTA V folders in Epic's install list (its .item files, UTF-8 too)
function Epic-Folders($Manifests) {
    if (-not (Is-There $Manifests)) { return }
    foreach ($f in Get-ChildItem -LiteralPath $Manifests -Filter *.item) {
        try { $j = Get-Content -LiteralPath $f.FullName -Raw -Encoding UTF8 | ConvertFrom-Json; if ($j.DisplayName -match "Grand Theft Auto V") { $j.InstallLocation } } catch {}
    }
}

function Steam-Libraries {
    $roots = @()
    foreach ($k in @("HKCU:\Software\Valve\Steam", "HKLM:\SOFTWARE\WOW6432Node\Valve\Steam", "HKLM:\SOFTWARE\Valve\Steam")) {
        try {
            $v = Get-ItemProperty -Path $k -ErrorAction Stop
            if ($v.SteamPath) { $roots += ($v.SteamPath -replace '/', '\') }
            if ($v.InstallPath) { $roots += $v.InstallPath }
        } catch {}
    }
    $libs = @()
    foreach ($r in ($roots | Select-Object -Unique)) {
        $libs += $r
        $libs += @(Libraries-In (Join-Safe $r "steamapps\libraryfolders.vdf"))
    }
    return $libs | Select-Object -Unique
}

# ---- the track: which build it is ----
$TrackLayout = "lite"
# Raise this when tools\surfacegen or tools\gtaextract change what the track is like: the setup then offers a rebuild.
#   1 = before 2 Dec 2026 (never stamped)   2 = bridge fixes (cracks closed, roads stored upside down turned up)
#   3 = 25 Dec 2026: road layers lying close over each other kept apart, so wheels no longer drop onto the lower one
$TrackVersion = 3
# What building it takes (measured on GTA V Enhanced, December 2026)
$TrackMinutes = "10-20"
$TrackMemoryGB = 24  # it takes up to 21 GB: with less, Windows uses the disk as memory (slower)
$TrackDiskGB = 6
$WorkDiskGB = 5

function Track-Dir($AcDir) { return Join-Path $AcDir "content\tracks\gta_ls" }
function Track-Stamp($AcDir) { return Join-Path (Track-Dir $AcDir) "$TrackLayout\los_setto_track.json" }
function Write-TrackStamp($AcDir, $GtaVersion) {
    Write-InstallRecord (Track-Stamp $AcDir) @{ TrackVersion = $TrackVersion; GtaVersion = $GtaVersion; Built = (Get-Date).ToString("yyyy-MM-dd HH:mm") }
}
# "missing", "old" (an older track builder, or no stamp), "gta" (GTA was updated since) or "ok"
function Track-State($AcDir, $GtaVersion) {
    $d = Track-Dir $AcDir
    foreach ($f in @("gta_ls_$TrackLayout.kn5", "models_$TrackLayout.ini", "$TrackLayout\data\surfaces.ini")) {
        if (-not (Test-Path -LiteralPath (Join-Path $d $f))) { return "missing" }
    }
    $r = Read-InstallRecord (Track-Stamp $AcDir)
    if (-not $r -or -not $r.TrackVersion -or [int]$r.TrackVersion -lt $TrackVersion) { return "old" }
    if ($GtaVersion -and $r.GtaVersion -and $r.GtaVersion -ne $GtaVersion) { return "gta" }
    return "ok"
}

# ---- what the PC allows ----
# Can this run (without admin rights) put files there? Tried with a real file.
function Can-Write($Dir) {
    while ($Dir -and -not (Test-Path -LiteralPath $Dir)) { $Dir = Split-Path -Parent $Dir }
    if (-not $Dir) { return $false }
    $t = Join-Path $Dir ("los_setto_" + [guid]::NewGuid().ToString("N") + ".tmp")
    try { [IO.File]::WriteAllText($t, "x"); [IO.File]::Delete($t); return $true } catch { return $false }
}
function Free-GB($Dir) {
    try { return [math]::Round((New-Object IO.DriveInfo ([IO.Path]::GetPathRoot($Dir))).AvailableFreeSpace / 1GB, 1) } catch { return $null }
}
function Memory-GB { try { return [math]::Round((Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 1GB, 1) } catch { return $null } }

# ScriptHookV itself, and one of the DLLs that load .asi scripts. ScriptHookV's zip has one for each GTA: dinput8.dll
# only works on Legacy (Enhanced never loads a dinput8.dll), xinput1_4.dll is Enhanced's
function Has-ScriptHook($GtaDir) { return Test-Path -LiteralPath (Join-Path $GtaDir "ScriptHookV.dll") }
function Loader-File($Edition) { if ($Edition -eq "Legacy") { return "dinput8.dll" }; return "xinput1_4.dll" }
function Asi-Loader($GtaDir, $Edition) {
    $all = @("xinput1_4.dll", "dsound.dll", "version.dll", "winmm.dll")
    if ($Edition -eq "Legacy") { $all = @("dinput8.dll", "xinput1_4.dll", "version.dll", "winmm.dll", "dsound.dll", "winhttp.dll") }
    foreach ($f in $all) {
        if (Test-Path -LiteralPath (Join-Path $GtaDir $f)) { return $f }
    }
    return $null
}
# CSP's version from its manifest, or "" (not installed)
function Csp-Version($AcDir) {
    $m = Join-Path $AcDir "extension\config\data_manifest.ini"
    if (-not (Test-Path -LiteralPath $m)) { return "" }
    foreach ($l in Get-Content -LiteralPath $m) { if ($l -match '^\s*SHADERS_PATCH\s*=\s*([\d.]+)') { return $Matches[1] } }
    return "unknown"
}
# One of CSP's settings files as "SECTION/NAME" -> value: CSP's own values, with the player's (in Documents) on top.
# $Names gets each name's description from CSP's file
function Csp-Settings($AcDir, $Documents, $File, $Names = @{}) {
    $v = @{}
    foreach ($p in @((Join-Path $AcDir "extension\config\$File"), (Join-Path $Documents "Assetto Corsa\cfg\extension\$File"))) {
        if (-not (Test-Path -LiteralPath $p)) { continue }
        $section = ""
        foreach ($l in Get-Content -LiteralPath $p) {
            if ($l -match '^\s*\[([^\]]+)\]') { $section = $Matches[1] }
            elseif ($l -match '^\s*(\w+)\s*=\s*([^;]*)(;.*)?$') {
                $k = "$section/$($Matches[1])"
                $v[$k] = $Matches[2].Trim()
                if ($Matches[3] -and -not $Names.ContainsKey($k)) { $Names[$k] = $Matches[3] }
            }
        }
    }
    return $v
}
# AC is always behind GTA. The CSP settings that silence it or slow it down there, each as what to change
function Csp-Background($AcDir, $Documents) {
    $where = "Content Manager, Settings, Custom Shaders Patch"
    $general = Csp-Settings $AcDir $Documents "general.ini"
    if ($general["AUDIO/QUIET_WHEN"] -eq "BACKGROUND") { "No car sound while you're in GTA: set `"Silence audio`" to `"Never`" ($where, General Patch settings, Audio)" }
    $names = @{}
    $dxgi = Csp-Settings $AcDir $Documents "dxgi_tweaks.ini" $names
    if ($dxgi["COMMON/BACKGROUND_PAUSE"] -and $dxgi["COMMON/BACKGROUND_PAUSE"] -ne "0") {
        "AC slows down while you're in GTA: set `"Idle in background`" to `"Disabled`" ($where, DXGI)"
    }
    # new in CSP 0.3.0; found by its description
    foreach ($k in $names.Keys) {
        if ($names[$k] -match "efficiency mode" -and $dxgi[$k] -eq "1") {
            "Windows may slow AC down while you're in GTA: switch off the efficiency mode for AC in the background ($where, DXGI)"
        }
    }
}
# What must be in the unzipped folder; returns what isn't
function Missing-Parts($Here) {
    $need = @("common.ps1", "uninstall.ps1", "tested_versions.txt", "gta\GtaAcLink.asi", "gta\gta_link.ini", "ac\GtaLink\GtaLink.lua",
              "ac\GtaLink\manifest.ini", "tools\surfacegen\surfacegen.exe", "tools\gtaextract-src\GtaExtract.csproj")
    return @($need | Where-Object { -not (Test-Path -LiteralPath (Join-Path $Here $_)) })
}
# What to tell the player when parts are missing. pack.ps1 is only in the source code, never in the player's zip: GitHub's
# "Code" button and "Source code (zip)" have a setup.bat too, but not the finished mod
function Incomplete-Why($Here, $Missing) {
    if (Test-Path -LiteralPath (Join-Path $Here "pack.ps1")) {
        return "this is the source code, not the mod itself. Download GtaAcLink.zip here: https://github.com/Hebe007/LosSetto/releases/latest/download/GtaAcLink.zip - unzip all of it into a new folder and run setup.bat in there"
    }
    return "this folder isn't complete ($($Missing -join ', ')). Unzip the whole GtaAcLink.zip and run setup.bat in there; if a virus scanner took a file, restore it there"
}
# One line for all of a folder's source files: changes when any of them does
function Source-Hash($Dir) {
    $all = Get-ChildItem -LiteralPath $Dir -File | Sort-Object Name | ForEach-Object { $_.Name + (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash }
    $sha = [Security.Cryptography.SHA256]::Create()
    return ([BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::UTF8.GetBytes(($all -join "|"))))).Replace("-", "").Substring(0, 16)
}

# Reads GTA with the first of these CodeWalker versions that can: one that can't be built counts like one that can't
# read. $Build and $Read get the version and return true when it worked. "ok", else what went wrong: "build" or "read"
function Read-WithEither($Versions, [scriptblock]$Build, [scriptblock]$Read) {
    $why = "build"
    foreach ($v in $Versions) {
        if (-not @(& $Build $v)[-1]) { continue }
        if (@(& $Read $v)[-1]) { return "ok" }
        $why = "read"
    }
    return $why
}

function Is-Gta($d) { return [bool]($d -and ((Is-There (Join-Safe $d "GTA5_Enhanced.exe")) -or (Is-There (Join-Safe $d "GTA5.exe")))) }
function Is-Ac($d) { return [bool]($d -and (Is-There (Join-Safe $d "acs.exe"))) }

# Every folder GTA V could be in on this PC: Epic's install list, Steam's libraries, the Rockstar Games Launcher's
# registry keys, Windows' list of installed programs, the usual folders.
function Gta-Candidates {
    $c = @(Epic-Folders (Join-Safe $env:ProgramData "Epic\EpicGamesLauncher\Data\Manifests"))
    foreach ($l in Steam-Libraries) {
        $c += (Join-Safe $l "steamapps\common\Grand Theft Auto V Enhanced")
        $c += (Join-Safe $l "steamapps\common\Grand Theft Auto V")
    }
    foreach ($k in @("HKLM:\SOFTWARE\WOW6432Node\Rockstar Games", "HKLM:\SOFTWARE\Rockstar Games")) {
        if (Test-Path $k) {
            foreach ($sub in Get-ChildItem $k -ErrorAction SilentlyContinue) {
                try { $v = Get-ItemProperty $sub.PSPath -ErrorAction Stop; if ($v.InstallFolder) { $c += $v.InstallFolder } } catch {}
            }
        }
    }
    foreach ($k in @("HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall", "HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall",
                     "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall")) {
        foreach ($sub in Get-ChildItem $k -ErrorAction SilentlyContinue) {
            try {
                $v = Get-ItemProperty $sub.PSPath -ErrorAction Stop
                if ($v.DisplayName -match "Grand Theft Auto V" -and $v.InstallLocation) { $c += $v.InstallLocation }
            } catch {}
        }
    }
    $c += @("C:\Program Files\Epic Games\GTAVEnhanced", "C:\Program Files\Epic Games\GTAV",
            "C:\Program Files\Rockstar Games\Grand Theft Auto V Enhanced", "C:\Program Files\Rockstar Games\Grand Theft Auto V")
    return $c | Where-Object { $_ } | Select-Object -Unique
}

# The GTA V folder: Enhanced first (it's the one this mod is made for), else Legacy. $Candidates: the folders to
# look in (tests); by default all of this PC's.
function Find-Gta([string[]]$Candidates = $null) {
    if ($null -eq $Candidates) { $Candidates = Gta-Candidates }
    foreach ($d in $Candidates) { if ($d -and (Is-There (Join-Safe $d "GTA5_Enhanced.exe"))) { return $d } }
    foreach ($d in $Candidates) { if (Is-Gta $d) { return $d } }
    return $null
}

function Find-Ac {
    foreach ($l in Steam-Libraries) { $d = Join-Safe $l "steamapps\common\assettocorsa"; if (Is-Ac $d) { return $d } }
    foreach ($d in @("C:\Program Files (x86)\Steam\steamapps\common\assettocorsa", "C:\Program Files\Steam\steamapps\common\assettocorsa")) {
        if (Is-Ac $d) { return $d }
    }
    return $null
}

# "Enhanced", "Legacy", "Store" (Microsoft Store / PC Game Pass: ScriptHookV doesn't support it as far as we know)
# or "" (no GTA V there)
function Gta-Edition($d) {
    if (-not $d) { return "" }
    if ($d -match '\\(WindowsApps|XboxGames|ModifiableWindowsApps)(\\|$)') { return "Store" }
    if (Is-There (Join-Safe $d "GTA5_Enhanced.exe")) { return "Enhanced" }
    if (Is-There (Join-Safe $d "GTA5.exe")) { return "Legacy" }
    return ""
}

# Which launcher installed it, from its folder: "Steam", "Epic", "Rockstar", "Store" or "unknown"
function Gta-Launcher($d) {
    if (-not $d) { return "unknown" }
    if ($d -match '\\(WindowsApps|XboxGames|ModifiableWindowsApps)(\\|$)') { return "Store" }
    if ($d -match '\\steamapps\\') { return "Steam" }
    if ($d -match '\\Epic Games\\') { return "Epic" }
    if ($d -match '\\Rockstar Games\\') { return "Rockstar" }
    return "unknown"
}

# The track's files: its whole folder, or only our layout's parts when someone built other layouts next to it
function Track-Paths($AcDir) {
    $d = Track-Dir $AcDir
    $other = @(Get-ChildItem -LiteralPath $d -Filter *.kn5 -ErrorAction SilentlyContinue | Where-Object { $_.Name -ne "gta_ls_$TrackLayout.kn5" })
    if ($other.Count -eq 0) { return @($d) }
    return @("gta_ls_$TrackLayout.kn5", "models_$TrackLayout.ini", $TrackLayout, "ui\$TrackLayout") | ForEach-Object { Join-Path $d $_ }
}

# Everything the mod puts on the PC. Kind: "mod" (installed or made by it: removed on uninstall) or "data" (the
# player's own settings, routes and records: removed only if they say so).
function Mod-Files($GtaDir, $AcDir, $Work, $Docs) {
    $f = @()
    if ($GtaDir) {
        $f += [pscustomobject]@{ Path = (Join-Path $GtaDir "GtaAcLink.asi"); Kind = "mod"; What = "the GTA script" }
        $f += [pscustomobject]@{ Path = (Join-Path $GtaDir "gta_link.ini"); Kind = "mod"; What = "its settings file" }
        $f += [pscustomobject]@{ Path = (Join-Path $GtaDir "gta_link_holes.txt"); Kind = "mod"; What = "a log" }
        $f += [pscustomobject]@{ Path = (Join-Path $GtaDir "gta_link_stuck.txt"); Kind = "mod"; What = "a log" }
        $f += [pscustomobject]@{ Path = (Join-Path $GtaDir "gta_race_routes.txt"); Kind = "data"; What = "old race routes" }
        $f += [pscustomobject]@{ Path = (Join-Path $GtaDir "gta_race_results.txt"); Kind = "data"; What = "old race results" }
    }
    if ($AcDir) {
        $f += [pscustomobject]@{ Path = (Join-Path $AcDir "apps\lua\GtaLink"); Kind = "mod"; What = "the AC app" }
        foreach ($p in Track-Paths $AcDir) { $f += [pscustomobject]@{ Path = $p; Kind = "mod"; What = "the AC track" } }
    }
    if ($Work) { $f += [pscustomobject]@{ Path = $Work; Kind = "mod"; What = "the work folder (collision reader, logs)" } }
    if ($Docs) { $f += [pscustomobject]@{ Path = $Docs; Kind = "data"; What = "your settings, routes, drift tracks and records" } }
    return $f
}

# Removes what's there (the player's files only without -KeepData); returns the paths removed
function Remove-ModFiles($Files, [bool]$KeepData) {
    $gone = @()
    foreach ($x in $Files) {
        if ($x.Kind -eq "data" -and $KeepData) { continue }
        if (Is-There $x.Path) {
            Remove-Item -LiteralPath $x.Path -Recurse -Force -ErrorAction SilentlyContinue
            if (-not (Is-There $x.Path)) { $gone += $x.Path }
        }
    }
    return $gone
}

function Folder-SizeKB([string[]]$Paths) {
    $bytes = 0
    foreach ($p in $Paths) {
        if (Is-There $p) {
            $m = Get-ChildItem -LiteralPath $p -Recurse -File -Force -ErrorAction SilentlyContinue | Measure-Object -Property Length -Sum
            if ($m.Sum) { $bytes += $m.Sum }
        }
    }
    return [int]($bytes / 1024)
}

# A file's version ("1.0.889.22") from Windows, or "" (GTA5_Enhanced.exe, ScriptHookV.dll)
function File-Version($Path) {
    if (-not (Is-There $Path)) { return "" }
    try {
        $v = (Get-Item -LiteralPath $Path).VersionInfo
        if ($v.FileMajorPart -or $v.FileMinorPart -or $v.FileBuildPart -or $v.FilePrivatePart) {
            return "$($v.FileMajorPart).$($v.FileMinorPart).$($v.FileBuildPart).$($v.FilePrivatePart)"
        }
    } catch {}
    return ""
}

# > 0: a is newer, 0: the same, < 0: older; $null if either isn't a version
function Compare-Version($a, $b) {
    try { return ([version]$a).CompareTo([version]$b) } catch { return $null }
}

# The newest GTA version in the list (one per line, # starts a comment), or $null
function Newest-Tested($Path) {
    if (-not (Is-There $Path)) { return $null }
    $best = $null
    foreach ($line in Get-Content -LiteralPath $Path) {
        $v = ($line -replace '#.*', '').Trim()
        if (-not $v) { continue }
        if ($null -eq $best -or (Compare-Version $v $best) -gt 0) { $best = $v }
    }
    return $best
}

function Write-InstallRecord($Path, $Info) { ($Info | ConvertTo-Json) | Set-Content -LiteralPath $Path -Encoding UTF8 }
function Read-InstallRecord($Path) {
    if (-not (Is-There $Path)) { return $null }
    try { return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json } catch { return $null }
}

# Windows' app list (Settings > Apps): the mod with its uninstall command. $Root: the registry key it goes under
# (the user's own list; tests use their own key).
function Register-App($Root, $Name, $Display, $Version, $Publisher, $Command, $Location, $SizeKB) {
    $k = Join-Path $Root $Name
    New-Item -Path $k -Force | Out-Null
    Set-ItemProperty -Path $k -Name DisplayName -Value $Display
    Set-ItemProperty -Path $k -Name DisplayVersion -Value $Version
    Set-ItemProperty -Path $k -Name Publisher -Value $Publisher
    Set-ItemProperty -Path $k -Name UninstallString -Value $Command
    Set-ItemProperty -Path $k -Name InstallLocation -Value $Location
    New-ItemProperty -Path $k -Name EstimatedSize -Value $SizeKB -PropertyType DWord -Force | Out-Null
    New-ItemProperty -Path $k -Name NoModify -Value 1 -PropertyType DWord -Force | Out-Null
    New-ItemProperty -Path $k -Name NoRepair -Value 1 -PropertyType DWord -Force | Out-Null
}
function Unregister-App($Root, $Name) {
    $k = Join-Path $Root $Name
    if (Test-Path $k) { Remove-Item $k -Recurse -Force }
}

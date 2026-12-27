# Tests of installer/common.ps1 on fake game folders and a test registry key. The build runs it on Windows:
#   powershell -NoProfile -ExecutionPolicy Bypass -File installer\test_installer.ps1
$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "common.ps1")
$script:fail = 0
function Check($what, $ok) { if ($ok) { Write-Host "ok   $what" } else { Write-Host "FAIL $what"; $script:fail++ } }
function Touch($p) { New-Item -ItemType Directory -Force (Split-Path $p) | Out-Null; Set-Content -Path $p -Value "x" }

$t = Join-Path $env:TEMP ("lossetto_test_" + [guid]::NewGuid().ToString("N"))
try {
    # editions and launchers from fake folders
    $enh = Join-Path $t "SteamLibrary\steamapps\common\Grand Theft Auto V Enhanced"; Touch (Join-Path $enh "GTA5_Enhanced.exe")
    $leg = Join-Path $t "Rockstar Games\Grand Theft Auto V"; Touch (Join-Path $leg "GTA5.exe")
    $epic = Join-Path $t "Epic Games\GTAVEnhanced"; Touch (Join-Path $epic "GTA5_Enhanced.exe")
    $store = Join-Path $t "XboxGames\Grand Theft Auto V\Content"; Touch (Join-Path $store "GTA5_Enhanced.exe")
    Check "Enhanced is Enhanced" ((Gta-Edition $enh) -eq "Enhanced")
    Check "Legacy is Legacy" ((Gta-Edition $leg) -eq "Legacy")
    Check "a Store / Game Pass copy is Store" ((Gta-Edition $store) -eq "Store")
    Check "no GTA there" ((Gta-Edition (Join-Path $t "nothing")) -eq "")
    Check "Steam folder" ((Gta-Launcher $enh) -eq "Steam")
    Check "Rockstar folder" ((Gta-Launcher $leg) -eq "Rockstar")
    Check "Epic folder" ((Gta-Launcher $epic) -eq "Epic")
    Check "Store folder" ((Gta-Launcher $store) -eq "Store")
    Check "Enhanced found before Legacy" ((Find-Gta @($leg, $enh)) -eq $enh)
    Check "Legacy found if it's the only one" ((Find-Gta @((Join-Path $t "nothing"), $leg)) -eq $leg)
    Check "nothing found" ($null -eq (Find-Gta @((Join-Path $t "nothing"))))

    # odd folders: a drive that isn't there, characters a path can't have, [ ] and accents in the name (review 26 Dec)
    $free = [string](@(90..65 | ForEach-Object { [char]$_ } | Where-Object { -not (Test-Path -LiteralPath "${_}:\") })[0])
    Check "a folder on a missing drive isn't GTA" (-not (Is-Gta "${free}:\Games\GTAV"))
    Check "nor Assetto Corsa" (-not (Is-Ac "${free}:\Games\AC"))
    Check "a missing drive in the list: the next folder is found" ((Find-Gta @("${free}:\SteamLibrary\GTA", $enh)) -eq $enh)
    Check "a path with quotes isn't GTA" (-not (Is-Gta "`"$enh`""))
    Check "no path isn't GTA" (-not (Is-Gta "") -and -not (Is-Gta $null))
    Check "a drive's root stays a root" ((Join-Safe "C:" "x.exe") -eq "C:\x.exe" -and (Join-Safe "C:\" "x.exe") -eq "C:\x.exe")
    $odd = Join-Path $t "Games [SSD]\GTAV"
    New-Item -ItemType Directory -Force $odd | Out-Null
    [IO.File]::WriteAllText("$odd\GTA5_Enhanced.exe", "x"); [IO.File]::WriteAllText("$odd\GtaAcLink.asi", "x")
    [IO.File]::Copy("$env:SystemRoot\System32\cmd.exe", "$odd\cmd.exe")
    Check "GTA in a folder with [ ]" ((Is-Gta $odd) -and (Find-Gta @($odd)) -eq $odd -and (Gta-Edition $odd) -eq "Enhanced")
    Check "its version too" ((File-Version "$odd\cmd.exe") -match '^\d+\.')
    Write-InstallRecord "$odd\r.json" @{ GtaDir = $odd }
    Check "a record in there" ((Read-InstallRecord "$odd\r.json").GtaDir -eq $odd)
    Check "its size counts" ((Folder-SizeKB @($odd)) -gt 100)
    $null = Remove-ModFiles @([pscustomobject]@{ Path = "$odd\GtaAcLink.asi"; Kind = "mod"; What = "x" }) $true
    Check "and the script can be removed from it" (-not [IO.File]::Exists("$odd\GtaAcLink.asi"))
    $accent = "D:\Jeux " + [char]0xE9 + "t" + [char]0xE9 + "\" + [char]0x6E38 + [char]0x620F
    $utf8 = New-Object Text.UTF8Encoding $false
    [IO.File]::WriteAllText("$t\lib.vdf", "`"libraryfolders`" { `"0`" { `"path`" `"$($accent.Replace('\', '\\'))`" } }", $utf8)
    Check "a Steam library with accents" ((Libraries-In "$t\lib.vdf") -eq $accent)
    New-Item -ItemType Directory -Force "$t\manifests" | Out-Null
    [IO.File]::WriteAllText("$t\manifests\a.item", "{`"DisplayName`":`"Grand Theft Auto V Enhanced`",`"InstallLocation`":`"$($accent.Replace('\', '\\'))`"}", $utf8)
    Check "an Epic folder with accents" ((Epic-Folders "$t\manifests") -eq $accent)

    # what's handed on to the copy with admin rights arrives as it was, also a whole drive (Documents on D:\)
    [IO.File]::WriteAllText("$t\args.ps1", 'param([string]$A, [string]$B, [string]$Out) [IO.File]::WriteAllText($Out, "$A|$B")')
    foreach ($p in @("D:\", "D:\My Documents", "\\server\share\")) {
        Start-Process powershell -NoNewWindow -Wait -ArgumentList @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", (Quote-Arg "$t\args.ps1"),
            "-A", (Quote-Arg $p), "-B", "next", "-Out", (Quote-Arg "$t\args.txt"))
        Check "handed on as it was: $p" ([IO.File]::ReadAllText("$t\args.txt") -eq "$p|next")
    }

    # the two CodeWalker versions: when one can't be built, or can't read GTA, the other gets its turn
    $script:did = @()
    $build = { param($v) $script:did += "build $v"; return $v -ne "broken" }
    $read = { param($v) $script:did += "read $v"; return $v -ne "blind" }
    Check "the first works: only that one" ((Read-WithEither @("a", "b") $build $read) -eq "ok" -and ($script:did -join ",") -eq "build a,read a")
    $script:did = @()
    Check "the first can't be built: the other" ((Read-WithEither @("broken", "b") $build $read) -eq "ok" -and ($script:did -join ",") -eq "build broken,build b,read b")
    Check "the first can't read: the other" ((Read-WithEither @("blind", "b") $build $read) -eq "ok")
    Check "neither can be built" ((Read-WithEither @("broken", "broken") $build $read) -eq "build")
    Check "neither can read" ((Read-WithEither @("blind", "broken") $build $read) -eq "read")

    # what the mod put there, and removing it
    $ac = Join-Path $t "assettocorsa"; Touch (Join-Path $ac "acs.exe")
    Touch (Join-Path $enh "GtaAcLink.asi"); Touch (Join-Path $enh "gta_link.ini"); Touch (Join-Path $enh "gta_link_holes.txt")
    Touch (Join-Path $enh "ScriptHookV.dll")
    Touch (Join-Path $ac "apps\lua\GtaLink\GtaLink.lua"); Touch (Join-Path $ac "content\tracks\gta_ls\gta_ls_lite.kn5")
    Touch (Join-Path $ac "content\tracks\other_track\x.kn5")
    $work = Join-Path $t "LocalAppData\GtaAcLink"; Touch (Join-Path $work "install.json")
    $docs = Join-Path $t "Documents\GtaAcLink"; Touch (Join-Path $docs "settings.ini")
    $files = Mod-Files $enh $ac $work $docs
    Check "the list has the script, the app, the track, the work folder" (($files | Where-Object { $_.Kind -eq "mod" }).Count -ge 7)
    Check "your files are data" ((($files | Where-Object { $_.Path -eq $docs }).Kind) -eq "data")
    $gone = Remove-ModFiles $files $true
    Check "the script is gone" (-not (Test-Path (Join-Path $enh "GtaAcLink.asi")))
    Check "the AC app is gone" (-not (Test-Path (Join-Path $ac "apps\lua\GtaLink")))
    Check "the track is gone" (-not (Test-Path (Join-Path $ac "content\tracks\gta_ls")))
    Check "the work folder is gone" (-not (Test-Path $work))
    Check "your files stay (kept)" (Test-Path (Join-Path $docs "settings.ini"))
    Check "ScriptHookV stays" (Test-Path (Join-Path $enh "ScriptHookV.dll"))
    Check "the game stays" (Test-Path (Join-Path $enh "GTA5_Enhanced.exe"))
    Check "other AC tracks stay" (Test-Path (Join-Path $ac "content\tracks\other_track\x.kn5"))
    Check "it says what it removed" ($gone -contains (Join-Path $enh "GtaAcLink.asi"))
    $null = Remove-ModFiles $files $false
    Check "your files go too when you say so" (-not (Test-Path $docs))

    # someone built other layouts of the track next to ours: only ours goes
    $dev = Join-Path $t "dev_ac"
    foreach ($f in @("gta_ls_lite.kn5", "models_lite.ini", "lite\data\surfaces.ini", "ui\lite\ui_track.json",
                     "gta_ls_lite2.kn5", "models_lite2.ini", "lite2\data\surfaces.ini")) { Touch (Join-Path (Track-Dir $dev) $f) }
    $null = Remove-ModFiles (Mod-Files $null $dev $null $null) $true
    Check "our layout is gone" (-not (Test-Path (Join-Path (Track-Dir $dev) "gta_ls_lite.kn5")) -and -not (Test-Path (Join-Path (Track-Dir $dev) "lite")))
    Check "their own layout stays" ((Test-Path (Join-Path (Track-Dir $dev) "gta_ls_lite2.kn5")) -and (Test-Path (Join-Path (Track-Dir $dev) "lite2\data\surfaces.ini")))

    # the track: missing, half built, from an older version, up to date, GTA updated since
    $tk = Join-Path $t "track_ac"
    Check "no track" ((Track-State $tk "1.0.1") -eq "missing")
    Touch (Join-Path (Track-Dir $tk) "gta_ls_lite.kn5")
    Check "a track that stopped halfway counts as missing" ((Track-State $tk "1.0.1") -eq "missing")
    Touch (Join-Path (Track-Dir $tk) "models_lite.ini"); Touch (Join-Path (Track-Dir $tk) "lite\data\surfaces.ini")
    Check "a track without a stamp is old" ((Track-State $tk "1.0.1") -eq "old")
    Write-TrackStamp $tk "1.0.1"
    Check "just built: up to date" ((Track-State $tk "1.0.1") -eq "ok")
    Check "GTA updated since" ((Track-State $tk "1.0.2") -eq "gta")
    Write-InstallRecord (Track-Stamp $tk) @{ TrackVersion = ($TrackVersion - 1); GtaVersion = "1.0.1" }
    Check "an older track builder's is old" ((Track-State $tk "1.0.1") -eq "old")

    # what the setup looks at before it starts
    $g = Join-Path $t "game [1] (x)"; Touch (Join-Path $t "x.txt"); New-Item -ItemType Directory -Force $g | Out-Null
    Check "a normal folder can be written to" (Can-Write $g)
    Check "one that isn't there yet, in a normal folder" (Can-Write (Join-Path $g "apps\lua\GtaLink"))
    Check "nothing is left of the try" (@(Get-ChildItem -LiteralPath $g).Count -eq 0)
    $sid = [Security.Principal.WindowsIdentity]::GetCurrent().User
    $acl = Get-Acl -LiteralPath $g
    $deny = New-Object Security.AccessControl.FileSystemAccessRule($sid, "CreateFiles", "Deny")
    $acl.AddAccessRule($deny); Set-Acl -LiteralPath $g -AclObject $acl
    Check "a protected folder is noticed" (-not (Can-Write $g))
    $null = $acl.RemoveAccessRule($deny); Set-Acl -LiteralPath $g -AclObject $acl
    Check "no script loader" ($null -eq (Asi-Loader $g))
    # GTA V Enhanced never loads dinput8.dll (that one is Legacy's): a player had only that, and no mod started
    [IO.File]::WriteAllText((Join-Path $g "dinput8.dll"), "x")
    Check "Legacy's loader does nothing on Enhanced" ($null -eq (Asi-Loader $g "Enhanced"))
    Check "Legacy's loader on Legacy" ((Asi-Loader $g "Legacy") -eq "dinput8.dll")
    [IO.File]::WriteAllText((Join-Path $g "xinput1_4.dll"), "x")
    Check "Enhanced's loader, next to Legacy's" ((Asi-Loader $g "Enhanced") -eq "xinput1_4.dll")
    [IO.File]::Delete((Join-Path $g "xinput1_4.dll")); [IO.File]::WriteAllText((Join-Path $g "dsound.dll"), "x")
    Check "another loader that Enhanced does load" ((Asi-Loader $g "Enhanced") -eq "dsound.dll")
    Check "the file to copy" ((Loader-File "Enhanced") -eq "xinput1_4.dll" -and (Loader-File "Legacy") -eq "dinput8.dll")
    Check "no ScriptHookV" (-not (Has-ScriptHook $g))
    Check "no CSP" ((Csp-Version $g) -eq "")
    Touch (Join-Path $tk "extension\config\data_manifest.ini")
    Set-Content (Join-Path $tk "extension\config\data_manifest.ini") "[VERSION]`r`nSHADERS_PATCH=0.2.11`r`nSHADERS_PATCH_BUILD=3465"
    Check "CSP's version" ((Csp-Version $tk) -eq "0.2.11")
    # what CSP does while AC is behind GTA: your own values (Documents) go before CSP's
    $cd = Join-Path $t "CspDocs"; $cfg = Join-Path $tk "extension\config"; $own = Join-Path $cd "Assetto Corsa\cfg\extension"
    Check "no CSP settings: nothing to say" (@(Csp-Background $tk $cd).Count -eq 0)
    Set-Content (Join-Path $cfg "general.ini") "[AUDIO]`r`nQUIET_WHEN=MINIMIZED ; Silence audio; NONE for Never, MINIMIZED for when minimized, BACKGROUND for when in background`r`n[OTHER]`r`nQUIET_WHEN=BACKGROUND"
    Set-Content (Join-Path $cfg "dxgi_tweaks.ini") "[COMMON]`r`nBACKGROUND_PAUSE=0 ; Idle in background (lowers FPS when AC is in background); 0 for Disabled, 2 for 30 FPS, 1 for 2 FPS"
    Check "CSP 0.2.11 as it comes: nothing to say" (@(Csp-Background $tk $cd).Count -eq 0)
    New-Item -ItemType Directory -Force $own | Out-Null
    Set-Content (Join-Path $own "general.ini") "[AUDIO]`r`nQUIET_WHEN=BACKGROUND"
    $b = @(Csp-Background $tk $cd)
    Check "silent in the background" ($b.Count -eq 1 -and $b[0] -match "Silence audio.*Never")
    Set-Content (Join-Path $own "dxgi_tweaks.ini") "[COMMON]`r`nBACKGROUND_PAUSE=1"
    $b = @(Csp-Background $tk $cd)
    Check "slow in the background too" ($b.Count -eq 2 -and $b[1] -match "Idle in background.*Disabled")
    Set-Content (Join-Path $own "general.ini") "[AUDIO]`r`nQUIET_WHEN=NONE"
    Set-Content (Join-Path $own "dxgi_tweaks.ini") "[COMMON]`r`nBACKGROUND_PAUSE=0"
    Check "set right: nothing to say" (@(Csp-Background $tk $cd).Count -eq 0)
    Add-Content (Join-Path $cfg "dxgi_tweaks.ini") "SOME_NAME=1 ; Use efficiency mode in background (Windows 11); 1 or 0"
    $b = @(Csp-Background $tk $cd)
    Check "CSP 0.3's efficiency mode, whatever its name" ($b.Count -eq 1 -and $b[0] -match "efficiency mode")
    Add-Content (Join-Path $own "dxgi_tweaks.ini") "SOME_NAME=0"
    Check "and switched off" (@(Csp-Background $tk $cd).Count -eq 0)
    Check "free space is a number" ((Free-GB $t) -gt 0)
    Check "an incomplete download is noticed" ((Missing-Parts $t) -contains "gta\GtaAcLink.asi")
    # the source code downloaded instead of the mod (GalantGuppie, 27 Dec): say so, with the link to the right file
    $why = Incomplete-Why $PSScriptRoot @("gta\GtaAcLink.asi")
    Check "the source code is recognised, with the right download" ($why -match "source code" -and $why -match "releases/latest/download/GtaAcLink\.zip")
    $why = Incomplete-Why $t @("gta\GtaAcLink.asi")
    Check "a half unzipped mod isn't called source code" ($why -notmatch "source code" -and $why -match "gta\\GtaAcLink\.asi" -and $why -match "virus scanner")
    $h = Source-Hash (Join-Path $PSScriptRoot "..\tools\gtaextract")
    Check "the reader's source has a fingerprint" ($h -match '^[0-9A-F]{16}$')
    Check "the setup and uninstaller are plain ASCII (Windows PowerShell 5.1)" (@(Get-ChildItem $PSScriptRoot -Filter *.ps1 | Where-Object { [IO.File]::ReadAllText($_.FullName) -match '[^\x00-\x7F]' }).Count -eq 0)

    # versions: compared as numbers, the newest tested one from the list
    Check "1.0.900.1 is newer than 1.0.889.22" ((Compare-Version "1.0.900.1" "1.0.889.22") -gt 0)
    Check "the same version" ((Compare-Version "1.0.889.22" "1.0.889.22") -eq 0)
    Check "older" ((Compare-Version "1.0.812.8" "1.0.889.22") -lt 0)
    Check "not a version: not compared" ($null -eq (Compare-Version "" "1.0.889.22"))
    $tv = Join-Path $t "tested_versions.txt"
    Set-Content $tv "# GTA V Enhanced versions Los Setto was tested on`r`n1.0.812.8`r`n1.0.889.22`r`n`r`n1.0.850.1"
    Check "the newest tested" ((Newest-Tested $tv) -eq "1.0.889.22")
    Set-Content $tv "# none yet"
    Check "none listed: nothing" ($null -eq (Newest-Tested $tv))
    Check "no list: nothing" ($null -eq (Newest-Tested (Join-Path $t "missing.txt")))

    # the install record
    $rec = Join-Path $t "install.json"
    Write-InstallRecord $rec @{ GtaDir = $enh; AcDir = $ac; Edition = "Enhanced"; Launcher = "Steam"; Version = "test" }
    $r = Read-InstallRecord $rec
    Check "the record keeps the GTA folder" ($r.GtaDir -eq $enh)
    Check "the record keeps the launcher" ($r.Launcher -eq "Steam")
    Check "no record: nothing" ($null -eq (Read-InstallRecord (Join-Path $t "none.json")))

    # your folders and app list when the admin rights come from another account (review 2 Dec)
    $mine = User-Paths "" "" ""
    Check "on your own: your LOCALAPPDATA" ($mine.Work -eq (Join-Path $env:LOCALAPPDATA "GtaAcLink"))
    Check "on your own: your app list" ($mine.AppList -eq $AppListRoot)
    $other = User-Paths "D:\Users\kid\AppData\Local" "D:\Users\kid\Documents" "S-1-5-21-1-2-3-1001"
    Check "handed on: their work folder" ($other.Work -eq "D:\Users\kid\AppData\Local\GtaAcLink")
    Check "handed on: their documents" ($other.Docs -eq "D:\Users\kid\Documents\GtaAcLink")
    Check "handed on: their own app list" ($other.AppList -eq "Registry::HKEY_USERS\S-1-5-21-1-2-3-1001\Software\Microsoft\Windows\CurrentVersion\Uninstall")
    Check "your own SID: your app list" ((User-Paths "" "" (Me-Sid)).AppList -eq $AppListRoot)
    $ua = User-Args
    Check "the arguments hand the SID on" ($ua -contains (Me-Sid))

    # Windows' app list (a test key, not the real list)
    $root = "HKCU:\Software\LosSettoTest\Uninstall"
    Register-App $root $AppKey "Los Setto" "1.2.3" "Los Setto" "powershell -File x.ps1" $work 1234
    $v = Get-ItemProperty (Join-Path $root $AppKey)
    Check "listed with its name" ($v.DisplayName -eq "Los Setto")
    Check "with its uninstall command" ($v.UninstallString -eq "powershell -File x.ps1")
    Check "with its size" ($v.EstimatedSize -eq 1234)
    Unregister-App $root $AppKey
    Check "and gone again" (-not (Test-Path (Join-Path $root $AppKey)))
} finally {
    Remove-Item $t -Recurse -Force -ErrorAction SilentlyContinue
    Remove-Item "HKCU:\Software\LosSettoTest" -Recurse -Force -ErrorAction SilentlyContinue
}
if ($script:fail -gt 0) { Write-Host "$($script:fail) installer test(s) failed"; exit 1 }
Write-Host "installer tests passed"

# Installer: uninstaller, launchers, game versions (design, 2 Dec 2026)

Decided with the user (questions on 2 Dec):
- **Uninstaller** removes everything the mod installed: the GTA script (GtaAcLink.asi, gta_link.ini and its logs
  next to it), the AC app (apps\lua\GtaLink), the built track (content\tracks\gta_ls) and the work folder
  (%LOCALAPPDATA%\GtaAcLink: CodeWalker's download, the collision reader, logs). Then it **asks** whether to delete
  the player's own files too (Documents\GtaAcLink: settings, routes, drift tracks, best times and scores), **default
  no**. It never touches ScriptHookV, CSP or the .NET SDK (other mods and programs use them) and says so.
- **Found like a normal program:** the setup registers "Los Setto" in Windows' app list (Settings > Apps,
  HKCU\...\Uninstall\LosSetto: name, version, publisher, size, uninstall command), and copies the uninstaller to
  %LOCALAPPDATA%\GtaAcLink so the unzipped folder can be deleted. uninstall.bat also sits in the zip.
- **Install record:** the setup writes %LOCALAPPDATA%\GtaAcLink\install.json (GTA and AC folders, edition,
  launcher, version, date); the uninstaller uses it, else finds the games like the setup.
- **Versions:** made for GTA V **Enhanced**. Legacy: the setup says it's untested and that the dashboard needle and
  the steering measuring (they read GTA's memory) may not work, and asks before going on. The Microsoft Store /
  PC Game Pass copy (WindowsApps / XboxGames folders): ScriptHookV doesn't support it as far as we know - the setup
  says so and asks.
- **Launchers:** Steam (libraries from the registry and libraryfolders.vdf: "Grand Theft Auto V Enhanced" and
  "Grand Theft Auto V"), Epic (its install manifests), Rockstar Games Launcher (its registry keys, Windows' list of
  installed programs, the default folders). GTA V isn't sold on GOG. The launcher found goes in the log and the
  install record. Testing: Epic (the main PC), Steam and Rockstar (other PCs).

Tested on GitHub's Windows machine (installer/test_installer.ps1 in the build): game detection on fake folders,
edition and launcher, the uninstall file list, removing with and without the player's files, the app-list entry
(under a test registry key), the install record.

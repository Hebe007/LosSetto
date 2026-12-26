# Installer: uninstaller, launchers, versions - plan (spec: specs/2026-12-02-installer-uninstall-launchers-design.md)

1. installer/common.ps1: the shared functions (Steam-Libraries, Find-Gta with Rockstar registry + Windows' program
   list, Find-Ac, Gta-Edition, Gta-Launcher, Mod-Files, Remove-ModFiles, Write/Read-InstallRecord,
   Register/Unregister-App). setup.ps1 dot-sources it.
2. installer/test_installer.ps1: tests of those on fake folders and a test registry key; build.yml runs it and
   parses every .ps1.
3. setup.ps1: Legacy and Store warnings with a question, launcher in the log, install record, copies uninstall.ps1 +
   common.ps1 to %LOCALAPPDATA%\GtaAcLink, registers the app; version.txt from the build.
4. installer/uninstall.ps1 + uninstall.bat: admin rights, games closed, the list, confirm, the player's files
   question (default no), remove, unregister, done message.
5. README.txt and docs/install.md: uninstalling, launchers and versions. build.yml packs the new files.

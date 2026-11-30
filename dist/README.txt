AsciiWall - Windows x64

INSTALL
Download Setup or ZIP from https://github.com/Vovanosa/ASCII-wall/releases.
If you downloaded Setup, open it and follow the installer.
If you downloaded the ZIP, extract the complete archive to a folder and keep all files
together. Double-click asciiwall.exe to start the wallpaper.
The current GitHub installer is unsigned, so SmartScreen may show Unknown publisher.
The matching .sha256 file on the release page can be used to verify the download.

OPEN SETTINGS
The visual settings window is built into asciiwall.exe. Use the "AsciiWall Settings"
Start menu shortcut after installation, the included shortcut in the ZIP, or the tray
icon. The shortcut starts AsciiWall if it is not already running.

SETTINGS AND STARTUP
Your active settings are stored in %APPDATA%\AsciiWall\settings.ini.
The first launch copies the included settings.ini there if no settings file exists yet.
Choose a look in Presets, or use Scene to adjust the sky, weather, fire, trees and lights,
ground effects, or size. Size changes the composition. Apply full size profile also
changes the profile's weather and effects. The Sky page has moon, cloud, and shooting
star controls. Use the local preset list or open a shared .awpreset file to preview it.
Save applies your draft. Cancel discards it. Press Ctrl+F to find a setting by name.
Use System > Screen to enable or disable the wallpaper and control Windows startup.
System > Screensaver can select AsciiWall for this Windows account or start it now.
This per-user option is not a named entry in Windows' screensaver picker; Windows' idle
timeout and sign-in options remain unchanged.
Disabling AsciiWall restores the previous Windows screensaver selection unless you chose
another saver in Windows while AsciiWall was enabled.
If you enable startup or the screensaver from a different AsciiWall copy, Windows uses
that copy. Disabling an inactive copy leaves the active copy's Windows settings in place.

INTERACTION
Mouse interaction is enabled by default and does not capture clicks, so desktop icons
remain usable. Hold the left mouse button to gather nearby snow; releasing it lets the
snow fall. Moving the pointer alone does not attract snow. Clicking snowy trees shakes
snow loose without magnetizing snow during that press. The Interaction page controls fire
gust power, snow attraction, the tree snow shower, and ground-trail lifetime. Trails fade
after 10 seconds by default, can be set up to 60 seconds, or can be kept until the scene
reloads.
Fire speed is independent of FPS; setting Fire power or Fire speed to 0 hides the
campfire, including its logs, embers, and glow.

EXIT OR REMOVE
To close AsciiWall, choose Exit AsciiWall from its tray menu.
Before removing a ZIP program folder, turn off both Run at Windows startup and the
AsciiWall screensaver in System. The installer restores the previous screensaver
selection on uninstall if AsciiWall is still selected.
To also remove your personal settings, delete %APPDATA%\AsciiWall.

The ZIP release is not an installer. w64devkit is only needed to build AsciiWall from
source; it is not needed to run either release.

AsciiWall is distributed under the MIT License; see LICENSE.
Lua's separate license notice is in THIRD_PARTY_NOTICES.txt.
See ABOUT.md for the creator's note and contact details.

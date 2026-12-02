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
Choose one of ten built-in looks in Presets. Scene > Season and Weather lets you
choose a season and time of day. Winter offers Clear or Snow. Spring, Summer, and
Autumn offer Clear or Rain. Switching seasons keeps Clear or changes the
precipitation to match. The Snow or Rain page adjusts precipitation. Each offers
section presets that turn precipitation on and set its amount.
Decorative tree lights are available only in Winter. A manual season change
turns them off in the draft.
In Sky, set cloud coverage and choose Mixed, Small, Medium, or Large clouds. Sky
also controls the moon at sunset or night and shooting stars at night. Stars is
active at night. Size adjusts the composition. Apply full size profile also adjusts
effects for your current season.
In Scene > Live Conditions, turn on Use Live Conditions, select a city and the
effects to follow, and choose Save. The current scene stays visible while the
new city's data loads. Turning live conditions off remembers the city and effects.
The wallpaper checks about every 15 minutes and the screensaver can reuse its cache.
Weather data: https://open-meteo.com/ | City data: https://www.geonames.org/
Open a shared .awpreset file to preview it. Older presets keep your current season,
weather, and time of day. Saved tuning takes effect when its scene effects are active.
Save applies your draft. Cancel discards it. Press Ctrl+F to find a setting by name.
Use System > Screen to enable or disable the wallpaper and control Windows startup.

MULTIPLE MONITORS
Open Monitors to configure your displays. Use Symbol size to choose how large the
ASCII characters are on each display. Smaller symbols fit more character cells.
Scene default uses the size set by the scene. The choice applies to the wallpaper
and is saved separately for each display, even when displays share a scene.
Use Show wallpaper to enable AsciiWall on each display. Only the primary display
is enabled by default. Keep Use the same scene on enabled monitors selected for a
shared look, or turn it off and use Current scene to choose which display the Scene
and Presets pages edit. Save applies changes across the displays together.
Windows Duplicate mode shows the same wallpaper on the mirrored screens.
The screensaver uses the shared scene on the primary display.

SCREENSAVER
System > Screensaver can select AsciiWall for this Windows account or start it now.
This per-user option is not a named entry in Windows' screensaver picker; Windows' idle
timeout and sign-in options remain unchanged.
Disabling AsciiWall restores the previous Windows screensaver selection unless you chose
another saver in Windows while AsciiWall was enabled.
If you enable startup or the screensaver from a different AsciiWall copy, Windows uses
that copy. Disabling an inactive copy leaves the active copy's Windows settings in place.

INTERACTION
Mouse interaction is enabled by default and does not capture clicks, so desktop icons
remain usable. Snowflakes fall into the foreground and land at different depths.
In Snow weather, hold the left mouse button to gather nearby snow. Releasing it lets the
snow fall. In Winter, click snowy trees in Clear or Snow to shake snow off their branches.
That snow stays off until the scene reloads. In Autumn, click a tree to shake
loose leaves that drift with the wind. Every click can release more leaves. Set Leaf
shake amount in Interaction. That page also controls fire gusts, ground-trail lifetime,
and snow attraction in Snow weather. Trails fade after 10 seconds by default, can last
up to 60 seconds, or can stay until the scene reloads.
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

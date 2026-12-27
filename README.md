# <img src="src/asciiwall.svg" width="44" alt=""> AsciiWall

AsciiWall is a free, open-source live wallpaper and screensaver for Windows x64. Stir the ASCII campfire behind your desktop icons, shake snow from the trees, or light up plankton as you drag through Deep Sea.

[**Get it from the Microsoft Store**](https://get.microsoft.com/installer/download/9NH80RSL0XN7?referrer=appbadge) · [**Download from GitHub Releases**](https://github.com/Vovanosa/ASCII-wall/releases/latest) · [Installation guide](#install-and-get-started)

[![AsciiWall tour through four seasons, glowing plankton, feeding fish and ants, neon trails, fractals, Hanoi and a rotating bouquet. Wind moves across Europe and North America before a two-display setup and the screensaver controls appear.](docs/media/asciiwall-tour.webp)](docs/media/asciiwall-tour.webp)

## Wallpapers

[Customize Campfire](#campfire-seasons-and-presets) or try one of these wallpapers. Click an image for a closer look.

| Deep Sea | Wildflower Bouquet |
| --- | --- |
| [![Blue plankton glow around the pointer below drifting jellyfish](docs/media/deep-sea.png)](docs/media/deep-sea.png) | [![Multicolored ASCII flowers rise from a striped vase](docs/media/wildflower-bouquet.png)](docs/media/wildflower-bouquet.png) |
| Click to light up plankton. Drag to leave a wake. [Adjust the current](#deep-sea). | Drag to turn the bouquet. Scroll to zoom. [Choose flowers and a base](#wildflower-bouquet). |

| Tower of Hanoi | Fractal Drawing |
| --- | --- |
| [![A three-dimensional Tower of Hanoi board with colored rings on three pegs](docs/media/discover-hanoi.png)](docs/media/discover-hanoi.png) | [![A blue Hexaflake made from tiny ASCII marks](docs/media/discover-fractals.png)](docs/media/discover-fractals.png) |
| Drag to turn the puzzle as the rings move between pegs. | Watch a pattern emerge one dot at a time. |

| ASCII Aquarium | Ant Trails |
| --- | --- |
| [![Fish swim through light blue water past kelp, a rock cave, and a column of bubbles](docs/media/discover-aquarium.png)](docs/media/discover-aquarium.png) | [![Amber and blue ant trails lead to separate nests, with a red ladybug crossing the field](docs/media/discover-ants.png)](docs/media/discover-ants.png) |
| Click to feed the fish or tap the air pump for bubbles. | Drag to leave a trail of food for two rival colonies. |

| Neon Grid | Procedural World (beta) |
| --- | --- |
| [![Bright pulses trace right angles across a dark grid](docs/media/discover-neon-grid.png)](docs/media/discover-neon-grid.png) | [![A winding river passes between forest and rocky mountain slopes](docs/media/procedural-world.png)](docs/media/procedural-world.png) |
| Click for two pulses or drag for a stream of color. | Watch rivers carve new paths. [Generate a landscape](#procedural-world-beta). |

| World Weather | Windows Alchemy (optional) |
| --- | --- |
| [![Temperature colors across the world with coastlines and borders](docs/media/world-weather.png)](docs/media/world-weather.png) | [![Pink and green ribbons of light on black](docs/media/windows-alchemy.jpg)](docs/media/windows-alchemy.jpg) |
| Pan and zoom to follow [temperature and wind](#world-weather). | Play music to animate this full-color [Windows Media Player Legacy effect](#windows-alchemy). |

## Install and get started

- **Microsoft Store** handles installation and updates.
- **GitHub Setup** adds Start menu shortcuts and uninstall support. The installer is unsigned, so SmartScreen may show **Unknown publisher**. [Verify your download with its SHA-256 file](RELEASING.md#verify-a-download).
- **GitHub ZIP** is portable. Choose the Windows x64 ZIP under **Assets** and skip the source code archives. Extract the complete archive, keep its files together, and open `asciiwall.exe`.

Open **AsciiWall Settings** from the tray icon or the installed Start menu shortcut. In **Wallpapers**, choose a tile and select **Set wallpaper**. To edit the current wallpaper, select its name above the grid and choose **Save changes**.

Resize or maximize Settings to fit your desktop. In a compact window, open **Menu** to reach the sidebar pages. Scroll or press **Tab** to reach controls below the fold. The wallpaper action and **Cancel** stay within reach as you scroll.

Under **Settings → Screen**, adjust wallpaper and mouse interaction settings, Windows startup, and frame rates for plugged-in and battery operation. The defaults are 30 FPS when plugged in and 8 FPS on battery. Both sliders use the primary display?s current refresh rate as their maximum, or 60 FPS if Windows cannot report it. **Restore FPS defaults** changes only those two rates. With one display, Screen also includes symbol size. Settings follows Windows light, dark and high-contrast preferences.

## Redesigned Settings

Choose a display in **Wallpapers**. The **In use** checkmark shows which wallpaper is running there. Scroll down for Deep Sea and Wildflower Bouquet.

[![Wallpapers library with Campfire in use on the laptop display](docs/media/wallpapers.png)](docs/media/wallpapers.png)

Press **Ctrl+F** to find a wallpaper, preset, or setting. **Back** returns to the library or your search results and keeps your edits. You can try several changes before deciding what to save.

| Customize Campfire | Edit Fractal Drawing |
| --- | --- |
| [![Campfire draft preview beside the winter, snow, and night controls](docs/media/campfire.png)](docs/media/campfire.png) | [![Fractal pattern and speed controls with a notice that saving also updates the left display](docs/media/fractal-editor.png)](docs/media/fractal-editor.png) |

- **Set wallpaper** saves the open wallpaper’s edits and applies it to the selected display or all enabled displays in shared mode. **Save changes** updates an active wallpaper.
- **Save without applying** saves edits while keeping the current assignment. Wallpapers other than Campfire share their tuning across displays.
- **Return to Campfire** restores the saved assignment and leaves any Campfire edits pending. If you configured a Lua script, choose **Return to custom Lua**.
- **Save all** (**Ctrl+S**) saves pending settings and display assignments. To keep a [World Weather](#world-weather) map view, use **Save view** or **Set wallpaper** in the map editor. **Cancel** discards unsaved edits.

## Campfire, seasons, and presets

The campfire has four seasons and ten built-in presets. In **Wallpapers → Campfire → Customize → Season and Weather**, choose **Day**, **Sunset**, or **Night**. Add snow in winter or rain in the other seasons. Adjust the fire, trees, and precipitation, or use **Sky** to add a moon, drifting clouds, and shooting stars.

| Winter | Spring | Summer | Autumn |
| --- | --- | --- | --- |
| [![Snowstorm preset](docs/media/scene-snowstorm.png)](docs/media/scene-snowstorm.png) | [![Spring Shower preset](docs/media/scene-spring-shower.png)](docs/media/scene-spring-shower.png) | [![Summer Day preset](docs/media/scene-summer-day.png)](docs/media/scene-summer-day.png) | [![Autumn Glow preset](docs/media/scene-autumn-glow.png)](docs/media/scene-autumn-glow.png) |

Hold the left mouse button during snowfall to gather flakes, then release to let them fall. Click snowy winter trees or autumn trees to shake loose snow or leaves. Move the pointer near the fire to stir it or across the ground to leave trails.

Open **Campfire → Presets** and try **Summer Day** to see the snowy forest turn green. The draft preview updates half a second after you stop editing. Your desktop stays as it is until you apply the change.

[![Summer Day selected in Campfire Presets with a sunny forest preview and unsaved changes](docs/media/presets.png)](docs/media/presets.png)

Choose **Save preset** to export a custom look as a shareable `.awpreset` file, or **Open file** to preview an import.

## Live Conditions

Under **Wallpapers → Campfire → Customize → Live Conditions**, enable **Use Live Conditions**, choose a city, and select which effects should follow it. You can follow weather, season, time of day, cloud cover, and wind independently. Conditions refresh about every 15 minutes. The screensaver can reuse cached conditions, and manual settings work offline.

[Weather data by Open-Meteo](https://open-meteo.com/) · [City data by GeoNames](https://www.geonames.org/) · [Privacy policy](PRIVACY.md)

## Displays, startup, and screensaver

To run Campfire on your laptop and Fractal Drawing on a second monitor, open **Displays** and clear **Use the same wallpaper on all enabled displays**. Choose **Edit this display** for each screen, pick its **Wallpaper**, then select **Save all**.

[![Displays with Campfire on the laptop and Fractal Drawing on the left monitor](docs/media/displays.png)](docs/media/displays.png)

- **Displays** controls which displays use AsciiWall, whether they share a scene, and their individual **Symbol size**. Use **Identify** to match the rows to your displays. AsciiWall remembers display settings across reconnects. **Reassign settings** moves a disconnected display’s profile to a connected display.
- **Settings → Screen** controls wallpaper enablement, plugged-in and battery frame rates, and Windows startup. With one display, **Symbol size** appears here. Animation pauses when a window covers the display’s work area, when Windows locks, or when the display turns off.
- **Run at Windows startup** starts AsciiWall when you sign in. If the Microsoft Store copy doesn't start, check **Windows Settings → Apps → Startup → AsciiWall**. If Windows disabled it, turn it back on there. If you have multiple copies, enable startup for only one.
- **Settings → Screensaver** lets you preview the shared Campfire or configured Lua scene or set AsciiWall as your account’s screensaver. The full-screen saver uses the primary display. Windows handles the idle timeout and sign-in options.

Settings are stored in `%APPDATA%\AsciiWall\settings.ini`. To load a custom Lua file as the regular wallpaper, set `scene` under `[engine]`. Relative paths resolve from AsciiWall’s executable directory. [Bundled campfire scene](dist/scenes/campfire.lua)

**Only run Lua scenes you trust.** Custom scripts run under your Windows account, including when selected for the screensaver. They can read and write files and run programs. Slow scripts can also delay wallpaper updates and Settings. AsciiWall preset files contain data only.

## Microsoft Store updates

In the Microsoft Store edition, select the version number in Settings to check manually. **Settings → Screen → Check for and install updates automatically** is on by default and checks when Settings opens, at most once every 24 hours. If Microsoft Store allows silent installation, AsciiWall shows a short notice and can reopen Settings after restarting. Save or discard pending edits before checking again if an update is waiting.

## Wallpaper controls

<details>
<summary>Puzzle controls, all ten fractals, fish and ants</summary>

**Tower of Hanoi** — Watch the puzzle solve itself, celebrate with fireworks, and reverse its moves. Drag to orbit and tilt, scroll to turn sideways, and choose the ring count and speed in Settings.

**Fractal Drawing** — Watch ten patterns appear one dot at a time. Repeat a favorite or let the scene rotate through all ten. The speed control adjusts the drawing rate.

**ASCII Aquarium** — Fish school around swaying kelp and disappear behind rocks. Hermit crabs scuttle along the sand and hide when fish pass nearby. Click or drag to feed the fish, or click the air pump for a burst of bubbles.

**Ant Trails** — Two colonies forage from opposite ends of the field. Ants compete for berries, steal crumbs from rivals, carry leaves home in pairs, and scatter when a ladybug passes. Click or drag to leave food.

The ten patterns are Sierpiński Triangle, Barnsley Fern, Sierpiński Carpet, Heighway Dragon, Koch Snowflake, Fractal Tree, Vicsek Fractal, Hexaflake, Lévy C Curve, and Cantor Dust.

</details>

### Neon Grid

A throwback to early Android live wallpapers. Pulses cycle through 17 colors, tracing right angles across the grid as they fade. Click to launch a pair or drag to launch a stream.

### Deep Sea

Moon jellies glide past in the foreground while small lantern jellies and long-tentacled ribbon jellies swim farther out. Click the desktop to light up nearby plankton or drag to send a current through the water.

Use **Horizontal drift** and **Vertical drift** to set the current along each axis. Negative values move left or up, positive values move right or down, and zero removes the current along that axis. Higher **Plankton density** adds particles and enlarges both click and spontaneous blooms.

### Wildflower Bouquet

Grow a 3D ASCII bouquet of daisies, poppies, cornflowers, sunflowers, lavender, tulips, and roses. Left-drag on the desktop to orbit and tilt the bouquet, and scroll to zoom.

Choose the species, set **Stem count** from 5 to 25, and adjust **Wind speed**. Choose a **Vase**, **Paper wrap**, or **Tied stems** under **Base**. Set wind to 0% for a still bouquet, or clear every species for foliage only. **New bouquet** previews a fresh arrangement. Use **Set wallpaper** or **Save changes** to apply the arrangement shown in the preview.

### Windows Alchemy

Run the original Alchemy effect from Windows Media Player Legacy as a full-color wallpaper that reacts to your default Windows audio output. Its yellow title shows a tooltip about higher RAM use and the required Windows libraries. If the card is unavailable, enable **Windows Media Player Legacy** in Windows Optional Features.

The Alchemy preview uses a sample signal. The wallpaper analyzes audio locally in memory. Its renderer exits once no display is using Windows Alchemy.

### Procedural World (beta)

Fly over a generated landscape with rivers, forests, and changing regional climates. Rivers flow downhill, and migrating bends can leave oxbow lakes that become wetlands or dry out. About one simulated year passes each second.

Choose **New world** to queue another landscape. Generation starts when you save World or set it as your wallpaper. Settings shows the generation status, and the current flyover keeps playing until the replacement is ready.

### World Weather

Open **Wallpapers → World Weather** and choose **Temperature**, **Wind speed**, or **Temperature + wind**. Wind speed shows values in km/h. Temperature + wind keeps the temperature colors and city readings and adds moving strokes that show wind direction, both in Settings and on the wallpaper. Drag or use the arrow keys to pan, and scroll or use the zoom buttons to zoom. **World view** resets the framing, and **Refresh** requests new data.

<details>
<summary>Saving the map, refresh intervals and data sources</summary>

**Set wallpaper** saves the map center, zoom, and layer with the wallpaper assignment. Choose **Save view** to update an active map. The next time you open Settings, World Weather starts at the saved view for that display or the shared view. While the map is in use, AsciiWall checks every 15 minutes for GFS forecast fields closer to the current time and refreshes the shared station data about every 30 minutes.

City labels use airport station readings within about 20 km and up to 90 minutes old. A tilde (\~) marks a model estimate from the global 1° grid. The map displays the model's UTC valid time and keeps the last downloaded grid available offline. Coastlines, country borders, and first-level regional boundaries come from Natural Earth. The bundled city names and coordinates are adapted from the GeoNames `cities5000` extract under Creative Commons Attribution. [NOAA GFS open data](https://registry.opendata.aws/noaa-gfs-bdp-pds/) · [NOAA airport observations](https://aviationweather.gov/data/api/#cache) · [Natural Earth regional boundaries](https://www.naturalearthdata.com/downloads/10m-cultural-vectors/10m-admin-1-states-provinces/) · [GeoNames data and license](https://www.geonames.org/export/)

</details>

## Build from source

AsciiWall uses C, Win32, GDI, and bundled Lua 5.5.1. Build on Windows x64 from a [w64devkit](https://github.com/skeeto/w64devkit) shell.

```text
make
make test
make test-windows
make package
```

`make` defaults to `dist/asciiwall-dev.exe` and `dist/asciiwall-dev.scr`. DEV keeps its settings in `%APPDATA%\AsciiWall.Dev`, skips Store updates and leaves Windows startup and screensaver registration unchanged. Use `make ENVIRONMENT=PROD` for the standard binaries. `make package` builds PROD and writes a portable ZIP and checksum to `build/`. To build the Setup installer, install Inno Setup 6 and run `make installer`. [Development and release guide](RELEASING.md)

## Feedback

Include your AsciiWall version, Windows version, and the scene or setting you were using. [Report an issue or suggest an idea](https://github.com/Vovanosa/ASCII-wall/issues/new/choose) · [About the author](ABOUT.md)

## Code signing policy

The GitHub Setup installer is unsigned. GitHub Actions builds the release files from the tagged source and publishes SHA-256 checksums. [Verify your download](RELEASING.md#verify-a-download) · [Release workflow](.github/workflows/release.yml)

## License

AsciiWall is licensed under the MIT License. Lua's license is included in the third-party notices. [MIT License](LICENSE) · [Third-party notices](dist/THIRD_PARTY_NOTICES.txt)

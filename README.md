# AsciiWall

AsciiWall is a free, open-source live wallpaper and screensaver for Windows x64. Put an interactive ASCII campfire behind your desktop icons, or open **Discover** to explore wallpapers including a 3D puzzle, a freshwater aquarium, glowing deep-sea jellyfish, and a live weather map.

<a href="https://get.microsoft.com/installer/download/9NH80RSL0XN7?referrer=appbadge">
  <img src="https://get.microsoft.com/images/en-us%20dark.svg" width="200" alt="Download AsciiWall from the Microsoft Store">
</a>

[**Download from GitHub Releases**](https://github.com/Vovanosa/ASCII-wall/releases/latest)

[![AsciiWall showcase with winter, summer, and autumn campfires, Tower of Hanoi rotating, an aquarium bubbling, ants foraging, Neon Grid pulses, and temperature and wind over Europe](docs/media/asciiwall-showcase-1080p.gif)](docs/media/asciiwall-showcase-1080p.gif)

## Discover

Open **AsciiWall Settings** from the tray, select **Discover**, and open a card. **Set wallpaper** applies the Discover scene immediately to all enabled displays in shared mode or to the display selected under **Monitors** in individual mode. If you change a regular scene or choose a preset, Discover stays active until you select **Save**. Saving restores the regular wallpaper for the shared scene or the individual display whose scene you edited. You can also use **Restore regular wallpaper** in Discover to switch back immediately. Your desktop icons remain clickable while you interact with the wallpaper.

**Set wallpaper** saves the open Discover scene's tuning and applies it with the wallpaper assignment. You can also use **Save** to keep tuning changes without assigning a wallpaper. The saved tuning applies to every display using that experience. **Cancel** discards pending edits.

![AsciiWall Settings showing Discover cards for Tower of Hanoi, Fractal Drawing, and ASCII Aquarium, with a second gallery page available](docs/media/discover-gallery.jpg)

| Tower of Hanoi | Fractal Drawing |
| --- | --- |
| [![A three-dimensional Tower of Hanoi board with colored rings on three pegs](docs/media/discover-hanoi.png)](docs/media/discover-hanoi.png) | [![A blue Hexaflake made from tiny ASCII marks](docs/media/discover-fractals.png)](docs/media/discover-fractals.png) |
| Watch the puzzle solve itself, celebrate with fireworks, and reverse its moves. Drag to orbit and tilt, scroll to turn sideways, and choose the ring count and speed in Settings. | Watch ten patterns appear one dot at a time. Repeat a favorite or let the scene rotate through all ten. The speed control adjusts the drawing rate. |

<details>
<summary>All ten fractals</summary>

Sierpiński Triangle, Barnsley Fern, Sierpiński Carpet, Heighway Dragon, Koch Snowflake, Fractal Tree, Vicsek Fractal, Hexaflake, Lévy C Curve, and Cantor Dust.

</details>

| ASCII Aquarium | Ant Trails |
| --- | --- |
| [![Fish swim through light blue water past kelp, a rock cave, and a column of bubbles](docs/media/discover-aquarium.png)](docs/media/discover-aquarium.png) | [![Amber and blue ant trails lead to separate nests, with a red ladybug crossing the field](docs/media/discover-ants.png)](docs/media/discover-ants.png) |
| Fish school around swaying kelp and disappear behind rocks. Hermit crabs scuttle along the sand and hide when fish pass nearby. Click or drag to feed the fish, or click the air pump for a burst of bubbles. | Two colonies forage from opposite ends of the field. Ants compete for berries, steal crumbs from rivals, carry leaves home in pairs, and scatter when a ladybug passes. Click or drag to leave food. |

### Neon Grid

[![Glowing yellow, pink, green, and blue trails turn at right angles across a dark tile grid](docs/media/discover-neon-grid.png)](docs/media/discover-neon-grid.png)

A throwback to early Android live wallpapers. Pulses cycle through 17 colors, tracing right angles across the grid as they fade. Click to launch a pair or drag to launch a stream.

### Deep Sea

Moon jellies glide past in the foreground while small lantern jellies and long-tentacled ribbon jellies swim farther out. Click the desktop to light up nearby plankton or drag to send a current through the water.

Use **Horizontal drift** and **Vertical drift** to set the current along each axis. Negative values move left or up, positive values move right or down, and zero removes the current along that axis. Higher **Plankton density** adds particles and enlarges both click and spontaneous blooms.

### Wildflower Bouquet

Grow a 3D ASCII bouquet of daisies, poppies, cornflowers, sunflowers, lavender, tulips, and roses. Left-drag on the desktop to orbit and tilt the bouquet, and scroll to zoom.

Choose the species, set **Stem count** from 5 to 25, and adjust **Wind speed**. Choose a **Vase**, **Paper wrap**, or **Tied stems** under **Base**. Set wind to 0% for a still bouquet, or clear every species for foliage only. **New bouquet** previews a fresh arrangement. **Set wallpaper** saves and applies the arrangement shown in the preview.

### Windows Alchemy

Run the original Alchemy effect from Windows Media Player Legacy as a full-color wallpaper that reacts to your default Windows audio output. Its yellow title shows a tooltip about higher RAM use and the required Windows libraries. If the card is unavailable, enable **Windows Media Player Legacy** in Windows Optional Features.

The Discover preview uses a sample signal. The wallpaper analyzes audio locally in memory. Its renderer exits once no display is using Windows Alchemy.

### Procedural World (beta)

Fly over a generated landscape with rivers, forests, and changing regional climates. Rivers flow downhill, and migrating bends can leave oxbow lakes that become wetlands or dry out. About one simulated year passes each second.

Choose **New world** to generate another landscape. Settings shows the generation status, and the current flyover keeps playing until the replacement is ready.

### World Weather

Open **Discover → World Weather** and choose **Temperature**, **Wind speed**, or **Temperature + wind**. Wind speed shows values in km/h. Temperature + wind keeps the temperature colors and city readings and adds moving strokes that show wind direction, both in Settings and on the wallpaper. Drag or use the arrow keys to pan, and scroll or use the zoom buttons to zoom. **World view** resets the framing, and **Refresh** requests new data.

**Set wallpaper** saves the map center, zoom, and layer with the wallpaper assignment. Reopening World Weather restores the view saved for that display or the shared view. While the map is in use, AsciiWall checks every 15 minutes for GFS forecast fields closer to the current time and refreshes the shared station data about every 30 minutes.

City labels use airport station readings within about 20 km and up to 90 minutes old. A tilde (\~) marks a model estimate from the global 1° grid. The map displays the model's UTC valid time and keeps the last downloaded grid available offline. Coastlines, country borders, and first-level regional boundaries come from Natural Earth. The bundled city names and coordinates are adapted from the GeoNames `cities5000` extract under Creative Commons Attribution. [NOAA GFS open data](https://registry.opendata.aws/noaa-gfs-bdp-pds/) · [NOAA airport observations](https://aviationweather.gov/data/api/#cache) · [Natural Earth regional boundaries](https://www.naturalearthdata.com/downloads/10m-cultural-vectors/10m-admin-1-states-provinces/) · [GeoNames data and license](https://www.geonames.org/export/)

## Install and get started

- **Microsoft Store** handles installation and updates.
- **GitHub Setup** adds Start menu shortcuts and uninstall support. The installer is unsigned, so SmartScreen may show **Unknown publisher**. [Verify your download with its SHA-256 file](RELEASING.md#verify-a-download).
- **GitHub ZIP** is portable. Extract the complete archive, keep its files together, and open `asciiwall.exe`.

Open **AsciiWall Settings** from the tray or Start menu. Choose a look under **Presets** and select **Save**, or choose a scene under **Discover** and select **Set wallpaper**.

## Campfire, seasons, and presets

The campfire has four seasons and ten built-in presets. In **Scene → Season and Weather**, choose **Day**, **Sunset**, or **Night**. Add snow in winter or rain in the other seasons. Adjust the fire, trees, and precipitation, or use **Sky** to add a moon, drifting clouds, and shooting stars.

| Winter | Spring | Summer | Autumn |
| --- | --- | --- | --- |
| [![Snowstorm preset](docs/media/scene-snowstorm.png)](docs/media/scene-snowstorm.png) | [![Spring Shower preset](docs/media/scene-spring-shower.png)](docs/media/scene-spring-shower.png) | [![Summer Day preset](docs/media/scene-summer-day.png)](docs/media/scene-summer-day.png) | [![Autumn Glow preset](docs/media/scene-autumn-glow.png)](docs/media/scene-autumn-glow.png) |

Hold the left mouse button during snowfall to gather flakes, then release to let them fall. Click snowy winter trees or autumn trees to shake loose snow or leaves. Move the pointer near the fire to stir it or across the ground to leave trails.

Press **Ctrl+F** to find settings and Discover wallpapers. Choose **Save preset** to export a custom look as a shareable `.awpreset` file, or **Open file** to preview an import. **Save** applies your Settings changes.

## Live Conditions

Under **Scene → Live Conditions**, enable **Use Live Conditions**, choose a city, and select which effects should follow it. You can follow weather, season, time of day, cloud cover, and wind independently. Conditions refresh about every 15 minutes. The screensaver can reuse cached conditions, and manual settings work offline.

![Live Conditions in Settings with Bucharest and five selectable effects](docs/media/settings-live-conditions.png)

[Weather data by Open-Meteo](https://open-meteo.com/) · [City data by GeoNames](https://www.geonames.org/) · [Privacy policy](PRIVACY.md)

## Displays, startup, and screensaver

- **Monitors** controls which displays use AsciiWall, whether they share a scene, and their individual **Symbol size**. Use **Identify** to match the rows to your displays. AsciiWall remembers display settings across reconnects. **Reassign settings** moves a disconnected display’s profile to a connected display.
- **System → Screen** controls wallpaper enablement, plugged-in and battery frame rates, and Windows startup. With one display, **Symbol size** appears here. Animation pauses when a window covers the display’s work area, when Windows locks, or when the display turns off.
- **System → Screensaver** lets you preview the shared regular scene or set AsciiWall as your account’s screensaver. The full-screen saver uses the primary display. Windows handles the idle timeout and sign-in options.

Settings are stored in `%APPDATA%\AsciiWall\settings.ini`. To load a custom Lua file as the regular wallpaper, set `scene` under `[engine]`. Relative paths resolve from AsciiWall’s executable directory. [Bundled campfire scene](dist/scenes/campfire.lua)

## Microsoft Store updates

Select the version number in Settings to check manually. **System → Screen → Check for and install updates automatically** is on by default and checks when Settings opens, at most once every 24 hours. If Microsoft Store allows silent installation, AsciiWall shows a short notice and can reopen Settings after restarting. Save or discard pending edits before checking again if an update is waiting.

## Build from source

AsciiWall uses C, Win32, GDI, and bundled Lua 5.5.1. Build on Windows x64 from a [w64devkit](https://github.com/skeeto/w64devkit) shell.

```text
make
make test
make test-windows
make package
```

`make` builds the wallpaper executable and screensaver in `dist/`. `make package` writes a portable ZIP and checksum to `build/`. To build the Setup installer, install Inno Setup 6 and run `make installer`. [Development and release guide](RELEASING.md)

## Feedback

Include your AsciiWall version, Windows version, and the scene or setting you were using. [Report an issue or suggest an idea](https://github.com/Vovanosa/ASCII-wall/issues/new/choose) · [About the author](ABOUT.md)

## Code signing policy

The GitHub Setup installer is unsigned. GitHub Actions builds the release files from the tagged source and publishes SHA-256 checksums. [Verify your download](RELEASING.md#verify-a-download) · [Release workflow](.github/workflows/release.yml)

## License

AsciiWall is licensed under the MIT License. Lua's license is included in the third-party notices. [MIT License](LICENSE) · [Third-party notices](dist/THIRD_PARTY_NOTICES.txt)

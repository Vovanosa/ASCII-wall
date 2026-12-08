# AsciiWall

AsciiWall is a lightweight live wallpaper and screensaver for Windows x64. Keep an animated ASCII campfire on your desktop, or open **Discover** to explore interactive scenes and a full-color music visualizer.

<a href="https://get.microsoft.com/installer/download/9NH80RSL0XN7?referrer=appbadge">
  <img src="https://get.microsoft.com/images/en-us%20dark.svg" width="200" alt="Download AsciiWall from the Microsoft Store">
</a>

[**Download from GitHub Releases**](https://github.com/Vovanosa/ASCII-wall/releases/latest)

The screenshots below show the **0.2.5** build from this repository. Check the download pages for the builds currently available.

## Discover

Open **AsciiWall Settings** from the tray, select **Discover**, and open a card. On wallpaper cards, choose **Set wallpaper** to start the scene or **Restore regular wallpaper** to return to your usual AsciiWall scene. Desktop interaction uses the mouse while your icons remain clickable.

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

### Windows Alchemy

Run the original Alchemy effect from Windows Media Player Legacy as a full-color wallpaper that reacts to your default Windows audio output. Its yellow title shows a tooltip about higher RAM use and the required Windows libraries. If the card is unavailable, enable **Windows Media Player Legacy** in Windows Optional Features.

The Discover preview uses a sample signal. The wallpaper analyzes audio in memory, and its renderer exits when you switch away from Windows Alchemy.

### World Weather

Open **Discover → World Weather** and choose **Temperature**, **Wind speed**, or **Temperature + wind**. Wind speed shows wind values in km/h. Temperature + wind keeps temperature colors and city readings and adds moving strokes that show wind direction. The strokes animate in Settings and on the wallpaper. Drag or use the arrow keys to pan, and scroll or use the zoom buttons to move closer. **World view** resets the framing.

Choose **Set wallpaper** to save the framing and layer for the display selected under **Monitors**, or for all enabled displays in shared mode. **Restore regular wallpaper** switches back. AsciiWall checks every 15 minutes for GFS fields valid closer to the current time. Views share the data for their selected layers and a station update about every 30 minutes.

City labels use airport station readings within about 20 km and up to 90 minutes old. A tilde (\~) marks a model estimate from the global 1° grid. The map displays the model's UTC valid time and keeps the last downloaded grid available offline. Coastlines, country borders, and first-level regional boundaries come from Natural Earth. The bundled city names and coordinates are adapted from the GeoNames `cities5000` extract under Creative Commons Attribution. [NOAA GFS open data](https://registry.opendata.aws/noaa-gfs-bdp-pds/) · [NOAA airport observations](https://aviationweather.gov/data/api/#cache) · [Natural Earth regional boundaries](https://www.naturalearthdata.com/downloads/10m-cultural-vectors/10m-admin-1-states-provinces/) · [GeoNames data and license](https://www.geonames.org/export/)

## Install and get started

- **Microsoft Store** handles installation and updates.
- **GitHub Setup** adds Start menu shortcuts and uninstall support. The installer is unsigned, so SmartScreen may show **Unknown publisher**. [Verify your download with its SHA-256 file](RELEASING.md#verify-a-download).
- **GitHub ZIP** is portable. Extract the complete archive, keep its files together, and open `asciiwall.exe`.

Open **AsciiWall Settings** from the tray or Start menu. Choose a look under **Presets** and select **Save**, or choose a scene under **Discover** and select **Set wallpaper**.

## Campfire, seasons, and presets

![Animated winter campfire with snowfall and a tree shedding snow](docs/media/campfire-demo.gif)

The campfire has four seasons and ten built-in presets. In **Scene → Season and Weather**, choose **Day**, **Sunset**, or **Night**. Add snow in winter or rain in the other seasons, then adjust the fire, sky, clouds, and precipitation in Settings.

| Winter | Spring | Summer | Autumn |
| --- | --- | --- | --- |
| [![Snowstorm preset](docs/media/scene-snowstorm.png)](docs/media/scene-snowstorm.png) | [![Spring Shower preset](docs/media/scene-spring-shower.png)](docs/media/scene-spring-shower.png) | [![Summer Day preset](docs/media/scene-summer-day.png)](docs/media/scene-summer-day.png) | [![Autumn Glow preset](docs/media/scene-autumn-glow.png)](docs/media/scene-autumn-glow.png) |

Hold the mouse button on the winter desktop to gather snow. Click snowy trees or autumn trees to shake loose snow or leaves. Moving the pointer near the fire stirs it.

Press **Ctrl+F** to find settings. **Save preset** keeps a custom look in a shareable `.awpreset` file, and **Open file** previews what an imported preset changes.

## Live Conditions

Under **Scene → Live Conditions**, choose a city and decide whether the campfire should follow its weather, season, time of day, cloud cover, or wind. Conditions refresh about every 15 minutes. The screensaver can reuse cached conditions, and manual settings work offline.

![Live Conditions in Settings with Bucharest and five selectable effects](docs/media/settings-live-conditions.png)

[Weather data by Open-Meteo](https://open-meteo.com/) · [City data by GeoNames](https://www.geonames.org/) · [Privacy policy](PRIVACY.md)

## Displays, startup, and screensaver

- **Monitors** controls which displays show AsciiWall, whether displays share a scene, and how large the characters look on each display.
- **System → Screen** controls wallpaper playback, plugged-in and battery frame rates, and Windows startup. Wallpaper animation pauses when another window covers the desktop work area.
- **System → Screensaver** lets you preview the screensaver or set it for your Windows account. Windows handles the idle timeout and sign-in options.

Settings are stored in `%APPDATA%\AsciiWall\settings.ini`. In the Store edition, select the version number in Settings to check for updates. **System → Screen** also controls automatic update checks.

## Build from source

Build on Windows x64 from a [w64devkit](https://github.com/skeeto/w64devkit) shell.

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

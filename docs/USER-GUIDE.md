# AsciiWall user guide

[Home](../README.md) · [Developer guide](../RELEASING.md) · [Privacy](../PRIVACY.md)

- **First steps** · [Install](#getting-started) · [Settings and navigation](#settings-and-navigation)
- **Wallpapers** · [Campfire and presets](#campfire-seasons-and-presets) · [Live Conditions](#live-conditions) · [Wallpaper controls](#wallpaper-controls) · [World Weather](#world-weather)
- **Your setup** · [Displays](#multiple-displays) · [Performance and battery](#performance-and-battery) · [Startup](#windows-startup) · [Screensaver](#screensaver)
- **More help** · [Store updates](#microsoft-store-updates) · [Custom Lua scenes](#custom-lua-scenes) · [Troubleshooting](#troubleshooting)

## Getting started

| Download | What to do |
| --- | --- |
| [Microsoft Store](https://get.microsoft.com/installer/download/9NH80RSL0XN7?referrer=appbadge) | Install with automatic updates. |
| [GitHub Setup](https://github.com/Vovanosa/ASCII-wall/releases/latest) | Run Setup for Start menu shortcuts and uninstall support. The installer is unsigned, so SmartScreen may show **Unknown publisher**. [Verify the checksum](../RELEASING.md#verify-a-download). |
| [Portable ZIP](https://github.com/Vovanosa/ASCII-wall/releases/latest) | Under **Assets**, choose the Windows x64 ZIP. Skip the source archives. Extract everything together and run `asciiwall.exe`. |

1. Open **AsciiWall Settings** from the tray icon or Start menu shortcut.
2. In **Wallpapers**, select a display and a wallpaper tile.
3. Choose **Set wallpaper**. To edit it later, select its name above the grid.

## Settings and navigation

- **Ctrl+F** finds wallpapers, presets and settings. **Back** keeps your edits.
- In a small window, open **Menu** for the sidebar. Scroll or press **Tab** to reach more controls. Settings follows Windows light, dark and high-contrast preferences.
- **In use** marks the selected display’s current wallpaper.

[![Wallpapers library with Campfire in use on the laptop display](media/wallpapers.png)](media/wallpapers.png)

### Which save button should I use?

| To… | Choose |
| --- | --- |
| Save and apply a wallpaper to one display or all enabled displays in shared mode | **Set wallpaper** |
| Update the active wallpaper | **Save changes** |
| Keep edits without switching wallpapers | **Save without applying** |
| Keep the active [weather map](#world-weather) center, zoom and layer | **Save view** |
| Save pending settings and display assignments, except the weather map view | **Save all** (**Ctrl+S**) |
| Restore the saved scene and leave Campfire edits pending | **Return to Campfire** or **Return to custom Lua** |
| Discard unsaved edits | **Cancel** |

Changes to a wallpaper’s settings affect every display using it. Campfire settings and weather map views can differ by display.

| Customize Campfire | Edit Fractal Drawing |
| --- | --- |
| [![Campfire draft preview beside the winter, snow, and night controls](media/campfire.png)](media/campfire.png) | [![Fractal pattern and speed controls with a notice that saving also updates the left display](media/fractal-editor.png)](media/fractal-editor.png) |

**Reset section** restores the current page’s controls. **Apply full size profile** updates composition and scene settings together.

## Campfire, seasons, and presets

Open **Wallpapers → Campfire → Customize**. In **Season and Weather**, choose **Day**, **Sunset** or **Night**, with snow in winter or rain in other seasons. Adjust fire and trees, or add a moon, clouds and shooting stars under **Sky**.

| Winter | Spring | Summer | Autumn |
| --- | --- | --- | --- |
| [![Snowstorm preset](media/scene-snowstorm.png)](media/scene-snowstorm.png) | [![Spring Shower preset](media/scene-spring-shower.png)](media/scene-spring-shower.png) | [![Summer Day preset](media/scene-summer-day.png)](media/scene-summer-day.png) | [![Autumn Glow preset](media/scene-autumn-glow.png)](media/scene-autumn-glow.png) |

- Move near the fire to stir it or across the ground to leave trails.
- Hold the left mouse button to gather snowflakes. Release to drop them.
- Click trees to shake off winter snow or autumn leaves.

**Campfire → Presets** offers ten looks. The preview updates half a second after editing. Your desktop changes only when you apply the preset.

[![Summer Day selected in Campfire Presets with a sunny forest preview and unsaved changes](media/presets.png)](media/presets.png)

**Save preset** exports a shareable `.awpreset` file. **Open file** previews one. Presets leave wallpaper on/off, startup, screensaver and frame rate settings unchanged.

## Live Conditions

Under **Wallpapers → Campfire → Customize → Live Conditions**, turn on **Use Live Conditions** and choose a city. Select weather, season, time of day, cloud cover and wind independently.

Updates run about every 15 minutes. The screensaver can reuse cached conditions. Manual settings work offline.

[Weather data by Open-Meteo](https://open-meteo.com/) · [City data by GeoNames](https://www.geonames.org/) · [Privacy policy](../PRIVACY.md)

## Wallpaper controls

[Tower of Hanoi](#tower-of-hanoi) · [Fractal Drawing](#fractal-drawing) · [ASCII Aquarium](#ascii-aquarium) · [Ant Trails](#ant-trails) · [Neon Grid](#neon-grid) · [Deep Sea](#deep-sea) · [Wildflower Bouquet](#wildflower-bouquet) · [Windows Alchemy](#windows-alchemy) · [Procedural World](#procedural-world-beta) · [World Weather](#world-weather)

### Tower of Hanoi

Drag to orbit and tilt. Scroll to rotate sideways. Set **Rings** (3–10) and **Speed** (50–500%). The puzzle solves itself, then reverses after the fireworks.

### Fractal Drawing

Under **Fractal**, select one pattern to repeat or **All** to cycle through ten. Adjust **Speed** from 1–200%.

<details>
<summary>Available patterns</summary>

Sierpiński Triangle, Barnsley Fern, Sierpiński Carpet, Heighway Dragon, Koch Snowflake, Fractal Tree, Vicsek Fractal, Hexaflake, Lévy C Curve, and Cantor Dust.

</details>

### ASCII Aquarium

Click or drag to feed fish. Click the air pump for bubbles. Adjust **Fish density** (8–48).

### Ant Trails

Click or drag to leave food for both colonies. Adjust **Colony size** (24–128).

### Neon Grid

Click for two pulses or drag for a stream. Pulses cycle through 17 colors.

### Deep Sea

Click to light up plankton. Drag to create a current.

| Control | Effect |
| --- | --- |
| **Horizontal drift** | Negative moves left, positive moves right. Set 0 to stop horizontal drift. |
| **Vertical drift** | Negative moves up, positive moves down. Set 0 to stop vertical drift. |
| **Plankton density** | Higher values add particles and enlarge both spontaneous and click-triggered blooms. |

### Wildflower Bouquet

Left-drag to rotate and tilt. Scroll to zoom.

- Choose flower species or clear all for foliage only.
- Set **Stem count** (5–25) and **Wind speed** (0% for still flowers).
- Under **Base**, choose **Vase**, **Paper wrap** or **Tied stems**.
- **New bouquet** previews another arrangement. **Set wallpaper** or **Save changes** applies the preview.

### Windows Alchemy

Play audio through your default Windows output. The preview uses a sample. The wallpaper processes audio locally in memory and closes its renderer when unused.

Alchemy uses more RAM than other wallpapers. Hover over the yellow title for details. If Alchemy is unavailable, enable **Windows Media Player Legacy** in Windows Optional Features.

### Procedural World (beta)

Choose **New world**, then save or apply to start generation. Settings shows progress while the current flyover continues. About one simulated year passes per second.

### World Weather

Open **Wallpapers → World Weather**. Choose **Temperature**, **Wind speed** (km/h) or **Temperature + wind** for temperature readings with animated wind direction in both preview and wallpaper.

| To… | Use |
| --- | --- |
| Pan | Drag or press arrow keys |
| Zoom | Scroll or use the zoom buttons |
| Reset framing | **World view** |
| Request fresh data | **Refresh** |

#### Find a city

In **Search cities**, type a name and press **Enter** or choose **Find city**. Search works offline. Accents are optional (`Sao Paulo` finds São Paulo).

- **Partial name** shows up to 12 matches. Type more letters to narrow the list.
- **Full name** shows only exact matches, with no limit. For `Santa Cruz`, choose by coordinates.

Zooming out keeps a centered city label in place even with the pointer off-center. Pan to move away. Near the poles, the map may shift to stay within bounds.

#### Save the view

Search centers the preview without changing your desktop. Choose **Set wallpaper** or **Save view** to keep the center, zoom and layer for that display or shared view. Settings reopens there.

#### Weather readings and sources

A `~` marks an estimate from the global 1° grid. Other city readings come from airport stations within about 20 km and up to 90 minutes old. The map shows the model’s UTC valid time and keeps the last grid offline.

<details>
<summary>Refresh intervals and data sources</summary>

While active, the map checks for newer GFS forecasts every 15 minutes and refreshes station data about every 30 minutes. Natural Earth supplies coastlines, borders and regional boundaries. City names and coordinates are adapted from GeoNames `cities5000` under Creative Commons Attribution.

[NOAA GFS open data](https://registry.opendata.aws/noaa-gfs-bdp-pds/) · [NOAA airport observations](https://aviationweather.gov/data/api/#cache) · [Natural Earth regional boundaries](https://www.naturalearthdata.com/downloads/10m-cultural-vectors/10m-admin-1-states-provinces/) · [GeoNames data and license](https://www.geonames.org/export/)

</details>

## Multiple displays

1. Open **Displays**. Use **Identify** to match screens to rows and enable the displays you want.
2. For different wallpapers, clear **Use the same wallpaper on all enabled displays**.
3. Choose **Edit this display** for each screen, pick its **Wallpaper** and select **Save all**.

[![Displays with Campfire on the laptop and Fractal Drawing on the left monitor](media/displays.png)](media/displays.png)

Adjust **Symbol size** per display. AsciiWall remembers reconnected displays. **Reassign settings** transfers a disconnected display’s profile to a connected one.

## Performance and battery

Under **Settings → Screen**, adjust frame rates separately for plugged-in use (30 FPS by default) and battery (8 FPS). Lower FPS saves power without slowing the animation.

Both sliders stop at the primary display’s refresh rate, or 60 FPS if unknown. **Restore FPS defaults** resets only these rates. With one display, **Symbol size** is here too.

## Windows startup

Toggle **Settings → Screen → Run at Windows startup**. Enable only one copy. If the Store edition fails to start at sign-in, enable AsciiWall under **Windows Settings → Apps → Startup**.

## Screensaver

Under **Settings → Screensaver**, preview or set shared Campfire or your custom Lua scene for your account. Full-screen playback uses the primary display. Windows controls idle time and sign-in.

## Microsoft Store updates

Select the version number in Settings to check manually. **Settings → Screen → Check for and install updates automatically** defaults to on. It checks when Settings opens, at most once every 24 hours.

Save or discard edits before retrying a pending update. If the Store allows silent installation, AsciiWall shows a notice and can reopen Settings after restarting.

## Custom Lua scenes

**Only run trusted Lua scripts.** They can read files, write files and run programs under your account, including in the screensaver. Slow scripts can delay Settings and wallpaper updates. Presets contain data only.

In `%APPDATA%\AsciiWall\settings.ini`, set `scene` under `[engine]`. Relative paths start at the executable’s folder. [Bundled Campfire example](../dist/scenes/campfire.lua)

## Troubleshooting

| Problem | Try this |
| --- | --- |
| Wallpaper stopped moving | Uncover the desktop. Animation pauses when a window covers the work area, Windows locks or the display turns off. Check **Settings → Screen → Enable animated wallpaper**. |
| Clicks and drags do nothing | Turn on **Settings → Screen → Enable mouse interactions** and try an empty desktop area. |
| A display lost its settings | Use **Identify** and **Reassign settings** in [Displays](#multiple-displays). |
| The map reset after saving | Use **Save view** in [World Weather](#save-the-view) instead of **Save all**. |

[Report an issue](https://github.com/Vovanosa/ASCII-wall/issues/new/choose) with your AsciiWall version, Windows version and affected wallpaper or setting.

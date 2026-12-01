# AsciiWall

AsciiWall is a lightweight live wallpaper and screensaver for Windows x64. Its interactive ASCII campfire has four seasons, seasonal weather, and a customizable sky. The wallpaper and screensaver work offline. Wallpaper animation pauses when another window covers the desktop.

<a href="https://get.microsoft.com/installer/download/9NH80RSL0XN7?referrer=appbadge">
  <img src="https://get.microsoft.com/images/en-us%20dark.svg" width="200" alt="Download AsciiWall from the Microsoft Store">
</a>

[**Download from GitHub Releases**](https://github.com/Vovanosa/ASCII-wall/releases/latest)

![AsciiWall's campfire, snowfall, tree shake, and Quiet Night preset](docs/media/campfire-demo.gif)

## Install

Use the Microsoft Store badge above for installation and Store-managed updates. GitHub Releases offers two download options.

- Choose **Setup** for Start menu shortcuts and uninstall support.
- Choose **ZIP** for a portable copy. Extract the whole archive, keep the files together, and open `asciiwall.exe`.

The current GitHub installer is unsigned. Microsoft Defender SmartScreen may show **Unknown publisher** when you open the download. Get AsciiWall from the release page above and use the matching SHA-256 file to verify the download. [Verify a release download](RELEASING.md#verify-a-download)

### Code signing policy

AsciiWall is applying to the SignPath Foundation for GitHub release signing. If the application is approved, free code signing will be provided by [SignPath.io](https://signpath.io/), with a certificate from the [SignPath Foundation](https://signpath.org/).

[Volodymyr Mykhailiuk (@Vovanosa)](https://github.com/Vovanosa) is the project author, reviewer, and signing approver. He reviews external contributions before merge and manually approves each release signing request. Project members must use multi-factor authentication on GitHub and SignPath. Signing requests cover AsciiWall binaries built from the public source by the [GitHub Actions release workflow](.github/workflows/release.yml).

See the [AsciiWall privacy policy](PRIVACY.md) for how the app handles local settings and Store update checks.

## Preset scenes

| Classic Campfire | Quiet Night | Snowstorm |
| --- | --- | --- |
| ![An amber campfire between evergreen trees under a starry sky](docs/media/scene-classic.png) | ![A low fire and a crescent moon in a quiet forest](docs/media/scene-quiet-night.png) | ![A full moon over a brighter fire, heavy snowfall, and snow-covered trees](docs/media/scene-snowstorm.png) |

## Make it yours

Open **AsciiWall Settings** from the tray or Start menu.

![The native AsciiWall Settings window](docs/media/settings.png)

- **Presets** has ten built-in looks, from **Classic Campfire** and **Winter Sunset** to **Spring Shower**, **Summer Day**, and **Autumn Drizzle**.
- Choose a season and time of day in **Scene → Season and Weather**. Clear is available in every season. Winter offers Snow, while Spring, Summer, and Autumn offer Rain. Switching seasons keeps Clear or changes the precipitation to match. Decorative tree lights are available only in Winter. A manual season change turns them off in the draft.
- Use **Snow** or **Rain** to adjust precipitation or enable it with a section preset. In **Sky**, set cloud coverage and choose Mixed, Small, Medium, or Large clouds. **Sky** also controls the moon at sunset or night and shooting stars at night. **Stars** is active at night.
- **Size** adjusts the composition. **Apply full size profile** also adjusts fire, weather tuning, and effects for your current season.
- In **Scene → Live Conditions**, turn on **Use Live Conditions**, select a city, and choose which effects to follow. Click **Save** to apply. The current scene stays visible while the new city's data loads. AsciiWall checks about every 15 minutes and remembers the city and effect choices when you turn live conditions off. The screensaver can use the wallpaper's cached conditions. [Weather data by Open-Meteo](https://open-meteo.com/) · [City data by GeoNames](https://www.geonames.org/)
- Save a named `.awpreset` to reuse or share scene values. Older presets keep your current season, weather, and time of day. Tuning for other conditions is saved for when those effects are active.
- Press **Ctrl+F** to find a setting. Choose **Save** to apply your draft or **Cancel** to discard it.
- Use **System** to enable the wallpaper, control its frame rate and startup, or select AsciiWall as your account's screensaver. Windows manages the idle timeout and sign-in options.

![Sky settings for moon phase, cloud coverage, and shooting stars](docs/media/settings-sky.png)

In Snow weather, hold the left mouse button over the desktop to gather snow, then release it to let the flakes fall into the foreground. In Winter, click snowy trees in Clear or Snow to shake snow off their branches. It stays off until the scene reloads. In Autumn, click a tree to shake loose leaves that drift with the wind. Every click can release more leaves. Nearby pointer movement can disturb the fire or leave a trail on the ground. Desktop icons and their context menus remain usable. Setting Fire power or Fire speed to zero hides the campfire, including its logs, embers, and glow.

Settings are stored in `%APPDATA%\AsciiWall\settings.ini`. [About the author](ABOUT.md)

## Microsoft Store updates

With the Store edition of AsciiWall 0.2.2 or newer, select the version number in Settings to check for updates. If an update is available, choose **Open Microsoft Store** to install it. AsciiWall also checks when you open Settings, at most once every 24 hours. Turn off **Automatically check for updates** under **System → Screen** to disable checks initiated by AsciiWall.

![Screen settings showing the clickable version and automatic update preference](docs/media/settings-system.png)

## Feedback

Share how installation, Settings, or the wallpaper worked on your PC. Include the AsciiWall version and the wording of any Windows prompt. [Send feedback on GitHub](https://github.com/Vovanosa/ASCII-wall/issues/new/choose)

## Build from source

Building requires Windows x64 and [w64devkit](https://github.com/skeeto/w64devkit), which provides GCC and Make. From the project directory:

```text
make
make test
make test-windows
make package
```

To build the Windows installer, also install [Inno Setup 6](https://jrsoftware.org/isinfo.php), then run:

```text
make installer
```

Release files are created under `build\`. End users do not need w64devkit or Inno Setup.
The root `VERSION` file is the single source for the version shown in Settings and used in release filenames.

For local development, release testing, and publishing new versions, see [RELEASING.md](RELEASING.md).

## License

AsciiWall is licensed under the MIT License; see [LICENSE](LICENSE). Lua's license is included in `dist\THIRD_PARTY_NOTICES.txt`.

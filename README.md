# AsciiWall

AsciiWall is a lightweight live wallpaper and screensaver for Windows x64. By default, an animated ASCII campfire flickers behind the desktop icons on your primary display. Pick a season, set the weather and sky, or let the scene follow a city’s local conditions. The wallpaper and screensaver work offline with manual settings.

<a href="https://get.microsoft.com/installer/download/9NH80RSL0XN7?referrer=appbadge">
  <img src="https://get.microsoft.com/images/en-us%20dark.svg" width="200" alt="Download AsciiWall from the Microsoft Store">
</a>

[**Download from GitHub Releases**](https://github.com/Vovanosa/ASCII-wall/releases/latest)

![Animated winter campfire with snowfall, a tree shedding snow, and the Quiet Night preset](docs/media/campfire-demo.gif)

## Install and get started

- **Microsoft Store** provides installation and Store-managed updates.
- **GitHub Setup** adds Start menu shortcuts and uninstall support. The installer is unsigned, so Microsoft Defender SmartScreen may show **Unknown publisher**. [Verify your download with the matching SHA-256 file](RELEASING.md#verify-a-download).
- **GitHub ZIP** is portable. Extract the complete archive, keep its files together, and open `asciiwall.exe`.

Open **AsciiWall Settings** from the tray icon or the installed Start menu shortcut. Choose a look in **Presets**, then select **Save** to apply it.

## Four seasons, ten presets

| Winter · Snowstorm | Spring · Spring Shower |
| --- | --- |
| ![Heavy snow falls around a campfire under a full moon](docs/media/scene-snowstorm.png) | [![Animated Spring Shower preset with rain, ground splashes, and a flickering campfire](docs/media/scene-spring-shower.gif)](docs/media/scene-spring-shower.png) |

| Summer · Summer Day | Autumn · Autumn Glow |
| --- | --- |
| ![Sunlight over dense green trees and grass](docs/media/scene-summer-day.png) | [![Animated Autumn Glow preset with falling leaves and rising embers at sunset](docs/media/scene-autumn-glow.gif)](docs/media/scene-autumn-glow.png) |

Select an animation to open its full-size screenshot.

In **Scene → Season and Weather**, choose **Day**, **Sunset**, or **Night**. Clear skies are available year-round, with snow in winter and rain in spring, summer, and autumn. Fine-tune the fire, precipitation, clouds, and sky from Settings.

![AsciiWall Settings showing all ten built-in presets and the controls for saving and opening presets](docs/media/settings.png)

Use **Save preset…** to keep a custom look as an `.awpreset` file you can share. **Open file…** previews what an imported preset changes before you apply it. Press **Ctrl+F** to find a setting, **Save** to apply your changes, or **Cancel** to discard them.

## Live Conditions

In **Scene → Live Conditions**, turn on **Use Live Conditions**, search for a city or postal code, select a result, and choose **Save**. You can follow the city’s weather, season, time of day, cloud cover, and wind independently.

![Live Conditions in AsciiWall Settings with Bucharest selected and all five options enabled](docs/media/settings-live-conditions.png)

The wallpaper keeps the current scene visible while it fetches data for the new city. It refreshes about every 15 minutes while Live Conditions is active. The screensaver can use the wallpaper’s cached conditions. Turning Live Conditions off returns the scene to manual settings and keeps your city and effect choices for next time.

[Weather data by Open-Meteo](https://open-meteo.com/) · [City data by GeoNames](https://www.geonames.org/) · [AsciiWall privacy policy](PRIVACY.md)

## Wallpaper and screensaver

- **Wallpaper.** On the desktop, hold the left mouse button to gather falling snow, then release it to let the flakes fall. Click snowy winter trees to shake off snow or autumn trees to shake loose leaves. Moving the pointer near the fire can stir it or leave trails on the ground. Desktop icons remain clickable, and the animation pauses when another window covers the desktop work area.
- **Screen settings.** Open **System → Screen** to enable the wallpaper, set frame rates for plugged-in and battery use, or turn on **Run at Windows startup**.
- **Screensaver.** Open **System → Screensaver** and select **Start screensaver now** to try it. To use it when the PC is idle, enable **Use AsciiWall as this account’s screensaver** and save. Windows controls the idle timeout and sign-in options.

Settings are stored in `%APPDATA%\AsciiWall\settings.ini`.

### Microsoft Store updates

In the Store edition of AsciiWall 0.2.2 or newer, select the version number in Settings to check for updates. If one is available, choose **Open Microsoft Store** to install it. AsciiWall also checks when you open Settings, at most once every 24 hours. You can turn off these app-initiated checks under **System → Screen → Automatically check for updates**.

## Feedback

For installation, Settings, or wallpaper issues, include your AsciiWall version and the wording of any Windows prompt. [Send feedback on GitHub](https://github.com/Vovanosa/ASCII-wall/issues/new/choose) · [About the author](ABOUT.md)

## Build from source

Build on Windows x64 with GCC and Make from [w64devkit](https://github.com/skeeto/w64devkit). Run these commands from a w64devkit shell in the project directory.

```text
make
make test
make test-windows
make package
```

`make` builds the wallpaper executable and screensaver in `dist/`. `make package` writes the ZIP and checksum to `build/`. To build the Setup installer, install Inno Setup 6 and run `make installer`. [Inno Setup](https://jrsoftware.org/isinfo.php) · [Development and release guide](RELEASING.md)

## Code signing policy

AsciiWall is applying to the SignPath Foundation for GitHub release signing. If the application is approved, SignPath.io will provide free code signing with a certificate from the SignPath Foundation. [SignPath.io](https://signpath.io/) · [SignPath Foundation](https://signpath.org/)

Volodymyr Mykhailiuk (@Vovanosa) is the project author, reviewer, and signing approver. He reviews external contributions before merge and manually approves each release signing request. Project members must use multi-factor authentication on GitHub and SignPath. Signing requests cover AsciiWall binaries built from the public source by the GitHub Actions release workflow. [Maintainer](https://github.com/Vovanosa) · [Release workflow](.github/workflows/release.yml)

## License

AsciiWall is licensed under the MIT License. Lua’s license is included in the third-party notices. [MIT License](LICENSE) · [Third-party notices](dist/THIRD_PARTY_NOTICES.txt)

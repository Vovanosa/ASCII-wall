# AsciiWall

AsciiWall is a lightweight live wallpaper and screensaver for Windows x64. Its interactive ASCII campfire has falling snow, glowing trees, and a customizable sky. The native app runs offline and pauses the wallpaper when another window covers the desktop.

<a href="https://get.microsoft.com/installer/download/9NH80RSL0XN7?referrer=appbadge">
  <img src="https://get.microsoft.com/images/en-us%20dark.svg" width="200" alt="Download AsciiWall from the Microsoft Store">
</a>

[**Download from GitHub Releases**](https://github.com/Vovanosa/ASCII-wall/releases/latest)

![AsciiWall's campfire, snowfall, tree shake, and Quiet Night preset](docs/media/campfire-demo.gif)

The images and settings below show the current development build.

## Install

Use the Microsoft Store badge above for installation and Store-managed updates. GitHub Releases offers two download options.

- Choose **Setup** for Start menu shortcuts and uninstall support.
- Choose **ZIP** for a portable copy. Extract the whole archive, keep the files together, and open `asciiwall.exe`.

The current GitHub installer is unsigned. Microsoft Defender SmartScreen may show **Unknown publisher** when you open the download. Get AsciiWall from the release page above and use the matching SHA-256 file to verify the download. [Verify a release download](RELEASING.md#verify-a-download)

## Make it yours

Open **AsciiWall Settings** from the tray or Start menu.

![The Settings window showing the three scene presets](docs/media/settings.png)

- Pick **Classic Campfire**, **Quiet Night**, or **Snowstorm** in Presets. Save a named preset to reuse or share. Shared `.awpreset` files carry scene values only.
- Mix section presets in **Scene** or tune individual values for the moon, clouds, snowfall, fire, tree lights, and more. **Size** adjusts the composition. Use **Apply full size profile** to include the original size profile's weather and effects.
- Press **Ctrl+F** to find a setting. Choose **Save** to apply your draft or **Cancel** to discard it.
- Use **System** to enable the wallpaper, control its frame rate and startup, or select AsciiWall as your account's screensaver. Windows manages the idle timeout and sign-in options.

Hold the left mouse button over the desktop to gather snow, then release it to let the snow fall. Click a snowy tree to shake it. Nearby pointer movement can disturb the fire or leave a trail in the snow. Desktop icons and their context menus remain usable. Setting Fire power or Fire speed to zero hides the campfire, including its logs, embers, and glow.

Settings are stored in `%APPDATA%\AsciiWall\settings.ini`. [About the author](ABOUT.md)

## Feedback

Share how installation, Settings, or the wallpaper worked on your PC. Include the AsciiWall version and the wording of any Windows prompt. [Send feedback on GitHub](https://github.com/Vovanosa/ASCII-wall/issues/new/choose)

## Build from source

Building requires Windows x64 and [w64devkit](https://github.com/skeeto/w64devkit), which provides GCC and Make. From the project directory:

```text
make
make test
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

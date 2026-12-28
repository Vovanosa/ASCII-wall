# <img src="src/asciiwall.svg" width="44" alt=""> AsciiWall

AsciiWall is a free, open-source live wallpaper and screensaver for Windows x64. Stir the ASCII campfire behind your desktop icons, shake snow from the trees, or light up plankton as you drag through Deep Sea.

[**Get it from the Microsoft Store**](https://get.microsoft.com/installer/download/9NH80RSL0XN7?referrer=appbadge) · [**Download from GitHub Releases**](https://github.com/Vovanosa/ASCII-wall/releases/latest) · [Quick start](#install-and-get-started) · [User guide](docs/USER-GUIDE.md) · [Developer guide](RELEASING.md) · [Feedback](#feedback)

[![AsciiWall tour through four seasons, glowing plankton, feeding fish and ants, neon trails, fractals, Hanoi and a rotating bouquet. Wind moves across Europe and North America before a two-display setup and the screensaver controls appear.](docs/media/asciiwall-tour.webp)](docs/media/asciiwall-tour.webp)

## Wallpapers

[Customize Campfire](docs/USER-GUIDE.md#campfire-seasons-and-presets) or try another wallpaper. Select a title for controls or an image for a closer look.

| [Deep Sea](docs/USER-GUIDE.md#deep-sea) | [Wildflower Bouquet](docs/USER-GUIDE.md#wildflower-bouquet) |
| --- | --- |
| [![Blue plankton glow around the pointer below drifting jellyfish](docs/media/deep-sea.png)](docs/media/deep-sea.png) | [![Multicolored ASCII flowers rise from a striped vase](docs/media/wildflower-bouquet.png)](docs/media/wildflower-bouquet.png) |
| Click to light up plankton. Drag to leave a wake. | Drag to turn the bouquet. Scroll to zoom. |

| [Tower of Hanoi](docs/USER-GUIDE.md#tower-of-hanoi) | [Fractal Drawing](docs/USER-GUIDE.md#fractal-drawing) |
| --- | --- |
| [![A three-dimensional Tower of Hanoi board with colored rings on three pegs](docs/media/discover-hanoi.png)](docs/media/discover-hanoi.png) | [![A blue Hexaflake made from tiny ASCII marks](docs/media/discover-fractals.png)](docs/media/discover-fractals.png) |
| Drag to turn the puzzle as the rings move between pegs. | Watch a pattern emerge one dot at a time. |

| [ASCII Aquarium](docs/USER-GUIDE.md#ascii-aquarium) | [Ant Trails](docs/USER-GUIDE.md#ant-trails) |
| --- | --- |
| [![Fish swim through light blue water past kelp, a rock cave, and a column of bubbles](docs/media/discover-aquarium.png)](docs/media/discover-aquarium.png) | [![Amber and blue ant trails lead to separate nests, with a red ladybug crossing the field](docs/media/discover-ants.png)](docs/media/discover-ants.png) |
| Click to feed the fish or tap the air pump for bubbles. | Drag to leave a trail of food for two rival colonies. |

| [Neon Grid](docs/USER-GUIDE.md#neon-grid) | [Procedural World (beta)](docs/USER-GUIDE.md#procedural-world-beta) |
| --- | --- |
| [![Bright pulses trace right angles across a dark grid](docs/media/discover-neon-grid.png)](docs/media/discover-neon-grid.png) | [![A winding river passes between forest and rocky mountain slopes](docs/media/procedural-world.png)](docs/media/procedural-world.png) |
| Click for two pulses or drag for a stream of color. | Watch rivers carve new paths. Generate a new landscape. |

| [World Weather](docs/USER-GUIDE.md#world-weather) | [Windows Alchemy (optional)](docs/USER-GUIDE.md#windows-alchemy) |
| --- | --- |
| [![Temperature colors across the world with coastlines and borders](docs/media/world-weather.png)](docs/media/world-weather.png) | [![Pink and green ribbons of light on black](docs/media/windows-alchemy.jpg)](docs/media/windows-alchemy.jpg) |
| Pan and zoom to follow temperature and wind. | Play music to animate this full-color Windows Media Player Legacy effect. |

## Install and get started

1. Install from the [Microsoft Store](https://get.microsoft.com/installer/download/9NH80RSL0XN7?referrer=appbadge) or choose **Setup** or the portable **Windows x64 ZIP** from [GitHub Releases](https://github.com/Vovanosa/ASCII-wall/releases/latest). [Installation details](docs/USER-GUIDE.md#getting-started)
2. If you chose the ZIP, extract it and run `asciiwall.exe`. Open **AsciiWall Settings** from the tray icon or the installed Start menu shortcut.
3. In **Wallpapers**, choose a tile and select **Set wallpaper**.

## Features

- **Customize Campfire.** Try four seasons, ten presets, or [live weather and daylight](docs/USER-GUIDE.md#live-conditions) for a city you choose.
- **Interact with the desktop.** Shake snow from trees, feed fish, or spin a bouquet.
- **Use multiple displays.** Share a wallpaper or [choose one for each screen](docs/USER-GUIDE.md#multiple-displays).
- **Save battery.** Set separate frame rates for battery and plugged-in use. Animation pauses when the desktop is covered.
- **Set a screensaver.** Preview Campfire or a custom Lua scene in [Screensaver settings](docs/USER-GUIDE.md#screensaver).

## Documentation

- [User guide](docs/USER-GUIDE.md) covers controls, presets, display settings and troubleshooting.
- [Developer guide](RELEASING.md) covers building from source, testing and releases.
- [Privacy policy](PRIVACY.md) explains how AsciiWall handles data.

## Feedback

Include your AsciiWall version, Windows version, and the scene or setting you were using. [Report an issue or suggest an idea](https://github.com/Vovanosa/ASCII-wall/issues/new/choose) · [About the author](ABOUT.md)

## Code signing policy

The GitHub Setup installer is unsigned. GitHub Actions builds the release files from the tagged source and publishes SHA-256 checksums. [Verify your download](RELEASING.md#verify-a-download) · [Release workflow](.github/workflows/release.yml)

## License

AsciiWall is licensed under the MIT License. Lua's license is included in the third-party notices. [MIT License](LICENSE) · [Third-party notices](dist/THIRD_PARTY_NOTICES.txt)

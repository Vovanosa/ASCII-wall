# AsciiWall privacy policy

AsciiWall renders wallpapers and the screensaver locally. Settings and built-in scenes such as Campfire work offline. Fresh weather data and Store update checks require an internet connection. The app has no account, ads, analytics, or crash reporting.

AsciiWall stores preferences and saved presets on your PC. When you enable mouse interactions, the wallpaper uses pointer position, movement, and button presses to animate the scene. It does not record an input history. When you enable launch at sign-in or the screensaver, AsciiWall stores the corresponding preferences in your Windows user profile.

By default, the Microsoft Store version checks for updates when you open Settings, at most once every 24 hours. You can turn off **Check for and install updates automatically** under **Settings → Screen** or check manually by selecting the version number. AsciiWall remembers the last check and your preference locally. Microsoft handles the check, downloads, and updates under its own [privacy statement](https://privacy.microsoft.com/privacystatement). If you use GitHub to download AsciiWall or report an issue, [GitHub’s privacy statement](https://docs.github.com/en/site-policy/privacy-policies/github-general-privacy-statement) applies to your use of GitHub.

When you search for a city in **Live Conditions**, AsciiWall sends the search text directly to Open-Meteo. If you enable live conditions, AsciiWall sends the saved city's coordinates to Open-Meteo about every 15 minutes. Open-Meteo can see your public IP address. The selected city and recent weather data are stored on your PC. [Open-Meteo privacy policy](https://open-meteo.com/en/terms#privacy)

When the **Windows Alchemy** wallpaper is visible, AsciiWall analyzes sound from the default Windows audio output in memory to animate the scene. The visualizer does not use a microphone, save audio, or send audio over the network. Audio capture stops when Windows Alchemy pauses or becomes inactive.

When you open **Wallpapers → World Weather** or use it as wallpaper, AsciiWall can download global model data from NOAA's public archive on Amazon S3 and airport observations from NOAA's Aviation Weather Center. Those services can see your public IP address. Map position, zoom, pointer coordinates, and city lookups stay on your PC. AsciiWall stores the most recent downloaded grids and station reports in weather cache files beside your settings. [Amazon Web Services privacy notice](https://aws.amazon.com/privacy/)

You can delete AsciiWall’s local settings, weather cache, and preset files from your Windows user profile. For questions, contact the maintainer through the [AsciiWall support page](https://github.com/Vovanosa/ASCII-wall/issues).

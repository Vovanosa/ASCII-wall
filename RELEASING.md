# Development, Testing, and Releases

This guide covers local development, testing published builds, and creating GitHub releases with Actions.

## Development and published builds

- DEV builds produce `dist/asciiwall-dev.exe` and `dist/asciiwall-dev.scr`. PROD keeps `dist/asciiwall.exe` and `dist/asciiwall.scr`. Rebuild PROD before running a packaging script directly.
- Set `ENVIRONMENT=DEV` or `ENVIRONMENT=PROD` in the ignored `.env` and rebuild. Local builds default to DEV when the key is absent. A command-line setting such as `make ENVIRONMENT=PROD` overrides the file. Package and installer targets build PROD and reject an explicit DEV override.
- Use `make print-environment` to check the local selection and `./dist/asciiwall-dev.exe --environment | cat` in w64devkit to inspect a DEV binary. Windows package identity is independent of build mode.
- `make run` requests exit in the selected mode before rebuilding and relaunching. Only one wallpaper can own the desktop. Exit the other mode from its tray menu before switching. With the other mode running, `--settings` opens a standalone editor for the requested profile.
- Unchecking **Enable animated wallpaper** only hides the scene; it leaves the app running and can lock the executable.
- DEV starts from the bundled defaults in a separate `%APPDATA%\AsciiWall.Dev` profile. It skips Store checks, disables the Store review action and leaves startup and screensaver registration alone. Manual screensaver previews remain available. Existing Run entries keep their original paths.
- PROD uses `%APPDATA%\AsciiWall`. To test Windows registration and Store update behavior, use `make ENVIRONMENT=PROD test-windows` for the private registry and simulated Store cases.
- For isolated release testing, use Windows Sandbox, a VM, or a separate Windows account. Avoid installing a test build over your regular per-user installation if you want to keep it unchanged.

**Reset section** restores the controls on the current page. **Apply full size profile** updates the composition and scene values together. Scene presets preserve wallpaper enablement, startup, screensaver selection, and render FPS.

## Build and test locally

Building requires Windows x64 and w64devkit. Building the installer also requires Inno Setup 6. Run commands from `C:\asciiwall` in a w64devkit terminal:

```text
make
make test package installer
make test-windows
```

`make test-windows` opens a temporary Settings window to exercise search, presets, accessibility names, and save and cancel behavior. It checks that Save preserves untouched INI values, including hand-edited precision, and that Settings and the Save button remain visible when the work area shrinks at the same DPI. It also tests startup and screensaver registration through a private registry namespace. The multi-monitor fixture exercises separate scene profiles, signed coordinates, mixed scaling, per-display pausing, and both Explorer attachment layouts on a private Windows desktop. A test with two Windows-recognized displays separately verifies the actual Explorer desktop. The automated tests use temporary INIs and leave the current profile's AsciiWall and Windows choices intact.

Run `make test-windows` to exercise simulated Store update results and the native Settings notice. Use the Store-installed app to check live availability. The **Check for and install updates automatically** checkbox is under **System → Screen** in the Store app.

The root `VERSION` file is the single source for the Settings version and release filenames. Update it once when preparing a new version.

The outputs are:

- `build\AsciiWall-<version>-windows-x64.zip`
- `build\AsciiWall-<version>-windows-x64.zip.sha256`
- `build\installer\AsciiWall-Setup-<version>.exe`
- `build\installer\AsciiWall-Setup-<version>.exe.sha256`

Run `.\scripts\verify-release.ps1` from PowerShell to check both SHA-256 files, installer version metadata, and the complete ZIP payload against the build. Build `make build/shortcut-check.exe` and add `-ShortcutChecker .\build\shortcut-check.exe` to verify that Windows resolves the extracted Settings shortcut to its sibling executable. The check disables Shell search and tracking so it exercises relocation.

Run `.\scripts\build-installer.ps1 -VerifyTasks` to exercise startup preferences with the actual Inno task policy before producing Setup. By default, Setup initializes startup from the account's current setting. Explicit `/TASKS` and startup-specific `/MERGETASKS` choices take precedence.

To smoke-test the extracted ZIP's actual screensaver executable from an existing AsciiWall profile, build `make build/screensaver-check.exe` and pass the path to the extracted `asciiwall.scr` to it. This requires the bundled scene in the active profile. The check uses a fresh Windows desktop object to test fullscreen keyboard exit and the embedded preview. It verifies that the preview follows its host's size and stops when the host closes.

## Clean Windows test

Use a standard account and keep the usual Windows protections enabled. For each run, record the Windows build, AsciiWall version, download type, and exact wording of any Windows prompt. Use a fresh snapshot or account when switching between the ZIP and Setup.

1. Download the candidate from GitHub in a browser if it has been published. Verify its checksum, then test Setup and the extracted ZIP separately. For the ZIP, use a path containing spaces and launch the included Settings shortcut.
2. Check the first-run campfire, tray settings, and the Quiet Night preset. Save, exit through the tray, and reopen. Check that settings persist. Try activating another window that covers the desktop, then return to the wallpaper.
3. For Setup, install the previous stable release first in a clean snapshot to test the upgrade. Change a scene setting, install the candidate, and verify the setting survived. Test opt-in startup across sign-out and sign-in.
4. Select a different Windows screensaver before enabling AsciiWall's saver. Test the preview, idle launch, restore, and uninstall paths. Verify that a newer screensaver choice made in Windows survives when AsciiWall is disabled or removed. The installer is listed under **Settings → Apps → Installed apps** and preserves `%APPDATA%\AsciiWall`.
5. Test keyboard navigation, Windows high contrast, a screen reader, and moving Settings between monitors with different DPI. Measure a longer CPU sample with the desktop visible before posting a public performance figure.

For offline ZIP and Setup tests on a Windows Sandbox host, run `.\scripts\new-sandbox-test.ps1` to stage verified release files in a read-only folder. Pass `-PreviousSetup` for a verified older installer and `-LocalMsix` for an optional developer test package. Open the generated `.wsb` file on the host where it was generated. Use a networked disposable Windows installation for the browser and SmartScreen checks. [Windows Sandbox configuration](https://learn.microsoft.com/en-us/windows/security/application-security/application-isolation/windows-sandbox/windows-sandbox-configure-using-wsb-file)

## Measure the running wallpaper

Build the standalone sampler with `make build/wallpaper-benchmark.exe`. Launch the exact release executable you want to measure and verify that the scene animates. Keep the display on and the Windows session unlocked. Record the Windows build, executable SHA-256, scene preset, and frame rate from Settings so the run can be reproduced.

From PowerShell, collect a minute on the uncovered desktop:

```powershell
.\build\wallpaper-benchmark.exe uncovered 60 > .\build\wallpaper-uncovered.csv
```

The sampler prints the running executable's path and waits five seconds before recording, giving you time to expose the desktop. Run again with `covered` while an application covers the primary work area to measure the paused renderer. For a separate Settings-open run, open Settings before sampling, leave the wallpaper visible around it, and confirm `settings_open=1` in the CSV header. Discard incomplete output if the command exits with a nonzero status.

Report median `private_working_bytes` and `total_working_bytes` separately in MiB. For CPU, divide the difference between the last and first `cpu_seconds` values by the change in `elapsed_seconds` and multiply by 100 for the percentage of one logical CPU. Divide again by the header's `logical_cpus` for the percentage of the machine. Repeat with the same preset, FPS, power source, resolution, and Settings state when comparing versions. [Windows process memory counters](https://learn.microsoft.com/en-us/windows/win32/api/psapi/ns-psapi-process_memory_counters_ex2)

## Commits and version tags

You can make and push several commits to `main` without publishing a release. A release is built from the exact commit named by its version tag. Therefore, commit and push every change intended for that release before pushing its tag.
The workflow file must be committed and pushed to `main` before the first release tag is pushed.

For a release, the tag must match the value in `VERSION`:

```powershell
$version = (Get-Content -LiteralPath .\VERSION -Raw).Trim()
$tag = "v$version"
git status
git add <the-files-you-reviewed>
git diff --cached --check
git diff --cached
git commit -m "Prepare $tag release"
git push origin main
git tag $tag
git push origin $tag
```

For `git add`, replace the placeholder with the specific paths you reviewed; do not type angle brackets literally.
The release workflow verifies the tag matches `VERSION` and uses that value for the build. Pushing to `main` alone does not run the release workflow. All commits reachable from the tagged commit are included; later commits are not.

Do not move or reuse a tag after its release has been published. Use a new version instead.

Confirm the value in `VERSION` is the next unused version before tagging.

## What the release workflow does

The workflow is `.github/workflows/release.yml`. It runs when a tag matching `vX.Y.Z` is pushed:

1. Checks out the tagged source on a Windows runner.
2. Reads the canonical version from `VERSION` and verifies the tag matches it.
3. Installs GCC and Make through MSYS2 and Inno Setup.
4. Runs the native Settings and Windows registration tests, then runs the Lua scene regression checks and builds the portable ZIP and shortcut verifier.
5. Runs the installer task regression checks and builds Setup.
6. Verifies both checksums, installer metadata, the ZIP payload, and how Windows resolves the relocated shortcut.
7. Attests the ZIP and installer so their GitHub build origin can be verified.
8. Creates the GitHub Release with generated notes and a link to the code signing policy, then attaches the ZIP, installer, and both checksums.

The workflow uses GitHub's built-in credentials for publishing and build attestation. After pushing a tag, follow the run under the repository's **Actions** tab. When it succeeds, find the release under **Releases**. The workflow creates the release.

If an Actions run fails, open the run and inspect the failed step's log. Rerun it for a temporary failure. The workflow leaves previously published downloads intact, and reports a draft or missing assets for review. If source code needs fixing, commit and push the fix first. A tag still points to its original commit.

Only if the failed tag has **no GitHub Release**, you may retarget it to the fixed commit:

```powershell
$tag = Read-Host "Enter the unpublished failed version tag"
git fetch --tags origin
git tag -d $tag
git push origin --delete $tag
git tag $tag
git push origin $tag
```

Replace the example with the unpublished failed version. Never retarget a published release tag.

## What users download

Users choose one release asset:

- The **Setup** `.exe` for the easiest installation.
- The **ZIP** for extraction and use without installation.

The `.sha256` files are optional integrity checks. GitHub's automatic **Source code** archives are not needed to run AsciiWall.

## Verify a download

1. Open the [official release page](https://github.com/Vovanosa/ASCII-wall/releases/latest).
2. Download the Setup or ZIP and the matching `.sha256` file into the same folder.
3. In PowerShell, switch to that folder and set `$asset` to the filename you downloaded.

```powershell
$asset = '.\AsciiWall-Setup-0.1.5.exe'
$expected = ((Get-Content -LiteralPath "$asset.sha256" -Raw).Trim() -split '\s+')[0]
(Get-FileHash -LiteralPath $asset -Algorithm SHA256).Hash -eq $expected
```

`True` means the file matches the checksum from that release. If it returns `False`, download the matching pair again from the official release page.

The current GitHub installer is unsigned, so Windows may show **Unknown publisher**. Checksums verify file integrity. Windows evaluates publisher and download reputation separately. [Microsoft SmartScreen guidance](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/smartscreen-reputation)

For releases built with attestations, use `gh attestation verify <downloaded-file> -R Vovanosa/ASCII-wall` to verify build provenance. [GitHub artifact attestations](https://docs.github.com/en/actions/how-tos/secure-your-work/use-artifact-attestations/use-artifact-attestations)

## Microsoft Store MSIX

The tagged release workflow builds `AsciiWall-<version>-windows-x64.msix` with the published Store identity. Download the `asciiwall-store-msix` artifact from the workflow run for a manual upload under **Packages** in Partner Center. Microsoft signs the package after certification.

Copy `.env.example` to `.env` and fill in the values from the **Product identity** page in Partner Center. For GitHub builds, add the same four names and values as **repository secrets** under **Settings → Secrets and variables → Actions**. The build job uses the package name, publisher, and publisher display name. The Store submission job also uses the product ID. Keep the Entra credentials in the `microsoft-store` environment as described below.

### Enable automatic submissions

1. Link a Microsoft Entra tenant in **Partner Center → Account settings → Tenants**. Create a tenant there if you need one. Under **User management → Microsoft Entra applications**, register or add a dedicated application with the **Manager** role required by Microsoft's submission workflow. Create a client secret for that application. [Tenant setup](https://learn.microsoft.com/en-us/windows/apps/publish/partner-center/create-new-azure-ad-tenant) · [Microsoft's GitHub Actions guide](https://learn.microsoft.com/en-us/windows/apps/publish/msstore-dev-cli/github-actions)
2. In **GitHub → Settings → Environments**, create `microsoft-store`. Add these environment secrets using the Entra application and the seller ID from Partner Center's account identifiers.

   | Secret | Value |
   | --- | --- |
   | `AZURE_AD_TENANT_ID` | Entra directory (tenant) ID |
   | `AZURE_AD_APPLICATION_CLIENT_ID` | Entra application (client) ID |
   | `AZURE_AD_APPLICATION_SECRET` | Client secret value |
   | `SELLER_ID` | Numeric **Seller ID** for the account that owns AsciiWall, under **Account settings → Legal info → Developer → Publisher IDs** in Partner Center |

3. Run **Build and publish release** manually from `main` in the Actions tab. This runs the read-only Store connection check. A successful check reports the published package version.
4. When ready, set the Actions **repository variable** `MSSTORE_AUTO_SUBMIT` to `true`. Future version tags submit the MSIX for certification after the GitHub release job succeeds. Leave the variable unset to upload the artifact manually. A failed Store job can be retried after resolving the issue in Partner Center. Existing pending submissions need to be reviewed there before retrying. Wait for the Store job to finish before starting a manual submission for the same product.

### Verify an installed Store upgrade

Use two successive Store builds, with the older build already carrying the silent updater. On that build, enable **Run at Windows startup** and **Use AsciiWall as this account's screensaver**, save Settings, and save a named preset. Run the first command before the Store update. Keep Store app updates active and use an unmetered connection. [Microsoft Store silent updates](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/package-updates-from-store#download-and-install-package-updates-silently)

With the wallpaper running and **Check for and install updates automatically** enabled, open AsciiWall Settings when its next daily check is due. For a separate manual run, click the version. In both runs, leave the update notice alone. It should announce a five-second wait and then start the download. When testing just after launch, deployment waits until the process has run for 60 seconds so Windows can restart it. Verify the wallpaper and tray return on their own and Settings opens with the new version. Run the second command before changing Settings or reselecting AsciiWall in Windows. [Win32 restart behavior](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-registerapplicationrestart)

```powershell
.\scripts\test-store-upgrade.ps1 -Phase Before
.\scripts\test-store-upgrade.ps1 -Phase After
```

The check compares the INI and preset files and verifies that the startup and screensaver registry entries point to the upgraded package. The baseline is stored under `build/`. Sign out and back in to verify startup, then let Windows reach the idle timeout to test screensaver launch.

### Build locally

Build the native app with `make ENVIRONMENT=PROD` before packaging for the Store. The MSIX script uses the existing binaries. From the project root, load the ignored `.env` and pass its package identity and the path to the Windows SDK's `MakeAppx.exe` to `scripts/build-msix.ps1`.

```powershell
$store = Get-Content -LiteralPath .env -Raw | ConvertFrom-StringData
.\scripts\build-msix.ps1 -MakeAppx '<path to MakeAppx.exe>' `
    -IdentityName $store.MSSTORE_PACKAGE_NAME -Publisher $store.MSSTORE_PUBLISHER `
    -PublisherDisplayName $store.MSSTORE_PUBLISHER_DISPLAY_NAME
```

The script builds an unsigned package under `build/msix/` and accepts `-DistDirectory` for an isolated build. Verify the generated manifest before submitting the package. Partner Center accepts the [privacy policy](PRIVACY.md) as text or as a published URL. [Store readiness checklist](https://learn.microsoft.com/en-us/windows/apps/publish/store-readiness-checklist)

For an isolated Windows 11 test VM, pass `-LocalUnsigned` to generate a developer test MSIX with a separate package identity and filename. Use Microsoft's documented unsigned-package test procedure in the VM. Test wallpaper attachment, startup, screensaver launch and restoration, and migration of settings across install and update. Package installation and virtualized registry behavior still need verification. [Unsigned development packages](https://learn.microsoft.com/en-us/windows/msix/package/unsigned-package) · [Microsoft Store packaging](https://learn.microsoft.com/en-us/windows/apps/publish/get-started) · [MSIX desktop runtime behavior](https://learn.microsoft.com/en-us/windows/msix/desktop/desktop-to-uwp-behind-the-scenes)

## WinGet draft

Run `.\scripts\new-winget-manifest.ps1` after the stable GitHub release is published. The generator reads the official Setup URL and SHA-256 digest from the tagged GitHub release and writes a per-user x64 manifest set under `build/winget/manifests/`. Use `winget validate --manifest <version-directory>` for the schema check. Test the installer in an isolated environment before submitting the manifests to Microsoft. [WinGet validation](https://learn.microsoft.com/en-us/windows/package-manager/winget/validate) · [WinGet submissions](https://learn.microsoft.com/en-us/windows/package-manager/package/repository)


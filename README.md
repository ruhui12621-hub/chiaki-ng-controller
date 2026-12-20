# chiaki-ng-controller

Based on [ruhui12621-hub/chiaki-ng](https://github.com/ruhui12621-hub/chiaki-ng/tree/b25b1c414dcdd50e8683c6e0df33a5dbe3442e4c). Use OBS with an HDMI capture card for picture and sound while the desktop client forwards controller input to the console.

New profiles default to **Settings → General → Audio/Video → Audio and Video Disabled**. Existing choices take precedence. Select **Audio and Video Enabled** and reconnect to restore streaming.

With video disabled the client requests the lowest desktop preset (360p, 30 fps, 2 Mbps target), skips decoder initialization and discards video before parsing. Remote Play still uses network bandwidth. Disabling game audio preserves PS5 haptic packets.

For native PS5 haptics on Windows, connect a DualSense via USB and leave its audio device enabled. Native feedback, adaptive triggers, background controller input and the inherited channel fix are enabled by default. True Haptics Intensity starts at 100%. Ordinary rumble is a fallback when native output is unavailable.

## Windows controller selection

Connect the controller before or during a PS5 session. Windows builds select one supported controller for input and feedback. This works both in standalone Chiaki and when OBS starts it. No PadForge, PadForgeTest, virtual DualSense or extra virtual gamepad driver is required. Close any old virtual controller mapper before playing. A virtual DualSense can appear as a Sony device and take priority.

| Connected controllers | What happens |
| --- | --- |
| Microsoft Xbox One / Series | Chiaki converts PS5 haptic audio into left and right grip rumble. Vibration effects can also drive both impulse triggers if SDL and the driver support them. Share (SDL Misc1) clicks the touchpad. |
| DualSense or DualSense Edge | Chiaki uses its native controller path. Use USB and enable the controller's audio device for full haptics. |
| Both | DualSense or Edge takes priority. Unplug it to return to Xbox without reconnecting to the PS5. Among devices of equal priority, the current one stays active. |
| Neither | The PS5 session can stay open while you reconnect. Other gamepads retain the existing SDL handling. |

Xbox motors cannot reproduce static trigger resistance. The automatic Xbox path requires a Microsoft vendor ID and an SDL Xbox One or Xbox 360 type. Third-party controllers may use the generic path.

Thanks to [hifihedgehog and the PadForge contributors](https://github.com/hifihedgehog/PadForge) for the grip and impulse-trigger algorithms that informed this implementation. See [algorithm sources, license and replay results](docs/xbox-feedback.md) and the [fork changelog](CHANGELOG.md).

## Session ownership

The same SessionManager handles discovery, registration, wake, connection,
retries, controller selection and shutdown in each launch mode. In tray mode
the tray owns this manager. On the first open, the window creates its QML
adapter and binds to the existing session. Hiding the window keeps the view
available for reuse. The controller path needs no window or video output.
The interactive and direct-stream entry points own their manager outside
the window as well. Video output drains pending frame callbacks before
teardown. The Windows package remains a single Qt application.

## Windows controller tray

Extract the whole ChiakiForge bundle to a new folder and run `Start-ChiakiForge.bat`. OBS 33.0.3-ruhui.9 and later verify the bundled Chiaki against the manifest and start it with `--controller-only --parent-pid <OBS PID>`. With separate installations set `CHIAKI_CONTROLLER_EXE` to the absolute path of chiaki.exe before starting OBS 33.0.3-ruhui.8 or later for automatic controller selection. The audio/video override applies only to that run. The tray icon opens the UI on demand. Controller-only connections keep the current window size.

OBS-managed sessions connect to the last successfully connected PS5, preferring LAN discovery. A single registered PS5 can be selected without history. With multiple consoles, select one manually first. Windows process handles track linked OBS instances, including crashes. Three seconds after the last one exits, Chiaki asks the connected PS5 to enter rest mode and exits.

Start chiaki.exe yourself for independent play. In controller mode click the tray icon to connect manually. Closing the window hides it. Use the tray menu to quit. Starting OBS later leaves a running independent instance alone.

## OBS fullscreen controls on Windows

Connect to the console, then move the mouse over a fullscreen projector in [OBS Studio](https://github.com/ruhui12621-hub/obs-studio) 33.0.3-ruhui.6 or later. Drag on the image to swipe. Hold PS for a long press or use Create, Touchpad and Options. The toolbar hides after three seconds. Windowed projectors and Multiview retain the usual OBS controls.

The receiver listens on a user-restricted local named pipe during a session. A disconnect or missing heartbeat releases projector input independently of gamepad state.

## Remote Play Haptics Decoding Fix

In **Settings → Controllers**, find **Remote Play Haptics Decoding Fix** between **Rumble Haptics** and **True Haptics Intensity**. It defaults to **on** and preserves your previous choice if you upgraded. Turn it off to compare with upstream processing.

The fix processes the PS5 haptic channels before resampling. It applies to USB DualSense playback and the audio that feeds Xbox grip rumble. It is separate from the PadForge-based loudness calculation. The switch does not change adaptive trigger resistance or the separate rumble emulation setting.

### Reproduce the left/right imbalance

1. On Windows, connect a DualSense over USB. Close any controller emulators and launch chiaki-ng directly. Start with the fix **off**, or use upstream v1.10.1.
2. Stream from a PS5 and open **ASTRO’s PLAYROOM → Controller Demo → Adaptive Triggers** (step 2). Hold R2 alone for 2–3 seconds, release fully and repeat for five presses. Repeat with L2 alone.
3. Compare the two grips. For a numerical check, capture channels 3 and 4 of the **DualSense playback device** using four-channel WASAPI loopback at 48 kHz. Exclude the first 300 ms and last 100 ms of each press. Compute RMS per channel for each hold, then average the five results.
4. Enable the fix and repeat with the same controller, game scene and haptic intensity. Check whether the active channel switches with the trigger, including after a pause.

These are measurements from one USB DualSense setup on Windows 11. They describe the audio sent to the playback endpoint. They do not measure individual actuator movement or establish what the console intended to send.

| Trigger | Upstream v1.10.1 · Ch 3 | Upstream · Ch 4 | Fix enabled · Ch 3 | Fix enabled · Ch 4 |
| --- | ---: | ---: | ---: | ---: |
| L2 only | 0.329 | 0.329 | 0.470 | 0.000 |
| R2 only | 0.112 | 0.000 | 0.000 | 0.461 |

In **Gran Turismo 7**, a similar symptom can make it hard to tell which wheels hit a kerb. For a second check, drive over a kerb with only the left wheels, then only the right wheels at a similar speed.

### What the fix does

The [detector](gui/include/xboxhaptics.h) looks for a repeating pattern in the [haptic samples before resampling](gui/src/streamsession.cpp). Treating adjacent values as a stereo pair can put nearly identical signals on both sides or leave one side silent. This fork uses an observed pattern as a compatibility heuristic. The underlying cause has not been confirmed.

- Across four active packets, the detector checks for a 32-position cycle with 17 active positions followed by 15 zeros. It also recognizes a full 16-position left span or an isolated right slot repeated in all four packets.
- Once aligned, it plays the first 16 values on the left and holds the 17th value on the right for the same duration. Silent packets preserve alignment. A gap of more than 100 ms between calls resets the detector.
- Initial samples can pass through before detection. Other signals with the same pattern can be misclassified. If an effect feels wrong, disable the fix and compare. [Regression tests](test/xboxhaptics.cpp) cover single-sided starts, silence and reacquisition.

## Other changes in this fork

| Area | Behavior |
| --- | --- |
| Video scaling | New settings use the **Custom** video preset with **FSR 1** upscaling. This scales the image locally and does not raise the stream resolution. Existing saved choices take precedence. |
| Local PS5 bitrate | At **1080p** on the local network, the default is **50 Mbps** when no nonzero bitrate is set. An explicit bitrate takes precedence. PS4 and internet streaming defaults are unchanged. |
| Windows display | During streaming, button presses, held controls, touchpad input and significant stick or trigger movement reset the display idle timer. Sensor reports and small axis fluctuations are ignored. Normal idle timing resumes when input stops. |
| Windows builds | Pushes to `main` trigger the [MSYS2 UCRT64 build](.github/workflows/build-msys2.yml). Pull requests to `main` reuse its Windows build and tests without uploading artifacts. Successful main builds feed [Windows publishing](.github/workflows/publish-windows.yml) and [ChiakiForge sync](.github/workflows/notify-chiakiforge.yml). |

## License and source

This is an **unofficial fork** maintained by [ruhui12621-hub](https://github.com/ruhui12621-hub). It builds on [chiaki-ng](https://github.com/chiaki-ng/chiaki-ng) by Street Pea and contributors, based on Chiaki by Florian Markl and contributors. See [dated changes](MODIFICATIONS.txt). Neither the upstream maintainers nor Sony Interactive Entertainment endorse this build.

The program and this fork's modifications are distributed under the **GNU Affero General Public License, version 3 only**, with the additional OpenSSL permission in [COPYING](COPYING). The software comes without warranty. Bundled libraries retain their own licenses. See the [PadForge attribution and licensing note](docs/xbox-feedback.md#credit-and-license) for the Xbox feedback work.

Windows releases of the parent repository do not include the controller-only defaults.

---

## Upstream project

![chiaki-ng Logo](gui/res/chiaking-logo.svg)

# [chiaki-ng](https://chiaki-ng.github.io/chiaki-ng/)

An open source PlayStation remote play project serving as the next-generation of Chiaki with improvements and ongoing support now that the original Chiaki project is in maintenance mode only. [Click here to see the accompanying site for documentation, updates and more](https://chiaki-ng.github.io/chiaki-ng/).

## Discord
[chiaki-ng community Discord](https://discord.gg/tAMbRuwXDH)

## Official downloads
Only download chiaki-ng from these sources:

- [GitHub Releases](https://github.com/chiaki-ng/chiaki-ng/releases)
- [Flathub](https://flathub.org/apps/io.github.streetpea.Chiaki4deck)
- winget: `winget install --id=StreetPea.chiaki-ng -e`
- Homebrew: `brew install --cask streetpea/streetpea/chiaki-ng`

Other websites offering chiaki-ng downloads, such as chiaki-ng.com, are not run by this project, and we can't vouch for the files they serve.

## Disclaimer
This project is not endorsed or certified by Sony Interactive Entertainment LLC.

Chiaki is a Free and Open Source Software Client for PlayStation 4 and PlayStation 5 Remote Play
for Linux, FreeBSD, OpenBSD, Android, macOS, Windows, Nintendo Switch and potentially even more platforms.

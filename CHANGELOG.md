# Controller fork changelog

Dates follow the commits in UTC+08:00. For the notice shipped with Windows builds, see [MODIFICATIONS.txt](MODIFICATIONS.txt).

## 2026-12-20

- Use automatic controller selection for all Windows sessions. Retired the Xbox-only switch and old launcher environment overrides. Windows checks for held input on demand while preserving the normal SDL input and feedback cadence.

- [Automatic selection and hotplug](https://github.com/ruhui12621-hub/chiaki-ng-controller/commit/5143e4f57ce785fbaf4268d7c7ddb4c08bd9c8da) replaced the separate Xbox launcher. DualSense and Edge take priority over Microsoft Xbox controllers. Switching releases the previous controller, clears its feedback and attaches the next one during the same PS5 session.
- For automatic selection in the bundle, use OBS 33.0.3-ruhui.8 or later. Remove any old Xbox-only override and exit virtual controller mappers. Independent launches of Chiaki also support automatic selection.
- Documented [PadForge credits and comparison results](docs/xbox-feedback.md). This documentation update changes no motor calculations.

## 2026-12-19

- [Direct Xbox mode](https://github.com/ruhui12621-hub/chiaki-ng-controller/commit/6367d333) introduced Windows input, grip rumble and impulse-trigger feedback inside Chiaki. The earlier setup used an external mapper to present a virtual DualSense. Direct mode removes that requirement.
- [OBS-managed sessions](https://github.com/ruhui12621-hub/chiaki-ng-controller/commit/ec30652c) start in the tray, reconnect to the last PS5 and request rest mode when the last linked OBS process exits. A manually started instance stays independent. [Connection retries](https://github.com/ruhui12621-hub/chiaki-ng-controller/commit/b7173627) stop on manual actions.
- Added [fullscreen projector controls](https://github.com/ruhui12621-hub/chiaki-ng-controller/commit/5674ecc6) and [on-demand tray UI](https://github.com/ruhui12621-hub/chiaki-ng-controller/commit/7335b382). Controller-only sessions preserve window size.
- [Controller-only defaults](https://github.com/ruhui12621-hub/chiaki-ng-controller/commit/b8d684c9) skip video decoding while keeping PS5 haptic data. [Windows builds](https://github.com/ruhui12621-hub/chiaki-ng-controller/commit/5b2d45f3) defer media workers and narrow FFmpeg decoding to H.264 and HEVC.

## 2026-12-16 through 2026-12-18

- The parent fork introduced the [Remote Play channel correction](README.md#remote-play-haptics-decoding-fix), improved single-sided detection and recovery after silence, and updated scaling, local bitrate defaults, display idle handling and Windows packaging.

# Xbox feedback on Windows

Chiaki reads Remote Play feedback directly. A Microsoft Xbox controller receives two grip motor requests and, when supported, two impulse-trigger requests. The [selection rules](../README.md#windows-controller-selection) also apply when OBS starts Chiaki. PadForge and PadForgeTest are historical references. Building, running and testing this repository in CI requires neither project.

## Credit and license

Thanks to **hifihedgehog and the PadForge contributors**. Copyright (c) 2025-2026 PadForge Contributors. [PadForge v6.1.4](https://github.com/hifihedgehog/PadForge/tree/089e659c0e0f1f981638794d89ffc81098f7800a) publishes its [license notice](https://github.com/hifihedgehog/PadForge/blob/089e659c0e0f1f981638794d89ffc81098f7800a/LICENSE) under [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/). No affiliation or endorsement is implied.

The development path ran through the [PadForge fork](https://github.com/ruhui12621-hub/padforge/tree/ef9c7ddefe424e53effe650871216535806b64aa) and the [PadForgeTest C++ prototype](https://github.com/ruhui12621-hub/padforgetest/blob/8500ab718384b81686e5b63fb1f915414d40f855/native/feedback.hpp) ([prototype notice](https://github.com/ruhui12621-hub/padforgetest/blob/8500ab718384b81686e5b63fb1f915414d40f855/NOTICE.md)). The four PadForge files linked below have identical Git blob IDs in that fork revision and the author's v6.1.4. Chiaki implements the feedback calculations in C++, consumes session events directly, and removes the prototype's virtual controller and audio endpoint.

Chiaki's [COPYING](../COPYING) specifies AGPLv3 with an OpenSSL permission. PadForge's terms include attribution, noncommercial use and share-alike conditions for covered material. This notice records provenance and changes. It grants no permission to relicense PadForge material under the AGPL. Whether any protected expression in the implementation requires separate permission remains unresolved.

## Which parts came from where?

| Reference | Role in this fork |
| --- | --- |
| [PersonaHapticRumble.cs](https://github.com/hifihedgehog/PadForge/blob/089e659c0e0f1f981638794d89ffc81098f7800a/PadForge.App/Common/Input/PersonaHapticRumble.cs) | Grip envelope, channel assignment, stale level handling and merging with ordinary rumble. |
| [HapticToneReducer.cs](https://github.com/hifihedgehog/PadForge/blob/089e659c0e0f1f981638794d89ffc81098f7800a/PadForge.Engine/Haptics/HapticToneReducer.cs) | The silence threshold used by the grip calculation. Chiaki does not use the tone frequency estimator. |
| [AtToImpulseTranslator.cs](https://github.com/hifihedgehog/PadForge/blob/089e659c0e0f1f981638794d89ffc81098f7800a/PadForge.App/Common/Input/AtToImpulseTranslator.cs) | Trigger travel, zones and timing for vibration modes 0x06, 0x23, 0x26 and 0x27. Static resistance has no Xbox motor equivalent. |
| [XboxImpulseHidWriter.cs](https://github.com/hifihedgehog/PadForge/blob/089e659c0e0f1f981638794d89ffc81098f7800a/PadForge.App/Common/Input/XboxImpulseHidWriter.cs) | Output comparison only. PadForge scales requests to 0–100 and writes device reports. Chiaki passes 16-bit requests to SDL. |

The parent fork's [optional channel correction](../gui/include/xboxhaptics.h) runs before resampling. [XboxDirect](../gui/include/xboxdirect.h) reads channels 3 and 4 of the 48 kHz signed 16-bit stream. Each channel tracks mean square with a 20 ms time constant. Multiply its square root by 1.4, silence levels below 0.02 and cap at 1. Take the stronger of this level and ordinary rumble per side, then apply the configured intensity. Audio expires after 100 ms without updates. Ordinary rumble and trigger effects expire after five seconds.

[StreamSession](../gui/src/streamsession.cpp) reads current trigger travel and sends the four values through SDL. Unchanged active requests are refreshed after 50 ms with a 120 ms duration. Windows, the driver and the device determine the final motor behavior.

## Replay comparison

Compared [Chiaki 5143e4f5](https://github.com/ruhui12621-hub/chiaki-ng-controller/tree/5143e4f57ce785fbaf4268d7c7ddb4c08bd9c8da) with the author's C# calculations above at unit gain, with no swap or extra rumble. Both implementations received the same inputs and timestamps.

| Input | Comparisons | Result |
| --- | ---: | --- |
| First capture, 105.74 s of samples | 10,574 stereo blocks, 2,369 active | Both grip values matched in every block |
| Second capture, 55.28 s of samples | 5,528 stereo blocks, 844 active | Both grip values matched in every block |
| Synthetic trigger programs | 65,536 cases, 26,863 nonzero | All values matched, opposite side remained idle |
| SDL 2 compatibility layer and SDL 3.4.18 virtual callbacks | 81,638 replayed requests | No errors or changed values |

### Method

1. Record the two haptic channels of the four-channel Windows playback endpoint during the ASTRO’s PLAYROOM trigger demo. These captures contain PCM and trigger travel, without the original console trigger programs. The recordings are local test inputs and are not distributed here.
2. Reset state between recordings. For each 480-frame block, round each float sample times 32,768 to the nearest even integer, clamp to signed 16-bit and place the pair at byte offsets 4 and 6 of an eight-byte frame. Leave the front channels silent. Advance the test clock by 10 ms.
3. Run PadForge's C# PersonaHapticRumble.Follow with stride 8 at 48 kHz and compare both unpacked values to XboxDirect.audio followed by read. Compare the 16-bit integers before device-specific conversion, including silence. The two implementations produced identical byte streams.
4. Separately use the [.NET 10 trigger vector generator](https://github.com/ruhui12621-hub/padforgetest/blob/8500ab718384b81686e5b63fb1f915414d40f855/tests/Reference.cs) with seed 127 and the author's AtToImpulseTranslator. Feed each 11-byte program to alternating sides, setting the other side to zero. Compare at the generated position and time. The test includes inactive modes and positions.
5. Replay the resulting grip and trigger pairs through the bundled SDL libraries to a virtual device and check each callback state. This reuses the same data as the first three rows.

For a steady-state check, exclude the first 300 ms and last 100 ms of each sustained press and average the remaining blocks by condition. Both implementations requested these percentages of full scale.

| Press | Blocks | Left grip | Right grip |
| --- | ---: | ---: | ---: |
| Left only | 480 | 63.47% | 0.00% |
| Right only | 782 | 0.00% | 63.57% |
| Both | 1,270 | 64.37% | 64.61% |

The comparison starts after channel processing. It does not measure live scheduling, USB or Bluetooth delivery, physical amplitude, latency or subjective quality. Equal software values do not establish identical physical feedback. The trigger test uses synthetic programs and cannot reconstruct what the game sent.

For regression checks without recordings, see [motor tests](../test/xboxdirect.cpp), [selection tests](../test/controllerchoice.cpp) and [channel tests](../test/xboxhaptics.cpp). The [Windows workflow](../.github/workflows/build-msys2.yml) runs these separately from the historical replay.

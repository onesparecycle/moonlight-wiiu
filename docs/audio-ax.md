# Try native AX audio on Wii U

WarpU uses SDL audio by default. RC3.5 adds an experimental path from the Opus decoder straight to two Wii U AX voices. It supports 48 kHz stereo over Sunshine and Steam. Its goal is to reduce queued sound while keeping playback smooth. Physical delay, channel routing and stability still need verification on a Wii U.

## First listen

1. Start with the working SDL profile. Enable Summary logging or Per frame logging. Set the GamePad volume low and listen to both channels during a normal test.
2. Quit WarpU and back up `sd:/wiiu/apps/warpu/warpu.conf`. In the same profile set `audio_ax = true`. Keep `audio_queue_ms = 60` for the first comparison. Leave the host and video settings alone.
3. Start the same stream. A low volume setting in Quick controls changes the gain on newly decoded samples. The physical GamePad slider remains independent. Check the TV and handheld separately.
4. Open [Motion](../server/motion.html) on the host. Press **M** for alternating left and right clicks. Check that the sound comes from the correct side. Record the click and flash together at the start and end of a 15-minute run. A camera with synchronized audio can show a relative change in offset. The browser, host and recording device also contribute delay.
5. Disconnect normally. Open the corresponding events CSV and check `audio_backend_ax`. Repeat each test three times, including a reconnect. For a lower queue ceiling, change only `audio_queue_ms` from 60 to 40 and repeat. If you hear repeated skips, a buzz or a lost channel, set `audio_ax = false` and relaunch.

If SDL and AX are both silent, check the volume in Quick controls, the physical slider, the selected output on the computer and host audio capture permissions. Confirm stereo sound in a local recording on that computer. See the [host guide](../server/README.md).

## Read the events CSV

| Event | Interpretation |
| --- | --- |
| `audio_backend_ax` | Actual renderer. 1 means AX and 0 means SDL. Missing means neither reported success or the log is incomplete. |
| `audio_ax_fallback` | WarpU tried SDL after AX setup failed. 1 means unsupported format, 2 renderer or rate unavailable, 3 no voice pair, 4 rate or output routing setup failed, 5 frame callback registration failed. Check `sdl_open_error` if both fail. |
| `audio_rate_hz`, `audio_period_samples` | AX expects 48,000 stereo frames per second in 144-frame periods of 3 ms. `audio_samples` only changes SDL. |
| `audio_ax_initial_ms`, `audio_limit_ms` | Initial AX queue ceiling and effective ceiling in whole milliseconds. AX records the final ceiling once at cleanup. It can grow to hold two of the longest decoded packets. |
| `audio_ax_underruns` | Number of times the AX callback ran short of fresh PCM after playback began. Continuous starvation counts once until playback refills. |
| `audio_ax_silent_frames` | Stereo frames of silence inserted by AX after startup, including refill pauses. Divide by 48 for milliseconds. This can include silence during teardown. |
| `audio_ax_resyncs` | Unexpected hardware cursor movement or a left/right disagreement. WarpU stops both voices and primes them together again. Repeated events warrant a return to SDL. |

AX counters cover the whole session, including warm-up. Restarting a video trial leaves them running. In the summary CSV, `audio_peak_ms` is the maximum sampled software queue after handling a decoded packet. `audio_trims` counts packets dropped to bound that queue. AX voice staging, the GamePad radio and the physical speaker are outside this figure. SDL's `audio_queue_empty` event is a software observation and has a different meaning from an AX underrun.

## Implementation and tests

The decoder publishes signed, native-endian interleaved PCM to a bounded single-producer queue. The AX callback splits left and right into cache-aligned mono planes and routes each voice to the corresponding front channel on both TV and DRC. It keeps one extra 3 ms period prepared. The startup and recovery threshold is at least two periods and at most 23 ms. Normal 5, 10 and 20 ms packets need two packets to start. A 60 ms ceiling does not request 60 ms of priming.

With `audio_queue_ms = 0` AX still has a physical limit of 32,768 stereo frames, about 683 ms. The callback never logs or allocates. The decoder remains active when the destination queue is full, preserving Opus predictor state. Shutdown removes the callback and waits for in-flight work before releasing either voice. Only a renderer initialized by this backend is shut down by it.

Run `sh tests/ax/run.sh` on a Linux host for a simulated mixer test of the actual C implementation. The fixture checks stereo routing, sample order and gain, counter wrap, packet cadence, underflow, recovery, fallback and shutdown with a callback in flight. Run `python3 tests/media/run.py` for the existing SDL and media regression tests. The device API is defined in wut's [core](https://github.com/devkitPro/wut/blob/master/include/sndcore2/core.h) and [voice](https://github.com/devkitPro/wut/blob/master/include/sndcore2/voice.h) headers.

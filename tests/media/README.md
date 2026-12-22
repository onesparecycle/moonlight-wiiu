# Media regression tests

From the repository root, use Python 3 and a host C11 compiler.

```sh
python3 tests/media/run.py
```

To run with AddressSanitizer and UndefinedBehaviorSanitizer on a supported host, use

```sh
CC=cc CFLAGS="-O1 -g -fsanitize=address,undefined" python3 tests/media/run.py
```

The runner extracts the implementation from the checked-out client into a temporary include and compiles it alongside mocked SDK calls. Keep the region boundaries in `run.py` current when refactoring these functions.

The checks cover the compressed frame cap, malformed chains, IDR requests, queue ownership and accounting during 400,000 synthetic frame transitions, a frame arriving during a flip wait, TV draw suppression, PCM queue trimming, input deduplication, shortcut timing, view-only mode and rumble routing.

These single-threaded tests simulate producer and consumer steps. Actual lock scheduling, H.264 output, VPAD timing, haptics, sound quality and display latency still require hardware testing.

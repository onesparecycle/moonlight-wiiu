# Steam protocol tracking and host tests

RC1 integrates the [MIT Steam client](https://github.com/JoaoGabrielSantosFranco/steamlink-muos/tree/fa5fe730d7889325d30c55dd0c634f4c0e2e7774) into the Wii U executable. The separate experiment/steam branch preserves the earlier offline bridge. For usage see [pairing and startup](../../docs/steam.md).

## Offline bridge checks

Use a C11 compiler and pthreads. Add devkitPPC to PATH for the optional cross-compile.

```sh
sh experimental/steam/check.sh
sh experimental/steam/check.sh --ppc
```

The runner uses the RC1 copies of the serializer and headers and compares the included licenses. The host checks little-endian wire bytes, representative 854 × 480 at 60 fps preferences, H.264 and Opus callback types, rejection of unsupported formats, immediate network buffer reuse, oversized input, counter wrap and recovery after video loss. A separate three-thread test accounts for 200,000 synthetic submissions, including intentional drops. The PowerPC option compiles the serializer, adapter and single-thread tests into objects. Only the host executes tests.

## How to track the protocol project

The local upstream-steam branch tracks steam/main. The fetch-only steam remote points at the muOS project. The upstream branch already names the original Moonlight mirror, so Git cannot also store a branch named upstream/steam. Keep both histories separate. Avoid merging the entire muOS tree into the client.

```sh
git fetch --no-tags steam
git log --oneline upstream-steam..steam/main
git diff upstream-steam..steam/main -- client/src LICENSE
git switch upstream-steam
git merge --ff-only steam/main
git switch release/ultimate-rc1
```

If starting from a clone that lacks the steam remote, add it and fetch the history first.

```sh
git remote add --no-tags -t main steam https://github.com/JoaoGabrielSantosFranco/steamlink-muos.git
git remote set-url --push steam disabled://read-only
git fetch --no-tags steam
git branch --track upstream-steam steam/main
```

Fetching new versions leaves tests pinned. To adopt a reviewed revision, port the relevant changes, update upstream.commit to its full commit ID, check the MIT notice and repeat both test commands. The GitHub mirror moves only when deliberately updated. Keep the upstream license with any reused sources. Moonlight Wii U retains its GPLv3 license.

## Hardware comparison

Use the same wired host, scene, display mode and game input for Steam and Sunshine. Request H.264 SDR at 854 × 480, 60 fps, 3500 kbit/s, stereo Opus at 48 kHz. Record the negotiated format. Compare one minute of continuous motion and two reconnects per backend. Track the 95th and 99th percentile frame intervals, drops, keyframe recovery time and audio backlog. A 60 Hz GamePad has about 16.7 ms per frame. Measure button-to-screen latency with a camera. The overlay cannot measure the final GamePad radio and panel delay.

## References

- [muOS callback contract](https://github.com/JoaoGabrielSantosFranco/steamlink-muos/blob/fa5fe730d7889325d30c55dd0c634f4c0e2e7774/client/src/session.h)
- [Negotiation and frame assembly](https://github.com/JoaoGabrielSantosFranco/steamlink-muos/blob/fa5fe730d7889325d30c55dd0c634f4c0e2e7774/client/src/session.c)
- [Alternate IHSlib byte-order code](https://github.com/mariotaku/ihslib/blob/1881b9a05f2033a9e9c41252515e96b8af8185cf/src/endianness.h). This revision copies native integers for little-endian fields, so a PowerPC port would need explicit conversion.
- [NSteamLink](https://github.com/kxn/nsteamlink) offers useful examples of console navigation, per-host history and Steam Input.

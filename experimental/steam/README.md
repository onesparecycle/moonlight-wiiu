# Steam Remote Play on Wii U • offline experiment

The experiment tests the interface between the [MIT-licensed muOS Steam client](https://github.com/JoaoGabrielSantosFranco/steamlink-muos/tree/fa5fe730d7889325d30c55dd0c634f4c0e2e7774) and an eventual Wii U decoder worker. It builds on the NG R1 source. Steam is unavailable in both existing WUHB packages. The experiment opens no sockets, reads no credentials and never starts a session.

## Run locally

The checkout already includes the upstream objects. Use a host with Git, a C11 compiler and pthreads. Add devkitPPC to PATH for the optional cross-compile.

```sh
git switch experiment/steam
sh experimental/steam/check.sh
sh experimental/steam/check.sh --ppc
```

The runner reads pb.c, pb.h, session.h, util.h and the license from the commit recorded in upstream.commit. It leaves the working tree clean. The host checks little-endian wire bytes, representative 854 × 480 at 60 fps preferences, H.264 and Opus callback types, rejection of unsupported formats, immediate network buffer reuse, oversized input, counter wrap and recovery after video loss. A separate three-thread test accounts for 200,000 synthetic submissions, including intentional drops. The PowerPC option compiles the serializer, adapter and single-thread tests into objects. Only the host executes tests.

## How to track the protocol project

The local upstream-steam branch tracks steam/main. The fetch-only steam remote points at the muOS project. The upstream branch already names the original Moonlight mirror, so Git cannot also store a branch named upstream/steam. Keep both histories separate. Avoid merging the entire muOS tree into the client.

```sh
git fetch --no-tags steam
git log --oneline upstream-steam..steam/main
git diff upstream-steam..steam/main -- client/src LICENSE
git switch upstream-steam
git merge --ff-only steam/main
git switch experiment/steam
```

If starting from a clone that lacks the steam remote, add it and fetch the history first.

```sh
git remote add --no-tags -t main steam https://github.com/JoaoGabrielSantosFranco/steamlink-muos.git
git remote set-url --push steam disabled://read-only
git fetch --no-tags steam
git branch --track upstream-steam steam/main
```

Fetching new versions leaves tests pinned. To adopt a reviewed revision, update upstream.commit to its full commit ID, check the MIT notice and repeat both test commands. Keep the upstream license with any reused sources. Moonlight Wii U retains its GPLv3 license.

## Next steps for a single client

1. Keep one host list with separate Sunshine and Steam pairing records. Start with a manually selected PC and the Steam PIN flow. Use verified TLS, a trusted clock, secure randomness and supported platform libraries. Store credentials outside the checkout in a dedicated per-host directory on the SD card. Never log PINs, identities, IP addresses, tokens or packet contents.
2. Port the session thread and UDP I/O. Review 32-bit sizes and timeouts on PowerPC. The muOS implementation uses Linux interfaces for broadcast discovery, OpenSSL for its session and pairing code, and FFmpeg for software playback. The first hardware gate is a clean pair, disconnect and reconnect to stock Steam. Confirm the negotiated format on Windows and macOS independently.
3. Attach bridge_callbacks to the session. Pass two separately allocated regions to bridge_init. Start with two 512 KiB video slots to match the current decoder limit and two 4 KiB audio slots. The network callback copies each accepted access unit once. A consumer borrows it with bridge_peek and calls bridge_release only after the hardware or audio worker has finished reading. The producer never waits for space. The Annex B check only validates a start code. Validate parameter sets, cropping and frame sizes before decoding. Restart the consumer on format changes and drain old frames safely.
4. Use the existing Wii U H.264 hardware, GX2 display and Opus audio backend. Keep the compressed queue shallow. Dropping a compressed reference can invalidate later pictures. The adapter raises needs_keyframe and ignores dependent video until a keyframe arrives. Connect that signal to rate-limited session_request_keyframe calls outside the network callback. The newest-frame switch belongs after decoding. Keep audio independent.
5. Route GamePad input through exactly one of Moonlight, Steam HID or DSU. DSU remains an optional emulator control path. Add rumble only after basic controls work. Reuse the overlay and numeric SD telemetry. Separate requested and negotiated dimensions from decoded and presented rates.

## Hardware comparison

Use the same wired host, scene, display mode and game input for Steam and Sunshine. Request H.264 SDR at 854 × 480, 60 fps, 3500 kbit/s, stereo Opus at 48 kHz. Record the negotiated format. Compare one minute of continuous motion and two reconnects per backend. Track the 95th and 99th percentile frame intervals, drops, keyframe recovery time and audio backlog. A 60 Hz GamePad has about 16.7 ms per frame. Measure button-to-screen latency with a camera. The overlay cannot measure the final GamePad radio and panel delay.

## References

- [muOS callback contract](https://github.com/JoaoGabrielSantosFranco/steamlink-muos/blob/fa5fe730d7889325d30c55dd0c634f4c0e2e7774/client/src/session.h)
- [Negotiation and frame assembly](https://github.com/JoaoGabrielSantosFranco/steamlink-muos/blob/fa5fe730d7889325d30c55dd0c634f4c0e2e7774/client/src/session.c)
- [Alternate IHSlib byte-order code](https://github.com/mariotaku/ihslib/blob/1881b9a05f2033a9e9c41252515e96b8af8185cf/src/endianness.h). This revision copies native integers for little-endian fields, so a PowerPC port would need explicit conversion.
- [NSteamLink](https://github.com/kxn/nsteamlink) offers useful examples of console navigation, per-host history and Steam Input.

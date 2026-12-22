# Steam Remote Play on Wii U

This is an experimental second transport, selected with **ZR** on Home. For ordinary Steam games, launching Steam Big Picture through Sunshine with **A** is the simplest first test. That path needs no Steam Remote Play profile.

## Create a profile for ZR

The helper uses the desktop Steam Link PIN flow. It needs internet access to Steam services, a correct clock, trusted system certificates and an interactive terminal. Use a PC on the same trusted LAN as the Steam computer. Enable Remote Play in Steam. Pick a private IPv4 address and keep it stable. A DHCP reservation helps.

Run these commands from the source root or the SD package's **Desktop** directory. Replace the example address with the Steam computer's address. The address identifies the file and the console destination. The PIN authorizes whichever PC you enter it on, so enter it only on the intended PC.

- On Linux install a C compiler, pkg-config, OpenSSL development headers and CA certificates.
- On macOS use the Xcode command line tools and Homebrew packages openssl@3 and pkg-config. This build path has not been tested on macOS.
- On Windows 10 or 11 use a Linux machine or WSL with the Linux prerequisites. WSL networking can interfere with LAN pairing. The package contains source code for the helper. No Windows executable is included.

```sh
sh tools/steam-pair/build.sh
./tools/steam-pair/steam-pair 192.168.1.40
```

1. On the host, open **Steam → Settings → Remote Play → Pair Steam Link**. Enter the PIN shown in your terminal. Never send anyone a PIN or a pairing file.
2. On success move the generated 56-byte file from your working directory to `sd:/wiiu/apps/moonlight/keys/steam-192.168.1.40.bin`, using your actual address. Preserve other files in the folder. The SD file contains a reusable secret. Keep it off public repositories, shared drives and screenshots. Revoke the paired device in Steam if the card is lost.
3. In the console client, use **Y** to set that same address, then press **A** to apply. The normal Sunshine check may fail if the host only runs Steam. After it returns to Home, press **ZR**. Sunshine pairing and the Sunshine app list are independent of this path.
4. **B** cancels while connecting. During play, hold **L + R + Minus** for 750 ms or **HOME** for three seconds. Close and reconnect twice. Release ZR after launching so the trigger can arm.

## What to verify

Start at 854 × 480, 60 FPS, 3500 kbps and stereo. Choose H.264 SDR on the host. HEVC and AV1 are unsupported. The host can choose its own size. The client checks the H.264 size at keyframes and stops on a size change. A missing sequence header on an IDR can also stop this candidate. No WAN, host picker from Steam, in-app PIN creation, Steam Input layout editor or Steam multi-controller forwarding is included.

The normal controller path maps one GamePad to Steam's virtual pad. Face button swaps are available. Steam mouse and touchscreen forwarding are absent. View only or DSU suppresses the built-in Steam pad. DSU sends input separately to a compatible emulator. The Home label Moonlight refers to the default input path when launching with A. For ZR the corresponding path uses Steam.

The network callback copies complete H.264 access units into two 512 KiB slots and Opus into two 4 KiB slots. A media worker feeds the existing hardware decoder and SDL audio. Full queues can drop frames. After losing a reference, the bridge waits for a new keyframe. The render loop starts after the first successful decode. Start with one minute of continuous motion and compare audio gaps, queue occupancy and frame intervals to the same scene on Sunshine.

SD events include steam, steam_width, steam_height and final steam_video_drops and steam_audio_drops. The displayed profile is the request. The width and height events prefixed with steam are negotiated. Assembly timing begins at the first fragment handed to frame assembly. Queue timing includes the bridge wait. The host latency field is unavailable here. A completed draw excludes the GamePad radio and LCD. The [test report](validation.md) describes the limits of the mock session.

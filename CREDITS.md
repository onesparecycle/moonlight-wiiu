# The people behind WarpU

By the time we arrived, Moonlight Wii U could already put a PC game on the GamePad. That is why we could spend our time arguing about how an IP address should feel under a thumb.

## Where the code came from

**GaryOderNichts and the [Moonlight Wii U contributors](https://github.com/GaryOderNichts/moonlight-wiiu/graphs/contributors)** gave us the console client. Our [starting revision](https://github.com/GaryOderNichts/moonlight-wiiu/tree/760e776193f942b7d407028a8389a4f30a9331f2) already had the Wii U decoder, display, audio and input paths. The original [project notes](docs/upstream.md) are preserved for context. Follow the [WarpU guide](README.md) for current paths.

**Iwan Timmer and the [Moonlight Embedded](https://github.com/moonlight-stream/moonlight-embedded) contributors** built the embedded client lineage behind our configuration, session flow and [GameStream client](libgamestream/). The **[Moonlight team](https://github.com/moonlight-stream)** supplies [moonlight-common-c](https://github.com/moonlight-stream/moonlight-common-c/tree/046c231b337e6567f06ace231c9c9e790d549ad7). We use its streaming protocol and adapt its buffer reporting, FEC telemetry and audio validation. Thanks also to **Lee Salzman** and the maintainers of [the ENet fork](https://github.com/cgutman/enet/tree/0032f5e750bda820fb90b25f99af65fc07ca978a), and to **Luigi Rizzo, Alain Knaff, Iwan Timmer** and the other authors of the [error-correction code](notices/reedsolomon.txt).

**João Gabriel Santos Franco** made [steamlink-muos](https://github.com/JoaoGabrielSantosFranco/steamlink-muos/tree/fa5fe730d7889325d30c55dd0c634f4c0e2e7774) available under the [MIT license](third_party/steamlink/LICENSE). We reuse serialization and adapt transport, session handling and desktop PIN pairing. Our additions include the Wii U media bridge, GamePad mapping, the local profile flow and interoperability tests. See [the port](third_party/steamlink/), [desktop helper](tools/steam-pair/) and [tracking notes](experimental/steam/README.md).

## Where the ideas came from

**[Mendeln00 and Lichii](https://github.com/Mendeln00/lichii-wiiu-gamepad/tree/fe49e11d44b8d601adf509ff4d342597b1781926)** showed how useful GamePad touch and motion could be for an emulator. Their Wii U relay proposal, button layout and reports on stale input and touch behavior informed our [independent DSU implementation](docs/relay.md). We followed the [Cemuhook UDP specification](https://github.com/v1993/cemuhook-protocol/tree/82bf8a8). The Wii U remains in the loop. Lichii's emulator, direct radio path and Toffee firmware are separate projects.

**[LizardByte and the Sunshine contributors](https://github.com/LizardByte/Sunshine)** maintain our reference host. They do the capture and encoding that make this possible. The user installs Sunshine separately. WarpU implements a small Bonjour client for the service Sunshine advertises, based on [Multicast DNS](https://www.rfc-editor.org/rfc/rfc6762) and [DNS-based service discovery](https://www.rfc-editor.org/rfc/rfc6763).

**Everyone who reported a freeze, an odd controller mapping or a failed pairing** gave us something to test. The [dated register](docs/donor-register.md) maps 294 public issues and pull requests to decisions, experiments or checks. It is a record of what we reviewed. Some items remain open, some describe different hardware and some still need a console. The [roadmap](docs/ROADMAP-1.0.md) records gaps.

![The in-app acknowledgement screen with the system font simulated](docs/credits.png)

## What WarpU adds

- **T01 and NG** added a GamePad-first wired profile, a performance overlay, SD telemetry with a separate writer, a desktop report and controls for video, audio and input timing.
- **RC1 through RC3** brought the transport and input experiments together, tracked frame ownership, added cancellation and recovery checks, and introduced named host profiles, an app grid, quick controls and wake packets.
- **RC3.1** introduced the reusable light UI and the IP editor with accelerated wheels, touch gestures and local hints.
- **RC3.2** adds the WarpU identity and SD layout, guarded migration, a computer picker, local-name resolution, pairing history and explicit discovery lifetimes. Home → Down → A shows the short credits on the console.

**Human-led, AI-assisted.** With 25 years in software engineering, **onesparecycle** sets the priorities, makes the design decisions and defines the tests. **Astra 6.3** helped develop, test and document WarpU. The test fixtures can catch a lost release event. They cannot tell us whether a game feels right at the far end of the living room. Please report WarpU regressions to this fork first.

## Building blocks and licenses

Thanks to **devkitPro, the WUT authors, the Aroma team** and the Wii U homebrew community. WarpU is based in part on the work of the [FreeType Team](https://freetype.org/). The renderer reads the system font from the console at runtime. A [DejaVu Sans subset](notices/DejaVu.txt) provides missing Cyrillic glyphs. The linked-screen artwork and wordmark are in [brand.svg](res/brand.svg).

The combined client is distributed under [GNU GPL v3](LICENSE). New files marked GPL-3.0-or-later allow later versions. The [notice index](notices/README.md) lists the separate licenses and attributions for bundled code, the SDK and linked libraries. Source headers retain their original terms. The SD distribution includes source, test fixtures and build scripts under Desktop. No warranty is offered. WarpU is an independent homebrew project. No endorsement by upstream contributors, Nintendo or Valve is implied.

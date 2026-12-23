# RC1 upstream issue and pull request register

See the [refreshed 295-item register](donor-register.md) for the RC2 through RC3.4 review, including the later Lichii hardware reports. The counts below are the original RC1 snapshot.

Public tracker snapshot from 22 December 2026. A PR has one entry even when GitHub returns it through both indexes. The three projects below supply the Wii U application, the relay design and the Steam transport. Library dependencies and unrelated reference apps are outside this review.

| Application | Issues | PRs | Open issues | Open PRs | Item decisions |
|---|---:|---:|---:|---:|---|
| GaryOderNichts/moonlight-wiiu | 80 | 11 | 41 | 4 | [1–45](donor-early.md) · [46–92](donor-recent.md) |
| Mendeln00/lichii-wiiu-gamepad | 80 | 120 | 20 | 3 | [1–100](lichii-001-100.md) · [101–200](lichii-101-200.md) |
| JoaoGabrielSantosFranco/steamlink-muos | 1 | 0 | 1 | 0 | [#1](https://github.com/JoaoGabrielSantosFranco/steamlink-muos/issues/1) asks where to report tested devices. Record Wii U results only after physical testing. |
| **Total** | **161** | **131** | **62** | **7** | **292 public items** |

We checked titles, descriptions, status and available discussion, including PR review timelines. For Moonlight, we also inspected the 11 PR file changes. For Lichii, we checked the 200 discussion records with 372 returned comments and the 120 PR timelines. We focused code review on the parts that intersect this client. No raw tracker dumps, user logs or identities are needed in this repo. The review does not certify every line of donor code.

Moonlight has no retrievable public #61. Its counts for #60 and #64 each exceed the retrieved discussion by one, including on a second lookup. Those missing contents remain unknown. All statuses belong to the donors at the time of review. No upstream issue was modified or closed.

## Decisions for RC1

| Topic | What changed or remains to test |
|---|---|
| Config and UI | Accept complete multiword titles, handle multiple hosts, reject invalid addresses, preserve the old pointer alias and offer an on-device editor. Compare first launch and normalized saves on the SD card. |
| Pairing and reconnect | Preserve existing identities, distinguish damaged files and use a main-thread stop path. Exercise two reconnects plus an abrupt host stop. Capture the first failing event and its timing. |
| Stylus and controllers | Compare absolute pointer_slop 0 and 6. Check a tap, drag, edge contact, long press and release. Verify external pad numbering and the host's Guide shortcut. |
| Lichii | Use a single DSU recipient on a trusted LAN. Check first-server pad zero, native 854 × 480 bounds, stale release and reconnect. Keep motion opt-in until hardware tests establish signs, units and drift. See the [relay guide](relay.md). |
| Audio and video | The Toffee radio pipeline uses a different encoder and audio transport. Reproduce clean and impaired runs separately. Check audio gaps, A/V drift, lost references and recovery under fast motion before transferring any encoder workaround. |
| Steam | Use a separate profile. A mock host exercises the transport. Desktop PIN completion, authentication against stock Steam, controller feedback, negotiated formats and physical decoding need live checks. See [Steam setup](steam.md). |
| Deferred | No microphone capture, TV-only switch, custom Sunshine port, host driver installation, virtual desktop management, remote bridge firmware or standalone controller mode. |

The [host test report](validation.md) and [console procedure](hardware.md) describe what would justify promoting this candidate.

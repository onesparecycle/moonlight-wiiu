# RC3.4 donor review · 23 December 2026

Compared the [RC3.3 index](donor-index.json) at commit `98fded6` with GitHub's public REST responses at 05:00–05:01 UTC. The refreshed [review register](donor-register.md) covers 295 items, including 161 issues and 134 pull requests.

| Tracker | Open issues | Closed issues | Open PRs | Closed without merge | Merged | Total |
|---|---:|---:|---:|---:|---:|---:|
| [Moonlight Wii U](https://github.com/GaryOderNichts/moonlight-wiiu/issues) | 41 | 39 | 4 | 3 | 4 | 91 |
| [Lichii Wii U GamePad](https://github.com/Mendeln00/lichii-wiiu-gamepad/issues) | 20 | 60 | 4 | 1 | 118 | 203 |
| [Steam Link for muOS](https://github.com/JoaoGabrielSantosFranco/steamlink-muos/issues) | 1 | 0 | 0 | 0 | 0 | 1 |

Queried all pages of `issues?state=all&per_page=100` and independently checked every PR against `pulls?state=all&per_page=100`. The two sets of PR numbers, states and update timestamps agreed. One item was new. Only one pre-existing item had a later update timestamp. All 294 older items remained visible.

## Switch controller feedback

- [Integration PR #203](https://github.com/Mendeln00/lichii-wiiu-gamepad/pull/203) at `85e9df5` is open. Its two changed files document the experiment and adjust a test script's comments. No discussion, inline comments or reviews were visible on the PR. The latest [#83 discussion](https://github.com/Mendeln00/lichii-wiiu-gamepad/issues/83#issuecomment-7967124294) reports that the GamePad accelerometer detected vibration during gameplay using a Toffee fork and a patched Lichii.
- [Emulator PR #3733](https://github.com/zortos293/Lichii/pull/3733) at `2cf8452` was still open. It proposes probing the four slots for motor counts. A sender should skip vibration when it receives no affirmative response. This separate emulator tracker is outside the three totals above. Its review raises questions about stopping vibration when a player is disabled and resetting output after socket recreation. Those are useful future tests. Neither the sender nor the Toffee receiver is part of WarpU.
- RC3.3 counted the optional [motor query](https://github.com/v1993/cemuhook-protocol/blob/82bf8a837cc7d2254e9257729f462a233d9ad184/README.md#L180-L209) as a rejected datagram. On a patched emulator, this could suggest broken input while normal reports continued. RC3.4 logs syntactically valid queries from the selected host as `dsu_motor_probes`. This is a whole-session count across slots. No query invokes a motor, triggers a capability response or grants or renews a controller lease. Actual motor commands remain unsupported.
- The [wire tests](../tests/dsu/test_wire.py) cover selectors, lengths, checksums and silent replies. The [loopback test](../tests/dsu_net/test.c) exercises a four-slot burst, normal input, a query during a lease, expiry, an unexpected source, malformed data, a motor command and counter reset. Real GamePad behavior is unverified.

## Metadata and missing evidence

The previous index classified 22 historical Lichii PRs as closed even though GitHub reports a merge timestamp. Corrected #1–3, #26, #28–29, #34–42, #48–51, #54, #56 and #61. Their update timestamps were unchanged. No new upstream changes were inferred from these corrections.

[Moonlight #61](https://github.com/GaryOderNichts/moonlight-wiiu/issues/61) still returned HTTP 404 from both the issue and pull request endpoints. [#60](https://github.com/GaryOderNichts/moonlight-wiiu/issues/60) reports one comment and returned zero. [#64](https://github.com/GaryOderNichts/moonlight-wiiu/issues/64) reports two and returned one. The missing content remains unknown. No private records were requested. The refreshed index keeps only repository codes, item numbers, type, state and update times.

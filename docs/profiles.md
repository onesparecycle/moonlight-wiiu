# Host profiles and presets

Use `moonlight-ng.conf` in the Moonlight app directory on the SD card. The flat
format still accepts up to eight `address` entries, a one-based `default_host`,
and settings shared by those entries. Use sections to give each host its own app,
transport, and tuning. L/R on Home walks the list in file order. Saving from Home
makes the selected host the startup default.

```ini
[general]
default_host = den
autostream = false
app = Desktop

[host.den]
name = Den PC
address = 192.168.1.40
protocol = sunshine
app = Steam Big Picture
preset = gamepad-fast

[host.tv]
name = TV PC
address = 192.168.1.41
protocol = sunshine
preset = tv-quality
bitrate = 6000

[host.steam-pc]
name = Steam PC
address = 192.168.1.42
protocol = steam
preset = living-room

[preset.living-room]
width = 854
height = 480
fps = 60
bitrate = 4000
```

A sectioned `default_host` uses the ID after `host.`. `name` is an optional menu
label of up to 63 bytes. IDs are case-insensitive, up to 31 ASCII letters, digits,
underscores or hyphens, with at least one non-digit. Host sections require an
IPv4 address or DNS name. Steam Remote Play requires a private IPv4 address and
a paired host. Its app selection is handled by Steam. Sunshine is the default
protocol and uses the exact Sunshine app title in `app`.

Each host starts with `[general]` and any flat settings above the first section.
The selected preset overrides those defaults, and explicit keys in `[host.ID]`
take precedence. Put `preset` in `[general]` to share a preset, or set
`preset = none` on a host to use the general settings directly. Presets accept
the video, audio, tuning and controls keys from the sample config. Set app titles,
addresses, protocol and `autostream` in the general or host sections as applicable.

| Built-in preset | Video | Display and frame selection | Input polling | Audio samples / queue |
| --- | --- | --- | --- | --- |
| `balanced` | 854×480 at 60 fps, 3500 kbps | TV and GamePad, normal frame selection | 8 ms | 1024 / 60 ms |
| `gamepad-fast` | 854×480 at 60 fps, 3500 kbps | GamePad only, newest completed frame | 4 ms | 512 / 40 ms |
| `tv-quality` | 1280×720 at 60 fps, 7000 kbps | TV and GamePad, normal frame selection | 8 ms | 1024 / 60 ms |

Add up to eight `[preset.ID]` sections. A custom section with a built-in ID
overrides the keys it defines and inherits the other values from the built-in.
A setting such as `bitrate = -1` stays automatic in a sectioned file and is
calculated for each host's effective resolution and frame rate on selection.

Menu edits to a sectioned host are kept when switching between hosts during the
same run. Saving writes those edits as host overrides and preserves preset
references. Flat addresses mixed into a sectioned file receive generated IDs on
save. The previous complete file is kept as `moonlight-ng.conf.bak`. An unresolved
default falls back to the first valid host. Invalid defaults disable automatic
startup for that run.
Automatic startup is also disabled for a run that recovers from the backup.

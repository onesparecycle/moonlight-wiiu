# Standalone IPv4 editor sample

This scripted C example draws a connection settings screen, an IPv4 wheel and a numeric keypad. It uses fictitious local and saved addresses. All interaction is simulated. The sample neither contacts a host nor writes connection settings.

## Build and run

On Debian or Ubuntu, install `build-essential pkg-config libfreetype-dev fonts-dejavu-core imagemagick`. From the project root run

```sh
sh samples/ip_editor/run.sh
```

Open `build/ip_editor/settings.png`, `wheel.png` and `keypad.png`. Pass an output directory as the first argument to write the three PNGs elsewhere. The script replaces files with those names.

```sh
SANITIZE=1 sh samples/ip_editor/run.sh /tmp/editor-preview
```

The optional sanitizer build enables ASan and UBSan. Leak detection defaults off for compatibility with traced hosts. If only the FreeType runtime is installed on Linux, set `FREETYPE_HEADERS` to an absolute directory containing compatible `ft2build.h` and `freetype/` headers.

## Using the example

- `sample.c` uses `system_ui.h` and `ip_editor.h`. Its settings view pairs `ui_screen` with `Font_EndCanvas`. The editor draws its own complete canvas. The same rectangle defines the highlighted control and its hit area.
- `ip_editor_open` copies the initial address and network. Keep the saved address array and strings alive while the editor is open.
- In an event loop, call `ip_editor_update` with a snapshot for each poll. Set `fresh` only for new controller samples and supply monotonic milliseconds in `wheel.now_ms`. The sample's `check` function asserts results from scripted events.
- On `IP_REDRAW`, call `ip_editor_draw`. On `IP_CONNECT`, format the result with `ip_format` and decide how to use it. On `IP_CANCEL`, discard the draft. Handle `IP_KEYBOARD` in the calling application. `IP_IDLE` needs no redraw.
- `host.c` runs the production FreeType renderer with the memory surface in `tests/menu/host.h`. It checks canvas locking, simulated TV and GamePad drawing, and untouched padding before exporting each frame.

The sample runs without a Wii U SDK or streaming libraries. The host font is DejaVu Sans. Verify font metrics, actual display scaling and controller feel on a console.

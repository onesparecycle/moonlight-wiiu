# Reusing the menu controls

Include `src/wiiu/system_ui.h` and keep `ui_geometry.h` alongside it. The geometry header also works alone for hit testing. The controls draw immediately. Your app stores focus, handles events and decides when to redraw.

Use a 1280 × 720 logical canvas with the origin at the top left. Map touch coordinates into the same space. The screen template reserves rows 0–93 for the title and rows 614–719 for the footer. Leave room inside the body for the top shadow. The menu uses 62 pixels of horizontal margin.

Supply the declarations in `font.h` and implement `Font_BeginCanvas`, `Font_EndCanvas`, `Font_Box`, `Font_TextWidth` and `Font_Label` for your renderer. Colors are 24-bit RGB. Mask out the optional FONT_LABEL_OUTLINE bit when drawing a plain title. Measure and draw with the same font and pixel size. Label coordinates specify the left edge and baseline. Clip or ellipsize text to the width supplied.

```c
#include "system_ui.h"

static const UiRect accept = {912, 633, 306, 65};

void draw_network(bool enabled)
{
    ui_screen("Network");  // Begins the canvas and paints the background.
    ui_action(accept, enabled ? UI_SELECTED : UI_DISABLED, 25, "A", "Connect");
    Font_EndCanvas();
}

bool tapped_connect(bool enabled, int x, int y)
{
    return enabled && ui_hit(accept, x, y);
}
```

Use the same rectangle for drawing and hit testing. Left and top edges are included. Right and bottom edges are excluded. The four-pixel shadow below a raised face is outside its hit area. `UI_DISABLED` changes appearance only. Ignore taps and controller actions for disabled controls in your input handler.

## Sizing controls

- For `ui_button`, allow the measured label width plus 12 pixels.
- For `ui_action`, the key badge width is the larger of the key width plus 15 and the font size plus 11. Allow the badge width plus the action width plus 21 pixels for the gap and margins.
- Leave at least 21 pixels in each dimension for a selected face. Give the text and badge additional room. The menu uses 45–65 pixel heights for most controls.
- `ui_mix` takes an integer from 0 to 256 inclusive. The endpoints select the first and second colors. `ui_gradient` fills a rounded rectangle vertically and clamps the radius to half the shorter side.

Run `sh tests/system_ui/run.sh` to check geometry and drawing calls without a device or font file. The menu harness in `tests/menu` checks actual text widths using FreeType and DejaVu Sans. Verify the target font and touch calibration on the device.

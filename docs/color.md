# Colour

Five settings adjust the game's picture on the SDR present path: brightness, contrast, saturation and gamma, chosen
through a colour profile. They are the **Colour** group on the F1 menu's Display tab, between Brightness and HDR, and
the `[display]` section of `xcx.ini` (`color_*`). All apply at once while playing, change no game files and save
nothing.

| Row | Key | Values | Default |
|---|---|---|---|
| Colour profile | `color_preset` | `default`, `vivid`, `clarity`, `custom` | `default` |
| Brightness | `color_brightness` | -30 to 30, % added | `0` |
| Contrast | `color_contrast` | 70 to 150, % | `100` |
| Saturation | `color_saturation` | 50 to 200, % | `100` |
| Gamma | `color_gamma` | 0.8 to 1.2, exponent | `1` |

At the defaults (0, 100, 100 and 1) nothing runs: the present records no pass and draws the game's image as before.
The three profiles write the four values:

| Profile | Brightness | Contrast | Saturation | Gamma |
|---|---|---|---|---|
| Game's own (`default`) | 0 | 100 | 100 | 1 |
| Vivid (OLED) (`vivid`) | 0 | 115 | 135 | 0.95 |
| Clarity (`clarity`) | 2 | 110 | 115 | 1 |

Vivid raises contrast and saturation and opens the shadows a little, made for OLED screens. Clarity raises contrast,
saturation and brightness slightly. Moving any of the four sliders makes the profile `custom`; choosing a profile
again sets the four values together.

## What the pass does

One compute pass (`runtime/shaders/color_grade.comp`, recorded by `runtime/vk_color.c`) reads the crop rectangle of
the game's picture and writes an RGBA16F image of its size, which FSR 1 (or Bilinear + sharpen) or the final bilinear
blit then scales to the window. It is the same pass TotK Recomp uses, with the same order and ranges: brightness is
added to every colour, contrast moves colours away from mid-grey, saturation mixes each colour against its Rec. 709
luma, then gamma is a power curve, and the result is clamped to 0..1.

The HUD is part of the game's picture, so it is adjusted with the scene. The F1 menu is drawn later, straight onto the
swapchain image, so it stays unadjusted. On an HDR10 swapchain (`hdr = 1` with HDR on) the PQ encode pass
(`vk_hdr_encode`) takes the image's place and the colour rows do not run; the adjustment is for the SDR path. The
in-game Brightness row (`brightness`) is separate: it changes the gain of the game's own final tonemap.

The values are read again whenever a setting changes, so edits through the menu or the test hooks take effect on the
next frame. When the pass is off it costs nothing; when it runs it adds one compute dispatch and one RGBA16F image the
size of the crop.

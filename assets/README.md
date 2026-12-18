# Assets

## QR Code
QR code was intitially generated at [https://www.qrcode-monkey.com/](https://www.qrcode-monkey.com/)

There is some subtle grey in it, so converted to flat black and white using [https://imageonline.io/black-white-converter/](https://imageonline.io/black-white-converter/)
to make the edges cleaner.

Resized to 199 by 199 (200 does not divide evenly into original size) at [https://imageresizer.com/](https://imageresizer.com/)

Then converted to qr_code.c via the LVGL image conversion script [here](../scripts/LVGLImage.py).

Used the following flags to the image conversion script:
```bash
lvgl-image --ofmt C --cf I1 -o ./apps/controller/src --name qr_code --background 0xFFFFFF
```

This created a 1BPP version of the image using white as the background (black as foreground).
The 1BPP was a significant space savings in flash memory over the 16 bits per pixel for RGB565.

## AO Embedded Logo
For this I used the [LVGL online converter](https://lvgl.io/tools/imageconverter) to convert the png to RGB565 (16BPP).

/*
 * Full-screen background image of the bottom display layer.
 *
 * The definition is generated at build time from assets/background.png by
 * tools/img2c.py (see src/app/CMakeLists.txt); its pixels go to the
 * ".bg_image" Flash section. Pixel format: CMake option APP_BG_FORMAT.
 */
#ifndef APP_ASSETS_BG_IMAGE_H
#define APP_ASSETS_BG_IMAGE_H

#include "lib/gfx.h"

extern const gfx_image_t g_bg_image;

#endif /* APP_ASSETS_BG_IMAGE_H */

#ifndef GUI_HANG_SITE_H
#define GUI_HANG_SITE_H

#include <stdint.h>

#define GUI_HANG_SITE_IDLE           0u
#define GUI_HANG_SITE_GIF_IN         1u
#define GUI_HANG_SITE_GIF_DEC        2u
#define GUI_HANG_SITE_GIF_REW_IN     3u
#define GUI_HANG_SITE_GIF_REW_DEC    4u
#define GUI_HANG_SITE_GIF_FB         5u
#define GUI_HANG_SITE_LCD_W_BASE   100u
#define GUI_HANG_SITE_LCD_O_BASE   200u
#define GUI_HANG_SITE_LCD_WL       300u
#define GUI_HANG_SITE_LCD_OL       301u

void gui_hang_site_set(uint32_t site);
uint32_t gui_hang_site_get(void);

#endif

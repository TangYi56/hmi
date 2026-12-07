#include "gui_hang_site.h"

static volatile uint32_t s_gui_hang_site;

void gui_hang_site_set(uint32_t site)
{
    s_gui_hang_site = site;
}

uint32_t gui_hang_site_get(void)
{
    return s_gui_hang_site;
}

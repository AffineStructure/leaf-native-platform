#include "wince.h"
#include "ce.h"

IMPORT(CreateCompatibleDC);
IMPORT(CreateDIBSection);
IMPORT(SelectObject);
IMPORT(DeleteObject);
IMPORT(DeleteDC);
IMPORT(BitBlt);
IMPORT(GetLocalTime);

int leaf_ce_open(LeafCE *c, uint32_t dc, uint32_t shadow[LEAF_SHADOW]) {
    if (!c || !dc || !shadow || c->memory_dc)
        return 0;
    c->target = dc;
    c->memory_dc = CE(CreateCompatibleDC, dc);
    if (!c->memory_dc)
        return 0;
    /* Top-down RGB565 DIB with three explicit BI_BITFIELDS masks. */
    const uint32_t info[13] = {40, 800, (uint32_t)-480, 0x00100001, 3,     768000, 0, 0,
                               0,  0,   0xf800,         0x07e0,     0x001f};
    uint32_t bits = 0;
    c->bitmap = CE(CreateDIBSection, dc, U(info), 0, U(&bits), 0, 0);
    if (!c->bitmap || !bits) {
        leaf_ce_close(c);
        return 0;
    }
    c->previous = CE(SelectObject, c->memory_dc, c->bitmap);
    if (c->previous == 0 || c->previous == 0xffffffffu) {
        c->previous = 0;
        leaf_ce_close(c);
        return 0;
    }
    c->display.lcd = (volatile uint32_t *)bits;
    c->display.shadow = shadow;
    c->display.valid = 0;
    for (unsigned i = 0; i < LEAF_SCREEN_WORDS; i++)
        c->display.lcd[i] = 0;
    return 1;
}
int leaf_ce_present(LeafCE *c, const uint32_t pixels[LEAF_PIXELS]) {
    if (!c || !c->display.lcd || !pixels)
        return 0;
    leaf_blit(&c->display, pixels);
    return CE(BitBlt, c->target, 0, 0, 800, 480, c->memory_dc, 0, 0, 0x00cc0020u) != 0;
}
void leaf_ce_close(LeafCE *c) {
    if (!c)
        return;
    if (c->previous)
        CE(SelectObject, c->memory_dc, c->previous);
    if (c->bitmap)
        CE(DeleteObject, c->bitmap);
    if (c->memory_dc)
        CE(DeleteDC, c->memory_dc);
    c->target = c->memory_dc = c->previous = c->bitmap = 0;
    c->display.valid = 0;
    c->display.lcd = 0;
    c->display.shadow = 0;
}
int leaf_ce_clock(uint8_t bcd[7]) {
    LeafTime now;
    CE(GetLocalTime, U(&now));
    return leaf_rtc(&now, bcd);
}

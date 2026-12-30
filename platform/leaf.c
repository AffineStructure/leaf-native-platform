#include "leaf.h"
int leaf_input(LeafInput *in, uint32_t frame, unsigned byte) {
    if (byte == '!') {
        in->held = in->keys = 0;
        return 1;
    }
    if (byte >= 'A' && byte <= 'J') {
        unsigned i = byte - 'A';
        in->held |= 1u << i;
        in->keys |= 1u << i;
        in->pressed_at[i] = frame;
        return 1;
    }
    if (byte >= 'a' && byte <= 'j') {
        in->held &= ~(1u << (byte - 'a'));
        return 1;
    }
    return 0;
}
uint16_t leaf_buttons(LeafInput *in, uint32_t frame) {
    for (unsigned i = 0; i < LEAF_KEYS; i++)
        if (!(in->held & (1u << i)) && frame - in->pressed_at[i] >= 2)
            in->keys &= ~(1u << i);
    return in->keys;
}
void leaf_pause(LeafLoop *loop, int paused) {
    loop->paused = !!paused;
    loop->pending = 0;
    leaf_input(&loop->input, loop->frames, '!');
}
void leaf_tick(LeafLoop *loop) {
    if (loop->paused)
        return;
    if (loop->pending < LEAF_MAX_TICKS)
        ++loop->pending;
    else
        ++loop->dropped_ticks;
}
int leaf_frame_keep(LeafLoop *loop, const LeafApp *app, uint32_t *pixels, unsigned keep) {
    if (!loop || !app || !pixels || !app->step || !app->render || !app->present ||
        !app->vblank || !app->audio_tick)
        return -1;
    if (loop->paused || !loop->pending)
        return 0;
    unsigned deferred = loop->pending - 1;
    if (deferred > keep)
        deferred = keep;
    unsigned ticks = loop->pending - deferred;
    loop->pending = deferred;
    app->step(app->user, leaf_buttons(&loop->input, loop->frames));
    app->render(app->user, pixels);
    app->present(app->user, pixels);
    /* The normal vblank also processes one sound tick. Extra sound ticks
       maintain audio time without advancing game logic or omitting a draw. */
    app->vblank(app->user);
    for (unsigned i = 1; i < ticks; i++)
        app->audio_tick(app->user);
    loop->ticks += ticks;
    ++loop->frames;
    return 1;
}
int leaf_frame(LeafLoop *loop, const LeafApp *app, uint32_t *pixels) {
    return leaf_frame_keep(loop, app, pixels, 0);
}
void leaf_blit(LeafDisplay *surface, const uint32_t *src) { leaf_blit_rows(surface, src, 0); }
void leaf_blit_rows(LeafDisplay *surface, const uint32_t *src, const uint8_t *dirty) {
    uint32_t *last = surface->shadow;
    volatile uint32_t *dst = surface->lcd + 20;
    for (unsigned y = 0; y < LEAF_H; y++) {
        if (surface->valid && dirty && !dirty[y]) {
            src += LEAF_W;
            last += LEAF_W / 2;
            if (y + 1 < LEAF_H)
                dst += 1200;
            continue;
        }
        volatile uint32_t *d = dst;
        for (unsigned x = 0; x < LEAF_W / 2; x++, d += 3, last++) {
            unsigned l = *src++ & 65535u, r = *src++ & 65535u, pair = l | (r << 16);
            if (surface->valid && *last == pair)
                continue;
            *last = pair;
            d[0] = d[400] = d[800] = l | (l << 16);
            d[1] = d[401] = d[801] = pair;
            d[2] = d[402] = d[802] = r | (r << 16);
        }
        if (y + 1 < LEAF_H)
            dst += 1200;
    }
    surface->valid = 1;
}
uint32_t leaf_hash(const void *data, size_t n) {
    const uint8_t *p = data;
    uint32_t h = 2166136261u;
    while (n--)
        h = (h ^ *p++) * 16777619u;
    return h;
}
static uint8_t bcd(unsigned v) { return (uint8_t)(v / 10 * 16 + v % 10); }
int leaf_rtc(const LeafTime *s, uint8_t out[7]) {
    static const uint8_t days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (!out || !s || s->year < 2000 || s->year > 2099 || s->month < 1 || s->month > 12 ||
        s->day < 1 || s->weekday > 6 || s->hour > 23 || s->minute > 59 || s->second > 60)
        return 0;
    unsigned end = days[s->month - 1] + (s->month == 2 && s->year % 4 == 0);
    if (s->day > end)
        return 0;
    out[0] = bcd(s->year - 2000);
    out[1] = bcd(s->month);
    out[2] = bcd(s->day);
    out[3] = (uint8_t)s->weekday;
    out[4] = bcd(s->hour);
    out[5] = bcd(s->minute);
    out[6] = bcd(s->second > 59 ? 59 : s->second);
    return 1;
}

#ifndef LEAF_PLATFORM_H
#define LEAF_PLATFORM_H
#include <stddef.h>
#include <stdint.h>

enum {
    LEAF_W = 240,
    LEAF_H = 160,
    LEAF_PIXELS = LEAF_W * LEAF_H,
    LEAF_SHADOW = LEAF_PIXELS / 2,
    LEAF_SCREEN_WORDS = 400 * 480,
    LEAF_KEYS = 10,
    LEAF_MAX_TICKS = 24
};
enum {
    LEAF_A = 1,
    LEAF_B = 2,
    LEAF_SELECT = 4,
    LEAF_START = 8,
    LEAF_RIGHT = 16,
    LEAF_LEFT = 32,
    LEAF_UP = 64,
    LEAF_DOWN = 128,
    LEAF_R = 256,
    LEAF_L = 512
};
typedef struct {
    uint32_t pressed_at[LEAF_KEYS];
    uint16_t keys, held;
} LeafInput;
typedef struct {
    volatile uint32_t *lcd;
    uint32_t *shadow;
    unsigned valid;
} LeafDisplay;
typedef struct {
    uint32_t frames, ticks, dropped_ticks;
    unsigned pending, paused;
    LeafInput input;
} LeafLoop;
typedef struct {
    void *user;
    void (*step)(void *, uint16_t);
    void (*render)(void *, uint32_t *);
    void (*present)(void *, const uint32_t *);
    void (*vblank)(void *);
    void (*audio_tick)(void *);
} LeafApp;

/* A..J press a button, a..j release it. ! releases everything immediately. */
int leaf_input(LeafInput *, uint32_t frame, unsigned byte);
uint16_t leaf_buttons(LeafInput *, uint32_t frame);
void leaf_pause(LeafLoop *, int paused);
void leaf_tick(LeafLoop *);
/* Returns 1 after one presentation, 0 when waiting and -1 on invalid callbacks. */
int leaf_frame(LeafLoop *, const LeafApp *, uint32_t *pixels);

/* Preserve up to keep elapsed ticks for future game updates. LEAF_MAX_TICKS
   selects one update and one audio tick at a time. Zero is the leaf_frame policy. */
int leaf_frame_keep(LeafLoop *, const LeafApp *, uint32_t *pixels, unsigned keep);

/* Aligned little-endian words. Source pixels have RGB565 in the low half.
   The application owns the 800 x 480 surface and clears both side margins. */
void leaf_blit(LeafDisplay *, const uint32_t *pixels);
/* If dirty is non-null, each nonzero byte marks a source row to process.
   An invalid surface always triggers a full repaint. */
void leaf_blit_rows(LeafDisplay *, const uint32_t *, const uint8_t *dirty);
uint32_t leaf_hash(const void *, size_t);
typedef struct {
    uint16_t year, month, weekday, day, hour, minute, second, ms;
} LeafTime;
/* Convert an OS local time to year, month, day, weekday, hour, minute, second. */
int leaf_rtc(const LeafTime *, uint8_t bcd[7]);
#endif

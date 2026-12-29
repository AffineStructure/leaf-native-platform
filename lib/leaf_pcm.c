#include "leaf_pcm.h"
#define ONE (1u << 23)
static int sample(LeafCache *c, const int8_t *src, uint32_t pos, const int8_t *delta) {
    uint32_t block = pos >> 6;
    if (c->base != src || c->block != block) {
        const uint8_t *ptr = (const uint8_t *)src + block * 33;
        uint8_t cur = ptr[0];
        c->base = src;
        c->block = block;
        c->samples[0] = (int8_t)cur;
        for (unsigned k = 1; k < 64; k++) {
            unsigned m = ptr[1 + ((k - 1) >> 1)];
            cur += delta[(k & 1) ? (m & 15) : (m >> 4)];
            c->samples[k] = (int8_t)cur;
        }
    }
    return c->samples[pos & 63];
}
void leaf_clear(LeafPair *bus, unsigned n) {
    for (unsigned i = 0; i < n; i++) {
        bus[i].l = 0;
        bus[i].r = 0;
    }
}
int leaf_voice(LeafPair *bus, unsigned n, LeafVoice *v, LeafCache *cache, const int8_t *delta,
               int mix) {
    if (!v->source || !v->length || v->pos >= v->length || !v->step || v->frac >= ONE ||
        (v->looping && v->loop >= v->length) || (v->compressed && (!delta || !cache)))
        return 0;
    uint32_t p = v->pos, frac = v->frac;
    for (unsigned i = 0; i < n; i++) {
        if (mix) {
            int s = v->compressed ? sample(cache, v->source, p, delta) : v->source[p];
            bus[i].l += s * v->left;
            bus[i].r += s * v->right;
        }
        uint32_t increment = (v->step >> 23);
        frac += v->step & (ONE - 1);
        increment += frac >> 23;
        frac &= ONE - 1;
        if (v->reverse) {
            if (increment > p) {
                v->frac = 0;
                v->pos = v->length;
                return 0;
            }
            p -= increment;
        } else if (increment >= v->length - p) {
            if (!v->looping) {
                v->frac = 0;
                v->pos = v->length;
                return 0;
            }
            p = v->loop + (increment - (v->length - p)) % (v->length - v->loop);
        } else
            p += increment;
    }
    v->pos = p;
    v->frac = frac;
    return 1;
}
/* Phase is unsigned 8.24. Channel types 0/1=pulse, 2=wave, 3=noise. */
void leaf_chip(LeafPair *bus, unsigned n, LeafChip *c, unsigned kind, unsigned rate,
               unsigned shape, int l, int r, const uint8_t *wave) {
    static const unsigned duty[4] = {1, 2, 4, 6};
    if (kind == 2 && !wave)
        return;
    if (!c->noise)
        c->noise = 0x7fff;
    for (unsigned i = 0; i < n; i++) {
        unsigned phase = c->phase;
        int s;
        c->phase = (phase + rate) & 0xffffffu;
        if (kind == 3) {
            unsigned changes = (phase + rate) >> 24;
            while (changes--) {
                unsigned bit = (c->noise ^ (c->noise >> 1)) & 1;
                c->noise = (c->noise >> 1) | (bit << 14);
                if (shape & 8)
                    c->noise = (c->noise & ~64u) | (bit << 6);
            }
            s = (c->noise & 1) ? -8 : 8;
        } else if (kind == 2) {
            unsigned k = phase >> 19;
            s = (int)((wave[k >> 1] >> ((k & 1) ? 0 : 4)) & 15) - 8;
        } else
            s = (phase >> 21) < duty[shape & 3] ? 8 : -8;
        bus[i].l += s * l;
        bus[i].r += s * r;
    }
}
static int limiter(int x, LeafStats *s) {
    if (x > 31000 || x < -31000) {
        s->clips++;
        return x < 0 ? -31000 : 31000;
    }
    return x;
}
/* Linear sample-rate conversion, DC blocking, attenuation and clipping telemetry.
 * Pack low-left / high-right. A full block must fit before any samples are emitted. */
unsigned leaf_output(LeafOutput *o, const LeafPair *in, unsigned n, uint32_t *out,
                     unsigned count, LeafStats *stats) {
    if (!n || !count || n > LEAF_FRAMES || count > 2048)
        return 0;
    unsigned step = (n << 16) / count, t = 0;
    int pl = o->prev_l, pr = o->prev_r, dl = o->dc_l, dr = o->dc_r;
    for (unsigned j = 0; j < count; j++, t += step) {
        unsigned k = t >> 16, f = (t >> 8) & 255;
        int l = in[k].l >> 1, r = in[k].r >> 1;
        if (k + 1 < n) {
            l += (((in[k + 1].l >> 1) - l) * (int)f) >> 8;
            r += (((in[k + 1].r >> 1) - r) * (int)f) >> 8;
        }
        dl += l - pl - (dl >> 8);
        dr += r - pr - (dr >> 8);
        pl = l;
        pr = r;
        int a = limiter(dl, stats), b = limiter(dr, stats);
        unsigned peak = a < 0 ? -a : a;
        unsigned right = b < 0 ? -b : b;
        if (right > peak)
            peak = right;
        if (peak > stats->peak)
            stats->peak = peak;
        stats->active += (peak > 12);
        out[j] = (uint16_t)a | ((uint32_t)(uint16_t)b << 16);
    }
    o->prev_l = pl;
    o->prev_r = pr;
    o->dc_l = dl;
    o->dc_r = dr;
    stats->frames += count;
    return count;
}

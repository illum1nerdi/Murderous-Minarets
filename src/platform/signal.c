#include "signal.h"

/* The console emits 8 samples per pixel and 12 per turn of the color wave. */
enum { PER_PIXEL = 8, PER_TURN = 12, MARGIN = 48, LINE = VIEW_W * PER_PIXEL, PER_OUT = LINE / SIGNAL_W };

/* Filter widths in samples. A luma width of one full turn cancels the color wave
 * in flat areas, and lets it leak through at edges. */
static const struct { int luma, chroma; } FILTERS[SIGNAL_COUNT] = {
    [SIGNAL_RCA] = { PER_TURN, PER_TURN * 2 },
};

/* Where the television places zero hue, in samples, and its color control. */
static const float TINT = 3.8f, SATURATION = 1.0f;

static float wave[64][PER_TURN], carrier_i[PER_TURN], carrier_q[PER_TURN];

static void prepare(void) {
    /* Measured voltages of the two halves of the wave, by brightness row. */
    static const float low[4] = { 0.350f, 0.518f, 0.962f, 1.550f }, high[4] = { 1.094f, 1.506f, 1.962f, 1.962f };
    const float black = 0.518f, white = 1.962f;
    for (int color = 0; color < 64; color++) {
        const int hue = color & 15, row = hue > 13 ? 1 : color >> 4;
        const float lo = hue == 0 ? high[row] : low[row], hi = hue >= 13 ? low[row] : high[row];
        for (int p = 0; p < PER_TURN; p++) wave[color][p] = (((hue + p) % PER_TURN < 6 ? hi : lo) - black) / (white - black);
    }
    for (int p = 0; p < PER_TURN; p++) {
        carrier_i[p] = SDL_cosf(((float)p + TINT) * SDL_PI_F / 6);
        carrier_q[p] = SDL_sinf(((float)p + TINT) * SDL_PI_F / 6);
    }
}

static uint32_t channel(float v) {
    return v <= 0 ? 0 : v >= 1 ? 255 : (uint32_t)(v * 255 + 0.5f);
}

void signal_decode(uint8_t view[VIEW_H][VIEW_W], SignalQuality quality, unsigned tick, uint32_t *out, int pitch) {
    if (carrier_i[0] == 0) prepare();
    const int luma = FILTERS[quality].luma / 2, chroma = FILTERS[quality].chroma / 2;
    const float luma_scale = 0.5f / (float)luma, chroma_scale = SATURATION / (float)chroma;

    for (int y = 0; y < VIEW_H; y++) {
        /* Running totals, so that any filter width costs two lookups. */
        static float sum_y[LINE + MARGIN * 2 + 1], sum_i[LINE + MARGIN * 2 + 1], sum_q[LINE + MARGIN * 2 + 1];
        float total_y = 0, total_i = 0, total_q = 0;
        int phase = (int)((unsigned)y * 4 + (tick & 1) * 4) % PER_TURN;
        for (int s = 0; s < LINE + MARGIN * 2; s++) {
            const int x = SDL_clamp((s - MARGIN) >> 3, 0, VIEW_W - 1);
            const float v = wave[view[y][x] & 63][phase];
            sum_y[s] = total_y;
            sum_i[s] = total_i;
            sum_q[s] = total_q;
            total_y += v;
            total_i += v * carrier_i[phase];
            total_q += v * carrier_q[phase];
            if (++phase == PER_TURN) phase = 0;
        }
        uint32_t *row = (uint32_t *)((uint8_t *)out + y * pitch);
        for (int x = 0; x < SIGNAL_W; x++) {
            const int s = MARGIN + x * PER_OUT + PER_OUT / 2;
            const float l = (sum_y[s + luma] - sum_y[s - luma]) * luma_scale;
            const float i = (sum_i[s + chroma] - sum_i[s - chroma]) * chroma_scale;
            const float q = (sum_q[s + chroma] - sum_q[s - chroma]) * chroma_scale;
            row[x] = 0xFF000000u | channel(l + 0.9469f * i + 0.6236f * q) << 16 | channel(l - 0.2748f * i - 0.6357f * q) << 8 |
                     channel(l - 1.1085f * i + 1.7090f * q);
        }
    }
}

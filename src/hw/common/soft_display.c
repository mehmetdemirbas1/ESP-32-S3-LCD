#include "hw/soft_display.h"

#include <string.h>

#include "port/hal_time.h"

/* --- Rectangles ------------------------------------------------------------- */

static bool rect_empty(const soft_rect_t *r)
{
    return r->x0 >= r->x1 || r->y0 >= r->y1;
}

static uint32_t rect_area(const soft_rect_t *r)
{
    return rect_empty(r) ? 0u : (uint32_t)(r->x1 - r->x0) * (uint32_t)(r->y1 - r->y0);
}

static soft_rect_t rect_union(const soft_rect_t *a, const soft_rect_t *b)
{
    soft_rect_t u;

    u.x0 = (a->x0 < b->x0) ? a->x0 : b->x0;
    u.y0 = (a->y0 < b->y0) ? a->y0 : b->y0;
    u.x1 = (a->x1 > b->x1) ? a->x1 : b->x1;
    u.y1 = (a->y1 > b->y1) ? a->y1 : b->y1;
    return u;
}

/* Overlapping or touching: merging them costs no extra pixels in between. */
static bool rect_touches(const soft_rect_t *a, const soft_rect_t *b)
{
    return a->x0 <= b->x1 && b->x0 <= a->x1 && a->y0 <= b->y1 && b->y0 <= a->y1;
}

/* Screen rectangle from a position and size; clipped to the screen. */
static soft_rect_t rect_make(const soft_display_t *sd, int32_t x, int32_t y, int32_t width,
                             int32_t height)
{
    soft_rect_t r = { 0, 0, 0, 0 };
    int64_t     x1 = (int64_t)x + width;
    int64_t     y1 = (int64_t)y + height;

    if (x < 0) {
        x = 0;
    }
    if (y < 0) {
        y = 0;
    }
    if (x1 > sd->width) {
        x1 = sd->width;
    }
    if (y1 > sd->height) {
        y1 = sd->height;
    }
    if ((int64_t)x < x1 && (int64_t)y < y1) {
        r.x0 = (uint16_t)x;
        r.y0 = (uint16_t)y;
        r.x1 = (uint16_t)x1;
        r.y1 = (uint16_t)y1;
    }
    return r;
}

static void dirty_add(soft_display_t *sd, soft_rect_t r)
{
    size_t   best = 0;
    uint32_t best_growth = UINT32_MAX;

    if (rect_empty(&r)) {
        return;
    }
    for (size_t i = 0; i < sd->dirty_count; i++) {
        if (rect_touches(&sd->dirty[i], &r)) {
            sd->dirty[i] = rect_union(&sd->dirty[i], &r);
            return;
        }
    }
    if (sd->dirty_count < SOFT_DISPLAY_DIRTY_MAX) {
        sd->dirty[sd->dirty_count++] = r;
        return;
    }
    /* List full: grow the rectangle that needs the fewest extra pixels. */
    for (size_t i = 0; i < sd->dirty_count; i++) {
        soft_rect_t u = rect_union(&sd->dirty[i], &r);
        uint32_t    growth = rect_area(&u) - rect_area(&sd->dirty[i]);

        if (growth < best_growth) {
            best_growth = growth;
            best = i;
        }
    }
    sd->dirty[best] = rect_union(&sd->dirty[best], &r);
}

static void dirty_all(soft_display_t *sd)
{
    sd->dirty_count = 0;
    dirty_add(sd, rect_make(sd, 0, 0, sd->width, sd->height));
}

static soft_rect_t layer_window(const soft_display_t *sd, const soft_layer_t *layer)
{
    return rect_make(sd, layer->cfg.x, layer->cfg.y, layer->cfg.width, layer->cfg.height);
}

static void dirty_layer(soft_display_t *sd, const soft_layer_t *layer)
{
    if (layer->configured && layer->enabled) {
        dirty_add(sd, layer_window(sd, layer));
    }
}

/* --- Pixels ----------------------------------------------------------------- */

/* over on top of under with alpha 0..255. */
static inline uint16_t blend565(uint16_t under, uint16_t over, uint32_t alpha)
{
    uint32_t inv = 255u - alpha;
    uint32_t r = ((((uint32_t)over >> 11) & 0x1Fu) * alpha + (((uint32_t)under >> 11) & 0x1Fu) * inv) / 255u;
    uint32_t g = ((((uint32_t)over >> 5) & 0x3Fu) * alpha + (((uint32_t)under >> 5) & 0x3Fu) * inv) / 255u;
    uint32_t b = (((uint32_t)over & 0x1Fu) * alpha + ((uint32_t)under & 0x1Fu) * inv) / 255u;

    return (uint16_t)((r << 11) | (g << 5) | b);
}

static inline uint16_t rgb_to_565(uint32_t r, uint32_t g, uint32_t b)
{
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

static bool palette_format(display_pixfmt_t format)
{
    return format == DISPLAY_PIXFMT_L8 || format == DISPLAY_PIXFMT_AL44;
}

static void layer_update_entry(soft_layer_t *layer, uint32_t index, uint32_t rgb)
{
    rgb &= 0x00FFFFFFu;
    layer->palette[index] = rgb;
    layer->lut[index] = soft_display_rgb565(rgb);
    /* Compared after the palette lookup (see hal_display.h on portability). */
    layer->transparent[index] =
        (layer->cfg.color_key_enable && rgb == (layer->cfg.color_key_rgb & 0x00FFFFFFu)) ? 1u : 0u;
}

static void layer_refresh_key(soft_layer_t *layer)
{
    for (uint32_t i = 0; i < SOFT_DISPLAY_PALETTE_SIZE; i++) {
        layer_update_entry(layer, i, layer->palette[i]);
    }
    layer->key565 = soft_display_rgb565(layer->cfg.color_key_rgb);
}

/* Bounding box of every palette index, from one pass over the buffer. */
static void layer_scan_boxes(soft_layer_t *layer)
{
    const display_layer_cfg_t *cfg = &layer->cfg;
    const uint8_t             *src = cfg->buffer;
    uint8_t                    mask = (cfg->format == DISPLAY_PIXFMT_AL44) ? 0x0Fu : 0xFFu;

    for (uint32_t i = 0; i < SOFT_DISPLAY_PALETTE_SIZE; i++) {
        layer->boxes[i] = (soft_rect_t){ UINT16_MAX, UINT16_MAX, 0, 0 };
    }
    for (uint32_t y = 0; y < cfg->height; y++) {
        const uint8_t *row = &src[(size_t)y * cfg->width];
        uint16_t       sy = (uint16_t)(cfg->y + y);

        for (uint32_t x = 0; x < cfg->width; x++) {
            soft_rect_t *box = &layer->boxes[row[x] & mask];
            uint16_t     sx = (uint16_t)(cfg->x + x);

            if (sx < box->x0) {
                box->x0 = sx;
            }
            if (sx >= box->x1) {
                box->x1 = (uint16_t)(sx + 1u);
            }
            if (sy < box->y0) {
                box->y0 = sy;
            }
            box->y1 = (uint16_t)(sy + 1u); /* rows come in increasing order */
        }
    }
    layer->boxes_valid = true;
}

/* Draws the part of `layer` on screen row y, columns x0..x1-1, over line[]. */
static void layer_compose_span(const soft_layer_t *layer, uint16_t y, uint16_t x0, uint16_t x1,
                               uint16_t *line)
{
    const display_layer_cfg_t *cfg = &layer->cfg;
    uint32_t                   lx0 = cfg->x;
    uint32_t                   lx1 = (uint32_t)cfg->x + cfg->width;
    uint32_t                   from = (x0 > lx0) ? x0 : lx0;
    uint32_t                   to = (x1 < lx1) ? x1 : lx1;
    uint32_t                   alpha = cfg->alpha;
    uint32_t                   bytes = display_pixfmt_bytes(cfg->format);
    const uint8_t             *src;

    if (!layer->configured || !layer->enabled || alpha == 0u || from >= to || y < cfg->y ||
        y >= (uint32_t)cfg->y + cfg->height) {
        return;
    }
    src = (const uint8_t *)cfg->buffer +
          ((size_t)(y - cfg->y) * cfg->width + (from - lx0)) * bytes;

    switch (cfg->format) {
    case DISPLAY_PIXFMT_L8:
        if (alpha == 255u) {
            /* The common case (UI layer, background image): table lookups only. */
            for (uint32_t x = from; x < to; x++) {
                uint8_t idx = *src++;

                if (!layer->transparent[idx]) {
                    line[x] = layer->lut[idx];
                }
            }
        } else {
            for (uint32_t x = from; x < to; x++) {
                uint8_t idx = *src++;

                if (!layer->transparent[idx]) {
                    line[x] = blend565(line[x], layer->lut[idx], alpha);
                }
            }
        }
        break;

    case DISPLAY_PIXFMT_AL44:
        for (uint32_t x = from; x < to; x++) {
            uint8_t  p = *src++;
            uint32_t a = ((uint32_t)(p >> 4) * 17u * alpha) / 255u;

            if (a != 0u && !layer->transparent[p & 0x0Fu]) {
                line[x] = (a == 255u) ? layer->lut[p & 0x0Fu]
                                      : blend565(line[x], layer->lut[p & 0x0Fu], a);
            }
        }
        break;

    case DISPLAY_PIXFMT_RGB565:
        for (uint32_t x = from; x < to; x++, src += 2) {
            uint16_t c = (uint16_t)(src[0] | ((uint16_t)src[1] << 8)); /* little endian, any alignment */

            if (cfg->color_key_enable && c == layer->key565) {
                continue;
            }
            line[x] = (alpha == 255u) ? c : blend565(line[x], c, alpha);
        }
        break;

    case DISPLAY_PIXFMT_RGB888:
        for (uint32_t x = from; x < to; x++, src += 3) {
            uint32_t rgb = (uint32_t)src[0] | ((uint32_t)src[1] << 8) | ((uint32_t)src[2] << 16);
            uint16_t c = rgb_to_565(src[2], src[1], src[0]);

            if (cfg->color_key_enable && rgb == (cfg->color_key_rgb & 0x00FFFFFFu)) {
                continue;
            }
            line[x] = (alpha == 255u) ? c : blend565(line[x], c, alpha);
        }
        break;

    case DISPLAY_PIXFMT_ARGB8888:
        for (uint32_t x = from; x < to; x++, src += 4) {
            uint32_t rgb = (uint32_t)src[0] | ((uint32_t)src[1] << 8) | ((uint32_t)src[2] << 16);
            uint32_t a = ((uint32_t)src[3] * alpha) / 255u;

            if (a == 0u || (cfg->color_key_enable && rgb == (cfg->color_key_rgb & 0x00FFFFFFu))) {
                continue;
            }
            line[x] = (a == 255u) ? rgb_to_565(src[2], src[1], src[0])
                                  : blend565(line[x], rgb_to_565(src[2], src[1], src[0]), a);
        }
        break;

    default:
        break;
    }
}

static void compose_rect(soft_display_t *sd, const soft_rect_t *r)
{
    uint16_t *line = sd->line;
    size_t    bytes = (size_t)(r->x1 - r->x0) * sizeof(uint16_t);

    for (uint16_t y = r->y0; y < r->y1; y++) {
        for (uint16_t x = r->x0; x < r->x1; x++) {
            line[x] = sd->background;
        }
        for (uint32_t i = 0; i < SOFT_DISPLAY_LAYERS; i++) {
            layer_compose_span(&sd->layers[i], y, r->x0, r->x1, line);
        }
        memcpy(&sd->fb[(size_t)y * sd->width + r->x0], &line[r->x0], bytes);
    }
    if (sd->backend->written != NULL) {
        sd->backend->written(sd->backend->ctx, r->x0, r->y0, (uint16_t)(r->x1 - r->x0),
                             (uint16_t)(r->y1 - r->y0));
    }
    sd->counters.composed_pixels += rect_area(r);
    sd->counters.composed_rects++;
}

void soft_display_compose(soft_display_t *sd)
{
    uint64_t start_us;
    uint32_t took_us;

    if (sd == NULL || !sd->ready || sd->dirty_count == 0u) {
        return;
    }
    start_us = hal_time_us();
    for (size_t i = 0; i < sd->dirty_count; i++) {
        compose_rect(sd, &sd->dirty[i]);
    }
    sd->dirty_count = 0;
    took_us = (uint32_t)(hal_time_us() - start_us);
    if (took_us > sd->counters.compose_us_max) {
        sd->counters.compose_us_max = took_us;
    }
}

void soft_display_get_counters(soft_display_t *sd, soft_display_counters_t *counters)
{
    if (sd == NULL || counters == NULL) {
        return;
    }
    *counters = sd->counters;
    sd->counters.compose_us_max = 0;
}

/* --- hal_display ops ------------------------------------------------------------ */

static status_t sd_init(void *ctx, const panel_desc_t *panel)
{
    soft_display_t *sd = ctx;
    uint16_t       *fb = NULL;
    status_t        st;

    if (panel == NULL || panel->timing.h_active == 0u || panel->timing.v_active == 0u) {
        return STATUS_INVALID_ARG;
    }
    if (sd->ready) {
        return STATUS_BUSY;
    }
    if (panel->timing.h_active > SOFT_DISPLAY_MAX_WIDTH) {
        return STATUS_NOT_SUPPORTED;
    }
    st = sd->backend->start(sd->backend->ctx, panel, &fb);
    if (st != STATUS_OK) {
        return st;
    }
    if (fb == NULL) {
        return STATUS_ERROR;
    }
    sd->panel = panel;
    sd->fb = fb;
    sd->width = panel->timing.h_active;
    sd->height = panel->timing.v_active;
    sd->background = 0;
    memset(sd->layers, 0, sizeof(sd->layers));
    memset(&sd->counters, 0, sizeof(sd->counters));
    sd->ready = true;
    dirty_all(sd);
    return STATUS_OK;
}

static status_t sd_deinit(void *ctx)
{
    soft_display_t *sd = ctx;

    if (!sd->ready) {
        return STATUS_NOT_READY;
    }
    sd->ready = false;
    sd->dirty_count = 0;
    return sd->backend->stop(sd->backend->ctx);
}

static status_t sd_get_caps(void *ctx, display_caps_t *caps)
{
    (void)ctx;
    if (caps == NULL) {
        return STATUS_INVALID_ARG;
    }
    caps->layer_count = SOFT_DISPLAY_LAYERS;
    caps->pixfmt_mask = (1u << DISPLAY_PIXFMT_L8) | (1u << DISPLAY_PIXFMT_AL44) |
                        (1u << DISPLAY_PIXFMT_RGB565) | (1u << DISPLAY_PIXFMT_RGB888) |
                        (1u << DISPLAY_PIXFMT_ARGB8888);
    caps->palette    = true;
    caps->color_key  = true;
    caps->vsync_wait = true;
    return STATUS_OK;
}

static status_t sd_set_background(void *ctx, uint32_t rgb)
{
    soft_display_t *sd = ctx;
    uint16_t        c = soft_display_rgb565(rgb);

    if (!sd->ready) {
        return STATUS_NOT_READY;
    }
    if (c != sd->background) {
        sd->background = c;
        dirty_all(sd);
    }
    return STATUS_OK;
}

static status_t sd_layer_configure(void *ctx, uint8_t index, const display_layer_cfg_t *cfg)
{
    soft_display_t *sd = ctx;
    soft_layer_t   *layer;

    if (!sd->ready) {
        return STATUS_NOT_READY;
    }
    if (index >= SOFT_DISPLAY_LAYERS || cfg == NULL || cfg->buffer == NULL ||
        cfg->width == 0u || cfg->height == 0u ||
        (uint32_t)cfg->x + cfg->width > sd->width || (uint32_t)cfg->y + cfg->height > sd->height) {
        return STATUS_INVALID_ARG;
    }
    if (display_pixfmt_bytes(cfg->format) == 0u) {
        return STATUS_NOT_SUPPORTED;
    }
    layer = &sd->layers[index];
    dirty_layer(sd, layer); /* where it was */
    layer->cfg = *cfg;
    layer->configured = true;
    layer->boxes_valid = false;
    layer_refresh_key(layer);
    dirty_layer(sd, layer); /* where it is now */
    return STATUS_OK;
}

static status_t sd_layer_enable(void *ctx, uint8_t index, bool enable)
{
    soft_display_t *sd = ctx;
    soft_layer_t   *layer;

    if (!sd->ready) {
        return STATUS_NOT_READY;
    }
    if (index >= SOFT_DISPLAY_LAYERS) {
        return STATUS_INVALID_ARG;
    }
    layer = &sd->layers[index];
    if (layer->enabled != enable) {
        layer->enabled = true; /* so that dirty_layer() marks the window */
        dirty_layer(sd, layer);
        layer->enabled = enable;
    }
    return STATUS_OK;
}

static status_t sd_layer_set_palette(void *ctx, uint8_t index, const uint32_t *colors,
                                     uint16_t count)
{
    soft_display_t *sd = ctx;
    soft_layer_t   *layer;

    if (!sd->ready) {
        return STATUS_NOT_READY;
    }
    if (index >= SOFT_DISPLAY_LAYERS || colors == NULL || count == 0u ||
        count > SOFT_DISPLAY_PALETTE_SIZE) {
        return STATUS_INVALID_ARG;
    }
    layer = &sd->layers[index];
    for (uint32_t i = 0; i < count; i++) {
        layer_update_entry(layer, i, colors[i]);
    }
    if (layer->configured && palette_format(layer->cfg.format) && !layer->boxes_valid) {
        layer_scan_boxes(layer);
    }
    dirty_layer(sd, layer);
    return STATUS_OK;
}

static status_t sd_layer_update_palette(void *ctx, uint8_t index, uint16_t first,
                                        const uint32_t *colors, uint16_t count)
{
    soft_display_t *sd = ctx;
    soft_layer_t   *layer;
    bool            window_marked = false;

    if (!sd->ready) {
        return STATUS_NOT_READY;
    }
    if (index >= SOFT_DISPLAY_LAYERS || colors == NULL || count == 0u ||
        first + (uint32_t)count > SOFT_DISPLAY_PALETTE_SIZE) {
        return STATUS_INVALID_ARG;
    }
    layer = &sd->layers[index];
    for (uint32_t i = 0; i < count; i++) {
        uint32_t entry = first + i;

        if (layer->palette[entry] == (colors[i] & 0x00FFFFFFu)) {
            continue;
        }
        layer_update_entry(layer, entry, colors[i]);
        if (!layer->configured || !layer->enabled) {
            continue;
        }
        if (layer->boxes_valid && palette_format(layer->cfg.format)) {
            dirty_add(sd, layer->boxes[entry]); /* empty box: index not used */
        } else if (!window_marked) {
            dirty_layer(sd, layer);
            window_marked = true;
        }
    }
    return STATUS_OK;
}

static status_t sd_layer_set_buffer(void *ctx, uint8_t index, const void *buffer)
{
    soft_display_t *sd = ctx;
    soft_layer_t   *layer;

    if (!sd->ready) {
        return STATUS_NOT_READY;
    }
    if (index >= SOFT_DISPLAY_LAYERS || buffer == NULL) {
        return STATUS_INVALID_ARG;
    }
    layer = &sd->layers[index];
    layer->cfg.buffer = buffer;
    layer->boxes_valid = false;
    dirty_layer(sd, layer);
    return STATUS_OK;
}

static status_t sd_wait_vsync(void *ctx, uint32_t timeout_ms)
{
    soft_display_t *sd = ctx;
    status_t        st;

    if (!sd->ready) {
        return STATUS_NOT_READY;
    }
    st = sd->backend->wait_vsync(sd->backend->ctx, timeout_ms);
    soft_display_compose(sd); /* also after a timeout: the picture must not freeze */
    return st;
}

static status_t sd_set_sync_line(void *ctx, uint16_t line)
{
    soft_display_t *sd = ctx;

    if (!sd->ready) {
        return STATUS_NOT_READY;
    }
    if (line > sd->height) {
        return STATUS_INVALID_ARG;
    }
    /* Accepted; composing always starts at the vertical blanking here. */
    return STATUS_OK;
}

static status_t sd_get_stats(void *ctx, display_stats_t *stats)
{
    soft_display_t         *sd = ctx;
    soft_display_counters_t counters;

    if (stats == NULL) {
        return STATUS_INVALID_ARG;
    }
    memset(stats, 0, sizeof(*stats));
    if (sd->backend->get_stats != NULL) {
        sd->backend->get_stats(sd->backend->ctx, stats);
    }
    soft_display_get_counters(sd, &counters);
    stats->composed_pixels = counters.composed_pixels;
    stats->compose_us_max  = counters.compose_us_max;
    return STATUS_OK;
}

static status_t sd_layer_invalidate(void *ctx, uint8_t index, uint16_t x, uint16_t y,
                                    uint16_t width, uint16_t height)
{
    soft_display_t *sd = ctx;
    soft_layer_t   *layer;
    soft_rect_t     r;

    if (!sd->ready) {
        return STATUS_NOT_READY;
    }
    if (index >= SOFT_DISPLAY_LAYERS) {
        return STATUS_INVALID_ARG;
    }
    layer = &sd->layers[index];
    if (!layer->configured) {
        return STATUS_OK;
    }
    layer->boxes_valid = false; /* the content changed */
    if (!layer->enabled || x >= layer->cfg.width || y >= layer->cfg.height) {
        return STATUS_OK;
    }
    if ((uint32_t)x + width > layer->cfg.width) {
        width = (uint16_t)(layer->cfg.width - x);
    }
    if ((uint32_t)y + height > layer->cfg.height) {
        height = (uint16_t)(layer->cfg.height - y);
    }
    r = rect_make(sd, (int32_t)layer->cfg.x + x, (int32_t)layer->cfg.y + y, width, height);
    dirty_add(sd, r);
    return STATUS_OK;
}

static const hal_display_ops_t s_ops = {
    .init                 = sd_init,
    .deinit               = sd_deinit,
    .get_caps             = sd_get_caps,
    .set_background       = sd_set_background,
    .layer_configure      = sd_layer_configure,
    .layer_enable         = sd_layer_enable,
    .layer_set_palette    = sd_layer_set_palette,
    .layer_update_palette = sd_layer_update_palette,
    .layer_set_buffer     = sd_layer_set_buffer,
    .wait_vsync           = sd_wait_vsync,
    .set_sync_line        = sd_set_sync_line,
    .get_stats            = sd_get_stats,
    .layer_invalidate     = sd_layer_invalidate,
};

void soft_display_create(soft_display_t *sd, const soft_display_backend_t *backend,
                         hal_display_t *dev)
{
    memset(sd, 0, sizeof(*sd));
    sd->backend = backend;
    dev->ops = &s_ops;
    dev->ctx = sd;
}

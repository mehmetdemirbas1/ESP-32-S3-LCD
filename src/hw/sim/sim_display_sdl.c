/*
 * Simulated display: the software layer compositor (hw/soft_display.h, the
 * same code as on the ESP32-S3) writes an RGB565 frame buffer; a display
 * task shows that buffer in an SDL window at a fixed 60 Hz, dimmed by the
 * simulated backlight, and signals vsync after every frame.
 *
 * One window pixel = one panel pixel. Not modelled: pixel clock, porches,
 * FIFO underruns. Like the real scan-out, the window shows the frame buffer
 * while the compositor may be writing it.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "hw/soft_display.h"
#include "port/hal_time.h"
#include "port/osal.h"
#include "sim.h"

#define FRAME_PERIOD_MS   16u   /* about 60 Hz (16.7 ms); the vsync rate of the simulator */
#define TASK_STACK_BYTES  8192u /* host thread stacks are the host's; this is FreeRTOS bookkeeping */

static const panel_desc_t *s_panel;
static uint16_t           *s_fb;             /* RGB565, written by the compositor */
static uint16_t            s_width;
static uint16_t            s_height;
static volatile bool       s_scanning;       /* hal_display_init() done */
static volatile uint32_t   s_frames;
static osal_sem_t          s_vsync_sem;
static osal_sem_t          s_window_ready;

static soft_display_t      s_soft;
hal_display_t              g_sim_display;

/* --- Window (display task) ----------------------------------------------------- */

static SDL_Window   *s_window;
static SDL_Renderer *s_renderer;
static SDL_Texture  *s_texture;

static bool window_create(void)
{
    bool ok;

    sim_host_lock();
    ok = SDL_Init(SDL_INIT_VIDEO);
    if (ok) {
        /* No GPU driver needed: the frame is a plain texture copy. */
        (void)SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
        ok = SDL_CreateWindowAndRenderer("ESP32-S3 LCD - simulator", s_width, s_height, 0,
                                         &s_window, &s_renderer);
    }
    if (ok) {
        s_texture = SDL_CreateTexture(s_renderer, SDL_PIXELFORMAT_RGB565,
                                      SDL_TEXTUREACCESS_STREAMING, s_width, s_height);
        ok = (s_texture != NULL);
    }
    if (!ok) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
    }
    sim_host_unlock();
    return ok;
}

static bool screenshot(const char *path)
{
    SDL_Surface *surface;
    bool         ok;

    surface = SDL_CreateSurfaceFrom(s_width, s_height, SDL_PIXELFORMAT_RGB565, s_fb,
                                    (int)(s_width * sizeof(uint16_t)));
    if (surface == NULL) {
        return false;
    }
    ok = SDL_SaveBMP(surface, path);
    SDL_DestroySurface(surface);
    return ok;
}

static _Noreturn void leave(int code)
{
    const char *path = getenv("SIM_SCREENSHOT");

    sim_host_lock();
    if (path != NULL) {
        if (screenshot(path)) {
            printf("screenshot: %s\n", path);
        } else {
            fprintf(stderr, "screenshot failed: %s\n", SDL_GetError());
        }
    }
    SDL_Quit();
    fflush(stdout);
    sim_host_unlock();
    sim_exit(code);
}

/* One frame: window events, frame buffer -> window. Returns false when the window was closed. */
static bool frame_show(void)
{
    uint8_t   backlight = sim_backlight_level();
    bool      running = true;
    SDL_Event event;

    sim_host_lock();
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            running = false;
        }
    }
    if (s_scanning) {
        (void)SDL_UpdateTexture(s_texture, NULL, s_fb, (int)(s_width * sizeof(uint16_t)));
    }
    (void)SDL_SetTextureColorMod(s_texture, backlight, backlight, backlight);
    (void)SDL_SetRenderDrawColor(s_renderer, 0, 0, 0, 255);
    (void)SDL_RenderClear(s_renderer);
    if (s_scanning) {
        (void)SDL_RenderTexture(s_renderer, s_texture, NULL, NULL);
    }
    (void)SDL_RenderPresent(s_renderer);
    sim_host_unlock();
    return running;
}

static void display_task(void *arg)
{
    const char *exit_after = getenv("SIM_EXIT_AFTER_MS");
    uint32_t    exit_at_ms = (exit_after != NULL) ? (uint32_t)strtoul(exit_after, NULL, 10) : 0u;
    uint32_t    last_wake = hal_time_ms();

    (void)arg;
    if (!window_create()) {
        sim_exit(EXIT_FAILURE);
    }
    (void)osal_sem_give(s_window_ready);

    for (;;) {
        if (!frame_show()) {
            leave(EXIT_SUCCESS);
        }
        if (s_scanning) {
            s_frames++;
            (void)osal_sem_give(s_vsync_sem);
        }
        if (exit_at_ms != 0u && hal_time_ms() >= exit_at_ms) {
            leave(EXIT_SUCCESS);
        }
        osal_delay_until_ms(&last_wake, FRAME_PERIOD_MS);
    }
}

/* --- soft_display backend (UI task) --------------------------------------------- */

static status_t backend_start(void *ctx, const panel_desc_t *panel, uint16_t **framebuffer)
{
    (void)ctx;
    if (panel != s_panel &&
        (panel->timing.h_active != s_width || panel->timing.v_active != s_height)) {
        return STATUS_NOT_SUPPORTED; /* the window was made for the board's panel */
    }
    /* The window is created by the display task; wait until it exists. */
    if (osal_sem_take(s_window_ready, 5000) != STATUS_OK) {
        return STATUS_TIMEOUT;
    }
    (void)osal_sem_give(s_window_ready); /* stays "ready" for a later init */
    memset(s_fb, 0, (size_t)s_width * s_height * sizeof(uint16_t));
    *framebuffer = s_fb;
    s_frames = 0;
    s_scanning = true;
    return STATUS_OK;
}

static status_t backend_stop(void *ctx)
{
    (void)ctx;
    s_scanning = false;
    return STATUS_OK;
}

static status_t backend_wait_vsync(void *ctx, uint32_t timeout_ms)
{
    (void)ctx;
    (void)osal_sem_take(s_vsync_sem, 0); /* drop a stale event: wait for the next frame */
    return osal_sem_take(s_vsync_sem, timeout_ms);
}

static void backend_get_stats(void *ctx, display_stats_t *stats)
{
    (void)ctx;
    stats->frames         = s_frames;
    stats->pixel_clock_hz = (s_panel != NULL) ? s_panel->timing.pixel_clock_typ_hz : 0u;
}

static const soft_display_backend_t s_backend = {
    .start      = backend_start,
    .stop       = backend_stop,
    .wait_vsync = backend_wait_vsync,
    .get_stats  = backend_get_stats,
    .written    = NULL,
    .ctx        = NULL,
};

/* --- Start-up ---------------------------------------------------------------------- */

status_t sim_display_start(const panel_desc_t *panel)
{
    status_t st;

    if (panel == NULL) {
        return STATUS_INVALID_ARG;
    }
    s_panel  = panel;
    s_width  = panel->timing.h_active;
    s_height = panel->timing.v_active;

    sim_host_lock();
    s_fb = calloc((size_t)s_width * s_height, sizeof(uint16_t));
    sim_host_unlock();
    if (s_fb == NULL) {
        return STATUS_NO_MEMORY;
    }
    soft_display_create(&s_soft, &s_backend, &g_sim_display);

    st = osal_sem_create(&s_vsync_sem, 1, 0);
    if (st == STATUS_OK) {
        st = osal_sem_create(&s_window_ready, 1, 0);
    }
    if (st == STATUS_OK) {
        st = osal_task_create(NULL, "display", display_task, NULL, TASK_STACK_BYTES,
                              OSAL_PRIO_REALTIME);
    }
    return st;
}

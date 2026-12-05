#pragma once

/* ============================================================================
 * TV-OS ARM32  —  Native App SDK ABI (v1)
 * ============================================================================
 * Every downloadable TV-OS app (.pda compiled as ARM32 ET_DYN ELF) exports:
 *
 *     int tvos_app_main(const tvos_sdk_t *sdk);
 *
 * TV-OS passes this function table at launch, giving standalone apps full
 * access to 1080p anti-aliased rendering, input, HTTPS/TLS, and image
 * decoding without baking any app code into the OS kernel.
 * ============================================================================ */

#include <stdint.h>
#include <stddef.h>

#define TVOS_SDK_VERSION 1

/* Key codes matching TV-OS keyboard/remote/D-pad */
#define TVOS_KEY_UP        0x11
#define TVOS_KEY_DOWN      0x12
#define TVOS_KEY_LEFT      0x13
#define TVOS_KEY_RIGHT     0x14
#define TVOS_KEY_ENTER     0x0A
#define TVOS_KEY_BACKSPACE 0x08
#define TVOS_KEY_ESC       0x1B

typedef struct tvos_sdk {
    uint32_t version;

    /* Display & Anti-Aliased Roku-Style Graphics */
    int       (*width)(void);
    int       (*height)(void);
    uint32_t *(*backbuffer)(void);
    void      (*flip)(void);
    void      (*fill_rect)(int x, int y, int w, int h, uint32_t col);
    void      (*fill_rrect_aa)(int x, int y, int w, int h, int r, uint32_t top, uint32_t bot);
    void      (*draw_rrect_border_aa)(int x, int y, int w, int h, int r, int thick, uint32_t col, int glow);
    void      (*fill_circle_aa)(int cx, int cy, int r, uint32_t col);
    void      (*draw_str)(int x, int y, const char *s, uint32_t fg);
    void      (*draw_str_scaled)(int x, int y, const char *s, uint32_t fg, int scale, int shadow);
    int       (*str_w_scaled)(const char *s, int scale);

    /* Input & Timing */
    char      (*keyboard_poll)(void);
    int       (*mouse_x)(void);
    int       (*mouse_y)(void);
    uint8_t   (*mouse_buttons)(void);
    void      (*yield)(void);
    void      (*delay_ms)(uint32_t ms);
    uint32_t  (*ticks_ms)(void);

    /* Networking & Image Decoding */
    int       (*net_is_up)(void);
    int       (*https_get)(const char *host, const char *path, char *buf, int buf_size, int *out_status);
    uint32_t *(*img_decode)(const uint8_t *data, int len, int *out_w, int *out_h);

    /* Memory */
    void     *(*kmalloc)(size_t sz);
    void      (*kfree)(void *ptr);
} tvos_sdk_t;

typedef int (*tvos_app_entry_t)(const tvos_sdk_t *sdk);

#pragma once

/* ============================================================================
 * TV-OS ARM32  —  Native App SDK ABI (v2)
 * ============================================================================ */

#include <stdint.h>
#include <stddef.h>

#define TVOS_SDK_VERSION 4

/* Key codes matching TV-OS keyboard/remote/D-pad */
#define TVOS_KEY_UP        0x11
#define TVOS_KEY_DOWN      0x12
#define TVOS_KEY_LEFT      0x13
#define TVOS_KEY_RIGHT     0x14
#define TVOS_KEY_ENTER     0x0A
#define TVOS_KEY_BACKSPACE 0x08
#define TVOS_KEY_ESC       0x1B

/* Smooth Anti-Aliased Font Style Flags */
#define TVOS_FONT_REGULAR   0
#define TVOS_FONT_BOLD      1
#define TVOS_FONT_ITALIC    2
#define TVOS_FONT_UNDERLINE 4

typedef void (*tvos_batch_cb_t)(int index, const uint8_t *data, int len, int status, void *ud);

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

    /* SDK v2 Extensions: Styled Anti-Aliased Fonts, AA Triangles, POST & Keep-Alive Batch */
    void      (*draw_text_styled)(int x, int y, const char *s, uint32_t fg, int scale, int style, int shadow);
    void      (*fill_triangle_aa)(int x0, int y0, int x1, int y1, int x2, int y2, uint32_t col);
    int       (*https_post)(const char *host, const char *path, const char *body, int body_len,
                            char *buf, int buf_size, int *out_status);
    int       (*https_batch_get)(const char *host, const char **paths, int count,
                                 tvos_batch_cb_t cb, void *ud);

    /* SDK v3 Extensions: Streaming MP4 + H.264 Video Playback */
    int       (*play_mp4_https)(const char *host, const char *path, const char *title);
    int       (*play_mp4_file)(const char *vfs_path, const char *title);

    /* SDK v4 Extensions: OAuth Bearer Header & Persistent App Config I/O */
    void      (*set_auth_bearer)(const char *token);
    int       (*read_file)(const char *path, void *buf, int max_len);
    int       (*write_file)(const char *path, const void *buf, int len);
} tvos_sdk_t;

typedef int (*tvos_app_entry_t)(const tvos_sdk_t *sdk);

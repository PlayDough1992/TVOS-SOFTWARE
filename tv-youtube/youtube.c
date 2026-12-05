/* ============================================================================
 * TV-OS Official App  —  YouTube TV (tv-youtube v1.0.1)
 * ============================================================================
 * Connects DIRECTLY to www.youtube.com and i.ytimg.com over TLS 1.2 (0x002F)
 * with ZERO third-party mirrors and ZERO API key required!
 *
 * Features:
 *   • Live YouTube XML Feeds (Tech, Gaming, Science, Entertainment)
 *   • Live YouTube Search ('/' key -> www.youtube.com/results?search_query=...)
 *   • Real JPEG Thumbnails decoded from i.ytimg.com/vi/<id>/mqdefault.jpg
 *   • Smooth anti-aliased 10-foot YouTube TV UI (Esc returns to TVE)
 * ============================================================================ */

#include "tvos_sdk.h"

#define YT_RGB(r,g,b) (((uint32_t)(uint8_t)(r)<<16)|((uint32_t)(uint8_t)(g)<<8)|(uint32_t)(uint8_t)(b))
#define YT_MAX_VIDS 9

typedef struct {
    char      title[72];
    char      author[40];
    char      vid_id[16];
    uint32_t *thumb;
    int       tw;
    int       th;
} yt_video_t;

static int yt_strlen(const char *s) { int n = 0; while (s && s[n]) n++; return n; }

static void yt_strncpy(char *d, const char *s, int max_n)
{
    int i = 0;
    for (; i < max_n - 1 && s && s[i]; i++) d[i] = s[i];
    d[i] = '\0';
}

static const char *yt_strstr(const char *h, const char *n)
{
    if (!h || !n || !*n) return h;
    for (; *h; h++) {
        const char *a = h, *b = n;
        while (*a && *b && *a == *b) { a++; b++; }
        if (!*b) return h;
    }
    return 0;
}

static void yt_strcat(char *dst, const char *src, int max_n)
{
    int l = yt_strlen(dst), i = 0;
    while (l + i < max_n - 1 && src[i]) { dst[l + i] = src[i]; i++; }
    dst[l + i] = '\0';
}

static void yt_url_encode(const char *src, char *dst, int max_n)
{
    static const char hex[] = "0123456789ABCDEF";
    int j = 0;
    for (int i = 0; src[i] && j < max_n - 4; i++) {
        unsigned char c = (unsigned char)src[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_') {
            dst[j++] = (char)c;
        } else if (c == ' ') {
            dst[j++] = '+';
        } else {
            dst[j++] = '%';
            dst[j++] = hex[(c >> 4) & 0xF];
            dst[j++] = hex[c & 0xF];
        }
    }
    dst[j] = '\0';
}

/* Decode basic XML entities (&amp; &quot; &#39;) in place */
static void yt_clean_xml(char *s)
{
    char *r = s, *w = s;
    while (*r) {
        if (r[0] == '&') {
            if (r[1]=='a' && r[2]=='m' && r[3]=='p' && r[4]==';') { *w++ = '&'; r += 5; continue; }
            if (r[1]=='q' && r[2]=='u' && r[3]=='o' && r[4]=='t' && r[5]==';') { *w++ = '"'; r += 6; continue; }
            if (r[1]=='#' && r[2]=='3' && r[3]=='9' && r[4]==';') { *w++ = '\''; r += 5; continue; }
            if (r[1]=='l' && r[2]=='t' && r[3]==';') { *w++ = '<'; r += 4; continue; }
            if (r[1]=='g' && r[2]=='t' && r[3]==';') { *w++ = '>'; r += 4; continue; }
        }
        *w++ = *r++;
    }
    *w = '\0';
}

static const char *xml_extract(const char *p, const char *open_tag, const char *close_tag,
                               char *out, int max_n)
{
    const char *s = yt_strstr(p, open_tag);
    if (!s) return 0;
    s += yt_strlen(open_tag);
    const char *e = yt_strstr(s, close_tag);
    if (!e) return 0;
    int len = (int)(e - s);
    if (len >= max_n) len = max_n - 1;
    for (int i = 0; i < len; i++) out[i] = s[i];
    out[len] = '\0';
    yt_clean_xml(out);
    return e + yt_strlen(close_tag);
}

static void yt_free_thumbs(const tvos_sdk_t *sdk, yt_video_t *vids, int cnt)
{
    for (int i = 0; i < cnt; i++) {
        if (vids[i].thumb) {
            sdk->kfree(vids[i].thumb);
            vids[i].thumb = 0;
            vids[i].tw = 0;
            vids[i].th = 0;
        }
    }
}

static void yt_load_thumbnails(const tvos_sdk_t *sdk, yt_video_t *vids, int cnt)
{
    uint8_t *jbuf = (uint8_t *)sdk->kmalloc(65536);
    if (!jbuf) return;
    for (int i = 0; i < cnt; i++) {
        char tpath[64];
        yt_strncpy(tpath, "/vi/", sizeof(tpath));
        yt_strcat(tpath, vids[i].vid_id, sizeof(tpath));
        yt_strcat(tpath, "/hqdefault.jpg", sizeof(tpath));
        int st = 0;
        int jn = sdk->https_get("i.ytimg.com", tpath, (char *)jbuf, 65535, &st);
        if (jn > 256 && st == 200) {
            vids[i].thumb = sdk->img_decode(jbuf, jn, &vids[i].tw, &vids[i].th);
        }
        sdk->yield();
    }
    sdk->kfree(jbuf);
}

/* Official public YouTube channel RSS feeds (direct www.youtube.com, 0 API key) */
typedef struct {
    const char *label;
    const char *channel_id;
} yt_cat_t;

static const yt_cat_t s_cats[4] = {
    { "Tech",          "UCBJycsmduvYEL83R_U4JriQ" }, /* MKBHD */
    { "Hardware",      "UCXuqSBlHAE6Xw-yeJA0Tunw" }, /* Linus Tech Tips */
    { "Science",       "UCHnyfMqiRRG1u-2MsSQLbXA" }, /* Veritasium */
    { "Gaming",        "UCKy1dAqELo0zrOtPkf0eTMw" }  /* IGN */
};

static int yt_fetch_feed(const tvos_sdk_t *sdk, int cat_idx, const char *query,
                         yt_video_t *vids, int *out_cnt, char *status, int st_max)
{
    yt_free_thumbs(sdk, vids, *out_cnt);
    *out_cnt = 0;

    if (!sdk->net_is_up()) {
        yt_strncpy(status, "Offline: Connect USB Ethernet / Tethering to browse YouTube", st_max);
        return -1;
    }

    int cnt = 0;
    if (query && query[0]) {
        /* Direct YouTube Search HTML: www.youtube.com/results?search_query=... */
        char *buf = (char *)sdk->kmalloc(262144);
        if (!buf) { yt_strncpy(status, "Out of memory", st_max); return -2; }
        char enc[96], path[160];
        yt_url_encode(query, enc, sizeof(enc));
        yt_strncpy(path, "/results?search_query=", sizeof(path));
        yt_strcat(path, enc, sizeof(path));

        int http_st = 0;
        int n = sdk->https_get("www.youtube.com", path, buf, 262143, &http_st);
        if (n <= 0) {
            sdk->kfree(buf);
            yt_strncpy(status, "Search request failed — press R to retry", st_max);
            return -3;
        }
        buf[n] = '\0';

        const char *p = buf;
        while (cnt < YT_MAX_VIDS && p && *p) {
            const char *vr = yt_strstr(p, "\"videoRenderer\":{\"videoId\":\"");
            if (!vr) break;
            vr += 29;
            int id_i = 0;
            while (vr[id_i] && vr[id_i] != '"' && id_i < 15) { vids[cnt].vid_id[id_i] = vr[id_i]; id_i++; }
            vids[cnt].vid_id[id_i] = '\0';

            const char *ti = yt_strstr(vr, "\"title\":{\"runs\":[{\"text\":\"");
            if (!ti) { p = vr + 12; continue; }
            ti += 26;
            int ti_i = 0;
            while (ti[ti_i] && ti[ti_i] != '"' && ti_i < 71) { vids[cnt].title[ti_i] = ti[ti_i]; ti_i++; }
            vids[cnt].title[ti_i] = '\0';

            yt_strncpy(vids[cnt].author, "YouTube Search", sizeof(vids[cnt].author));
            vids[cnt].thumb = 0; vids[cnt].tw = 0; vids[cnt].th = 0;
            if (yt_strlen(vids[cnt].vid_id) == 11) cnt++;
            p = ti + ti_i;
        }
        sdk->kfree(buf);
    } else {
        /* Direct YouTube RSS XML Feed (~20 KB, instant, 100% reliable) */
        char *buf = (char *)sdk->kmalloc(49152);
        if (!buf) { yt_strncpy(status, "Out of memory", st_max); return -2; }

        char path[96];
        yt_strncpy(path, "/feeds/videos.xml?channel_id=", sizeof(path));
        yt_strcat(path, s_cats[cat_idx & 3].channel_id, sizeof(path));

        int http_st = 0;
        int n = sdk->https_get("www.youtube.com", path, buf, 49151, &http_st);
        if (n <= 64) {
            sdk->kfree(buf);
            yt_strncpy(status, "Could not reach www.youtube.com — press R to retry", st_max);
            return -3;
        }
        buf[n] = '\0';

        const char *p = buf;
        while (cnt < YT_MAX_VIDS && p && *p) {
            const char *ent = yt_strstr(p, "<entry>");
            if (!ent) break;
            const char *p1 = xml_extract(ent, "<yt:videoId>", "</yt:videoId>", vids[cnt].vid_id, sizeof(vids[cnt].vid_id));
            if (!p1) break;
            const char *p2 = xml_extract(ent, "<media:title>", "</media:title>", vids[cnt].title, sizeof(vids[cnt].title));
            if (!p2) p2 = xml_extract(ent, "<title>", "</title>", vids[cnt].title, sizeof(vids[cnt].title));
            if (!xml_extract(ent, "<name>", "</name>", vids[cnt].author, sizeof(vids[cnt].author))) {
                yt_strncpy(vids[cnt].author, s_cats[cat_idx & 3].label, sizeof(vids[cnt].author));
            }
            vids[cnt].thumb = 0; vids[cnt].tw = 0; vids[cnt].th = 0;
            if (yt_strlen(vids[cnt].vid_id) == 11) cnt++;
            p = p2 ? p2 : (p1 + 8);
        }
        sdk->kfree(buf);
    }

    if (cnt > 0) yt_load_thumbnails(sdk, vids, cnt);
    *out_cnt = cnt;

    if (cnt > 0) yt_strncpy(status, "Direct YouTube Connected  |  1-4: Categories  |  /: Search  |  Enter: Watch  |  Esc: Exit", st_max);
    else         yt_strncpy(status, "No videos found — press 1-4 for feeds or '/' to search", st_max);
    return 0;
}

/* Smooth bilinear-filtered thumbnail blit (auto-crops 4:3 hqdefault letterbox to 16:9) */
static void yt_blit_thumb(const tvos_sdk_t *sdk, const uint32_t *pix, int tw, int th,
                          int dx, int dy, int dw, int dh)
{
    if (!pix || tw <= 1 || th <= 1 || dw <= 0 || dh <= 0) return;
    uint32_t *bb = sdk->backbuffer();
    int sw = sdk->width(), sh = sdk->height();

    /* Crop 45px top/bottom black bars on 480x360 hqdefault.jpg -> crisp 480x270 16:9 */
    int crop_y = (tw == 480 && th == 360) ? 45 : 0;
    int eff_h  = th - crop_y * 2;
    if (eff_h < 2) { crop_y = 0; eff_h = th; }

    for (int y = 0; y < dh; y++) {
        int py = dy + y;
        if (py < 0 || py >= sh) continue;
        int fy = (y * (eff_h - 1) * 256) / (dh > 1 ? dh - 1 : 1);
        int sy0 = crop_y + (fy >> 8);
        int sy1 = (sy0 + 1 < th) ? sy0 + 1 : sy0;
        int wy = fy & 255;
        int iwy = 256 - wy;
        const uint32_t *r0 = pix + (size_t)sy0 * (size_t)tw;
        const uint32_t *r1 = pix + (size_t)sy1 * (size_t)tw;
        uint32_t *drow = bb + (size_t)py * (size_t)sw + dx;

        for (int x = 0; x < dw; x++) {
            int px = dx + x;
            if (px < 0 || px >= sw) continue;
            int fx = (x * (tw - 1) * 256) / (dw > 1 ? dw - 1 : 1);
            int sx0 = fx >> 8;
            int sx1 = (sx0 + 1 < tw) ? sx0 + 1 : sx0;
            int wx = fx & 255;
            int iwx = 256 - wx;

            uint32_t c00 = r0[sx0], c10 = r0[sx1];
            uint32_t c01 = r1[sx0], c11 = r1[sx1];

            uint32_t r = ((((c00 >> 16) & 255) * iwx + ((c10 >> 16) & 255) * wx) * iwy +
                          (((c01 >> 16) & 255) * iwx + ((c11 >> 16) & 255) * wx) * wy) >> 16;
            uint32_t g = ((((c00 >>  8) & 255) * iwx + ((c10 >>  8) & 255) * wx) * iwy +
                          (((c01 >>  8) & 255) * iwx + ((c11 >>  8) & 255) * wx) * wy) >> 16;
            uint32_t b = ((( c00        & 255) * iwx + ( c10        & 255) * wx) * iwy +
                          (( c01        & 255) * iwx + ( c11        & 255) * wx) * wy) >> 16;
            drow[x] = (r << 16) | (g << 8) | b;
        }
    }
}

static void yt_watch_modal(const tvos_sdk_t *sdk, const yt_video_t *v)
{
    int sw = sdk->width(), sh = sdk->height();
    sdk->fill_rect(0, 0, sw, sh, YT_RGB(12, 12, 16));
    sdk->fill_rrect_aa(48, 36, sw - 96, sh - 72, 22, YT_RGB(24, 24, 32), YT_RGB(16, 16, 22));
    sdk->draw_rrect_border_aa(48, 36, sw - 96, sh - 72, 22, 2, YT_RGB(235, 32, 42), 1);

    int pw = sw - 320, ph = (pw * 9) / 16;
    if (ph > sh - 260) { ph = sh - 260; pw = (ph * 16) / 9; }
    int px = (sw - pw) / 2, py = 74;

    sdk->fill_rrect_aa(px, py, pw, ph, 16, YT_RGB(10, 10, 14), YT_RGB(6, 6, 10));
    if (v->thumb) yt_blit_thumb(sdk, v->thumb, v->tw, v->th, px + 6, py + 6, pw - 12, ph - 12);

    sdk->fill_circle_aa(px + pw / 2, py + ph / 2, 42, YT_RGB(230, 28, 36));
    sdk->draw_str_scaled(px + pw / 2 - 8, py + ph / 2 - 16, ">", YT_RGB(255, 255, 255), 2, 0);

    sdk->draw_str_scaled(84, py + ph + 22, v->title, YT_RGB(255, 255, 255), 2, 1);
    char sub[128];
    yt_strncpy(sub, "Channel: ", sizeof(sub));
    yt_strcat(sub, v->author, sizeof(sub));
    yt_strcat(sub, "   |   URL: https://youtu.be/", sizeof(sub));
    yt_strcat(sub, v->vid_id, sizeof(sub));
    sdk->draw_str(84, py + ph + 66, sub, YT_RGB(185, 190, 210));
    sdk->draw_str(84, py + ph + 94, "Press Esc / Backspace / Right-Click to return to YouTube grid", YT_RGB(255, 120, 120));
    sdk->flip();

    uint8_t pb = sdk->mouse_buttons();
    for (;;) {
        sdk->yield();
        uint8_t b = sdk->mouse_buttons();
        if ((b & 2u) && !(pb & 2u)) return;
        pb = b;
        char k = sdk->keyboard_poll();
        if ((uint8_t)k == TVOS_KEY_ESC || k == TVOS_KEY_BACKSPACE || k == 'q') return;
        sdk->delay_ms(8);
    }
}

__attribute__((visibility("default")))
int tvos_app_main(const tvos_sdk_t *sdk)
{
    if (!sdk || sdk->version != TVOS_SDK_VERSION) return -1;

    yt_video_t vids[YT_MAX_VIDS];
    int vid_cnt = 0;
    int cat_idx = 0;
    int sel = 0;
    int search_mode = 0;
    char query[64]; query[0] = '\0';
    int qlen = 0;
    char status[112];
    yt_strncpy(status, "Connecting directly to www.youtube.com...", sizeof(status));

    int sw = sdk->width(), sh = sdk->height();
    sdk->fill_rect(0, 0, sw, sh, YT_RGB(15, 15, 19));
    sdk->fill_rrect_aa(sw / 2 - 230, sh / 2 - 64, 460, 128, 22, YT_RGB(32, 24, 30), YT_RGB(20, 16, 22));
    sdk->fill_rrect_aa(sw / 2 - 190, sh / 2 - 22, 62, 44, 12, YT_RGB(235, 28, 36), YT_RGB(190, 16, 22));
    sdk->draw_str_scaled(sw / 2 - 166, sh / 2 - 16, ">", YT_RGB(255, 255, 255), 2, 0);
    sdk->draw_str_scaled(sw / 2 - 104, sh / 2 - 20, "YouTube TV", YT_RGB(255, 255, 255), 2, 1);
    sdk->draw_str(sw / 2 - 104, sh / 2 + 22, "Loading live feed + thumbnails...", YT_RGB(185, 190, 205));
    sdk->flip();

    yt_fetch_feed(sdk, cat_idx, "", vids, &vid_cnt, status, sizeof(status));

    int dirty = 1;
    uint8_t pb = sdk->mouse_buttons();

    for (;;) {
        sdk->yield();
        char k;
        while ((k = sdk->keyboard_poll()) != 0) {
            uint8_t uk = (uint8_t)k;
            if (search_mode) {
                if (uk == TVOS_KEY_ESC) { search_mode = 0; dirty = 1; }
                else if (uk == TVOS_KEY_ENTER || k == '\r') {
                    search_mode = 0;
                    yt_fetch_feed(sdk, cat_idx, query, vids, &vid_cnt, status, sizeof(status));
                    sel = 0; dirty = 1;
                } else if (k == TVOS_KEY_BACKSPACE) {
                    if (qlen > 0) { query[--qlen] = '\0'; dirty = 1; }
                } else if (k >= 32 && k < 127 && qlen < 58) {
                    query[qlen++] = k; query[qlen] = '\0'; dirty = 1;
                }
                continue;
            }

            if (uk == TVOS_KEY_ESC || k == TVOS_KEY_BACKSPACE) {
                yt_free_thumbs(sdk, vids, vid_cnt);
                return 0;
            }
            if (k >= '1' && k <= '4') {
                cat_idx = k - '1';
                qlen = 0; query[0] = '\0';
                yt_fetch_feed(sdk, cat_idx, "", vids, &vid_cnt, status, sizeof(status));
                sel = 0; dirty = 1;
            } else if (k == '/' || k == 'f' || k == 'F') { search_mode = 1; dirty = 1; }
            else if (k == 'r' || k == 'R') {
                yt_fetch_feed(sdk, cat_idx, query, vids, &vid_cnt, status, sizeof(status));
                sel = 0; dirty = 1;
            } else if (uk == TVOS_KEY_RIGHT || k == 'd') { if (sel + 1 < vid_cnt) { sel++; dirty = 1; } }
            else if (uk == TVOS_KEY_LEFT  || k == 'a') { if (sel > 0) { sel--; dirty = 1; } }
            else if (uk == TVOS_KEY_DOWN  || k == 's') { if (sel + 3 < vid_cnt) { sel += 3; dirty = 1; } }
            else if (uk == TVOS_KEY_UP    || k == 'w') { if (sel >= 3) { sel -= 3; dirty = 1; } }
            else if ((uk == TVOS_KEY_ENTER || k == '\r') && sel >= 0 && sel < vid_cnt) {
                yt_watch_modal(sdk, &vids[sel]);
                dirty = 1;
            }
        }

        uint8_t b = sdk->mouse_buttons();
        if ((b & 2u) && !(pb & 2u)) { yt_free_thumbs(sdk, vids, vid_cnt); return 0; }
        pb = b;

        if (dirty) {
            dirty = 0;
            sdk->fill_rect(0, 0, sw, sh, YT_RGB(14, 14, 18));

            /* Top Header Bar */
            sdk->fill_rrect_aa(24, 16, sw - 48, 68, 16, YT_RGB(26, 26, 34), YT_RGB(20, 20, 26));
            sdk->fill_rrect_aa(44, 28, 56, 42, 12, YT_RGB(235, 28, 36), YT_RGB(185, 16, 22));
            sdk->draw_str_scaled(64, 33, ">", YT_RGB(255, 255, 255), 2, 0);
            sdk->draw_str_scaled(114, 33, "YouTube", YT_RGB(255, 255, 255), 2, 1);

            /* Category Pills (1-4) */
            for (int c = 0; c < 4; c++) {
                int cx = 290 + c * 116;
                int act = (qlen == 0 && cat_idx == c);
                sdk->fill_rrect_aa(cx, 32, 106, 34, 17,
                                   act ? YT_RGB(230, 32, 42) : YT_RGB(38, 38, 50),
                                   act ? YT_RGB(175, 18, 26) : YT_RGB(28, 28, 38));
                sdk->draw_str(cx + 14, 41, s_cats[c].label, YT_RGB(255, 255, 255));
            }

            /* Search Pill */
            int sx = 770, sw_box = sw - 1070;
            if (sw_box > 180) {
                sdk->fill_rrect_aa(sx, 28, sw_box, 42, 21, YT_RGB(14, 14, 20), YT_RGB(12, 12, 18));
                sdk->draw_rrect_border_aa(sx, 28, sw_box, 42, 21, search_mode ? 2 : 1,
                                          search_mode ? YT_RGB(245, 56, 66) : YT_RGB(68, 72, 92), search_mode);
                if (qlen > 0 || search_mode) {
                    char sb[72]; yt_strncpy(sb, query, sizeof(sb));
                    if (search_mode) yt_strcat(sb, "_", sizeof(sb));
                    sdk->draw_str(sx + 18, 41, sb, YT_RGB(255, 255, 255));
                } else {
                    sdk->draw_str(sx + 18, 41, "Press '/' to search...", YT_RGB(140, 145, 165));
                }
            }
            sdk->draw_str(sw - 270, 41, "Esc: Back to TV-OS", YT_RGB(180, 185, 205));

            /* 3x3 Video Card Grid */
            int gx = 36, gy = 104, gap = 24;
            int cw = (sw - gx * 2 - gap * 2) / 3;
            int ch = (sh - gy - 72 - gap * 2) / 3;
            if (ch < 210) ch = 210;

            if (vid_cnt == 0) {
                sdk->fill_rrect_aa(gx, gy + 20, sw - gx * 2, 140, 18, YT_RGB(28, 28, 36), YT_RGB(20, 20, 28));
                sdk->draw_str_scaled(gx + 32, gy + 46, "No YouTube videos loaded", YT_RGB(255, 255, 255), 2, 1);
                sdk->draw_str(gx + 32, gy + 94, status, YT_RGB(220, 160, 160));
            } else {
                for (int i = 0; i < vid_cnt; i++) {
                    int cx = gx + (i % 3) * (cw + gap);
                    int cy = gy + (i / 3) * (ch + gap);
                    int foc = (i == sel && !search_mode);
                    sdk->fill_rrect_aa(cx, cy, cw, ch, 16, YT_RGB(28, 28, 38), YT_RGB(20, 20, 28));
                    int th_h = ch - 76;
                    if (vids[i].thumb) {
                        yt_blit_thumb(sdk, vids[i].thumb, vids[i].tw, vids[i].th, cx + 10, cy + 10, cw - 20, th_h);
                    } else {
                        sdk->fill_rrect_aa(cx + 10, cy + 10, cw - 20, th_h, 12, YT_RGB(48, 20, 26), YT_RGB(24, 14, 18));
                    }
                    sdk->draw_str(cx + 14, cy + th_h + 18, vids[i].title, YT_RGB(255, 255, 255));
                    sdk->draw_str(cx + 14, cy + th_h + 42, vids[i].author, YT_RGB(165, 170, 190));
                    if (foc) sdk->draw_rrect_border_aa(cx - 2, cy - 2, cw + 4, ch + 4, 18, 3, YT_RGB(245, 56, 66), 1);
                }
            }

            /* Bottom Status Pill */
            sdk->fill_rrect_aa(24, sh - 48, sw - 48, 34, 12, YT_RGB(22, 22, 30), YT_RGB(18, 18, 24));
            sdk->draw_str(44, sh - 39, status, YT_RGB(190, 195, 215));
            sdk->flip();
        } else {
            sdk->delay_ms(6);
        }
    }
}

/** \file
 * Camera held vertically: draw the info bars and the small graphics from LiveView upright.
 */

#include "dryos.h"
#include "bmp.h"
#include "property.h"
#include "config.h"
#include "menu.h"
#include "gui.h"
#include "lens.h"
#include "lvinfo.h"
#include "rbf_font.h"
#include "vertical.h"

#ifdef FEATURE_TIDY_VERTICAL

#ifndef FEATURE_TIDY_LVINFO
#error FEATURE_TIDY_VERTICAL requires FEATURE_TIDY_LVINFO
#endif

static CONFIG_INT("vertical.bars", vertical_enabled, 1);

/* as reported by the camera (the same value is used for the rotation tag of the pictures); -1 = not received yet */
static volatile int camera_dir = -1;

/* how our things are displayed right now; only changed by the LiveView task */
static volatile int active_dir = 0;

PROP_HANDLER(PROP_ORIENTATION)
{
    camera_dir = (buf[0] == 1 || buf[0] == 2) ? (int) buf[0] : 0;
}

int vertical_dir()
{
    if (!active_dir) return 0;
    if (!lv || gui_menu_shown() || PLAY_OR_QR_MODE || EXT_MONITOR_CONNECTED || !lvinfo_tidy_style()) return 0;
    return active_dir;
}

struct rotation vertical_rotation()
{
    return (struct rotation) { .dir = vertical_dir() };
}

#define TURN_DELAY 300      /* ms */

int vertical_update(int wait)
{
    extern int menu_upside_down;
    static int next_dir = 0;
    static int since = 0;

    int dir = (vertical_enabled && !menu_upside_down) ? MAX(camera_dir, 0) : 0;

    if (dir == active_dir)
    {
        next_dir = dir;
        return 0;
    }

    /* not while recording (no extra work) and not while focusing or taking a picture */
    if (RECORDING || get_halfshutter_pressed()) return 0;

    if (wait)
    {
        int now = get_ms_clock();
        if (dir != next_dir)
        {
            next_dir = dir;
            since = now;
        }
        if (now - since < TURN_DELAY) return 0;
    }

    active_dir = next_dir = dir;
    return 1;
}

void vertical_find_borders(struct rotation * r, int x)
{
    /* they are in the BMP mirror: black, with a thin line next to the image (see default_movie_cropmarks) */
    uint8_t * mirror = get_bvram_mirror();
    r->black_top = r->black_bottom = 0;
    if (!r->dir || !mirror) return;

    #define IS_BORDER(y) (mirror[BM(x,y)] == (COLOR_BLACK | 0x80) || mirror[BM(x,y)] == (COLOR_GRAY(70) | 0x80))
    while (r->black_top < VERTICAL_WIDTH && IS_BORDER(r->black_top)) r->black_top++;
    while (r->black_bottom < VERTICAL_WIDTH - r->black_top && IS_BORDER(VERTICAL_WIDTH - 1 - r->black_bottom)) r->black_bottom++;
    #undef IS_BORDER
}

/* single pixel: from user's view to screen coordinates */
static void rot_point(const struct rotation * r, int * x, int * y)
{
    int x0 = *x, y0 = *y;
    switch (r->dir)
    {
        case 1:
            *x = y0;
            *y = VERTICAL_WIDTH - 1 - x0;
            break;
        case 2:
            *x = VERTICAL_HEIGHT - 1 - y0;
            *y = x0;
            break;
    }
}

void rot_rect(const struct rotation * r, int * x, int * y, int * w, int * h)
{
    if (!r->dir) return;

    /* opposite corners */
    int x1 = *x, y1 = *y;
    int x2 = *x + *w - 1, y2 = *y + *h - 1;
    rot_point(r, &x1, &y1);
    rot_point(r, &x2, &y2);

    int w0 = *w;
    *x = MIN(x1, x2);
    *y = MIN(y1, y2);
    *w = *h;
    *h = w0;
}

uint8_t * rot_pixel(const struct rotation * r, uint8_t * bvram, int x, int y, int * step_x, int * step_y)
{
    rot_point(r, &x, &y);
    *step_x = (r->dir == 1) ? -BMPPITCH : (r->dir == 2) ?  BMPPITCH : 1;
    *step_y = (r->dir == 1) ?  1        : (r->dir == 2) ? -1        : BMPPITCH;
    return bvram + x + y * BMPPITCH;
}

void rot_fill(const struct rotation * r, int color, int x, int y, int w, int h)
{
    if (w <= 0 || h <= 0) return;
    rot_rect(r, &x, &y, &w, &h);

    if (r->dir && color == COLOR_BG_DARK)
    {
        /* black borders above and below (on the screen, that is) */
        int y1 = COERCE(r->black_top, y, y + h);
        int y2 = COERCE(VERTICAL_WIDTH - r->black_bottom, y1, y + h);
        if (y1 > y)     bmp_fill(COLOR_BLACK, x, y, w, y1 - y);
        if (y + h > y2) bmp_fill(COLOR_BLACK, x, y2, w, y + h - y2);
        h = y2 - y1;
        y = y1;
        if (h <= 0) return;
    }

    bmp_fill(color, x, y, w, h);
}

void rot_draw_rect(const struct rotation * r, int color, int x, int y, int w, int h)
{
    rot_rect(r, &x, &y, &w, &h);
    bmp_draw_rect(color, x, y, w, h);
}

void rot_draw_line(const struct rotation * r, int x1, int y1, int x2, int y2, int color)
{
    rot_point(r, &x1, &y1);
    rot_point(r, &x2, &y2);
    draw_line(x1, y1, x2, y2, color);
}

/* returns the width; each pixel is only written once (no flicker) */
static int FAST rot_draw_char(const struct rotation * r, uint8_t * bvram, int fontspec, int ch, int x, int y)
{
    int row_width, width, height;
    const uint8_t * glyph = rbf_get_glyph((font *) fontspec_font(fontspec)->bitmap, ch, &row_width, &width, &height);
    if (!glyph) return 0;

    /* never outside the buffer */
    int bx = x, by = y, bw = width, bh = height;
    rot_rect(r, &bx, &by, &bw, &bh);
    if (bx < BMP_W_MINUS || by < BMP_H_MINUS || bx + bw > BMP_W_PLUS || by + bh > BMP_H_PLUS) return width;

    int fg = FONT_FG(fontspec);
    int bg = FONT_BG(fontspec);
    int shadow = fontspec & SHADOW_MASK;
    int step_x, step_y;
    uint8_t * p0 = rot_pixel(r, bvram, x, y, &step_x, &step_y);

    #define GLYPH_PIXEL(xx,yy) (glyph[(yy) * row_width / 8 + (xx) / 8] & (1 << ((xx) % 8)))

    for (int xx = 0; xx < width; xx++, p0 += step_x)
    {
        /* this is a single row on the screen */
        int row = (r->dir == 1) ? VERTICAL_WIDTH - 1 - (x + xx) : x + xx;
        int border = r->dir && (row < r->black_top || row >= VERTICAL_WIDTH - r->black_bottom);
        int bg_here = (border && bg == COLOR_BG_DARK) ? COLOR_BLACK : bg;
        uint8_t * p = p0;

        for (int yy = 0; yy < height; yy++, p += step_y)
        {
            if (GLYPH_PIXEL(xx, yy))
            {
                *p = fg;
            }
            else if (shadow)
            {
                /* only next to the letter */
                int near = 0;
                for (int i = MAX(xx-1, 0); i <= MIN(xx+1, width-1); i++)
                    for (int j = MAX(yy-1, 0); j <= MIN(yy+1, height-1); j++)
                        near |= GLYPH_PIXEL(i, j);
                if (near) *p = bg_here;
            }
            else if (bg != NO_BG_ERASE)
            {
                *p = bg_here;
            }
        }
    }
    #undef GLYPH_PIXEL

    return width;
}

int rot_printf(const struct rotation * r, int fontspec, int x, int y, const char * fmt, ...)
{
    char buf[128];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf) - 1, fmt, ap);
    va_end(ap);

    if (!r->dir)
    {
        return bmp_puts(fontspec, &x, &y, buf);
    }

    uint8_t * bvram = bmp_vram();
    if (!bvram) return 0;

    int width = bmp_string_width(fontspec, buf);
    switch (fontspec & FONT_ALIGN_MASK)
    {
        case FONT_ALIGN_CENTER: x -= width/2; break;
        case FONT_ALIGN_RIGHT:  x -= width;   break;
    }

    for (char * c = buf; *c; c++)
    {
        x += rot_draw_char(r, bvram, fontspec, (uint8_t) *c, x, y);
    }
    return width;
}

static MENU_UPDATE_FUNC(vertical_display)
{
    /* also useful to check whether the camera reports its position */
    MENU_SET_RINFO(
        camera_dir == 0 ? "Horizontal" :
        camera_dir == 1 ? "Grip down" :
        camera_dir == 2 ? "Grip up" :
                          "No sensor data"
    );
}

static struct menu_entry vertical_menus[] = {
    {
        .name   = "Vertical info bars",
        .priv   = &vertical_enabled,
        .max    = 1,
        .update = vertical_display,
        .help   = "LiveView: turn the info bars when the camera is held vertically.",
        .help2  = "They don't turn while recording. On the right: camera position.",
        .depends_on = DEP_GLOBAL_DRAW,
    },
};

static void vertical_init()
{
    menu_add("Display", vertical_menus, COUNT(vertical_menus));
}

INIT_FUNC("vertical", vertical_init);

#endif /* FEATURE_TIDY_VERTICAL */

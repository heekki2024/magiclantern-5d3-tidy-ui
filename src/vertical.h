#ifndef _vertical_h_
#define _vertical_h_

/* Camera held vertically: the info bars and the small graphics from LiveView are drawn upright.
 *
 * Nothing is rotated afterwards: the same drawing code gets its coordinates as seen by the user
 * (480x720, origin in the corner that is at the top left right now), and the functions from below
 * put each pixel in the right place. With dir = 0 they are identical to the normal ones from bmp.h. */

#define VERTICAL_WIDTH  480
#define VERTICAL_HEIGHT 720

/* from the bottom edge (as seen by the user): info bar, histogram with its label */
#define VERTICAL_GRAPHS_HEIGHT 119
#define VERTICAL_LARGE_GRAPHS_HEIGHT 370         /* same, with a large waveform above the histogram */

struct rotation
{
    int dir;                    /* 0 = camera held normally; 1 = vertical, grip down; 2 = vertical, grip up */

    /* Rows covered by black borders (16:9 video), at the top and bottom of the screen when the camera is held normally;
     * they become the left and right side. A see-through background (COLOR_BG_DARK) is painted black there. */
    int black_top;              /* number of rows */
    int black_bottom;
};

#ifdef FEATURE_TIDY_VERTICAL

/* how to draw right now; always 0 outside LiveView, in our menu and on external monitors */
int vertical_dir();

/* same, as a rotation without black borders */
struct rotation vertical_rotation();

/* find the black borders next to some column of the screen (x: camera held normally) */
void vertical_find_borders(struct rotation * r, int x);

/* To be called all the time from the LiveView task; returns 1 if the camera was turned and everything has to be drawn again.
 * wait: ignore very short changes. */
int vertical_update(int wait);

/* rectangle: from user's view to screen coordinates */
void rot_rect(const struct rotation * r, int * x, int * y, int * w, int * h);

/* pixel address, and the distance to the next pixel to the right and below, as seen by the user */
uint8_t * rot_pixel(const struct rotation * r, uint8_t * bvram, int x, int y, int * step_x, int * step_y);

void rot_fill(const struct rotation * r, int color, int x, int y, int w, int h);
void rot_draw_rect(const struct rotation * r, int color, int x, int y, int w, int h);
void rot_draw_line(const struct rotation * r, int x1, int y1, int x2, int y2, int color);

/* single line of text; supports colors, left/center/right alignment and shadow; returns the width */
int rot_printf(const struct rotation * r, int fontspec, int x, int y, const char * fmt, ...);

#else

static inline int vertical_dir() { return 0; }
static inline struct rotation vertical_rotation() { return (struct rotation) { 0 }; }
static inline void vertical_find_borders(struct rotation * r, int x) { }
static inline void rot_rect(const struct rotation * r, int * x, int * y, int * w, int * h) { }
static inline uint8_t * rot_pixel(const struct rotation * r, uint8_t * bvram, int x, int y, int * step_x, int * step_y)
{
    *step_x = 1;
    *step_y = BMPPITCH;
    return bvram + x + y * BMPPITCH;
}

#define rot_fill(r, ...)        bmp_fill(__VA_ARGS__)
#define rot_draw_rect(r, ...)   bmp_draw_rect(__VA_ARGS__)
#define rot_draw_line(r, ...)   draw_line(__VA_ARGS__)
#define rot_printf(r, ...)      bmp_printf(__VA_ARGS__)

#endif

#endif

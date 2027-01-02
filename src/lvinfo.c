#include <dryos.h>
#include <property.h>
#include <menu.h>
#include <bmp.h>
#include <lvinfo.h>
#include <cropmarks.h>
#include <gui-common.h>
#include <gui.h>
#include <zebra.h>
#include <vertical.h>
#include <histogram.h>

#define MAX_ITEMS 64
#define MIN_SPACING 24
#define TOTAL_WIDTH 720

//~ #define LVINFO_PERF_MON

/* all registered info items go here */
/* note: these are somewhat private; they get first sorted in top/bottom bars,
 * and most of the code works at bar level, without accessing _info_items directly */
static struct semaphore * lvinfo_sem = 0;

static GUARDED_BY(lvinfo_sem)   struct lvinfo_item * _info_items[MAX_ITEMS];
static GUARDED_BY(lvinfo_sem)   int _info_items_count = 0;
static GUARDED_BY(lvinfo_sem)   int layout_dirty = 0;

static GUARDED_BY(lvinfo_sem)   int default_font = FONT_MED_LARGE | FONT_ALIGN_CENTER;   /* used in normal situations */
static GUARDED_BY(lvinfo_sem)   int small_font = FONT_MED | FONT_ALIGN_CENTER;           /* used if the layout gets really tight */

/* fixme: false thread safety warning
 * when called from INIT_FUNC's, the semaphore may not be initialized yet
 * but these functions are called sequentially, so there's no race condition possible
 */
EXCLUDES(lvinfo_sem) NO_THREAD_SAFETY_ANALYSIS
void lvinfo_add_items(struct lvinfo_item * items, int count)
{
    if (lvinfo_sem) take_semaphore(lvinfo_sem, 0);
    for (int i = 0; i < count && _info_items_count < MAX_ITEMS; i++)
    {
        _info_items[_info_items_count] = &items[i];
        _info_items_count++;
    }
    layout_dirty = 1;
    if (lvinfo_sem) give_semaphore(lvinfo_sem);
}

void lvinfo_add_item(struct lvinfo_item * item)
{
    lvinfo_add_items(item, 1);
}

static int is_active(struct lvinfo_item * item)
{
    return item->width && !item->hidden && !item->disabled;
}

/* call the update functions and compute the metrics */
static REQUIRES(lvinfo_sem)
void lvinfo_update_items(struct lvinfo_item * items[], int count, int override_font)
{
    /* everybody measure themselves! */
    for (int i = 0; i < count; i++)
    {
        items[i]->width = 0;
        items[i]->height = 0;
        items[i]->hidden = 0;
        
        if (override_font) items[i]->fontspec = override_font;
        int fnt = items[i]->fontspec;
        items[i]->color_fg = FONT_FG(fnt);
        items[i]->color_bg = FONT_BG(fnt);

        if (items[i]->update)
        {
            items[i]->update(items[i], 0);
        }

        /* no width/height specified? use defaults */
        if (!items[i]->width && items[i]->value)
        {
            items[i]->width = bmp_string_width(fnt, items[i]->value);
        }
        if (!items[i]->height)
        {
            items[i]->height = fontspec_font(fnt)->height;
        }
    }
}

static REQUIRES(lvinfo_sem)
int lvinfo_check_if_needs_reflow(struct lvinfo_item * items[], int count, int bar_x, int bar_width)
{
    int too_tight = 0;
    int max_spacing = INT_MIN;
    int min_spacing = INT_MAX;
    int prev_right = bar_x;

    for (int i = 0; i <= count; i++)
    {
        /* how far we are from the previous one? */
        if (i == count || is_active(items[i]))
        {
            int now_left = (i < count) ?
                items[i]->x - items[i]->width/2 :   /* normal case: spacing between items */
                bar_x + bar_width ;                 /* special case: after last item */
            
            int spacing = now_left - prev_right;
            if (i == 0 || i == count)               /* spacing at the borders is normally half of spacing between items */
                spacing *= 2;                       /* multiply by 2 so we can compare these things */
            
            min_spacing = MIN(min_spacing, spacing);
            max_spacing = MAX(max_spacing, spacing);

            /* for debugging */
            //~ bmp_fill(i == 0 || i == count ? COLOR_BLUE : COLOR_RED, prev_right, 100, now_left - prev_right, 2);
            
            if (spacing < MIN_SPACING * 2/3)
            {
                too_tight = 1;
            }

            if (i < count)
            {
                prev_right = items[i]->x + items[i]->width/2;
            }
        }
    }
    
    int imbalanced = (max_spacing - min_spacing > MIN_SPACING*2);
    return too_tight || imbalanced;
}


/* assign some items from the global list to top/bottom bars */
static REQUIRES(lvinfo_sem)
void lvinfo_distribute_items(int which_bar, struct lvinfo_item * items[], int* count, int* space)
{
    for (int i = 0; i < _info_items_count; i++)
    {
        if (!_info_items[i]->placed && (which_bar == -1 || _info_items[i]->which_bar == which_bar))
        {
            *space -= _info_items[i]->width + (is_active(_info_items[i]) ? MIN_SPACING : 0);

            if (*space > 0)
            {
                items[(*count)++] = _info_items[i];
                _info_items[i]->placed = 1;
            }
        }
    }
}

static REQUIRES(lvinfo_sem)
void lvinfo_mark_all_as_not_placed()
{
    for (int i = 0; i < _info_items_count; i++)
    {
        _info_items[i]->placed = 0;
    }
}

/* how many items are still left to be placed? */
static REQUIRES(lvinfo_sem)
int lvinfo_remaining_items()
{
    int count = 0;
    for (int i = 0; i < _info_items_count; i++)
    {
        if (!_info_items[i]->placed)
        {
            count++;
        }
    }
    return count;
}

/* distribute spacing evenly between items */
static REQUIRES(lvinfo_sem)
void lvinfo_justify_items(struct lvinfo_item * items[], int count, int total_width)
{
    int used_items = 0;
    int used_width = 0;
    for (int i = 0; i < count; i++)
    {
        int active = is_active(items[i]);
        used_items += active ? 1 : 0;
        used_width += active ? items[i]->width : 0;
    }
    
    /* how much we can stretch? */
    int extra_spacing = total_width - used_width;

    /* todo: use Bresenham algorithm to get rid of these floats */
    float spacing_per_item = (float) extra_spacing / used_items;
    float x = spacing_per_item / 2;
    
    for (int i = 0; i < count; i++)
    {
        items[i]->x = x + items[i]->width/2;

        if (is_active(items[i]))
        {
            x += items[i]->width + spacing_per_item;
        }
    }
}

/* heuristic that tells whether we should try to enlarge the font */
static REQUIRES(lvinfo_sem)
int lvinfo_should_enlarge(struct lvinfo_item * items[], int count, int total_width)
{
    int used_items = 0;
    int used_width = 0;
    for (int i = 0; i < count; i++)
    {
        int active = is_active(items[i]);
        used_items += active ? 1 : 0;
        used_width += active ? items[i]->width : 0;
    }
    
    int extra_spacing = total_width - used_width;
    int spacing_per_item = extra_spacing / used_items;
        
    return spacing_per_item > MIN_SPACING * 5/4;
}

/* shrink some items or hide low-priority ones */
/* returns: INT_MIN if nothing was discarded, INT_MAX if error, otherwise it returns the priority of last item discarded */
static REQUIRES(lvinfo_sem)
int lvinfo_squeeze_space(struct lvinfo_item * items[], int count, int total_width)
{
    int used_items = 0;
    int used_width = 0;
    for (int i = 0; i < count; i++)
    {
        int active = is_active(items[i]);
        used_items += active ? 1 : 0;
        used_width += active ? items[i]->width + MIN_SPACING : 0;
    }
    
    /* how much we can stretch? */
    int spacing_needed = used_width - total_width;
    
    /* any real need to squeeze space? */
    if (spacing_needed <= MIN_SPACING)
        return INT_MIN;

    /* sort by priority (lowest first) */
    struct lvinfo_item * prio_items[MAX_ITEMS];
    memcpy(prio_items, items, sizeof(prio_items));
    for (int i = 0; i < count-1; i++)
    {
        for (int j = i+1; j < count; j++)
        {
            if (prio_items[i]->priority > prio_items[j]->priority)
            {
                struct lvinfo_item * aux = prio_items[i];
                prio_items[i] = prio_items[j];
                prio_items[j] = aux;
            }
        }
    }

    /* sort by width, largest first */
    struct lvinfo_item * big_items[MAX_ITEMS];
    memcpy(big_items, items, sizeof(big_items));
    for (int i = 0; i < count-1; i++)
    {
        for (int j = i+1; j < count; j++)
        {
            if (big_items[i]->width < big_items[j]->width)
            {
                struct lvinfo_item * aux = big_items[i];
                big_items[i] = big_items[j];
                big_items[j] = aux;
            }
        }
    }

    /* shrink items, starting with the largest ones */
    /* if we have to shrink 3 or more items, shrink them all */
    int shrunk = 0;
    for (int i = 0; i < count-1; i++)
    {
        if (is_active(big_items[i]))
        {
            int old_width = big_items[i]->width;
            lvinfo_update_items(&big_items[i], 1, small_font);
            int new_width = big_items[i]->width;
            spacing_needed -= (old_width - new_width);
            shrunk++;
            if (spacing_needed <= MIN_SPACING && shrunk < 3)
            {
                /* succeeded by shrinking 1 or 2 items? */
                return INT_MIN;
            }
        }
    }

    if (spacing_needed <= MIN_SPACING)
    {
        return INT_MIN;
    }

    /* discard all items until there's enough space; lower priority discarded first */
    for (int i = 0; i < count-1; i++)
    {
        if (is_active(prio_items[i]))
        {
            prio_items[i]->hidden = 1;
            spacing_needed -= (prio_items[i]->width + MIN_SPACING);
            if (spacing_needed <= MIN_SPACING)
            {
                return prio_items[i]->priority;
            }
        }
    }
    /* should be unreachable */
    return INT_MAX;
}

static REQUIRES(lvinfo_sem)
void lvinfo_valign_items(struct lvinfo_item * items[], int count, int bar_y, int bar_height)
{
    for (int i = 0; i < count; i++)
    {
        items[i]->y = bar_y + (bar_height - items[i]->height) / 2 + 2;
    }
}

static REQUIRES(lvinfo_sem)
void lvinfo_sort_by_position(struct lvinfo_item * items[], int count)
{
    /* sort by preferred position */
    /* we need to use a stable sorting algorithm, so items with the same preferred position will not get swapped */
    int done = 0;
    while (!done)
    {
        done = 1;
        for (int i = 0; i < count-1; i++)
        {
            if (items[i]->preferred_position > items[i+1]->preferred_position)
            {
                struct lvinfo_item * aux = items[i];
                items[i] = items[i+1];
                items[i+1] = aux;
                done = 0;
            }
        }
    }
}

/* top/bottom bar */
static GUARDED_BY(lvinfo_sem)   struct lvinfo_item * top_items[MAX_ITEMS];
static GUARDED_BY(lvinfo_sem)   struct lvinfo_item * bot_items[MAX_ITEMS];
static GUARDED_BY(lvinfo_sem)   int top_count = 0;
static GUARDED_BY(lvinfo_sem)   int bot_count = 0;

static REQUIRES(lvinfo_sem)
void lvinfo_refresh_layout()
{
    /* try 3 layouts:
     * normal (large font),
     * tight if there are still items that didn't fit,
     * and really tight, which attempts to squeeze everything and leave it up to the display routine to sort it out
     **/
    for (int tight = 0; tight <= 2; tight++)
    {
        /* reset the "placed" flag so we can rebuild the layout from scratch */
        lvinfo_mark_all_as_not_placed();
        
        /* reset top/bottom bars */
        top_count = bot_count = 0;
        
        /* distribute stuff to top/bottom bars */
        lvinfo_update_items(_info_items, _info_items_count, tight ? small_font : default_font);
        
        int top_space = tight == 2 ? TOTAL_WIDTH * 10 : TOTAL_WIDTH;
        int bot_space = top_space;
        
        /* first, move the items that can't be placed elsewhere */
        lvinfo_distribute_items(LV_TOP_BAR_ONLY,        top_items, &top_count, &top_space);
        lvinfo_distribute_items(LV_BOTTOM_BAR_ONLY,     bot_items, &bot_count, &bot_space);
        
        /* next, try to follow the preferences */
        lvinfo_distribute_items(LV_PREFER_TOP_BAR,      top_items, &top_count, &top_space);
        lvinfo_distribute_items(LV_PREFER_BOTTOM_BAR,   bot_items, &bot_count, &bot_space);
        
        /* still some items that couldn't fit according to preferences? move to the other bar */
        lvinfo_distribute_items(LV_PREFER_TOP_BAR,      bot_items, &bot_count, &bot_space);
        lvinfo_distribute_items(LV_PREFER_BOTTOM_BAR,   top_items, &top_count, &top_space);

        /* fill the remaining space with items that don't care where they are placed */
        lvinfo_distribute_items(LV_WHEREVER_IT_FITS,    top_items, &top_count, &top_space);
        lvinfo_distribute_items(LV_WHEREVER_IT_FITS,    bot_items, &bot_count, &bot_space);
        
        /* finished? hope so; otherwise, go back and try a tighter layout */
        if (lvinfo_remaining_items() == 0)
        {
            break;
        }
    }
    
    /* sort items */
    lvinfo_sort_by_position(top_items, top_count);
    lvinfo_sort_by_position(bot_items, bot_count);
    
    /* distribute spacing evenly between items */
    lvinfo_justify_items(top_items, top_count, TOTAL_WIDTH);
    lvinfo_justify_items(bot_items, bot_count, TOTAL_WIDTH);
}

static REQUIRES(lvinfo_sem)
void lvinfo_display_bar(struct lvinfo_item * items[], int count, int bar_x, int bar_y, int bar_width, int bar_height)
{
    int default_bg = FONT_BG(default_font);
    int default_bg_out = (default_bg == COLOR_BG_DARK ? 0 : default_bg);
    
    int prev_right = bar_x;
    int prev_bg = default_bg_out;
    for (int i = 0; i < count; i++)
    {
        /* don't process empty items */
        if (!is_active(items[i]))
            continue;
        
        /* position */
        int x = items[i]->x;
        int w = items[i]->width;
        int now_left = x - w/2;
        int now_right = x + w/2;
        int y = items[i]->y;
        int y0 = bar_y;
        int x0 = now_left;

        /* range checking */
        if (now_left < bar_x)
            continue;
        if (now_right > bar_x + bar_width)
            continue;

        /* font */
        int fnt = items[i]->fontspec;
        
        /* override colors */
        fnt = FONT(fnt, items[i]->color_fg, items[i]->color_bg);
        
        int bg = FONT_BG(fnt);

        /* fill the gap between this item and previous one */
        /* the Voronoi cell associated with each item will get filled by the same background color */
        if (prev_right >= 0 && now_left > prev_right)
        {
            int gap = now_left - prev_right + 1;
            bmp_fill(prev_bg, prev_right, y0, gap/2, bar_height);
            bmp_fill(bg, prev_right+gap/2, y0, gap/2, bar_height);
        }

        /* clear the space for current box */
        bmp_fill(bg, x0, y0, w, bar_height);
        
        /* for debugging: show the center of each item */
        //~ bmp_fill(COLOR_RED, x-1, y0-2, 2, 2);

        if (items[i]->custom_drawing)
        {
            /* anybody asked for custom drawing? */
            if (items[i]->update)
            {
                items[i]->update(items[i], 1);
            }
        }
        else
        {
            /* no custom draw? use our default print routine */
            bmp_printf(fnt, x, y, "%s", items[i]->value);
        }
        prev_right = x + w/2;
        prev_bg = bg;
    }

    /* fill the remaining space till the far right */
    if (count > 0)
    {
        int now_left = TOTAL_WIDTH;
        int gap = now_left - prev_right;
        bmp_fill(prev_bg, prev_right, bar_y, gap / 2, bar_height);
        bmp_fill(default_bg_out, prev_right + gap / 2, bar_y, gap / 2, bar_height);
    }
}

static REQUIRES(lvinfo_sem)
void lvinfo_align_and_display(struct lvinfo_item * items[], int count, int bar_x, int bar_y, int bar_width, int bar_height)
{
    #ifdef LVINFO_PERF_MON
    int64_t t0 = get_us_clock();
    #endif
    
    /* choose a default font */
    /* try to borrow the color from the cropmarks; if it's fully transparent, use transparent gray */
    int bg = (items == top_items) ? TOPBAR_BGCOLOR : BOTTOMBAR_BGCOLOR;
    if (bg == 0) bg = COLOR_BG_DARK;
    default_font = FONT(default_font, COLOR_WHITE, bg);
    small_font = FONT(small_font, COLOR_WHITE, bg);
    
    int font_changed = 0;

    for (int i = 0; i < count; i++)
    {
        /* colors changed? reset the font to large and refresh the layout */
        /* this will also update the text and dimensions for all items */
        int prev_fnt = items[i]->fontspec;
        int colors_changed = (prev_fnt & 0xFFFF) != (default_font & 0xFFFF);
        if (colors_changed) font_changed++;
        lvinfo_update_items(&items[i], 1, colors_changed ? default_font : 0);
    }

    /* should we try to display everything in large font? */
    /* if it doesn't look bad, keep the previous layout */
    int should_enlarge = lvinfo_should_enlarge(items, count, bar_width);

    if (should_enlarge)
    {
        for (int i = 0; i < count; i++)
        {
            /* check each item; if it was small and now it should be enlarged, update the font */
            int prev_fnt = items[i]->fontspec;
            int font_should_change = (prev_fnt & FONT_MASK) != (default_font & FONT_MASK);
            if (font_should_change)
            {
                font_changed++;
                lvinfo_update_items(&items[i], 1, default_font);
            }
        }
    }
    
    int needs_reflow = font_changed || lvinfo_check_if_needs_reflow(items, count, bar_x, bar_width);
    if (needs_reflow)
    {
        /* some items got too tight? try to re-distribute the spacing between them */
        lvinfo_justify_items(items, count, bar_width);

        /* things got really tight */
        int still_needs_reflow = lvinfo_check_if_needs_reflow(items, count, bar_x, bar_width);
        if (still_needs_reflow)
        {
            int severity = lvinfo_squeeze_space(items, count, bar_width);
            lvinfo_justify_items(items, count, bar_width);
            if (severity >= 0)
            {
                /* important items were disabled */
                /* it may be better if we try to rebuild the layout from scratch */
                layout_dirty = 1;
            }
        }
    }

    /* center items vertically */
    lvinfo_valign_items(items, count, bar_y, bar_height);

    #ifdef LVINFO_PERF_MON
    int64_t t1 = get_us_clock();
    #endif

    /* and... finally, display them! */
    lvinfo_display_bar(items, count, bar_x, bar_y, bar_width, bar_height);

    #ifdef LVINFO_PERF_MON
    int64_t t2 = get_us_clock();
    bmp_printf(FONT_MED, 10, items == top_items ? 100 : 200, "Layout : %d "SYM_MICRO"s \nDrawing: %d "SYM_MICRO"s", (int)(t1-t0), (int)(t2-t1));
    #endif
}

#ifdef FEATURE_TIDY_LVINFO

/* Tidy info bars: each item has its own place, so nothing moves when some value changes.
 * Exposure settings are large and white, the others are small and gray; filled boxes are only for warnings.
 * The items, their update functions and the refresh rate are the same as with the classic bars. */

/* If the camera is held vertically, the bars are shorter and everything is drawn upright.
 * All coordinates are as seen by the user; rot_* functions take care of the rest. */
static GUARDED_BY(lvinfo_sem) struct rotation tidy_rot = { 0 };

#define TIDY_WIDTH (tidy_rot.dir ? VERTICAL_WIDTH : TOTAL_WIDTH)
#define TIDY_LEFT 20
#define TIDY_RIGHT (TIDY_WIDTH - 20)
#define TIDY_GAP (tidy_rot.dir ? 15 : 20)
#define TIDY_SMALL_GAP 14
#define TIDY_MIN_GAP 16         /* between left and right side */
#define TIDY_GRAY tidy_gray
#define TIDY_DOT_WIDTH 26

int lvinfo_tidy_style()
{
    #ifdef FEATURE_TIDY_PHOTO_BARS
    return 1;
    #else
    return is_movie_mode();
    #endif
}

#ifdef FEATURE_TIDY_VERTICAL
/* fixme: false thread safety warning: only used by the items, while drawing the bars */
NO_THREAD_SAFETY_ANALYSIS
const struct rotation * lvinfo_rotation()
{
    return &tidy_rot;
}
#endif

#define TIDY_BAR_HEIGHT 32

/* where are our bars? */
static REQUIRES(lvinfo_sem)
int tidy_bar_pos(int bottom)
{
    if (tidy_rot.dir) return bottom ? VERTICAL_HEIGHT - 2 - TIDY_BAR_HEIGHT : 2;
    return bottom ? get_ml_bottombar_pos() : get_ml_topbar_pos();
}

/* the color of the small items, on the bar we are drawing right now */
static GUARDED_BY(lvinfo_sem) int tidy_gray = COLOR_GRAY(55);

/* background of our bars: black border, or see-through if they are over the image (photo mode, 3:2 raw video) */
static REQUIRES(lvinfo_sem)
int tidy_choose_background(int bottom)
{
    if (tidy_rot.dir)
    {
        /* our bars are on the left and right side of the screen, so the black borders (16:9 video) can only
         * cover their ends; rot_* functions take care of them. In 4:3 modes, the borders cover the entire bar. */
        vertical_find_borders(&tidy_rot, (tidy_rot.dir == 1) == !!bottom ? VERTICAL_HEIGHT - 1 : 0);
        int black = (tidy_rot.black_top == VERTICAL_WIDTH);
        tidy_gray = black ? COLOR_GRAY(55) : COLOR_GRAY(80);
        return black ? COLOR_BLACK : COLOR_BG_DARK;
    }

    int bg = bottom ? BOTTOMBAR_BGCOLOR : TOPBAR_BGCOLOR;
    if (bg == 0) bg = COLOR_BG_DARK;

    /* Canon's black borders are going to be erased, see cropmarks_erase_canon_borders */
    if (movie_cropmarks_are_fullscreen()) bg = COLOR_BG_DARK;

    if (is_movie_mode())
    {
        /* Canon may also use this one outside the 16:9 area */
        if (bg == COLOR_TRANSPARENT_GRAY) bg = COLOR_BG_DARK;
    }

    /* over the image: brighter, easier to read */
    tidy_gray = (is_movie_mode() && bg != COLOR_BG_DARK) ? COLOR_GRAY(55) : COLOR_GRAY(80);
    return bg;
}

static LVINFO_UPDATE_FUNC(tidy_status_update);
static LVINFO_UPDATE_FUNC(tidy_note_update);
static struct lvinfo_item tidy_status = { .name = "Tidy status", .update = tidy_status_update };
static struct lvinfo_item tidy_note   = { .name = "Tidy note",   .update = tidy_note_update   };

/* these are not displayed directly; tidy_status and tidy_note will show their contents */
static struct lvinfo_item * tidy_rec_raw = 0;
static struct lvinfo_item * tidy_rec_h264 = 0;
static struct lvinfo_item * tidy_free_space = 0;

enum tidy_place { TIDY_SOURCE, TIDY_MAIN, TIDY_SMALL, TIDY_SMALL_RIGHT };

struct tidy_slot
{
    const char * name;          /* item name; 0 = all other items from this bar */
    uint8_t bottom;             /* which bar? */
    uint8_t place;              /* from the left edge (main or small font), or from the right edge? */
    uint8_t rank;               /* not enough space? the items with low rank will disappear first */
    int16_t min_x;              /* preferred position */
    int16_t reserve;            /* reserved width, so the next items will not move */
    uint8_t upright;            /* custom drawing works on a vertically held camera, too */
};

#define TIDY_RANK_KEEP 45       /* reduce the font size before hiding these */
#define TIDY_RANK_OTHER 50

static const struct tidy_slot tidy_slots[] = {
    { "Rec. Status",            0, TIDY_SOURCE, 0, 0, 0, 0 },
    { "REC indicators",         0, TIDY_SOURCE, 0, 0, 0, 0 },
    { "Free space",             0, TIDY_SOURCE, 0, 0, 0, 0 },
    { "Tidy status",            0, TIDY_MAIN,        100, 0, 0, 1 },
    { "Pic Quality",            0, TIDY_MAIN,         80, 0, 0, 0 },
    { "FPS",                    0, TIDY_MAIN,         70, 0, 85, 0 },
    { "Tidy note",              0, TIDY_MAIN,         90, 0, 90, 0 },
    { "Clock",                  0, TIDY_SMALL_RIGHT,  20, 0, 0, 0 },
    { "Temperature",            0, TIDY_SMALL_RIGHT,  44, 0, 0, 0 },
    { "Pic.Style",              0, TIDY_SMALL_RIGHT,  14, 0, 0, 0 },
    { "MVI number",             0, TIDY_SMALL_RIGHT,  10, 0, 0, 0 },
    { "ALO/HTP",                0, TIDY_SMALL_RIGHT,  12, 0, 0, 0 },
    { "Disp preset",            0, TIDY_SMALL_RIGHT,  22, 0, 0, 0 },
    { 0,                        0, TIDY_SMALL_RIGHT,  TIDY_RANK_OTHER, 0, 0, 0 },
    { "Audio meters",           0, TIDY_SMALL_RIGHT,  42, 0, 0, 0 },

    { "Mode",                   1, TIDY_SMALL,        15, 0, 0, 0 },
    { "Crop info",              1, TIDY_SMALL,        45, 0, 0, 0 },
    { "Focal len",              1, TIDY_SMALL,        25, 0, 0, 0 },
    { "IS",                     1, TIDY_SMALL,        10, 0, 0, 0 },
    { "AF/MF",                  1, TIDY_SMALL,        35, 0, 0, 0 },
    { "Focus dist",             1, TIDY_SMALL,        30, 0, 0, 0 },
    { "Exposure Compensation",  1, TIDY_SMALL,        TIDY_RANK_OTHER, 0, 0, 0 },
    { 0,                        1, TIDY_SMALL,        TIDY_RANK_OTHER, 0, 0, 0 },
    { "Aperture",               1, TIDY_MAIN,         90, 222, 60, 0 },
    { "Shutter",                1, TIDY_MAIN,         90, 0, 64, 0 },
    { "ISO",                    1, TIDY_MAIN,         90, 0, 90, 0 },
    { "White Balance",          1, TIDY_MAIN,         90, 0, 0, 0 },
    { "Battery",                1, TIDY_SMALL_RIGHT,  80, 0, 0, 1 },
};

/* all items, in the same order as in tidy_slots; the first ones are for the top bar */
static GUARDED_BY(lvinfo_sem)   struct lvinfo_item * tidy_items[MAX_ITEMS + 2];
static GUARDED_BY(lvinfo_sem)   const struct tidy_slot * tidy_item_slots[MAX_ITEMS + 2];
static GUARDED_BY(lvinfo_sem)   int tidy_count = 0;
static GUARDED_BY(lvinfo_sem)   int tidy_top_count = 0;

static const struct tidy_slot * tidy_find_slot(struct lvinfo_item * item)
{
    int bottom = (item->which_bar == LV_BOTTOM_BAR_ONLY || item->which_bar == LV_PREFER_BOTTOM_BAR);
    const struct tidy_slot * other = 0;
    for (int i = 0; i < COUNT(tidy_slots); i++)
    {
        const struct tidy_slot * slot = &tidy_slots[i];
        if (!slot->name)
        {
            if (slot->bottom == bottom) other = slot;
        }
        else if (item->name && streq(slot->name, item->name))
        {
            return slot;
        }
    }
    return other;
}

/* only needed when new items are registered */
static REQUIRES(lvinfo_sem)
void tidy_assign_slots()
{
    const struct tidy_slot * slot_of[MAX_ITEMS + 2];
    struct lvinfo_item * all[MAX_ITEMS + 2];
    int count = 0;
    
    for (int i = 0; i < _info_items_count; i++)
    {
        all[count++] = _info_items[i];
    }
    all[count++] = &tidy_status;
    all[count++] = &tidy_note;

    for (int i = 0; i < count; i++)
    {
        slot_of[i] = tidy_find_slot(all[i]);
        if (!all[i]->name) continue;
        if (streq(all[i]->name, "Rec. Status"))    tidy_rec_raw = all[i];
        if (streq(all[i]->name, "REC indicators")) tidy_rec_h264 = all[i];
        if (streq(all[i]->name, "Free space"))     tidy_free_space = all[i];
    }

    tidy_count = tidy_top_count = 0;
    for (int s = 0; s < COUNT(tidy_slots); s++)
    {
        for (int i = 0; i < count; i++)
        {
            if (slot_of[i] == &tidy_slots[s])
            {
                tidy_items[tidy_count] = all[i];
                tidy_item_slots[tidy_count] = slot_of[i];
                tidy_count++;
                if (!tidy_slots[s].bottom) tidy_top_count++;
            }
        }
    }
}

/* the source items are always updated before calling these; if they have nothing to say, their value is empty */
static const char * tidy_source_value(struct lvinfo_item * item)
{
    return (item && item->value && !item->disabled) ? item->value : "";
}

/* left side: standby, or red dot + recording time */
static LVINFO_UPDATE_FUNC(tidy_status_update)
{
    LVINFO_BUFFER(24);
    if (!is_movie_mode()) return;
    int dot = COLOR_RED;
    const char * raw = tidy_source_value(tidy_rec_raw);
    const char * h264 = tidy_source_value(tidy_rec_h264);

    if (raw[0])
    {
        int color = tidy_rec_raw->color_bg;
        if (color == COLOR_BLUE)    dot = COLOR_LIGHT_BLUE;     /* pre-recording */
        if (color == COLOR_YELLOW)  dot = COLOR_YELLOW;         /* preparing, finishing */
        
        snprintf(buffer, sizeof(buffer), "%s", raw);

        /* time left: see tidy_note */
        char * left = strchr(buffer, '~');
        if (left && left > buffer) left[-1] = 0;

        if (!strchr(buffer, ':'))
        {
            /* recording stopped (number of frames: see tidy_note) */
            snprintf(buffer, sizeof(buffer), "STOP");
            dot = 0;
        }
    }
    else if (h264[0])
    {
        while (*h264 == ' ') h264++;
        snprintf(buffer, sizeof(buffer), "%s", h264);
        if (tidy_rec_h264->color_fg == COLOR_RED)
        {
            /* card almost full */
            item->color_fg = COLOR_WHITE;
            item->color_bg = COLOR_RED;
            dot = COLOR_WHITE;
        }
    }
    else if (RECORDING)
    {
        snprintf(buffer, sizeof(buffer), "REC");
    }
    else
    {
        snprintf(buffer, sizeof(buffer), "STBY");
        dot = 0;
    }
    
    if (!dot) item->color_fg = TIDY_GRAY;

    int dot_width = dot ? TIDY_DOT_WIDTH : 0;
    item->width = MAX(bmp_string_width(item->fontspec, buffer) + dot_width, 106);
    item->custom_drawing = 1;

    if (can_draw)
    {
        int x = item->x - item->width/2;
        if (dot)
        {
            int r = 8;
            int dx = r;
            int y = item->y + item->height/2 - 1;
            for (int dy = 0; dy <= r; dy++)
            {
                while (dx * dx + dy * dy > r * r + r) dx--;
                lvinfo_fill(dot, x + 9 - dx, y - dy, 2 * dx + 1, 1);
                lvinfo_fill(dot, x + 9 - dx, y + dy, 2 * dx + 1, 1);
            }
        }
        int fnt = FONT(item->fontspec, item->color_fg, item->color_bg) & ~FONT_ALIGN_MASK;
        lvinfo_printf(fnt, x + dot_width, item->y, "%s", buffer);
    }
}

/* free space; while recording: warnings about the card speed */
static LVINFO_UPDATE_FUNC(tidy_note_update)
{
    LVINFO_BUFFER(24);
    const char * raw = tidy_source_value(tidy_rec_raw);
    
    if (!raw[0])
    {
        snprintf(buffer, sizeof(buffer), "%s", tidy_source_value(tidy_free_space));
        return;
    }

    int color = tidy_rec_raw->color_bg;
    char * left = strchr(raw, '~');
    
    if (left)
    {
        snprintf(buffer, sizeof(buffer), "Stops in %d s", atoi(left + 1));
    }
    else if (!strchr(raw, ':'))
    {
        /* recording stopped, number of frames */
        snprintf(buffer, sizeof(buffer), "%s", raw);
    }
    else if (color == COLOR_ORANGE)
    {
        snprintf(buffer, sizeof(buffer), "May stop");
    }

    if (color == COLOR_ORANGE)
    {
        item->color_fg = COLOR_ORANGE;
    }
    else if (color == COLOR_DARK_RED && buffer[0])
    {
        item->color_bg = COLOR_RED;
    }
}

/* returns 1 if everything fits */
static REQUIRES(lvinfo_sem)
int tidy_layout(int first, int last, int use_reserved_space)
{
    int left = TIDY_LEFT;
    int right = TIDY_RIGHT;
    int left_end = 0;
    int right_start = right;
    int prev_small = 0;
    
    for (int i = first; i < last; i++)
    {
        struct lvinfo_item * item = tidy_items[i];
        const struct tidy_slot * slot = tidy_item_slots[i];
        int active = is_active(item);
        int gap = slot->place == TIDY_MAIN ? TIDY_GAP : TIDY_SMALL_GAP;

        if (slot->place == TIDY_SMALL_RIGHT)
        {
            if (!active) continue;
            right_start = right - item->width;
            item->x = right_start + item->width/2;
            right = right_start - gap;
        }
        else if (slot->place != TIDY_SOURCE)
        {
            int width = active ? item->width : 0;
            if (slot->place == TIDY_MAIN && prev_small)
            {
                left += TIDY_GAP - TIDY_SMALL_GAP;
                prev_small = 0;
            }
            if (use_reserved_space)
            {
                if (!tidy_rot.dir) left = MAX(left, slot->min_x);
                if (!item->hidden) width = MAX(width, slot->reserve);
            }
            if (!width) continue;
            item->x = left + item->width/2;
            left_end = left + width;
            left = left_end + gap;
            prev_small = (slot->place == TIDY_SMALL);
        }
    }

    return left_end + TIDY_MIN_GAP <= right_start;
}

static REQUIRES(lvinfo_sem)
void tidy_update_items(int first, int last, int bg, int font)
{
    for (int i = first; i < last; i++)
    {
        struct lvinfo_item * item = tidy_items[i];
        int is_main = (tidy_item_slots[i]->place == TIDY_MAIN);
        int is_white = is_main || tidy_item_slots[i]->rank == TIDY_RANK_OTHER;
        int fnt = FONT(is_main ? font : (int)FONT_MED, is_white ? COLOR_WHITE : TIDY_GRAY, bg) | FONT_ALIGN_CENTER;
        
        lvinfo_update_items(&item, 1, fnt);

        if (tidy_rot.dir && item->custom_drawing && !tidy_item_slots[i]->upright)
        {
            /* it can only draw itself for a normally held camera */
            item->width = 0;
        }
        
        if (item->color_bg != bg)
        {
            /* gray on colored background is hard to read */
            if (item->color_fg == TIDY_GRAY) item->color_fg = COLOR_WHITE;
            if (item->width && !item->custom_drawing) item->width += 16;
        }
        
        /* green is not a warning here */
        if (is_main && item->color_fg == COLOR_GREEN1) item->color_fg = COLOR_YELLOW;
    }
}

/* hide the least important item; returns 0 if there's nothing to hide */
static REQUIRES(lvinfo_sem)
int tidy_hide_one(int first, int last, int max_rank)
{
    int best = -1;
    for (int i = first; i < last; i++)
    {
        int rank = tidy_item_slots[i]->rank;
        if (tidy_item_slots[i]->place == TIDY_SOURCE || !is_active(tidy_items[i])) continue;
        if (tidy_items[i]->color_bg == COLOR_RED || tidy_items[i]->color_bg == COLOR_ORANGE) continue;  /* warnings */
        if (rank < max_rank && (best < 0 || rank < tidy_item_slots[best]->rank)) best = i;
    }
    if (best < 0) return 0;
    tidy_items[best]->hidden = 1;
    return 1;
}

/* bring back the hidden items that still have enough space, starting with the most important ones */
static REQUIRES(lvinfo_sem)
void tidy_unhide(int first, int last, int use_reserved_space)
{
    int changed = 0;
    for (int rank = TIDY_RANK_KEEP - 1; rank > 0; rank--)
    {
        for (int i = first; i < last; i++)
        {
            if (tidy_item_slots[i]->rank != rank || !tidy_items[i]->hidden) continue;
            tidy_items[i]->hidden = 0;
            if (!tidy_layout(first, last, use_reserved_space)) tidy_items[i]->hidden = 1;
            changed = 1;
        }
    }
    if (changed) tidy_layout(first, last, use_reserved_space);
}

static REQUIRES(lvinfo_sem)
void tidy_find_layout(int first, int last, int bg)
{
    int bottom = tidy_item_slots[first]->bottom;
    
    for (int small = 0; small < 2; small++)
    {
        tidy_update_items(first, last, bg, small ? FONT_MED : FONT_MED_LARGE);
        
        do
        {
            /* top bar: standby and recording should look the same, so the reserved space is more important */
            for (int reserved = 1; reserved >= (bottom || small ? 0 : 1); reserved--)
            {
                if (tidy_layout(first, last, reserved))
                {
                    tidy_unhide(first, last, reserved);
                    return;
                }
            }
        }
        while (tidy_hide_one(first, last, small ? 255 : TIDY_RANK_KEEP));
    }
}

/* draw one item and fill the space before it; returns the right edge */
static REQUIRES(lvinfo_sem)
int tidy_draw_item(struct lvinfo_item * item, int prev_right, int bar_y, int bar_height, int bg)
{
    int left = item->x - item->width/2;
    if (left < prev_right) return prev_right;
    
    item->y = bar_y + (bar_height - item->height + 1) / 2 + 1;
    
    int start = (item->color_bg == bg) ? prev_right : left;
    if (start > prev_right) lvinfo_fill(bg, prev_right, bar_y, start - prev_right, bar_height);
    lvinfo_fill(item->color_bg, start, bar_y, left + item->width - start, bar_height);
    
    if (item->custom_drawing)
    {
        if (item->update) item->update(item, 1);
    }
    else
    {
        lvinfo_printf(FONT(item->fontspec, item->color_fg, item->color_bg), item->x, item->y, "%s", item->value);
    }
    return left + item->width;
}

/* H.264: Canon draws its own red dot in the top right corner, partly under our top bar; we already have one near the recording time.
 * Look for it next to our bar (or from some other line), and erase only what was drawn by Canon:
 * unlike zebras, focus peaking and cropmarks, these pixels are not in the BMP mirror. */
#define TIDY_CANON_DOT_WIDTH 88         /* search area, from the right edge */
#define TIDY_CANON_DOT_HEIGHT 48

/* width: starting from the left side of the search area; returns 1 if there was something to erase */
static int tidy_erase_canon_dot(int width, int y, int dir, int max_distance, int y_max)
{
    uint8_t * bvram = bmp_vram();
    uint8_t * mirror = get_bvram_mirror();
    if (!bvram || !mirror) return 0;

    int x0 = (os.x_max - TIDY_CANON_DOT_WIDTH) & ~3;
    int found = 0;
    int empty = 0;

    for (int i = 0; i < max_distance + TIDY_CANON_DOT_HEIGHT && y >= os.y0 && y < y_max; i++, y += dir)
    {
        if (!found && i >= max_distance) break;

        uint8_t * b = bvram + BM(x0, y);
        uint8_t * m = mirror + BM(x0, y);

        /* background: black border or transparent */
        uint32_t bg = (b[0] == (m[0] & 0x7F)) ? 0 : b[0];
        uint32_t bg4 = bg * 0x01010101;
        int found_here = 0;

        for (int x = 0; x < width; x += 4)
        {
            /* usually there's nothing to do */
            if (*(uint32_t *)(b + x) == bg4) continue;

            for (int k = x; k < MIN(x + 4, width); k++)
            {
                if (b[k] && b[k] != bg && b[k] != (m[k] & 0x7F))
                {
                    b[k] = bg;
                    found_here = 1;
                }
            }
        }

        /* end of the dot? don't touch anything else (its black outline may be invisible on black background) */
        empty = found_here ? 0 : empty + 1;
        if (found && empty > 3) break;
        found |= found_here;
    }
    return found;
}

/* only outside our bar; returns 1 if Canon's dot was there */
static REQUIRES(lvinfo_sem)
int tidy_hide_canon_dot(int bar_y, int bar_height)
{
    if (!RECORDING_H264 || !is_movie_mode() || gui_menu_shown()) return 0;

    #ifdef FEATURE_REC_NOTIFY
    extern int rec_notify;
    if (rec_notify == 2) return 0;          /* "REC" is displayed over Canon's dot */
    #endif

    int width = TIDY_CANON_DOT_WIDTH;
    int y_max = os.y_max;

    if (tidy_rot.dir)
    {
        /* one of our bars is on the right side of the screen */
        width -= TIDY_BAR_HEIGHT + 2;

        /* grip down: the histogram is also there, see hist_draw_vertical */
        if (tidy_rot.dir == 1 && hist_draw) y_max = tidy_rot.black_top + HIST_VERTICAL_MARGIN;
    }
    else if (bar_y < os.y0 + os.y_ex / 2)
    {
        int below = tidy_erase_canon_dot(width, bar_y + bar_height, 1, 8, y_max);
        int above = tidy_erase_canon_dot(width, bar_y - 1, -1, TIDY_CANON_DOT_HEIGHT, y_max);
        return below || above;
    }

    /* our top bar is at the bottom of the screen, or the camera is held vertically */
    return tidy_erase_canon_dot(width, os.y0, 1, TIDY_CANON_DOT_HEIGHT, y_max);
}

static REQUIRES(lvinfo_sem)
void tidy_display_bar(int bottom, int bar_y, int bar_height)
{
    if (tidy_count != _info_items_count + 2)
    {
        tidy_assign_slots();
    }

    int first = bottom ? tidy_top_count : 0;
    int last = bottom ? tidy_count : tidy_top_count;
    
    int bg = tidy_choose_background(bottom);

    tidy_find_layout(first, last, bg);

    int x = 0;
    for (int i = first; i < last; i++)
    {
        int place = tidy_item_slots[i]->place;
        if ((place == TIDY_MAIN || place == TIDY_SMALL) && is_active(tidy_items[i]))
        {
            x = tidy_draw_item(tidy_items[i], x, bar_y, bar_height, bg);
        }
    }
    for (int i = last - 1; i >= first; i--)
    {
        if (tidy_item_slots[i]->place == TIDY_SMALL_RIGHT && is_active(tidy_items[i]))
        {
            x = tidy_draw_item(tidy_items[i], x, bar_y, bar_height, bg);
        }
    }
    lvinfo_fill(bg, x, bar_y, TIDY_WIDTH - x, bar_height);

    if (bg == COLOR_BG_DARK)
    {
        /* no thin line of bright image between our bar and the screen edge */
        int y0 = tidy_rot.dir ? 0 : os.y0;
        int y_max = tidy_rot.dir ? VERTICAL_HEIGHT : os.y_max;
        int above = bar_y - y0;
        int below = y_max - (bar_y + bar_height);
        if (above > 0 && above <= LVINFO_MAX_EDGE_GAP) lvinfo_fill(bg, 0, y0, TIDY_WIDTH, above);
        if (below > 0 && below <= LVINFO_MAX_EDGE_GAP) lvinfo_fill(bg, 0, bar_y + bar_height, TIDY_WIDTH, below);
    }

    if (!bottom)
    {
        tidy_hide_canon_dot(bar_y, bar_height);
    }
}

/* the right side of the top bar, without updating the items */
static REQUIRES(lvinfo_sem)
void tidy_repair_right_side(int bar_y, int bar_height)
{
    int bg = tidy_choose_background(0);

    int x0 = os.x_max - TIDY_CANON_DOT_WIDTH;
    int x = x0;
    for (int pass = 0; pass < 2; pass++)
    {
        for (int i = tidy_top_count - 1; i >= 0; i--)
        {
            struct lvinfo_item * item = tidy_items[i];
            if (tidy_item_slots[i]->place != TIDY_SMALL_RIGHT || !is_active(item) || item->custom_drawing) continue;
            if (item->x + item->width/2 <= x0) continue;

            if (pass == 0) x = MIN(x, item->x - item->width/2);
            else           x = tidy_draw_item(item, x, bar_y, bar_height, bg);
        }
    }
    lvinfo_fill(bg, x, bar_y, TIDY_WIDTH - x, bar_height);
}

/* H.264: show our red dot instead of Canon's, as soon as possible.
 * starting: the camera is preparing to record. The overlays are turned off (see get_global_draw), so only do the minimum here:
 * don't call the update functions of other items. (1 = first call, 2 = next calls) */
EXCLUDES(lvinfo_sem)
void lvinfo_replace_canon_dot(int starting)
{
    take_semaphore(lvinfo_sem, 0);

    tidy_rot = vertical_rotation();
    if (tidy_rot.dir) tidy_choose_background(0);
    int bar_y = tidy_bar_pos(0);
    int bar_height = TIDY_BAR_HEIGHT;
    int ok = lvinfo_tidy_style() && is_movie_mode() && tidy_count == _info_items_count + 2;
    int found = ok && tidy_hide_canon_dot(bar_y, bar_height);

    if (ok && starting)
    {
        if (found && !tidy_rot.dir) tidy_repair_right_side(bar_y, bar_height);

        /* camera held vertically, grip up: Canon's dot was over this one */
        if ((starting == 1 || (found && tidy_rot.dir)) && is_active(&tidy_status) && !gui_menu_shown())
        {
            /* red dot + REC */
            struct lvinfo_item * status = &tidy_status;
            lvinfo_update_items(&status, 1, 0);
            tidy_draw_item(status, status->x - status->width/2, bar_y, bar_height, status->color_bg);
        }
    }

    give_semaphore(lvinfo_sem);

    if (found && !starting)
    {
        /* Canon's dot was also over our bar */
        lvinfo_display(1, vertical_dir() && should_draw_bottom_bar());
    }
}

/* H.264: when recording is started or stopped from the button, don't even let Canon show its dot for a moment
 * (when stopping, Canon paints a black box over its dot, so also over our clock).
 * Same trick as "small hacks" from raw video: Canon can't draw on the screen (front buffer disabled).
 * Keep it short, because Canon's messages are not displayed either.
 * If anything unexpected happens, let Canon redraw its screen. */
#define CANON_HOLD_STEP 50              /* ms */
#define CANON_HOLD_AFTER 1000           /* after recording has started or stopped */
#define CANON_HOLD_NO_START 1000        /* recording didn't start? */
#define CANON_HOLD_MAX 3000             /* since last key press */

static volatile int canon_hold = 0;             /* Canon can't draw right now */
static volatile int canon_hold_timer = 0;       /* timer running */
static volatile int canon_hold_redraw = 0;      /* somebody asked for a redraw in the meantime */
static volatile int canon_hold_stopping = 0;    /* 0 = starting, 1 = stopping */
static volatile int canon_hold_elapsed = 0;
static volatile int canon_hold_done = 0;        /* time since recording has started or stopped */

/* also called from timer interrupt */
static void canon_hold_release(int also_redraw)
{
    canon_hold = 0;

    /* our menu was opened in the meantime? it will do the same when closing */
    if (gui_menu_shown()) return;

    WINSYS_BMP_DIRTY_BIT_NEG = 0;
    lens_display_set_dirty();
    if (also_redraw) redraw();
}

static void canon_hold_step()
{
    canon_hold_timer = 0;
    if (!canon_hold) return;

    canon_hold_elapsed += CANON_HOLD_STEP;

    if (canon_hold_stopping ? !RECORDING_H264 : RECORDING_H264_STARTED)
    {
        canon_hold_done += CANON_HOLD_STEP;
        if (canon_hold_done >= CANON_HOLD_AFTER)
        {
            /* all fine; after stopping, Canon may still have to paint its black box
             * (it couldn't do it until now), so let it redraw everything */
            canon_hold_release(canon_hold_redraw || canon_hold_stopping);
            return;
        }
    }

    int changed = canon_hold_done && (canon_hold_stopping ? RECORDING_H264 : !RECORDING_H264);
    int not_started = !canon_hold_stopping && !RECORDING_H264 && canon_hold_elapsed >= CANON_HOLD_NO_START;

    if (changed || not_started || gui_state != GUISTATE_IDLE || canon_hold_elapsed >= CANON_HOLD_MAX)
    {
        canon_hold_release(!RECORDING_H264_STARTING);
        return;
    }

    canon_hold_timer = 1;
    delayed_call(CANON_HOLD_STEP, canon_hold_step, 0);
}

/* called from GUI task, before Canon code gets the button */
void lvinfo_canon_dot_key(int key)
{
    if (canon_hold && (key == BGMT_INFO || key == BGMT_MENU || key == BGMT_PLAY))
    {
        canon_hold_release(1);
        return;
    }

    if (key != BGMT_LV) return;

    if (canon_hold)
    {
        /* pressed again: start counting from here */
        canon_hold_stopping = RECORDING_H264;
        canon_hold_elapsed = canon_hold_done = 0;
        return;
    }

    if (canon_hold_timer) return;
    if (!lv || !is_movie_mode() || RECORDING_CUSTOM || gui_menu_shown() || EXT_MONITOR_CONNECTED) return;
    if (!lvinfo_tidy_style() || !get_global_draw() || canon_gui_front_buffer_disabled()) return;

    #ifdef FEATURE_REC_NOTIFY
    extern int rec_notify;
    if (rec_notify == 1 || rec_notify == 2) return;     /* these are displayed on the screen and need a full redraw */
    #endif

    canon_hold_stopping = RECORDING_H264;
    canon_hold_elapsed = canon_hold_done = canon_hold_redraw = 0;
    canon_hold = 1;
    canon_gui_disable_front_buffer();
    canon_hold_timer = 1;
    delayed_call(CANON_HOLD_STEP, canon_hold_step, 0);
}

int lvinfo_canon_dot_on_hold()
{
    return canon_hold;
}

/* called when redrawing the screen; returns 1 if Canon's part has to wait */
int lvinfo_canon_dot_skip_redraw()
{
    if (!canon_hold) return 0;
    canon_hold_redraw = 1;
    return 1;
}

#endif /* FEATURE_TIDY_LVINFO */

EXCLUDES(lvinfo_sem)
void lvinfo_display(int top, int bottom)
{
    take_semaphore(lvinfo_sem, 0);

#ifdef FEATURE_TIDY_LVINFO
    static int prev_tidy = 0;
    int tidy = lvinfo_tidy_style();
    if (tidy)
    {
        tidy_rot = vertical_rotation();
        if (top)    tidy_display_bar(0, tidy_bar_pos(0), TIDY_BAR_HEIGHT);
        if (bottom) tidy_display_bar(1, tidy_bar_pos(1), TIDY_BAR_HEIGHT);
        prev_tidy = 1;
        give_semaphore(lvinfo_sem);
        return;
    }
    if (prev_tidy)
    {
        /* back to the classic style: all fonts and positions were changed */
        lvinfo_refresh_layout();
        prev_tidy = 0;
    }
#endif

    static int refresh_timer = INT_MIN;
    if (layout_dirty && should_run_polling_action(2000, &refresh_timer))
    {
        lvinfo_refresh_layout();
        layout_dirty = 0;
    }
    
    if (top)
    {
        lvinfo_align_and_display(top_items, top_count, 0, get_ml_topbar_pos(), TOTAL_WIDTH, 32);
    }
    
    if (bottom)
    {
        lvinfo_align_and_display(bot_items, bot_count, 0, get_ml_bottombar_pos(), TOTAL_WIDTH, 32);
    }
    
    give_semaphore(lvinfo_sem);
}

static void lvinfo_init()
{
    lvinfo_sem = create_named_semaphore("lvinfo_sem", SEM_CREATE_UNLOCKED);
}

INIT_FUNC("lvinfo", lvinfo_init);

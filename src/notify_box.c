/** \file
 * Dialog test code
 * Based on http://code.google.com/p/400plus/source/browse/trunk/menu_developer.c
 */
#include "dryos.h"
#include "bmp.h"
#include "tasks.h"
#include "debug.h"
#include "menu.h"
#include "property.h"
#include "config.h"
#include "gui.h"
#include "lens.h"

static struct semaphore * notify_box_show_sem = 0;
static struct semaphore * notify_box_main_sem = 0;

static int notify_box_timeout = 0;
static int notify_box_stop_request = 0;
static int notify_box_dirty = 0;
static char notify_box_msg[100];
static char notify_box_msg_tmp[100];

#ifdef FEATURE_TIDY_NOTIFY

/* Tidy notifications: centered black box, under the top info bar.
 * The box is redrawn all the time (other overlays may draw over it), so each pixel is written only once, to avoid flicker. */

#define NOTIFY_Y 52
#define NOTIFY_LEFT 28          /* space for the yellow mark */
#define NOTIFY_RIGHT 16
#define NOTIFY_MARGIN 7         /* above and below the text */
#define NOTIFY_MAX_TEXT_WIDTH (680 - NOTIFY_LEFT - NOTIFY_RIGHT)
#define NOTIFY_MAX_LINES 8

static char notify_box_text[sizeof(notify_box_msg)];
static char * notify_box_lines[NOTIFY_MAX_LINES];
static int notify_box_num_lines = 0;
static int notify_box_width = 0;
static int notify_box_font = 0;

/* split the message into lines; returns 1 if everything fits.
 * (truncate: cut the words that are wider than the box) */
static int notify_box_split(int font, int truncate)
{
    memcpy(notify_box_text, notify_box_msg, sizeof(notify_box_text));
    notify_box_text[sizeof(notify_box_text) - 1] = 0;

    notify_box_font = font;
    notify_box_num_lines = 0;
    notify_box_width = 0;

    char * text = notify_box_text;
    while (*text && notify_box_num_lines < NOTIFY_MAX_LINES)
    {
        char * end = text;
        while (*end && *end != '\n' && *end != '\r') end++;
        char * next = end;
        char end_char = *end;
        if (*next == '\r') next++;
        if (*next == '\n') next++;
        *end = 0;

        int max_len = bmp_strlen_clipped(font, text, NOTIFY_MAX_TEXT_WIDTH);
        if (max_len > 0 && max_len < end - text)
        {
            /* too long: break the line at the last space that fits */
            char * space = text + max_len;
            while (space > text && *space != ' ') space--;
            if (space > text)
            {
                *end = end_char;
                *space = 0;
                next = space + 1;
            }
            else if (truncate)
            {
                text[max_len] = 0;
            }
            else return 0;
        }

        notify_box_width = MAX(notify_box_width, bmp_string_width(font, text));
        notify_box_lines[notify_box_num_lines++] = text;
        text = next;
    }
    return !*text;
}

/* only needed when the message changes */
static void notify_box_layout()
{
    if (!notify_box_split(FONT_MED_LARGE, 0))
        notify_box_split(FONT_MED, 1);
}

static void notify_box_draw()
{
    int line_height = fontspec_font(notify_box_font)->height + 2;
    int w = NOTIFY_LEFT + notify_box_width + NOTIFY_RIGHT;
    int h = NOTIFY_MARGIN * 2 + notify_box_num_lines * line_height;
    int x = (720 - w) / 2;
    int y = NOTIFY_Y;
    int xt = x + NOTIFY_LEFT;
    int yt = y + NOTIFY_MARGIN;

    if (!notify_box_num_lines) return;

    /* above and below the text, with round corners */
    for (int i = 0; i < NOTIFY_MARGIN; i++)
    {
        int r = MAX(2 - i, 0);
        bmp_fill(COLOR_BLACK, x + r, y + i, w - 2*r, 1);
        bmp_fill(COLOR_BLACK, x + r, y + h - 1 - i, w - 2*r, 1);
    }

    /* yellow mark */
    int text_height = h - 2 * NOTIFY_MARGIN;
    bmp_fill(COLOR_BLACK, x, yt, 12, text_height);
    bmp_fill(COLOR_YELLOW, x + 12, yt + 3, 4, text_height - 6);
    bmp_fill(COLOR_BLACK, x + 12, yt, 4, 3);
    bmp_fill(COLOR_BLACK, x + 12, yt + text_height - 3, 4, 3);
    bmp_fill(COLOR_BLACK, x + 16, yt, NOTIFY_LEFT - 16, text_height);

    for (int i = 0; i < notify_box_num_lines; i++)
    {
        int len = bmp_printf(FONT(notify_box_font, COLOR_WHITE, COLOR_BLACK), xt, yt, "%s", notify_box_lines[i]);
        bmp_fill(COLOR_BLACK, xt + len, yt, x + w - xt - len, line_height);
        bmp_fill(COLOR_BLACK, xt, yt + line_height - 2, len, 2);
        yt += line_height;
    }
}

#endif /* FEATURE_TIDY_NOTIFY */

static void NotifyBox_task(void* priv)
{
    TASK_LOOP
    {
        // wait until some other task asks for a notification
        int err = take_semaphore(notify_box_show_sem, 500);
        if (err)
            continue;
        
        if (!notify_box_timeout) 
            continue;
        
        // show notification for a while, then redraw to erase it
        notify_box_stop_request = 0;
        notify_box_dirty = 0;
        #ifdef FEATURE_TIDY_NOTIFY
        notify_box_layout();
        #endif
        for ( ; notify_box_timeout > 0 ; notify_box_timeout -= 50)
        {
            if (notify_box_dirty)
            {
                /* clear old message */
                redraw();
                notify_box_dirty = 0;
                #ifdef FEATURE_TIDY_NOTIFY
                notify_box_layout();
                #endif
            }
            #ifdef FEATURE_TIDY_NOTIFY
            notify_box_draw();
            #else
            bmp_printf(FONT_LARGE,  50,  50, notify_box_msg);
            #endif
            msleep(50);
            if (notify_box_stop_request)
                break;
        }
        notify_box_timeout = 0;
        redraw();
    }
}

TASK_CREATE( "notifybox_task", NotifyBox_task, 0, 0x1b, 0x1000 );

void NotifyBoxHide()
{
    notify_box_stop_request = 1;
}

void NotifyBox(int timeout, char* fmt, ...) 
{
    // make sure this is thread safe
    take_semaphore(notify_box_main_sem, 0);
    
    va_list ap;
    va_start( ap, fmt );
    vsnprintf( notify_box_msg_tmp, sizeof(notify_box_msg_tmp)-1, fmt, ap );
    va_end( ap );
    
    if (notify_box_timeout && streq(notify_box_msg_tmp, notify_box_msg)) 
    {
        // same message: do not redraw, just re-set the timeout
        notify_box_timeout = MAX(timeout, 100);
        goto end;
    }

    // new message
    qprint("[NotifyBox] "); qprint(notify_box_msg_tmp); qprint("\n");
    memcpy(notify_box_msg, notify_box_msg_tmp, sizeof(notify_box_msg));
    notify_box_msg[sizeof(notify_box_msg)-1] = '\0';
    notify_box_timeout = MAX(timeout, 100);
    if (notify_box_timeout)
        notify_box_dirty = 1; // ask for a redraw, message changed

    give_semaphore(notify_box_show_sem); // request displaying the notification box

end:
    give_semaphore(notify_box_main_sem); // done, other call can be made now
}

static void dlg_init()
{
    notify_box_show_sem = create_named_semaphore("nbox_show_sem", SEM_CREATE_LOCKED);
    notify_box_main_sem = create_named_semaphore("nbox_done_sem", SEM_CREATE_UNLOCKED);
}

INIT_FUNC(__FILE__, dlg_init);

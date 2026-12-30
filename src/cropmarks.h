#ifndef _cropmarks_h_
#define _cropmarks_h_
/**
 * @brief Set custom movie cropmarks in LiveView
 *
 * @param x X coordinate
 * @param y Y coordinate
 * @param w Width
 * @param h Height
 * @addtogroup cropmarks
 */
void set_movie_cropmarks(int x, int y, int w, int h);
/**
 * @brief Reset LiveView movie cropmarks
 */
void reset_movie_cropmarks();
/**
 * @brief Raw video: the recorded image covers the entire screen, so there is nothing to hide behind black borders
 *        (the info bars will be drawn over the image).
 */
void set_movie_cropmarks_fullscreen();
/**
 * @brief Can the info bars be drawn over the recorded image? (if not, don't call set_movie_cropmarks_fullscreen)
 */
int movie_cropmarks_fullscreen_supported();
/**
 * @brief Are the info bars drawn over the recorded image right now?
 */
int movie_cropmarks_are_fullscreen();

void crop_set_dirty(int redraw_timeout);

#endif

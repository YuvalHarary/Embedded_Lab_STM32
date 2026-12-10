/* lab04_font.h: a vector font for an XY display.
 *
 * font_render() turns a text into a list of points that draw it as lines.
 * Each character is one continuous path where possible ('!' has two);
 * a move without drawing is one point, so it shows only as a faint line. Upper-case letters A to Z
 * (lower case is drawn as upper case), digits 0 to 9, '<', '!', and space.
 *
 * The points are in the square -1 to 1 on each axis, with (0, 0) at the
 * centre of the screen. The text is centred and scaled to fit. */
#ifndef LAB04_FONT_H
#define LAB04_FONT_H

#include <stdint.h>

/* Writes the points of text to x[] and y[], at most max_points of them.
 * Returns the number of points written. */
uint32_t font_render(const char *text, float *x, float *y,
                     uint32_t max_points);

#endif

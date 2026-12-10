/* lab04_font.c: a vector font for an XY display. See lab04_font.h. */
#include "lab04_font.h"
#include <math.h>
#include <string.h>

/* Each glyph is a list of (x, y) corners on a grid 4 wide and 6 high,
 * joined by lines. -1 lifts the pen; -2 ends the glyph. */
typedef struct {
  char c;
  signed char p[28];
} glyph_t;

static const glyph_t font[] = {
  {'A', {0,0, 1,3, 3,3, 1,3, 2,6, 4,0, -2}},
  {'B', {0,0, 0,6, 3,6, 4,5, 4,4, 3,3, 0,3, 3,3, 4,2, 4,1, 3,0, 0,0, -2}},
  {'C', {4,6, 0,6, 0,0, 4,0, -2}},
  {'D', {0,0, 0,6, 3,6, 4,4, 4,2, 3,0, 0,0, -2}},
  {'E', {4,6, 0,6, 0,3, 3,3, 0,3, 0,0, 4,0, -2}},
  {'F', {4,6, 0,6, 0,3, 3,3, 0,3, 0,0, -2}},
  {'G', {4,6, 0,6, 0,0, 4,0, 4,3, 2,3, -2}},
  {'H', {0,6, 0,0, 0,3, 4,3, 4,6, 4,0, -2}},
  {'I', {1,6, 3,6, 2,6, 2,0, 1,0, 3,0, -2}},
  {'J', {4,6, 4,0, 0,0, 0,2, -2}},
  {'K', {0,6, 0,0, 0,3, 4,6, 0,3, 4,0, -2}},
  {'L', {0,6, 0,0, 4,0, -2}},
  {'M', {0,0, 0,6, 2,3, 4,6, 4,0, -2}},
  {'N', {0,0, 0,6, 4,0, 4,6, -2}},
  {'O', {0,0, 0,6, 4,6, 4,0, 0,0, -2}},
  {'P', {0,0, 0,6, 4,6, 4,3, 0,3, -2}},
  {'Q', {4,0, 0,0, 0,6, 4,6, 4,0, 2,2, -2}},
  {'R', {0,0, 0,6, 4,6, 4,3, 0,3, 4,0, -2}},
  {'S', {4,6, 0,6, 0,3, 4,3, 4,0, 0,0, -2}},
  {'T', {0,6, 4,6, 2,6, 2,0, -2}},
  {'U', {0,6, 0,0, 4,0, 4,6, -2}},
  {'V', {0,6, 2,0, 4,6, -2}},
  {'W', {0,6, 1,0, 2,3, 3,0, 4,6, -2}},
  {'X', {0,0, 4,6, 2,3, 0,6, 4,0, -2}},
  {'Y', {0,6, 2,3, 4,6, 2,3, 2,0, -2}},
  {'Z', {0,6, 4,6, 0,0, 4,0, -2}},
  {'0', {0,0, 0,6, 4,6, 4,0, 0,0, 4,6, -2}},
  {'1', {1,5, 2,6, 2,0, 1,0, 3,0, -2}},
  {'2', {0,6, 4,6, 4,3, 0,3, 0,0, 4,0, -2}},
  {'3', {0,6, 4,6, 4,3, 1,3, 4,3, 4,0, 0,0, -2}},
  {'4', {0,6, 0,3, 4,3, 4,6, 4,0, -2}},
  {'5', {4,6, 0,6, 0,4, 3,4, 4,3, 4,1, 3,0, 0,0, -2}},
  {'6', {4,6, 0,6, 0,0, 4,0, 4,3, 0,3, -2}},
  {'7', {0,6, 4,6, 1,0, -2}},
  {'8', {0,3, 0,6, 4,6, 4,0, 0,0, 0,3, 4,3, -2}},
  {'9', {0,0, 4,0, 4,6, 0,6, 0,3, 4,3, -2}},
  {'<', {4,6, 0,3, 4,0, -2}},
  {'!', {2,6, 2,2, -1, 2,1, 2,0, -2}},
};

#define STEP 0.012f /* distance between two points of a line */

static const glyph_t *find_glyph(char c)
{
  if (c >= 'a' && c <= 'z') {
    c = (char)(c - 'a' + 'A');
  }
  for (unsigned i = 0; i < sizeof font / sizeof font[0]; i++) {
    if (font[i].c == c) {
      return &font[i];
    }
  }
  return 0;
}

typedef struct {
  float *x, *y;
  uint32_t n, max;
  float pen_x, pen_y;
} path_t;

static void add_point(path_t *p, float x, float y)
{
  if (p->n < p->max) {
    p->x[p->n] = x;
    p->y[p->n] = y;
    p->n++;
  }
  p->pen_x = x;
  p->pen_y = y;
}

static void line_to(path_t *p, float x, float y)
{
  float dx = x - p->pen_x, dy = y - p->pen_y;
  int steps = (int)(sqrtf(dx * dx + dy * dy) / STEP) + 1;
  float x0 = p->pen_x, y0 = p->pen_y;
  for (int s = 1; s <= steps; s++) {
    add_point(p, x0 + dx * (float)s / (float)steps,
          y0 + dy * (float)s / (float)steps);
  }
}

uint32_t font_render(const char *text, float *x, float *y, uint32_t max_points)
{
  unsigned len = (unsigned)strlen(text);
  while (len > 0 && (unsigned char)text[len - 1] < ' ') {
    len--;  /* a line ending takes no cell */
  }
  if (len == 0) {
    return 0;
  }
  float cell = 1.9f / (float)(len * 5);  /* one grid unit */
  if (cell > 0.06f) {
    cell = 0.06f;
  }
  float x0 = -cell * (5.0f * (float)len - 1.0f) / 2.0f, y0 = -3.0f * cell;
  path_t p = {x, y, 0, max_points, x0, y0};

  for (unsigned i = 0; i < len; i++) {
    const glyph_t *g = find_glyph(text[i]);
    if (g == 0) {
      continue;  /* space or an unknown character */
    }
    float gx = x0 + (float)i * 5.0f * cell;
    const signed char *c = g->p;
    int pen_up = 1;
    while (*c != -2) {
      if (*c == -1) {
        pen_up = 1;
        c++;
        continue;
      }
      float cx = gx + c[0] * cell, cy = y0 + c[1] * cell;
      if (pen_up) {
        add_point(&p, cx, cy);  /* one point: the jump */
        pen_up = 0;
      } else {
        line_to(&p, cx, cy);
      }
      c += 2;
    }
  }
  add_point(&p, x0, y0);  /* back to the start of the text */
  return p.n;
}

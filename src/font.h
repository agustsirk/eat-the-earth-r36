#ifndef FONT_H
#define FONT_H

#include <stdint.h>
#include <stddef.h>

/* Built-in 5x7 crisp bitmap font (ASCII 32..126) — zero SDL_ttf dependency! */
void draw_pixel(uint32_t *buf, int w, int h, int x, int y, uint32_t col);
void draw_rect(uint32_t *buf, int w, int h, int x, int y, int rw, int rh, uint32_t col);
void draw_rect_alpha(uint32_t *buf, int w, int h, int x, int y, int rw, int rh, uint32_t col, uint8_t alpha);
void draw_rect_outline(uint32_t *buf, int w, int h, int x, int y, int rw, int rh, uint32_t col);
void draw_circle(uint32_t *buf, int w, int h, int cx, int cy, int r, uint32_t col);
void draw_circle_outline(uint32_t *buf, int w, int h, int cx, int cy, int r, uint32_t col);
void draw_line(uint32_t *buf, int w, int h, int x0, int y0, int x1, int y1, uint32_t col);
void draw_text(uint32_t *buf, int w, int h, int x, int y, const char *str, uint32_t col, int scale);
void draw_text_shadow(uint32_t *buf, int w, int h, int x, int y, const char *str, uint32_t col, int scale);
void draw_text_centered(uint32_t *buf, int w, int h, int cx, int y, const char *str, uint32_t col, int scale);
int text_width(const char *str, int scale);

#endif

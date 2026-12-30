#include "font.h"
#include <stdlib.h>
#include <string.h>

/* Compact 5x7 font for ASCII 32..95 (lowercase maps to uppercase for crisp readability on 4" screen) */
static const uint8_t FONT5X7[64][5] = {
    {0x00,0x00,0x00,0x00,0x00}, /* 32 ' ' */
    {0x00,0x00,0x5F,0x00,0x00}, /* 33 '!' */
    {0x00,0x07,0x00,0x07,0x00}, /* 34 '"' */
    {0x14,0x7F,0x14,0x7F,0x14}, /* 35 '#' */
    {0x24,0x2A,0x7F,0x2A,0x12}, /* 36 '$' */
    {0x23,0x13,0x08,0x64,0x62}, /* 37 '%' */
    {0x36,0x49,0x55,0x22,0x50}, /* 38 '&' */
    {0x00,0x05,0x03,0x00,0x00}, /* 39 ''' */
    {0x00,0x1C,0x22,0x41,0x00}, /* 40 '(' */
    {0x00,0x41,0x22,0x1C,0x00}, /* 41 ')' */
    {0x14,0x08,0x3E,0x08,0x14}, /* 42 '*' */
    {0x08,0x08,0x3E,0x08,0x08}, /* 43 '+' */
    {0x00,0x50,0x30,0x00,0x00}, /* 44 ',' */
    {0x08,0x08,0x08,0x08,0x08}, /* 45 '-' */
    {0x00,0x60,0x60,0x00,0x00}, /* 46 '.' */
    {0x20,0x10,0x08,0x04,0x02}, /* 47 '/' */
    {0x3E,0x51,0x49,0x45,0x3E}, /* 48 '0' */
    {0x00,0x42,0x7F,0x40,0x00}, /* 49 '1' */
    {0x42,0x61,0x51,0x49,0x46}, /* 50 '2' */
    {0x21,0x41,0x45,0x4B,0x31}, /* 51 '3' */
    {0x18,0x14,0x12,0x7F,0x10}, /* 52 '4' */
    {0x27,0x45,0x45,0x45,0x39}, /* 53 '5' */
    {0x3C,0x4A,0x49,0x49,0x30}, /* 54 '6' */
    {0x01,0x71,0x09,0x05,0x03}, /* 55 '7' */
    {0x36,0x49,0x49,0x49,0x36}, /* 56 '8' */
    {0x06,0x49,0x49,0x29,0x1E}, /* 57 '9' */
    {0x00,0x36,0x36,0x00,0x00}, /* 58 ':' */
    {0x00,0x56,0x36,0x00,0x00}, /* 59 ';' */
    {0x08,0x14,0x22,0x41,0x00}, /* 60 '<' */
    {0x14,0x14,0x14,0x14,0x14}, /* 61 '=' */
    {0x00,0x41,0x22,0x14,0x08}, /* 62 '>' */
    {0x02,0x01,0x51,0x09,0x06}, /* 63 '?' */
    {0x32,0x49,0x79,0x41,0x3E}, /* 64 '@' */
    {0x7E,0x11,0x11,0x11,0x7E}, /* 65 'A' */
    {0x7F,0x49,0x49,0x49,0x36}, /* 66 'B' */
    {0x3E,0x41,0x41,0x41,0x22}, /* 67 'C' */
    {0x7F,0x41,0x41,0x22,0x1C}, /* 68 'D' */
    {0x7F,0x49,0x49,0x49,0x41}, /* 69 'E' */
    {0x7F,0x09,0x09,0x09,0x01}, /* 70 'F' */
    {0x3E,0x41,0x49,0x49,0x7A}, /* 71 'G' */
    {0x7F,0x08,0x08,0x08,0x7F}, /* 72 'H' */
    {0x00,0x41,0x7F,0x41,0x00}, /* 73 'I' */
    {0x20,0x40,0x41,0x3F,0x01}, /* 74 'J' */
    {0x7F,0x08,0x14,0x22,0x41}, /* 75 'K' */
    {0x7F,0x40,0x40,0x40,0x40}, /* 76 'L' */
    {0x7F,0x02,0x0C,0x02,0x7F}, /* 77 'M' */
    {0x7F,0x04,0x08,0x10,0x7F}, /* 78 'N' */
    {0x3E,0x41,0x41,0x41,0x3E}, /* 79 'O' */
    {0x7F,0x09,0x09,0x09,0x06}, /* 80 'P' */
    {0x3E,0x41,0x51,0x21,0x5E}, /* 81 'Q' */
    {0x7F,0x09,0x19,0x29,0x46}, /* 82 'R' */
    {0x46,0x49,0x49,0x49,0x31}, /* 83 'S' */
    {0x01,0x01,0x7F,0x01,0x01}, /* 84 'T' */
    {0x3F,0x40,0x40,0x40,0x3F}, /* 85 'U' */
    {0x1F,0x20,0x40,0x20,0x1F}, /* 86 'V' */
    {0x3F,0x40,0x38,0x40,0x3F}, /* 87 'W' */
    {0x63,0x14,0x08,0x14,0x63}, /* 88 'X' */
    {0x07,0x08,0x70,0x08,0x07}, /* 89 'Y' */
    {0x61,0x51,0x49,0x45,0x43}, /* 90 'Z' */
    {0x00,0x7F,0x41,0x41,0x00}, /* 91 '[' */
    {0x02,0x04,0x08,0x10,0x20}, /* 92 '\' */
    {0x00,0x41,0x41,0x7F,0x00}, /* 93 ']' */
    {0x04,0x02,0x01,0x02,0x04}, /* 94 '^' */
    {0x40,0x40,0x40,0x40,0x40}  /* 95 '_' */
};

static inline uint32_t blend_pixel(uint32_t dst, uint32_t src, uint8_t a) {
    uint32_t inv = 255 - a;
    uint32_t r = (((src >> 16) & 0xFF) * a + ((dst >> 16) & 0xFF) * inv) >> 8;
    uint32_t g = (((src >> 8) & 0xFF) * a + ((dst >> 8) & 0xFF) * inv) >> 8;
    uint32_t b = ((src & 0xFF) * a + (dst & 0xFF) * inv) >> 8;
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

void draw_pixel(uint32_t *buf, int w, int h, int x, int y, uint32_t col) {
    if ((unsigned)x < (unsigned)w && (unsigned)y < (unsigned)h) {
        buf[y * w + x] = 0xFF000000u | col;
    }
}

void draw_rect(uint32_t *buf, int w, int h, int x, int y, int rw, int rh, uint32_t col) {
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + rw; if (x1 > w) x1 = w;
    int y1 = y + rh; if (y1 > h) y1 = h;
    uint32_t c = 0xFF000000u | col;
    for (int py = y0; py < y1; py++) {
        uint32_t *row = buf + py * w;
        for (int px = x0; px < x1; px++) row[px] = c;
    }
}

void draw_rect_alpha(uint32_t *buf, int w, int h, int x, int y, int rw, int rh, uint32_t col, uint8_t alpha) {
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + rw; if (x1 > w) x1 = w;
    int y1 = y + rh; if (y1 > h) y1 = h;
    for (int py = y0; py < y1; py++) {
        uint32_t *row = buf + py * w;
        for (int px = x0; px < x1; px++) {
            row[px] = blend_pixel(row[px], col, alpha);
        }
    }
}

void draw_rect_outline(uint32_t *buf, int w, int h, int x, int y, int rw, int rh, uint32_t col) {
    draw_rect(buf, w, h, x, y, rw, 1, col);
    draw_rect(buf, w, h, x, y + rh - 1, rw, 1, col);
    draw_rect(buf, w, h, x, y, 1, rh, col);
    draw_rect(buf, w, h, x + rw - 1, y, 1, rh, col);
}

void draw_circle(uint32_t *buf, int w, int h, int cx, int cy, int r, uint32_t col) {
    int r2 = r * r;
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            if (dx * dx + dy * dy <= r2) {
                draw_pixel(buf, w, h, cx + dx, cy + dy, col);
            }
        }
    }
}

void draw_circle_outline(uint32_t *buf, int w, int h, int cx, int cy, int r, uint32_t col) {
    int x = r, y = 0, err = 1 - x;
    while (x >= y) {
        draw_pixel(buf, w, h, cx + x, cy + y, col);
        draw_pixel(buf, w, h, cx + y, cy + x, col);
        draw_pixel(buf, w, h, cx - y, cy + x, col);
        draw_pixel(buf, w, h, cx - x, cy + y, col);
        draw_pixel(buf, w, h, cx - x, cy - y, col);
        draw_pixel(buf, w, h, cx - y, cy - x, col);
        draw_pixel(buf, w, h, cx + y, cy - x, col);
        draw_pixel(buf, w, h, cx + x, cy - y, col);
        y++;
        if (err < 0) err += 2 * y + 1;
        else { x--; err += 2 * (y - x + 1); }
    }
}

void draw_line(uint32_t *buf, int w, int h, int x0, int y0, int x1, int y1, uint32_t col) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        draw_pixel(buf, w, h, x0, y0, col);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void draw_text(uint32_t *buf, int w, int h, int x, int y, const char *str, uint32_t col, int scale) {
    if (!str || scale < 1) return;
    int cx = x;
    for (const unsigned char *p = (const unsigned char *)str; *p; p++) {
        unsigned char ch = *p;
        if (ch == '\n') {
            cx = x;
            y += 9 * scale;
            continue;
        }
        if (ch >= 'a' && ch <= 'z') ch = (unsigned char)(ch - 'a' + 'A');
        if (ch < 32 || ch > 95) ch = '?';
        const uint8_t *glyph = FONT5X7[ch - 32];
        for (int col_i = 0; col_i < 5; col_i++) {
            uint8_t bits = glyph[col_i];
            for (int row_i = 0; row_i < 7; row_i++) {
                if (bits & (1 << row_i)) {
                    draw_rect(buf, w, h, cx + col_i * scale, y + row_i * scale, scale, scale, col);
                }
            }
        }
        cx += 6 * scale;
    }
}

void draw_text_shadow(uint32_t *buf, int w, int h, int x, int y, const char *str, uint32_t col, int scale) {
    draw_text(buf, w, h, x + scale, y + scale, str, 0x101018, scale);
    draw_text(buf, w, h, x, y, str, col, scale);
}

int text_width(const char *str, int scale) {
    if (!str) return 0;
    int len = (int)strlen(str);
    return len > 0 ? (len * 6 - 1) * scale : 0;
}

void draw_text_centered(uint32_t *buf, int w, int h, int cx, int y, const char *str, uint32_t col, int scale) {
    int tw = text_width(str, scale);
    draw_text_shadow(buf, w, h, cx - tw / 2, y, str, col, scale);
}

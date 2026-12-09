#include "lib/stdint.h"
#include "video/font.h"
#include "video/video.h"
#include "video/cursor.h"
#include "video/console.h"

#define SCREEN_MARGIN_X 2

static uint8_t global_scale = 2;

uint8_t get_font_scale(void) {
    return global_scale;
}

void set_font_scale(uint8_t scale) {
    global_scale = scale;
}

void new_line(void) {
    set_cursor(SCREEN_MARGIN_X, get_cursor_y() + 1);
}

void draw_char(uint16_t start_x, uint16_t start_y, uint8_t c, uint32_t color) {
    if (global_scale <= 0) global_scale = 2;

    uint8_t* vga_c = (uint8_t*)get_font(c);
    if (!vga_c) return;

    uint16_t scale = global_scale;
    uint16_t glyph_size = 8 * scale;
    if (glyph_size < 1) glyph_size = 1;

    for (int py = 0; py < glyph_size; py++) {
        int src_y = py / scale;
        if (src_y > 7) src_y = 7;

        unsigned char row = vga_c[src_y];

        for (int px = 0; px < glyph_size; px++) {
            int src_x = px / scale;
            if (src_x > 7) src_x = 7;

            if ((row & (0x80 >> src_x)) != 0) {
                put_pixel(start_x + px, start_y + py, color);
            }
        }
    }
}

void print_char(uint8_t ch, uint32_t color) {
    erase_cursor();

    if (ch == '\n') {
        new_line();
        return;
    } else if (ch == '\t') {
        move_cursor(4, 0);
    }

    if (get_cursor_x() < SCREEN_MARGIN_X) {
        set_cursor(SCREEN_MARGIN_X, get_cursor_y());
    }

    if (get_raw_cursor_x() >= SCREEN_WIDTH) {
        set_cursor(SCREEN_MARGIN_X, get_cursor_y() + 1);
    }

    if (get_raw_cursor_y() >= SCREEN_HEIGHT) {
        set_cursor(SCREEN_MARGIN_X, 0);
        clear(rgb(0, 0, 0));
    }

    draw_char(get_raw_cursor_x(), get_raw_cursor_y(), ch, color);
    move_cursor(1, 0);
}

void draw_black_square(uint16_t x, uint16_t y, uint32_t color) {
    uint16_t g = 8 * get_font_scale();
    fill_rect(x, y, g, g, color);
}

void clear(uint32_t color) {
    video_memset(0, 0, color, (uint32_t)SCREEN_WIDTH * SCREEN_HEIGHT);
}

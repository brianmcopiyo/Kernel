#ifndef DRIVERS_CONSOLE_CONSOLE_H
#define DRIVERS_CONSOLE_CONSOLE_H

#include <stdint.h>

void console_init(uint32_t fg_rgb, uint32_t bg_rgb);
void console_refresh_display(void);
void console_route_display(void);
void console_set_framebuffer_output(int enabled);
int console_framebuffer_output(void);
void console_set_viewport(uint64_t x, uint64_t y, uint64_t w, uint64_t h);
void console_replay_viewport(void);
void console_replay_clipped(uint64_t x, uint64_t y, uint64_t w, uint64_t h);
void console_clear_viewport(void);
void console_set_palette(uint32_t fg_rgb, uint32_t bg_rgb);
void console_set_glyph_hooks(void (*before)(void), void (*after)(void));
void console_set_damage_hook(void (*fn)(uint64_t x, uint64_t y, uint64_t w, uint64_t h));
void console_get_viewport(uint64_t *x, uint64_t *y, uint64_t *w, uint64_t *h);
void console_set_char_sink(void (*fn)(char c));
void console_save_cursor(uint64_t *col, uint64_t *row);
void console_restore_cursor(uint64_t col, uint64_t row);
void console_get_dimensions(uint64_t *cols, uint64_t *rows);
void console_putc(char c);
void console_puts(const char *str);
void console_put_hex16(uint16_t value);
void console_put_hex64(uint64_t value);
void console_put_dec(uint64_t value);

#endif

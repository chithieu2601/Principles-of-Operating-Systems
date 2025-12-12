#ifndef GRAPHICS_H
#define GRAPHICS_H

#include <stdint.h>

// Define color type (16-bit RGB565)
typedef uint16_t color_t;

// Function list
void init_graphics();
void exit_graphics();
void clear_screen();
char getkey();
void sleep_ms(long ms);
void draw_pixel(int x, int y, color_t color);
void draw_rect(int x, int y, int width, int height, color_t color);
void draw_text(int x, int y, const char* text, color_t color); 
#endif 
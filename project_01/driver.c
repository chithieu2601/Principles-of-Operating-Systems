#include "graphics.h"
#include <stdio.h>

int main() {
    // Initialize graphics
    init_graphics();

    // Clear screen
    clear_screen();

    // Draw a red rectangle
    color_t red = 0xF800; // RGB565
    draw_rect(50, 30, 100, 60, red);

    // Draw some text
    color_t white = 0xFFFF; // RGB565
    draw_text(60, 40, "Hello World!", white);

    // Wait for user to press 'q' to quit
    char key = 0;
    while (key != 'q') {
        key = getkey();
        sleep_ms(50);
    }

    // Exit graphics
    exit_graphics();

    return 0;
}
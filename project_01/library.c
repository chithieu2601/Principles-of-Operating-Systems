#include "graphics.h"
#include "iso_font.h"

#include <stdio.h>
#include <stdlib.h>

#include <unistd.h>
#include <termios.h>
#include <fcntl.h>
#include <time.h>

#include <linux/fb.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/select.h>

static int fb_fd = -1;
static unsigned short* fb_mem = NULL;
static size_t screen_width = 0;
static size_t screen_height = 0;

// Initialize graphics: map framebuffer and configure terminal
void init_graphics() {
    fb_fd = open("/dev/fb0", O_RDWR);
    if (fb_fd == -1) {
        printf("Error: Cannot open /dev/fb0.\n");
        exit(1);
    }

    struct fb_var_screeninfo vinfo;
    struct fb_fix_screeninfo finfo;

    if (ioctl(fb_fd, FBIOGET_VSCREENINFO, &vinfo) ==-1 ||
        ioctl(fb_fd, FBIOGET_FSCREENINFO, &finfo) == -1) {
        printf("Error:Cannot reading screen info.\n");
        close(fb_fd);
        exit(1);
    }

    screen_width = finfo.line_length;
    screen_height = vinfo.yres_virtual;

    fb_mem = mmap(NULL, screen_width * screen_height, PROT_READ | PROT_WRITE,
                  MAP_SHARED, fb_fd, 0);

    struct termios t;
    ioctl(STDIN_FILENO, TCGETS, &t);
    t.c_lflag &= ~(ICANON | ECHO);
    ioctl(STDIN_FILENO, TCSETS, &t);

    // Hide cursor
    write(STDOUT_FILENO, "\e[?25l", 6);
}

// Exit graphics: unmap framebuffer and restore terminal
void exit_graphics() {
    if (fb_mem) {
        munmap(fb_mem, screen_width * screen_height);
        fb_mem = NULL;
    }
    if (fb_fd >= 0) {
        close(fb_fd);
        fb_fd = -1;
    }

    struct termios t;
    ioctl(STDIN_FILENO, TCGETS, &t);
    t.c_lflag |= ICANON | ECHO;
    ioctl(STDIN_FILENO, TCSETS, &t);

    // Show cursor
    write(STDOUT_FILENO, "\e[?25h", 6);
}

// Clear the terminal screen
void clear_screen() {
    write(STDOUT_FILENO, "\033[2J", 4);
}

// Non-blocking key press
char getkey() {
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(STDIN_FILENO, &fds);

    struct timeval tv = {0, 0};

    if (select(STDIN_FILENO + 1, &fds, NULL, NULL, &tv) > 0) {
        char c;
        read(STDIN_FILENO, &c, 1);
        return c;
    }

    return -1;
}

// Sleep in milliseconds
void sleep_ms(long ms) {
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_sec = (ms % 1000) * 1000000;
    nanosleep(&ts, NULL);
}

// Draw a single pixel
void draw_pixel(int x, int y, color_t color) {
    if (x >= 0 && x < (int)(screen_width / 2) && y >= 0 && y < (int)screen_height) {
        fb_mem[y * (screen_width / 2) + x] = color;
    }
}

// Draw a filled rectangle
void draw_rect(int x, int y, int width, int height, color_t color) {
    int x_end = x + width;
    int y_end = y + height;

    if (x_end < x) { 
        int tmp = x; 
        x = x_end; 
        x_end = tmp; 
    }
    if (y_end < y) { 
        int tmp = y; 
        y = y_end; 
        y_end = tmp; 
    }

    for (int j = y; j < y_end; j++) {
        for (int i = x; i < x_end; i++) {
            draw_pixel(i, j, color);
        }
    }
}

// Draw text using iso_font
void draw_text(int x, int y, const char *text, color_t color) {
    for (; *text; text++) {
        for (int row = 0; row < 16; row++) {
            char bits = iso_font[(*text) * 16 + row];
            for (int col = 0; col < 8; col++) {
                if (bits & (1 << col)) {
                    draw_pixel(x + col, y + row, color);
                }
            }
        }
        x += 8;
    }
}

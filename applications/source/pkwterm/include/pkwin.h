#pragma once

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    const char * name;
    int width, height;
    uint16_t id;
} window_t;

void pkw_init(void);

window_t * pkw_window_init(const char * name);

bool pkw_window_resize(window_t * window, int w, int h);

void pkw_window_clear(window_t * window, uint8_t color);
void pkw_window_draw_char(window_t * window, int x, int y, char c);
void pkw_window_draw_str(window_t * window, int x, int y, char * str, int str_len);

char pkw_window_read_char(window_t * window);


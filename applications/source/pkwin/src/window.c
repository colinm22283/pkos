#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include <unistd.h>

#include <state.h>
#include <window.h>
#include <config.h>
#include <packet.h>
#include <font.h>

window_t * window_init(const char * name, int w, int h, int sock_fd, int id) {
    /* printf("window_init(name: %s, w: %i, h: %i, id: %i)\n", name, w, h, id); */
    window_t * window = malloc(sizeof(window_t));

    window->title = malloc(strlen(name) + 1);
    strcpy(window->title, name);

    window->x = 10;
    window->y = 10;

    window->id      = id;
    window->sock_fd = sock_fd;

    window->w = w;
    window->h = h;
    window->fb = map(0, NULL, window->w * window->h, 0, MAP_ANON | MAP_WRITE);
    if (window->fb == NULL) printf("OH DEAR 1\n");

    for (int i = 0; i < window->w * window->h; i++) window->fb[i] = 20;

    focus_window = window;

    return window;
}

void window_free(window_t * window) {
    /* free(window->fb); */
    free(window);
}

void window_click(window_t * window, int x, int y) {
    int rx = x - window->x;
    int ry = y - window->y;

    if (rx >= 0 && rx < window->w && ry >= 0 && window->h) printf("CLICKED\n");
    else if (rx >= 0 && rx < window->w && ry >= -bar_height && ry < 0) {
        held_window = window;
        focus_window = window;
    }
}

void window_press(window_t * window, uint16_t code) {
    static pkw_cmd_kbd_t message = {
        .header = {
            .command = PKW_CMD_KBD,
            .size = sizeof(pkw_cmd_kbd_t),
        },
        .action = 0,
    };

    message.header.window_id = window->id;
    message.scancode = code;

    int result = write(window->sock_fd, (char *) &message, sizeof(pkw_cmd_kbd_t));

    if (result < 0) {
        printf("Unable to send key to window: %s\n", strerrordesc_np(-result));
    }
}

void window_release(window_t * window, uint16_t code) {
    static pkw_cmd_kbd_t message = {
        .header = {
            .command = PKW_CMD_KBD,
            .size = sizeof(pkw_cmd_kbd_t),
        },
        .action = 1,
    };

    message.header.window_id = window->id;
    message.scancode = code;

    int result = write(window->sock_fd, (char *) &message, sizeof(pkw_cmd_kbd_t));

    if (result < 0) {
        printf("Unable to send key to window: %s\n", strerrordesc_np(-result));
    }
}

void window_draw_char(window_t * window, char c, int ix, int iy) {
    int ox = ((c - 32) % 32) * 6;
    int oy = ((c - 32) / 32) * 9;

    for (int x = 0; x < 5; x++) {
        for (int y = 0; y < 8; y++) {
            int sx = ix + x;
            int sy = iy + y;

            if (sx < 0 || sx >= window->w || sy < 0 || sy >= window->h) continue;

            if (font.pixels[(oy + y) * font.w + (ox + x)] != 16) {
                window->fb[sy * window->w + sx] = 16;
            }
        }
    }
}

void window_resize(window_t * window, int w, int h) {
    /* printf("window_resize(w: %i, h: %i)\n", w, h); */
    window->w = w;
    window->h = h;
    /* window->fb = realloc(window->fb, w * h); */
    window->fb = map(0, NULL, window->w * window->h, 0, MAP_ANON | MAP_WRITE);
    if (window->fb == NULL) printf("OH DEAR 1\n");
}


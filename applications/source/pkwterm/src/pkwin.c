#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdatomic.h>
#include <time.h>

#include <pkwin.h>
#include <packet.h>
#include <keys.h>

int recv_pos = 0;
int recv_size = 0;
pkw_cmd_header_t * recv_buffer[128];

atomic_flag pkw_lock = ATOMIC_FLAG_INIT;
atomic_flag pkw_recv_lock = ATOMIC_FLAG_INIT;

static inline void acquire(atomic_flag * lock) {
    while (atomic_flag_test_and_set_explicit(lock, memory_order_acquire)) {
        __builtin_ia32_pause();
        nanosleep(1);
    }
}

static inline void release(atomic_flag * lock) {
    atomic_flag_clear_explicit(lock, memory_order_release);
}

static inline char key_to_ascii(int key) {
    switch (key) {
        case KEY_A: return 'a';
        case KEY_B: return 'b';
        case KEY_C: return 'c';
        case KEY_D: return 'd';
        case KEY_E: return 'e';
        case KEY_H: return 'h';
        case KEY_I: return 'i';
        case KEY_K: return 'k';
        case KEY_L: return 'l';
        case KEY_M: return 'm';
        case KEY_N: return 'n';
        case KEY_O: return 'o';
        case KEY_P: return 'p';
        case KEY_S: return 's';
        case KEY_T: return 't';
        case KEY_W: return 'w';

        case KEY_DOT: return '.';

        case KEY_SPACE: return ' ';
        case KEY_ENTER: return '\n';

        default: return '\0';
    }
}

int sock_fd;

__attribute__((noreturn)) void pkw_recv_loop(void) {
    while (true) {
        char c;
        pkw_cmd_header_t * cmd = receive_command(sock_fd);

        if (cmd != NULL) {
            acquire(&pkw_recv_lock);

            if (recv_size < 128) {
                void * slot = recv_buffer[(recv_pos + recv_size) % 128] = malloc(cmd->size);
                memcpy(slot, cmd, cmd->size);

                recv_size = (recv_size + 1) % 128;
            }

            release(&pkw_recv_lock);
        }
    }
}

void * pkw_recv(void) {
    acquire(&pkw_recv_lock);

    while (recv_size == 0) {
        release(&pkw_recv_lock);

        nanosleep(1000000);

        acquire(&pkw_recv_lock);
    }

    pkw_cmd_header_t * cmd = recv_buffer[recv_pos];

    recv_pos = (recv_pos + 1) % 128;
    recv_size = (recv_size - 1) % 128;

    release(&pkw_recv_lock);

    return cmd;
}

void * pkw_recv_filter(uint8_t command) {
    acquire(&pkw_recv_lock);

    while (recv_size == 0 || recv_buffer[recv_pos]->command != command) {
        release(&pkw_recv_lock);

        nanosleep(1000000);

        acquire(&pkw_recv_lock);
    }

    pkw_cmd_header_t * cmd = recv_buffer[recv_pos];

    recv_pos = (recv_pos + 1) % 128;
    recv_size = (recv_size - 1) % 128;

    release(&pkw_recv_lock);

    return cmd;
}

void pkw_init(void) {
    sock_fd = socket(SOCKET_UNIX, SOCKET_STREAM, 0);
    if (sock_fd < 0) {
        printf("Error opening server socket: %s\n", strerrordesc_np(-sock_fd));
    }

    char addr_buffer[512];
    sockaddr_unix_t * sockaddr = (sockaddr_unix_t *) addr_buffer;
    strcpy(sockaddr->path, "/tmp/pkw.sock");

    int result;

    result = connect(sock_fd, (const sockaddr_t *) sockaddr, strlen(sockaddr->path) + 2);
    if (result < 0) {
        printf("Unable to connect to /tmp/pkw.sock: %s\n", strerrordesc_np(-result));
    }

    thread(pkw_recv_loop);
}

window_t * pkw_window_init(const char * name) {
    acquire(&pkw_lock);

    printf("Create window\n");

    pkw_cmd_create_win_t packet = {
        .header = {
            .command = PKW_CMD_CREATE_WIN,
            .size = sizeof(pkw_cmd_create_win_t),
            .window_id = 0,
        },
    };

    strcpy(packet.title, name);

    write(sock_fd, (char *) &packet, sizeof(pkw_cmd_create_win_t));

    pkw_stat_t * status = pkw_recv_filter(PKW_STAT);

    if (status->status != PKW_STAT_OK) {
        release(&pkw_lock);

        return NULL;
    }

    window_t * window = malloc(sizeof(window_t));

    window->name = name;
    window->width = 40;
    window->height = 40;
    window->id = status->header.window_id;

    release(&pkw_lock);

    free(status);

    return window;
}

bool pkw_window_resize(window_t * window, int w, int h) {
    acquire(&pkw_lock);

    pkw_cmd_resize_t packet = {
        .header = {
            .command = PKW_CMD_RESIZE,
            .size = sizeof(pkw_cmd_resize_t),
            .window_id = window->id,
        },
        .w = w,
        .h = h,
    };

    write(sock_fd, (char *) &packet, sizeof(pkw_cmd_resize_t));

    pkw_stat_t * status = pkw_recv_filter(PKW_STAT);

    window->width = w;
    window->height = h;

    release(&pkw_lock);

    bool ret = status->status == PKW_STAT_OK;

    free(status);

    return ret;
}

void pkw_window_clear(window_t * window, uint8_t color) {
    acquire(&pkw_lock);

    pkw_cmd_send_pixels_t * buf = malloc(sizeof(pkw_cmd_header_t) + window->width * window->height);

    buf->header.command = PKW_CMD_SEND_PIXELS;
    buf->header.size = sizeof(pkw_cmd_header_t) + window->width * window->height;
    buf->header.window_id = window->id;

    for (int i = 0; i < window->width * window->height; i++) {
        buf->pixels[i] = color;
    }

    write(sock_fd, (char *) buf, sizeof(pkw_cmd_header_t) + window->width * window->height);

    pkw_stat_t * status = pkw_recv_filter(PKW_STAT);

    free(buf);

    release(&pkw_lock);

    free(status);
}

void pkw_window_draw_char(window_t * window, int x, int y, char c) {
    acquire(&pkw_lock);

    pkw_cmd_draw_char_t packet = {
        .header = {
            .command = PKW_CMD_DRAW_CHAR,
            .size = sizeof(pkw_cmd_draw_char_t),
            .window_id = window->id,
        },
        .x = x,
        .y = y,
        .c = c,
    };

    write(sock_fd, (char *) &packet, sizeof(pkw_cmd_draw_char_t));

    pkw_stat_t * status = pkw_recv_filter(PKW_STAT);

    release(&pkw_lock);

    free(status);
}

char pkw_window_read_char(window_t * window) {
    pkw_cmd_kbd_t * cmd = pkw_recv_filter(PKW_CMD_KBD);

    if (cmd != NULL) {
        char c = key_to_ascii(cmd->scancode);

        free(cmd);

        return c;
    }

    return '\0';
}


#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdatomic.h>
#include <time.h>

#include <pkwin.h>
#include <packet.h>
#include <keys.h>

typedef struct cmd_ll_s {
    pkw_cmd_header_t * cmd;
    struct cmd_ll_s * next;
    struct cmd_ll_s * prev;
} cmd_ll_t;

extern cmd_ll_t cmd_head;
extern cmd_ll_t cmd_tail;

cmd_ll_t cmd_head = {
    .next = &cmd_tail,
    .prev = NULL,
};
cmd_ll_t cmd_tail = {
    .next = NULL,
    .prev = &cmd_head,
};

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

bool shift_down = false;

static inline char key_to_ascii(int key) {
    if (shift_down) {
        switch (key) {
            case KEY_7: return '&';

            case KEY_COMMA: return '<';
            case KEY_DOT: return '>';
            case KEY_BACKSLASH: return '|';

            default: return '\0';
        }
    }
    else {
        switch (key) {
            case KEY_A: return 'a';
            case KEY_B: return 'b';
            case KEY_C: return 'c';
            case KEY_D: return 'd';
            case KEY_E: return 'e';
            case KEY_G: return 'g';
            case KEY_H: return 'h';
            case KEY_I: return 'i';
            case KEY_K: return 'k';
            case KEY_L: return 'l';
            case KEY_M: return 'm';
            case KEY_N: return 'n';
            case KEY_O: return 'o';
            case KEY_P: return 'p';
            case KEY_R: return 'r';
            case KEY_S: return 's';
            case KEY_T: return 't';
            case KEY_U: return 'u';
            case KEY_W: return 'w';
            case KEY_Y: return 'y';

            case KEY_7: return '7';

            case KEY_COMMA: return ',';
            case KEY_DOT: return '.';

            case KEY_SPACE: return ' ';
            case KEY_ENTER: return '\n';

            default: return '\0';
        }
    }
}

int sock_fd;

__attribute__((noreturn)) void pkw_recv_loop(void) {
    while (true) {
        char c;
        pkw_cmd_header_t * cmd = receive_command(sock_fd);

        /* printf("Got command %s\n", cmd_to_str(cmd->command)); */

        if (cmd != NULL) {
            acquire(&pkw_recv_lock);

            /* printf("Recv %s\n", cmd_to_str(cmd->command)); */

            cmd_ll_t * node = malloc(sizeof(cmd_ll_t));

            node->cmd = malloc(cmd->size);
            memcpy(node->cmd, cmd, cmd->size);
            node->next = &cmd_tail;
            node->prev = cmd_tail.prev;

            cmd_tail.prev->next = node;
            cmd_tail.prev = node;

            release(&pkw_recv_lock);
        }
    }
}

void * pkw_recv_filter(uint8_t command) {
    acquire(&pkw_recv_lock);

    /* printf("Start %s...\n", cmd_to_str(command)); */

    pkw_cmd_header_t * cmd = NULL;

    while (true) {
        bool command_found = false;
        for (
            cmd_ll_t * node = cmd_head.next;
            node != &cmd_tail;
            node = node->next
        ) {
            if (node->cmd->command == command) {
                command_found = true;

                node->prev->next = node->next;
                node->next->prev = node->prev;

                cmd = node->cmd;

                free(node);

                break;
            }
        }
        if (command_found) break;

        release(&pkw_recv_lock);

        nanosleep(1);

        acquire(&pkw_recv_lock);
    }

    release(&pkw_recv_lock);

    /* printf("End %s...\n", cmd_to_str(command)); */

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

    /* printf("Create window\n"); */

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

    /* printf("Resize\n"); */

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

    /* printf("Clear\n"); */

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

    /* printf("Draw char\n"); */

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

void pkw_window_draw_str(window_t * window, int x, int y, char * str, int str_len) {
    acquire(&pkw_lock);

    /* printf("Draw char\n"); */

    int size = sizeof(pkw_cmd_draw_str_t) + str_len + 1;

    pkw_cmd_draw_str_t * packet = malloc(size);

    packet->header.command = PKW_CMD_DRAW_STR;
    packet->header.size = size;
    packet->header.window_id = window->id;
    packet->x = x;
    packet->y = y;

    memcpy(packet->str, str, str_len);
    packet->str[str_len] = '\0';

    write(sock_fd, (char *) packet, packet->header.size);

    free(packet);

    pkw_stat_t * status = pkw_recv_filter(PKW_STAT);

    release(&pkw_lock);

    free(status);
}

char pkw_window_read_char(window_t * window) {
    pkw_cmd_kbd_t * cmd = pkw_recv_filter(PKW_CMD_KBD);

    if (cmd != NULL) {
        if (cmd->action == 0) {
            if (cmd->scancode == KEY_LEFTSHIFT || cmd->scancode == KEY_RIGHTSHIFT) {
                shift_down = true;
            }
            else {
                char c = key_to_ascii(cmd->scancode);

                free(cmd);

                return c;
            }
        }
        else {
            if (cmd->scancode == KEY_LEFTSHIFT || cmd->scancode == KEY_RIGHTSHIFT) {
                shift_down = false;
            }
        }

        free(cmd);
    }

    return '\0';
}


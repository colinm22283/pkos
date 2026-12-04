#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>

#include <packet.h>

#include <packet.h>
#include <keys.h>

#define WIDTH (320)
#define HEIGHT (200)
uint8_t * fb;

typedef struct {
    int x, y, w, h;
} window_t;

size_t window_count;
window_t * windows;

static inline char key_to_ascii(int key) {
    switch (key) {
        case KEY_A: return 'a';
        case KEY_B: return 'b';
        case KEY_I: return 'i';
        case KEY_K: return 'k';
        case KEY_L: return 'l';
        case KEY_N: return 'n';
        case KEY_P: return 'p';
        case KEY_W: return 'w';

        case KEY_ENTER: return '\n';

        default: return '\0';
    }
}

int main(int argc, const char ** argv) {
    int fb_fd = open("/dev/vga", O_RDWR);
    fb = map(fb_fd, NULL, WIDTH * HEIGHT, 0, MAP_WRITE);

    window_count = 0;
    windows = malloc(1);

    printf("Open socket\n");
    int sock_fd = socket(SOCKET_UNIX, SOCKET_STREAM, 0);
    if (sock_fd < 0) {
        printf("Error opening server socket: %s\n", strerrordesc_np(-sock_fd));
        return 1;
    }

    char addr_buffer[512];
    sockaddr_unix_t * sockaddr = (sockaddr_unix_t *) addr_buffer;
    strcpy(sockaddr->path, "/tmp/pkw.sock");

    printf("connect()\n");

    int result;

    result = connect(sock_fd, (const sockaddr_t *) sockaddr, strlen(sockaddr->path) + 2);
    if (result < 0) {
        printf("Unable to connect to /tmp/pkw.sock: %s\n", strerrordesc_np(-result));
    }

    pkw_cmd_create_win_t packet = {
        .header = {
            .command = PKW_CMD_CREATE_WIN,
            .size = sizeof(pkw_cmd_create_win_t),
            .window_id = 0,
        },
    };

    strcpy(packet.title, "pkwterm");

    write(sock_fd, (char *) &packet, sizeof(pkw_cmd_create_win_t));

    pkw_stat_t status;
    read(sock_fd, (char *) &status, sizeof(pkw_stat_t));

    if (status.status != PKW_STAT_OK) {
        printf("Oh deary me!\n");
        return 1;
    }

    uint16_t window_id = status.header.window_id;

    if (status.status != PKW_STAT_OK) {
        printf("Oh deary me!\n");
        return 1;
    }

    int text_pos = 0;
    int text_len = 0;
    char text[32];

    while (true) {
        pkw_cmd_header_t * cmd = receive_command(sock_fd);

        if (cmd != NULL) {
            if (cmd->command == PKW_CMD_KBD) {
                pkw_cmd_kbd_t * kbd = (pkw_cmd_kbd_t *) cmd;

                char c = key_to_ascii(kbd->scancode);

                if (kbd->scancode == KEY_ENTER) {
                    text[text_len] = '\0';

                    char path[64] = "/bin/";
                    strcpy(path + 5, text);

                    char * argv[1] = { path };

                    printf("Executing %s\n", path);

                    if (fork() == 0) {
                        exit(0);
                    }
                    else {
                        exec(path, argv, 1);
                    }
                }
                else if (c != '\0') {
                    pkw_cmd_draw_char_t draw_char = {
                        .header = {
                            .command = PKW_CMD_DRAW_CHAR,
                            .size = sizeof(pkw_cmd_draw_char_t),
                            .window_id = window_id,
                        },
                        .x = text_pos,
                        .y = 5,
                        .c = c,
                    };

                    write(sock_fd, (char *) &draw_char, sizeof(pkw_cmd_draw_char_t));

                    read(sock_fd, (char *) &status, sizeof(pkw_stat_t));

                    text_pos += 5;

                    text[text_len++] = c;
                }
            }
        }
    }
}


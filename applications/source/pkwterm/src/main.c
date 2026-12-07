#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>

#include <packet.h>

#include <pkwin.h>
#include <packet.h>
#include <keys.h>

#define WIN_WIDTH 30

volatile char buffer[10][WIN_WIDTH];
volatile int char_recv_fd;
volatile window_t * window;
volatile int line_x = 0;
volatile int buf_pos = 0;

void print_char(char rc) {
    if (rc == '\0') return;

    if (rc != '\n') {
        pkw_window_draw_char(window, line_x, 8 * 9, rc);

        if (buf_pos < WIN_WIDTH) buffer[0][buf_pos++] = rc;

        line_x += 5;
    }
    else {
        pkw_window_clear(window, 31);

        for (int i = 9; i > 0; i--) {
            for (int j = 0; j < WIN_WIDTH; j++) {
                buffer[i][j] = buffer[i - 1][j];
            }

            pkw_window_draw_str(window, 0, (9 - i) * 8, buffer[i], WIN_WIDTH);
        }

        for (int j = 0; j < WIN_WIDTH; j++) {
            buffer[0][j] = 0;
        }

        line_x = 0;
        buf_pos = 0;
    }
}

__attribute__((noreturn)) void char_recv_thread(void) {
    while (true) {
        char c = pkw_window_read_char(window);

        /* printf("Sending char %i\n", (int) c); */

        print_char(c);

        if (c != '\0') write(char_recv_fd, &c, 1);
    }
}

int main(int argc, const char ** argv) {
    printf("Starting PKWTerm\n");

    int shell_out_fds[2];
    int shell_in_fds[2];
    pipe(shell_out_fds, 0);
    pipe(shell_in_fds, 0);

    int fork_res = fork();
    if (fork_res == 0) {
        dup(STDOUT_FILENO, shell_out_fds[0]);
        dup(STDIN_FILENO, shell_in_fds[1]);
        const char * args[1] = { "/bin/pksh" };
        exec(args[0], args, 1);
    }
    else {
        pkw_init();

        window = pkw_window_init("pkwterm");

        pkw_window_resize(window, 5 * WIN_WIDTH, 8 * 10);

        pkw_window_clear(window, 31);

        char_recv_fd = shell_in_fds[0];

        thread(char_recv_thread);

        while (true) {
            char rc;

            /* printf("Start shell read\n"); */
            int read_res = read(shell_out_fds[1], &rc, 1);
            /* printf("End shell read\n"); */

            if (read_res == 1) {
                print_char(rc);
            }
        }
    }

    return 0;

    /* printf("Open socket\n"); */
    /* int sock_fd = socket(SOCKET_UNIX, SOCKET_STREAM, 0); */
    /* if (sock_fd < 0) { */
        /* printf("Error opening server socket: %s\n", strerrordesc_np(-sock_fd)); */
        /* return 1; */
    /* } */

    /* char addr_buffer[512]; */
    /* sockaddr_unix_t * sockaddr = (sockaddr_unix_t *) addr_buffer; */
    /* strcpy(sockaddr->path, "/tmp/pkw.sock"); */

    /* printf("connect()\n"); */

    /* int result; */

    /* result = connect(sock_fd, (const sockaddr_t *) sockaddr, strlen(sockaddr->path) + 2); */
    /* if (result < 0) { */
        /* printf("Unable to connect to /tmp/pkw.sock: %s\n", strerrordesc_np(-result)); */
    /* } */

    /* pkw_cmd_create_win_t packet = { */
        /* .header = { */
            /* .command = PKW_CMD_CREATE_WIN, */
            /* .size = sizeof(pkw_cmd_create_win_t), */
            /* .window_id = 0, */
        /* }, */
    /* }; */

    /* strcpy(packet.title, "pkwterm"); */

    /* write(sock_fd, (char *) &packet, sizeof(pkw_cmd_create_win_t)); */

    /* pkw_stat_t status; */
    /* read(sock_fd, (char *) &status, sizeof(pkw_stat_t)); */

    /* if (status.status != PKW_STAT_OK) { */
        /* printf("Oh deary me!\n"); */
        /* return 1; */
    /* } */

    /* uint16_t window_id = status.header.window_id; */

    /* if (status.status != PKW_STAT_OK) { */
        /* printf("Oh deary me!\n"); */
        /* return 1; */
    /* } */

    /* int text_pos = 0; */
    /* int text_len = 0; */
    /* char text[32]; */

    /* while (true) { */
        /* pkw_cmd_header_t * cmd = receive_command(sock_fd); */

        /* if (cmd != NULL) { */
            /* if (cmd->command == PKW_CMD_KBD) { */
                /* pkw_cmd_kbd_t * kbd = (pkw_cmd_kbd_t *) cmd; */

                /* char c = key_to_ascii(kbd->scancode); */

                /* if (kbd->scancode == KEY_ENTER) { */
                    /* text[text_len] = '\0'; */

                    /* char path[64] = "/bin/"; */
                    /* strcpy(path + 5, text); */

                    /* char * argv[1] = { path }; */

                    /* printf("Executing %s\n", path); */

                    /* if (fork() == 0) { */
                        /* exit(0); */
                    /* } */
                    /* else { */
                        /* exec(path, argv, 1); */
                    /* } */
                /* } */
                /* else if (c != '\0') { */
                    /* pkw_cmd_draw_char_t draw_char = { */
                        /* .header = { */
                            /* .command = PKW_CMD_DRAW_CHAR, */
                            /* .size = sizeof(pkw_cmd_draw_char_t), */
                            /* .window_id = window_id, */
                        /* }, */
                        /* .x = text_pos, */
                        /* .y = 5, */
                        /* .c = c, */
                    /* }; */

                    /* write(sock_fd, (char *) &draw_char, sizeof(pkw_cmd_draw_char_t)); */

                    /* read(sock_fd, (char *) &status, sizeof(pkw_stat_t)); */

                    /* text_pos += 5; */

                    /* text[text_len++] = c; */
                /* } */
            /* } */
        /* } */
    /* } */
}


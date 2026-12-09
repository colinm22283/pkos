#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>

#include <unistd.h>

#include <packet.h>

uint16_t current_window_id = 0;

pkw_cmd_header_t * receive_command(int sock_fd, bool * reset) {
    *reset = false;

    pkw_cmd_header_t * header = malloc(sizeof(pkw_cmd_header_t));

    int result = read(sock_fd, (char *) header, sizeof(pkw_cmd_header_t));

    if (result != sizeof(pkw_cmd_header_t)) {
        if (result == -ECONNRESET) {
            *reset = true;
        }

        free(header);
        return NULL;
    }

    if (sizeof(pkw_cmd_header_t) < header->size) {
        header = realloc(header, header->size);
    }

    if (header->size - sizeof(pkw_cmd_header_t) != 0) {
        result = read(sock_fd, ((char *) header) + sizeof(pkw_cmd_header_t), header->size - sizeof(pkw_cmd_header_t));

        if (result != header->size - sizeof(pkw_cmd_header_t)) {
            if (result == -ECONNRESET) {
                *reset = true;
            }

            free(header);
            return NULL;
        }
    }

    uint16_t win_id = header->window_id;

    switch (header->command) {
        case PKW_CMD_CREATE_WIN: {
            if (header->size != sizeof(pkw_cmd_create_win_t)) {
                free(header);
                return NULL;
            }

            win_id = current_window_id++;
            header->window_id = win_id;
        } break;

        case PKW_CMD_MOVE_WIN: {
            if (header->size != sizeof(pkw_cmd_move_win_t)) {
                free(header);
                return NULL;
            }
        } break;

        case PKW_CMD_SEND_PIXELS: {
        } break;

        case PKW_CMD_DRAW_CHAR: {
            if (header->size != sizeof(pkw_cmd_draw_char_t)) {
                free(header);
                return NULL;
            }
        } break;

        case PKW_CMD_RESIZE: {
            if (header->size != sizeof(pkw_cmd_resize_t)) {
                free(header);
                return NULL;
            }
        } break;

        case PKW_CMD_KBD: {
            if (header->size != sizeof(pkw_cmd_kbd_t)) {
                free(header);
                return NULL;
            }
        } break;

        case PKW_STAT: {
            free(header);
            return NULL;
        } break;

        case PKW_CMD_DRAW_STR: {
        } break;

        case PKW_CMD_CLOSE: {
            if (header->size != sizeof(pkw_cmd_close_t)) {
                free(header);
                return NULL;
            }
        } break;

        default: {
            printf("INV %i\n", (int) header->command);

            send_status(sock_fd, PKW_STAT_INV_CMD, 0);

            free(header);

            return NULL;
        } break;
    }

    return (pkw_cmd_header_t *) header;
}

void send_status(int sock_fd, uint16_t status, uint16_t window_id) {
    pkw_stat_t message;

    message.header.command = PKW_STAT;
    message.header.window_id = window_id;
    message.header.size = sizeof(pkw_stat_t);
    message.status = status;

    write(sock_fd, (char *) &message, sizeof(pkw_stat_t));
}


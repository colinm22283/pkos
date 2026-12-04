#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include <unistd.h>

#include <packet.h>

uint16_t current_window_id = 0;

size_t command_buffer_size = 0;
char * command_buffer;

void command_buffer_init(void) {
    command_buffer_size = sizeof(pkw_cmd_header_t);
    command_buffer = malloc(command_buffer_size);
}

pkw_cmd_header_t * receive_command(int sock_fd) {
    read(sock_fd, command_buffer, sizeof(pkw_cmd_header_t));

    pkw_cmd_header_t * header = (pkw_cmd_header_t *) command_buffer;

    if (command_buffer_size < header->size) {
        command_buffer_size = header->size;
        command_buffer = realloc(command_buffer, command_buffer_size);
    }

    read(sock_fd, command_buffer + sizeof(pkw_cmd_header_t), header->size - sizeof(pkw_cmd_header_t));

    uint16_t win_id = header->window_id;

    switch (header->command) {
        case PKW_CMD_CREATE_WIN: {
            if (header->size != sizeof(pkw_cmd_create_win_t)) return NULL;

            win_id = current_window_id++;
            header->window_id = win_id;
        } break;

        case PKW_CMD_MOVE_WIN: {
            if (header->size != sizeof(pkw_cmd_move_win_t)) return NULL;
        } break;

        case PKW_CMD_SEND_PIXELS: {
        } break;

        case PKW_CMD_DRAW_CHAR: {
            if (header->size != sizeof(pkw_cmd_draw_char_t)) return NULL;
        } break;

        case PKW_CMD_RESIZE: {
            if (header->size != sizeof(pkw_cmd_resize_t)) return NULL;
        } break;

        case PKW_CMD_KBD: {
            if (header->size != sizeof(pkw_cmd_kbd_t)) return NULL;
        } break;

        case PKW_STAT: return NULL;

        default: {
            send_status(sock_fd, PKW_STAT_INV_CMD, 0);

            return NULL;
        } break;
    }

    return (pkw_cmd_header_t *) command_buffer;
}

void send_status(int sock_fd, uint16_t status, uint16_t window_id) {
    static pkw_stat_t message;

    message.header.command = PKW_STAT;
    message.header.window_id = window_id;
    message.header.size = sizeof(pkw_stat_t);
    message.status = status;

    write(sock_fd, (char *) &message, sizeof(pkw_stat_t));
}


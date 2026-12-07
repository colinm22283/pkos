#pragma once

#define __PACKED __attribute__((packed))

enum {
    PKW_STAT,
    PKW_CMD_CREATE_WIN,
    PKW_CMD_MOVE_WIN,
    PKW_CMD_SEND_PIXELS,
    PKW_CMD_DRAW_CHAR,
    PKW_CMD_RESIZE,
    PKW_CMD_KBD,
    PKW_CMD_DRAW_STR,
};

static inline const char * cmd_to_str(int cmd) {
    switch (cmd) {
        case PKW_STAT: return "STAT";
        case PKW_CMD_CREATE_WIN: return "CREATE_WIN";
        case PKW_CMD_MOVE_WIN: return "MOVE_WIN";
        case PKW_CMD_SEND_PIXELS: return "SEND_PIXELS";
        case PKW_CMD_DRAW_CHAR: return "DRAW_CHAR";
        case PKW_CMD_RESIZE: return "RESIZE";
        case PKW_CMD_KBD: return "KBD";
        default: return "UNKNOWN";
    }
}

enum {
    PKW_STAT_OK,
    PKW_STAT_INV_CMD,
};

typedef struct __PACKED {
    uint16_t window_id;
    uint8_t command;
    uint32_t size;
} pkw_cmd_header_t;

typedef struct __PACKED {
    pkw_cmd_header_t header;

    uint16_t status;
} pkw_stat_t;

typedef struct __PACKED {
    pkw_cmd_header_t header;

    char title[100];
} pkw_cmd_create_win_t;

typedef struct __PACKED {
    pkw_cmd_header_t header;

    uint32_t x, y;
} pkw_cmd_move_win_t;

typedef struct __PACKED {
    pkw_cmd_header_t header;

    uint8_t pixels[];
} pkw_cmd_send_pixels_t;

typedef struct __PACKED {
    pkw_cmd_header_t header;

    int x, y;
    char c;
} pkw_cmd_draw_char_t;

typedef struct __PACKED {
    pkw_cmd_header_t header;

    int w, h;
} pkw_cmd_resize_t;

typedef struct __PACKED {
    pkw_cmd_header_t header;

    uint8_t action;
    int scancode;
} pkw_cmd_kbd_t;

typedef struct __PACKED {
    pkw_cmd_header_t header;

    int x, y;
    char str[];
} pkw_cmd_draw_str_t;

pkw_cmd_header_t * receive_command(fd_t sock_fd);
void send_status(fd_t sock_fd, uint16_t status, uint16_t window_id);

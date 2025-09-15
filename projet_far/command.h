#ifndef COMMAND_H
#define COMMAND_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <stdbool.h>
#include "protocol.h"

#define MAX_DATA_LEN 1024
#define MAX_CMD_LEN 50
#define MAX_NAME_LEN 50

// Forward declarations of functions
char* help();
char* ping();
char* credits();
char* command(char* cmd);

// Prototypes des gestionnaires de commandes
// Define CommandHandler type first
typedef bool (*CommandHandler)(const Message* in, Message* out);

// Forward declarations for all handler functions
bool handle_connect(const Message* in, Message* out);
bool handle_register(const Message* in, Message* out);
bool handle_ping(const Message* in, Message* out);
bool handle_credits(const Message* in, Message* out);
bool handle_create_salon(const Message* in, Message* out);
bool handle_list_salon(const Message* in, Message* out);
bool handle_join(const Message* in, Message* out);
bool handle_leave_salon(const Message* in, Message* out);
bool handle_help(const Message* in, Message* out);
bool handle_shutdown(const Message* in, Message* out);
bool handle_upload(const Message* in, Message* out);
bool handle_download(const Message* in, Message* out);
bool handle_private_message(const Message* in, Message* out); // Add prototype for MP handler

// Now define the tables
static const struct {
    CommandType type;
    const char* name;
} cmd_table[] = {
    { CMD_AUTH,     "@connect"  },
    { CMD_REGISTER, "@register" },
    { CMD_PING,     "@ping"     },
    { CMD_CREDITS,  "@credits"  },
    { CMD_FILE,     "@upload"   },
    { CMD_FILE,     "@download" },
    { CMD_CREATE_SALON, "@create"},
    { CMD_LIST_SALON, "@list"},
    { CMD_JOIN,     "@join"     },
    { CMD_LEAVE,    "@leave"    },
    { CMD_HELP,     "@help"     },
    { CMD_SHUTDOWN, "@shutdown" },
    { CMD_MP,       "@mp"       },  // Add MP command
    { CMD_UNKNOWN,  NULL        }  
};

static const struct {
    CommandType     type;
    CommandHandler  handler;
} handle_table[] = {
    { CMD_AUTH,      handle_connect  },
    { CMD_REGISTER,  handle_register },
    { CMD_PING,      handle_ping     },
    { CMD_CREDITS,   handle_credits  },
    { CMD_FILE,      handle_upload   },   
    { CMD_FILE,      handle_download },
    { CMD_CREATE_SALON, handle_create_salon },
    { CMD_LIST_SALON, handle_list_salon },
    { CMD_JOIN,      handle_join     },
    { CMD_LEAVE,     handle_leave_salon },
    { CMD_HELP,      handle_help     },
    { CMD_SHUTDOWN,  handle_shutdown },
    { CMD_MP,        handle_private_message }, // Add MP handler
    { CMD_UNKNOWN,   NULL            }
};

bool dispatch_command(const Message* in, Message* out);
bool parse_message(const char* raw, Message* out);

#endif

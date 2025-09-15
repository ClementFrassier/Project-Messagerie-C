#ifndef IMPORT_H
#define IMPORT_H

#include <sys/types.h>  // pour pid_t et key_t
#include <time.h>       // pour time_t

#define USER_FILE "save_users.txt"
#define CREDITS_FILE "Credits.txt"
#define README_FILE "README.txt"


/* Constants */
#define MAX_DATA_LEN 1024
#define MAX_CMD_LEN 50
#define MAX_USERS 100
#define MAX_SALONS 10
#define MAX_USERS_PER_SALON 20
#define PORT 8080
#define SA struct sockaddr
#define MAX_NAME_LEN 50
#define MAX_BUFFER 100
#define MAX_LOGIN_LEN 12
#define MAX_PWD_LEN 12



/* Command types */
typedef enum {
    CMD_UNKNOWN,
    CMD_AUTH,       // Authentication (@connect)
    CMD_REGISTER,   // Registration (@register)
    CMD_PING,       // Ping (@ping)
    CMD_MSG,        // Standard message
    CMD_MP,         // New command for private messages
    CMD_FILE,       // File transfer
    CMD_CREATE_SALON,
    CMD_LIST_SALON,
    CMD_JOIN,       // Join a salon
    CMD_LEAVE,      // Leave a salon
    CMD_HELP,       // Help
    CMD_SHUTDOWN,       // Disconnect
    CMD_CREDITS     // Credits
} CommandType;

/* Message structure for client-server communication */
typedef struct {
    CommandType type;            // Command type
    char cmd[MAX_CMD_LEN];       // Command name (e.g., "@msg")
    char data[MAX_DATA_LEN];     // Data (e.g., "user1 Hello")
    char sender[MAX_NAME_LEN];   // Sender's username
    char salon[MAX_NAME_LEN];    // Current salon
} Message;

/* User roles */
typedef enum {
    ADMIN,
    REGULAR_USER
} Role;

// Structure User avec informations de connexion
typedef struct {
    Role   role;
    char   username[MAX_LOGIN_LEN];
    char   password[MAX_PWD_LEN];
    char   current_salon[MAX_NAME_LEN];
    int    socket;
    pid_t  server_process_id;   // PID du processus serveur qui gère ce client
} User;

typedef struct {
    User users[MAX_USERS];
    int  count;
} UserList;


/* Salon structure with dedicated message queue */
typedef struct {
    char name[MAX_NAME_LEN];     // Salon name
    User* users[MAX_USERS_PER_SALON]; // Users in the salon
    char* creator[MAX_LOGIN_LEN];
    int user_count;              // Number of users
    int message_queue_id;        // NOUVEAU: File IPC dédiée à ce salon
    key_t queue_key;            // Clé de la file pour debugging
} Salon;

/* List of salons */
typedef struct {
    Salon salons[MAX_SALONS];
    int count;
} SalonList;

/* Structure de message pour les files de salon */
typedef struct {
    long mtype;                 // Toujours 1 pour les messages de salon
    char sender[MAX_LOGIN_LEN];
    char content[MAX_DATA_LEN];
    int message_id;
    time_t timestamp;
    int recipients_count;       // Nombre d'utilisateurs qui ont reçu le message
    int total_recipients;       // Nombre total d'utilisateurs dans le salon (excluant l'expéditeur)
} SalonMessage;


#endif
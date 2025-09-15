#ifndef PROTOCOL_H
#define PROTOCOL_H

#define MAX_DATA_LEN 256
#define MAX_CMD_LEN 50

typedef enum {
    CMD_AUTH,       // Authentification (@connect)
    CMD_MSG,        // Message standard
    CMD_FILE,       // Transfert de fichier
    CMD_JOIN,       // Rejoindre un salon
    CMD_LEAVE,      // Quitter un salon
    CMD_HELP,       // Aide
    CMD_EXIT        // Déconnexion
} CommandType;

typedef struct {
    CommandType type;        // Type de commande
    char cmd[MAX_CMD_LEN];   // Nom de la commande (ex: "@msg")
    char data[MAX_DATA_LEN]; // Données (ex: "user1 Bonjour")
    char sender[50];         // Pseudo de l'expéditeur
} Message;

#endif
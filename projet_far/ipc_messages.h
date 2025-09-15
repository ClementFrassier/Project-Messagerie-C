#ifndef IPC_MESSAGES_H
#define IPC_MESSAGES_H

#include <sys/types.h>

// Types de messages distincts pour éviter les conflits
#define MSG_TYPE_SALON 1
#define MSG_TYPE_PRIVATE 2
#define MSG_TYPE_BROADCAST 3  // Nouveau type pour les messages de salon

// Structure unifiée pour tous les messages IPC
typedef struct {
    long mtype;              // Type du message (obligatoire pour IPC)
    char sender[50];         // Nom de l'expéditeur
    char target[50];         // Salon ou utilisateur cible
    char content[1024];      // Contenu du message
    int msg_id;             // ID unique du message pour éviter les doublons
} UnifiedIpcMessage;

// Fonctions de gestion de la file IPC
int create_message_queue();
void cleanup_message_queue(int msqid);

// Fonctions pour les messages de salon
int send_salon_message(int msqid, const char* sender, const char* salon, const char* content);
ssize_t receive_salon_messages(int msqid, UnifiedIpcMessage* msg, const char* salon_name);

// Fonctions pour les messages privés
int send_private_message(int msqid, const char* sender, const char* recipient, const char* message);
ssize_t receive_private_message(int msqid, UnifiedIpcMessage* msg, const char* recipient);

// Fonctions utilitaires
int generate_message_id();
void debug_queue_status(int msqid);

#endif /* IPC_MESSAGES_H */
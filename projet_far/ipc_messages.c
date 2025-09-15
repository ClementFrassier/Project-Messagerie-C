#include "ipc_messages.h"
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

static int message_counter = 0;

// Générer un ID unique pour chaque message
int generate_message_id() {
    return ++message_counter;
}

// Créer la file de messages System V IPC
int create_message_queue() {
    key_t key;
    
    // Générer une clé unique pour cette application
    key = ftok("/tmp", 'C');
    if (key == -1) {
        perror("ftok");
        return -1;
    }
    
    // Supprimer l'ancienne file si elle existe
    int old_msqid = msgget(key, 0);
    if (old_msqid != -1) {
        msgctl(old_msqid, IPC_RMID, NULL);
    }
    
    // Créer une nouvelle file de messages
    int msqid = msgget(key, IPC_CREAT | 0666);
    if (msqid == -1) {
        perror("msgget");
        return -1;
    }
    
    printf("File de messages créée avec ID: %d\n", msqid);
    return msqid;
}

// Nettoyer la file de messages
void cleanup_message_queue(int msqid) {
    if (msgctl(msqid, IPC_RMID, NULL) == -1) {
        perror("msgctl IPC_RMID");
    } else {
        printf("File de messages nettoyée\n");
    }
}

// Envoyer un message à un salon
int send_salon_message(int msqid, const char* sender, const char* salon, const char* content) {
    UnifiedIpcMessage msg;
    memset(&msg, 0, sizeof(msg));
    
    msg.mtype = MSG_TYPE_BROADCAST;  // Type spécifique pour les messages de salon
    msg.msg_id = generate_message_id();
    
    strncpy(msg.sender, sender, sizeof(msg.sender) - 1);
    msg.sender[sizeof(msg.sender) - 1] = '\0';
    
    strncpy(msg.target, salon, sizeof(msg.target) - 1);
    msg.target[sizeof(msg.target) - 1] = '\0';
    
    strncpy(msg.content, content, sizeof(msg.content) - 1);
    msg.content[sizeof(msg.content) - 1] = '\0';
    
    size_t msg_size = sizeof(UnifiedIpcMessage) - sizeof(long);
    
    if (msgsnd(msqid, &msg, msg_size, 0) == -1) {
        perror("msgsnd (salon)");
        return -1;
    }
    
    printf("Message salon envoyé: %s -> %s: %s\n", sender, salon, content);
    return 0;
}

// Recevoir les messages d'un salon spécifique
ssize_t receive_salon_messages(int msqid, UnifiedIpcMessage* msg, const char* salon_name) {
    size_t msg_size = sizeof(UnifiedIpcMessage) - sizeof(long);
    
    // Essayer de recevoir un message de type BROADCAST
    ssize_t bytes = msgrcv(msqid, msg, msg_size, MSG_TYPE_BROADCAST, IPC_NOWAIT);
    
    if (bytes == -1) {
        if (errno != ENOMSG) {
            perror("msgrcv (salon)");
        }
        return -1;
    }
    
    // Vérifier si le message est destiné au bon salon
    if (strcmp(msg->target, salon_name) != 0) {
        // Remettre le message dans la file avec le bon type
        msg->mtype = MSG_TYPE_BROADCAST;
        if (msgsnd(msqid, msg, msg_size, IPC_NOWAIT) == -1) {
            perror("msgsnd (remise salon)");
        }
        return 0;  // Pas pour ce salon
    }
    
    return bytes;
}

// Envoyer un message privé
int send_private_message(int msqid, const char* sender, const char* recipient, const char* message) {
    UnifiedIpcMessage msg;
    memset(&msg, 0, sizeof(msg));
    
    msg.mtype = MSG_TYPE_PRIVATE;
    msg.msg_id = generate_message_id();
    
    strncpy(msg.sender, sender, sizeof(msg.sender) - 1);
    msg.sender[sizeof(msg.sender) - 1] = '\0';
    
    strncpy(msg.target, recipient, sizeof(msg.target) - 1);
    msg.target[sizeof(msg.target) - 1] = '\0';
    
    // Préfixer le message pour indiquer qu'il est privé
    char private_content[sizeof(msg.content)];
    snprintf(private_content, sizeof(private_content), "[PRIVÉ] %s", message);
    strncpy(msg.content, private_content, sizeof(msg.content) - 1);
    msg.content[sizeof(msg.content) - 1] = '\0';
    
    size_t msg_size = sizeof(UnifiedIpcMessage) - sizeof(long);
    
    if (msgsnd(msqid, &msg, msg_size, 0) == -1) {
        perror("msgsnd (privé)");
        return -1;
    }
    
    printf("Message privé envoyé: %s -> %s: %s\n", sender, recipient, message);
    return 0;
}

// Recevoir les messages privés pour un utilisateur
ssize_t receive_private_message(int msqid, UnifiedIpcMessage* msg, const char* recipient) {
    size_t msg_size = sizeof(UnifiedIpcMessage) - sizeof(long);
    
    // Essayer de recevoir un message privé
    ssize_t bytes = msgrcv(msqid, msg, msg_size, MSG_TYPE_PRIVATE, IPC_NOWAIT);
    
    if (bytes == -1) {
        if (errno != ENOMSG) {
            perror("msgrcv (privé)");
        }
        return -1;
    }
    
    // Vérifier si le message est destiné au bon utilisateur
    if (strcmp(msg->target, recipient) != 0) {
        // Remettre le message dans la file
        msg->mtype = MSG_TYPE_PRIVATE;
        if (msgsnd(msqid, msg, msg_size, IPC_NOWAIT) == -1) {
            perror("msgsnd (remise privé)");
        }
        return 0;  // Pas pour cet utilisateur
    }
    
    return bytes;
}

// Fonction de debug pour afficher l'état de la file
void debug_queue_status(int msqid) {
    struct msqid_ds buf;
    if (msgctl(msqid, IPC_STAT, &buf) == -1) {
        perror("msgctl IPC_STAT");
        return;
    }
    
    printf("=== État de la file de messages ===\n");
    printf("Nombre de messages: %lu\n", buf.msg_qnum);
    printf("Taille totale: %lu bytes\n", buf.msg_cbytes);
    printf("==================================\n");
}
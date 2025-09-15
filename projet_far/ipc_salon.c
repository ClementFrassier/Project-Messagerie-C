#include "ipc_salon.h"
#include "salon.h"
#include "ipc_messages.h"  // Pour utiliser generate_message_id() d'ipc_messages.c
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

extern SalonList* salon_list;

// Supprimer la fonction generate_message_id - elle existe déjà dans ipc_messages.c

// Envoyer un message dans la file d'un salon spécifique
int send_message_to_salon(const char* salon_name, const char* sender, const char* content) {
    if (!salon_name || !sender || !content) {
        fprintf(stderr, "Paramètres invalides pour send_message_to_salon\n");
        return -1;
    }
    
    // Trouver le salon
    Salon* salon = get_salon(salon_list, salon_name);
    if (!salon) {
        fprintf(stderr, "Salon '%s' introuvable\n", salon_name);
        return -1;
    }
    
    // Préparer le message
    SalonMessage msg;
    memset(&msg, 0, sizeof(msg));
    
    msg.mtype = 1;  // Type fixe pour tous les messages de salon
    msg.message_id = (int)(time(NULL) % 1000000);  // ID simple basé sur le timestamp
    msg.timestamp = time(NULL);
    
    strncpy(msg.sender, sender, sizeof(msg.sender) - 1);
    msg.sender[sizeof(msg.sender) - 1] = '\0';
    
    strncpy(msg.content, content, sizeof(msg.content) - 1);
    msg.content[sizeof(msg.content) - 1] = '\0';
    
    // Envoyer le message dans la file du salon
    size_t msg_size = sizeof(SalonMessage) - sizeof(long);
    
    printf("DEBUG: Envoi message dans salon '%s' (Queue ID: %d)\n", 
           salon_name, salon->message_queue_id);
    printf("DEBUG: '%s' dit: '%s'\n", sender, content);
    
    if (msgsnd(salon->message_queue_id, &msg, msg_size, 0) == -1) {
        perror("msgsnd salon");
        fprintf(stderr, "Échec envoi dans queue %d pour salon '%s'\n", 
                salon->message_queue_id, salon_name);
        return -1;
    }
    
    printf("DEBUG: Message envoyé avec succès (ID: %d)\n", msg.message_id);
    return 0;
}

// Recevoir un message depuis la file d'un salon
ssize_t receive_message_from_salon(const char* salon_name, const char* username, SalonMessage* msg) {
    if (!salon_name || !username || !msg) {
        return -1;
    }
    
    // Trouver le salon
    Salon* salon = get_salon(salon_list, salon_name);
    if (!salon) {
        return -1;
    }
    
    size_t msg_size = sizeof(SalonMessage) - sizeof(long);
    
    // Essayer de recevoir un message (non-bloquant)
    ssize_t bytes = msgrcv(salon->message_queue_id, msg, msg_size, 1, IPC_NOWAIT);
    
    if (bytes <= 0) {
        if (errno != ENOMSG) {
            printf("DEBUG: Erreur msgrcv pour %s dans %s: %s\n", 
                   username, salon_name, strerror(errno));
        }
        return 0;  // Pas de message ou erreur
    }
    
    // Vérifier si ce n'est pas notre propre message
    if (strcmp(msg->sender, username) == 0) {
        printf("DEBUG: Message ignoré (expéditeur = récepteur: %s)\n", username);
        // Ne pas remettre le message dans la file pour éviter les boucles infinies
        return 0;
    }
    
    printf("DEBUG: %s a reçu message de %s: '%s' (ID: %d)\n", 
           username, msg->sender, msg->content, msg->message_id);
    
    // IMPORTANT: Remettre le message dans la file pour les autres utilisateurs
    msg->mtype = 1;
    if (msgsnd(salon->message_queue_id, msg, msg_size, IPC_NOWAIT) == -1) {
        perror("msgsnd (remise message salon)");
    } else {
        printf("DEBUG: Message remis dans la file pour les autres utilisateurs\n");
    }
    
    return bytes;
}

// Fonction de debug pour afficher l'état d'une file de salon
void debug_salon_queue_status(const char* salon_name) {
    if (!salon_name) return;
    
    Salon* salon = get_salon(salon_list, salon_name);
    if (!salon) {
        printf("DEBUG: Salon '%s' introuvable\n", salon_name);
        return;
    }
    
    struct msqid_ds buf;
    if (msgctl(salon->message_queue_id, IPC_STAT, &buf) == -1) {
        perror("msgctl IPC_STAT");
        return;
    }
    
    printf("=== État file salon '%s' (ID: %d) ===\n", salon_name, salon->message_queue_id);
    printf("Messages en attente: %lu\n", buf.msg_qnum);
    printf("Taille totale: %lu bytes\n", buf.msg_cbytes);
    printf("Dernière opération: %ld\n", buf.msg_stime);
    printf("======================================\n");
}
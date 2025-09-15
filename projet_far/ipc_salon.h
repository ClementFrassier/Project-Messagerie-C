#ifndef IPC_SALON_H
#define IPC_SALON_H

#include "protocol.h"
#include "ipc_messages.h"  // Pour accéder à generate_message_id()
#include <sys/types.h>

// Fonctions pour la gestion des messages de salon via files IPC dédiées
int send_message_to_salon(const char* salon_name, const char* sender, const char* content);
ssize_t receive_message_from_salon(const char* salon_name, const char* username, SalonMessage* msg);

// Fonctions utilitaires
void debug_salon_queue_status(const char* salon_name);
// generate_message_id() est déclarée dans ipc_messages.h

#endif /* IPC_SALON_H */
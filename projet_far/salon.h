#ifndef SALON_H
#define SALON_H

#include "protocol.h"

extern SalonList* salon_list;

// Fonctions existantes
SalonList* init_salon_list(void); 
void load_salons_from_file(void);
Salon* create_salon(SalonList* list,const char* name,User* creator);  
int    join_salon(SalonList* list,const char* name,User* user);
Salon* get_salon(const SalonList* list, const char* name);
int    leave_salon(SalonList* list, User* user);
void   list_salons(const SalonList* list);

// NOUVELLES FONCTIONS pour la gestion des files IPC par salon
int create_salon_message_queue(const char* salon_name);
void cleanup_salon_queue(int queue_id);
void cleanup_all_salon_queues(const SalonList* list);

#endif
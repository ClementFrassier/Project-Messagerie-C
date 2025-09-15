#ifndef UTILISATEUR_H
#define UTILISATEUR_H

#include <stdbool.h>
#include "protocol.h"
#include <sys/mman.h>    
#include <fcntl.h>      

#define SHM_NAME "/connected_users"  
// extern UserList *connected_users;  
User* find_connected_user(const char* login);

void print_connected_users(void);

UserList* init_connected_users_list(void); 
static bool is_user_connected(const char *login);

bool add_connected_user(const User *u); 
static void initialize_user_file();
bool user_exists(const char* username);

bool register_user(const char* login, const char* password);  
bool connect_user(const char* login, const char* password);  

User* get_user(const char* login); 
bool disconnect_user(const char* login);

#endif


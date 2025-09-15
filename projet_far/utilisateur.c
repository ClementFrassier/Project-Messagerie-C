#include "utilisateur.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <sys/stat.h>
#include <unistd.h>


#include "protocol.h"
#define USER_FILE "save_users.txt"
extern UserList *connected_users = NULL;  

UserList*  init_connected_users_list(void) {
    shm_unlink(SHM_NAME);
    int fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666);
    if (fd < 0) {
        perror("shm_open"); exit(EXIT_FAILURE);
    }
    if (ftruncate(fd, sizeof(UserList)) == -1) {
        perror("ftruncate"); close(fd); exit(EXIT_FAILURE);
    }
    void *addr = mmap(NULL, sizeof(UserList),
                      PROT_READ | PROT_WRITE, MAP_SHARED,
                      fd, 0);
    close(fd);
    if (addr == MAP_FAILED) {
        perror("mmap"); exit(EXIT_FAILURE);
    }
    connected_users = (UserList *)addr;
    connected_users->count = 0;  // MODIF: démarre la liste vide
    return connected_users;
}


static bool is_user_connected(const char *login) {
    for (int i = 0; i < connected_users->count; i++) {
        if (strcmp(connected_users->users[i].username, login) == 0)
            return true;
    }
    return false;
}


void print_connected_users(void) {
    printf("=== Utilisateurs connectés (%d) ===\n",
           connected_users->count);
    for (int i = 0; i < connected_users->count; i++) {
        printf(" - %s\n",
               connected_users->users[i].username);
    }
    printf("====================================\n");
}

bool add_connected_user(const User *u) {
    if (!connected_users || connected_users->count >= MAX_USERS) {
        return false;
    }
    connected_users->users[connected_users->count++] = *u;
    return true;
}


static void initialize_user_file() {
    FILE* file = fopen(USER_FILE, "r");
    if (file == NULL || fgetc(file) == EOF) {
        if (file) fclose(file);
        
        file = fopen(USER_FILE, "w");
        if (file != NULL) {
            fprintf(file, "admin password 1\n");  // 1 represents admin role
            fclose(file);
            printf("User file initialized with default admin account.\n");
        }
    } else {
        fclose(file);
    }
}


bool user_exists(const char* username) {
    FILE* file = fopen(USER_FILE, "r");
    if (file == NULL) {
        return false; 
    }

    User temp_user;
    while (fscanf(file, "%49s %49s %d", temp_user.username, temp_user.password, (int*)&temp_user.role) == 3) {
        if (strcmp(temp_user.username, username) == 0) {
            fclose(file);
            return true;
        }
    }

    fclose(file);
    return false;
}

bool save_user(User* user) {
    initialize_user_file(); 
    FILE* file = fopen(USER_FILE, "a");
    if (file == NULL) {
        return false;
    }
    fprintf(file, "%s %s %d\n", user->username, user->password, user->role);
    fclose(file);
    return true;
}

bool register_user(const char* login, const char* password) {
    initialize_user_file();  
    if (user_exists(login)) {
        printf("Error: User %s already exists.\n", login);
        return false;
    }

    User new_user;
    strncpy(new_user.username, login, sizeof(new_user.username) - 1);
    new_user.username[sizeof(new_user.username) - 1] = '\0';
    strncpy(new_user.password, password, sizeof(new_user.password) - 1);
    new_user.password[sizeof(new_user.password) - 1] = '\0';
    new_user.role = REGULAR_USER; //0

    if (save_user(&new_user)) {
        printf("User %s registered successfully.\n", login);
        return true;
    } else {
        printf("Error registering user %s.\n", login);
        return false;
    }
}

/* Authenticate a user */
bool connect_user(const char* login, const char* password) {
    initialize_user_file();

    if (is_user_connected(login)) {
        printf("Error: L'utilisateur '%s' est déjà connecté.\n", login);
        return false;
    }

    FILE *f = fopen(USER_FILE, "r");
    if (!f) {
        printf("Error: Impossible d'ouvrir '%s'.\n", USER_FILE);
        return false;
    }
    User tmp;
    bool found = false;
    while (fscanf(f, "%49s %49s %d",
                  tmp.username, tmp.password, (int*)&tmp.role) == 3) {
        if (strcmp(tmp.username, login) == 0) {
            found = true;
            if (strcmp(tmp.password, password) != 0) {
                printf("Error: Mot de passe incorrect pour '%s'.\n", login);
                fclose(f);
                return false;
            }
            break;
        }
    }
    fclose(f);

    if (!found) {
        printf("Error: Utilisateur '%s' non trouvé.\n", login);
        return false;
    }

    if (!add_connected_user(&tmp)) {
        return false;
    }

    printf("Connexion réussie. Bienvenue %s !\n", login);
    return true;
}

User* get_user(const char* login) {
    initialize_user_file();
    FILE *f = fopen(USER_FILE, "r");
    if (!f) return NULL;

    
    static User result;   
    while (fscanf(f, "%49s %49s %d",
                 result.username,
                  result.password,
                  (int*)&result.role) == 3) {
        if (strcmp(result.username, login) == 0) {
            fclose(f);
            return &result;  
        }
    }
    fclose(f);
    return NULL;
}

User* find_connected_user(const char* login) {
    for (int i = 0; i < connected_users->count; i++) {
        if (strcmp(connected_users->users[i].username, login) == 0)
            return &connected_users->users[i];
    }
    return NULL;
}

bool disconnect_user(const char* login) {
    for (int i = 0; i < connected_users->count; i++) {
        if (strcmp(connected_users->users[i].username, login) == 0) {
            memmove(&connected_users->users[i],
                    &connected_users->users[i + 1],
                    (connected_users->count - i - 1) * sizeof(User));
            connected_users->count--;  
            return true;              
        }
    }
    return false;  
}
bool save_all_users() {
    FILE* file = fopen(USER_FILE, "w");
    if (file == NULL) {
        return false;
    }
    for (int i = 0; i < connected_users->count; i++) {
        fprintf(file, "%s %s %d\n",
                connected_users->users[i].username,
                connected_users->users[i].password,
                connected_users->users[i].role);
    }
    fclose(file);
    return true;
}

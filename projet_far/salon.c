#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>      // shm_open
#include <sys/mman.h>   // mmap, PROT_*, MAP_*
#include <sys/stat.h>   // ftruncate
#include <unistd.h>     // close, getpid
#include <stdbool.h>    // Include for bool
#include <time.h>       // pour time()
#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <errno.h>      // AJOUTER CETTE LIGNE pour errno et EEXIST
#include "salon.h"      // vos typedef pour Salon et SalonList
#include "utilisateur.h"

#define SHM_NAME "/salonlist_shm"
#define SALON_FILE "salons.txt"

extern SalonList* salon_list = NULL;   

SalonList* init_salon_list(void) {
    salon_list = mmap(NULL, sizeof(SalonList), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (salon_list == MAP_FAILED) {
        perror("mmap");
        exit(EXIT_FAILURE);
    }
    salon_list->count = 0;
    return salon_list;
}

// NOUVELLE FONCTION: Créer une file de messages unique pour un salon (version simplifiée)
int create_salon_message_queue(const char* salon_name) {
    if (!salon_name || strlen(salon_name) == 0) {
        fprintf(stderr, "Nom de salon invalide\n");
        return -1;
    }
    
    // Créer une clé unique basée sur le nom du salon ET l'heure actuelle
    key_t key = ftok("/tmp", salon_name[0]);
    
    // Ajouter un hash plus robuste du nom
    unsigned int hash = 0;
    for (int i = 0; salon_name[i]; i++) {
        hash = hash * 31 + salon_name[i];
    }
    
    // Combiner avec l'heure pour garantir l'unicité
    key = (key + hash + (int)time(NULL)) % 65535;
    
    // S'assurer que la clé est positive et non nulle
    if (key <= 0) {
        key = (key < 0) ? -key : key;
        key = key + 1000;
    }
    
    printf("Tentative création file pour salon '%s' avec clé %d\n", salon_name, key);
    
    // Créer la file de messages
    int msqid = msgget(key, IPC_CREAT | 0666);
    if (msqid == -1) {
        perror("msgget pour salon");
        printf("Échec création file pour salon '%s' avec clé %d\n", salon_name, key);
        return -1;
    }
    
    printf("File créée pour salon '%s': ID=%d, Clé=%d\n", salon_name, msqid, key);
    return msqid;
}

// NOUVELLE FONCTION: Nettoyer une file de salon
void cleanup_salon_queue(int queue_id) {
    if (queue_id != -1) {
        if (msgctl(queue_id, IPC_RMID, NULL) == -1) {
            perror("msgctl IPC_RMID salon");
        } else {
            printf("File de salon nettoyée (ID: %d)\n", queue_id);
        }
    }
}

// NOUVELLE FONCTION: Nettoyer toutes les files de salons
void cleanup_all_salon_queues(const SalonList* list) {
    if (!list) return;
    
    printf("Nettoyage de %d files de salon...\n", list->count);
    for (int i = 0; i < list->count; i++) {
        cleanup_salon_queue(list->salons[i].message_queue_id);
    }
}

static void save_all_salons(const SalonList* list) {
    // Sauvegarder seulement les salons avec des files valides
    FILE* fp = fopen(SALON_FILE, "w");
    if (!fp) { perror("fopen salons.txt"); return; }
    
    for (int i = 0; i < list->count; i++) {
        Salon* s = &list->salons[i];
        
        // Vérifier que la file est valide avant de sauvegarder
        struct msqid_ds buf;
        if (msgctl(s->message_queue_id, IPC_STAT, &buf) == -1) {
            printf("Salon '%s' ignoré (file invalide: %d)\n", s->name, s->message_queue_id);
            continue;
        }
        
        // Format: name|creator|queue_id (pas besoin de sauvegarder les utilisateurs connectés)
        fprintf(fp, "%s|%s|%d|\n", s->name, s->creator, s->message_queue_id);
    }
    fclose(fp);
}

Salon* create_salon(SalonList* list, const char* name, User* creator) {
    // Modif: refuser doublon
    if (get_salon(list, name)) {
        fprintf(stderr, "create_salon: '%s' existe déjà\n", name);
        return NULL;
    }
    if (list->count >= MAX_SALONS) {
        fprintf(stderr, "create_salon: limite de salons atteinte (%d)\n", MAX_SALONS);
        return NULL;
    }

    Salon* salon = &list->salons[list->count];

    // Nom du salon
    strncpy(salon->name, name, MAX_NAME_LEN - 1);
    salon->name[MAX_NAME_LEN - 1] = '\0';

    // Login du créateur en champ "creator"
    strncpy(salon->creator, creator->username, MAX_LOGIN_LEN - 1);
    salon->creator[MAX_LOGIN_LEN - 1] = '\0';

    // NOUVEAU: Créer une file de messages dédiée pour ce salon
    salon->message_queue_id = create_salon_message_queue(name);
    if (salon->message_queue_id == -1) {
        fprintf(stderr, "Impossible de créer la file pour le salon '%s'\n", name);
        return NULL;
    }
    
    // Sauvegarder la clé pour debugging
    salon->queue_key = ftok("/tmp", name[0]);
    for (int i = 0; name[i]; i++) {
        salon->queue_key = (salon->queue_key * 31 + name[i]) % 65536;
    }
    if (salon->queue_key < 0) salon->queue_key = -salon->queue_key;

    // On ajoute directement le pointeur User* dans users[0]
    salon->users[0] = creator;
    salon->user_count = 1;

    // Incrémenter le nombre de salons
    list->count++;

    // Persistance dans le fichier
    save_all_salons(list);

    printf("Salon '%s' créé avec file IPC (ID: %d)\n", name, salon->message_queue_id);
    return salon;
}

Salon* get_salon(const SalonList* list, const char* name) {
    for (int i = 0; i < list->count; i++) {
        if (strcmp(list->salons[i].name, name) == 0)
            return &list->salons[i];
    }
    return NULL;
}

int join_salon(SalonList* list, const char* name, User* user) {
    Salon* s = get_salon(list, name);
    if (!s) return -1; 

    for (int i = 0; i < s->user_count; i++) {
        if (s->users[i] == user) return -2; // Déjà membre
    }
    
    if (s->user_count >= MAX_USERS_PER_SALON) return -3;
    s->users[s->user_count++] = user;
    save_all_salons(list);
    return 0; 
}

int leave_salon(SalonList* list, User* user) {
    Salon* s = get_salon(list, user->current_salon);
    if (!s) return -1;
    int idx = -1;
    for (int i = 0; i < s->user_count; i++) {
        if (s->users[i] == user) { idx = i; break; }
    }
    if (idx < 0) return -2; 
    for (int i = idx; i + 1 < s->user_count; i++) {
        s->users[i] = s->users[i+1];
    }
    s->users[--s->user_count] = NULL;
    user->current_salon[0] = '\0'; // Reset current salon
    save_all_salons(list);
    return 0;
}

void list_salons(const SalonList* list) {
    printf("Salons (%d) :\n", list->count);
    for (int i = 0; i < list->count; i++) {
        const Salon* s = &list->salons[i];
        printf(" - %s (créé par %s, %d membres, Queue ID: %d)\n",
                s->name, s->creator, s->user_count, s->message_queue_id);
    }
}

void load_salons_from_file(void) {
    salon_list->count = 0;
    FILE* fp = fopen(SALON_FILE, "r");
    if (!fp) {
        printf("Aucun fichier de salons trouvé, démarrage avec liste vide\n");
        return;
    }
    
    char buf[1024];
    while (fgets(buf, sizeof buf, fp)) {
        char *name = strtok(buf, "|"),
             *creator = strtok(NULL, "|"),
             *queue_id_str = strtok(NULL, "|"),
             *users = strtok(NULL, "|\n");
             
        if (!name || !creator) continue;
        
        // Vérifier que l'utilisateur créateur existe
        User* u = get_user(creator);
        if (!u) {
            printf("Créateur '%s' du salon '%s' introuvable, salon ignoré\n", creator, name);
            continue;
        }

        Salon* s = &salon_list->salons[salon_list->count];
        strncpy(s->name, name, MAX_NAME_LEN);
        strncpy(s->creator, creator, MAX_LOGIN_LEN);
        
        // IMPORTANT: Toujours créer une nouvelle file, ignorer l'ancien ID
        s->message_queue_id = create_salon_message_queue(name);
        if (s->message_queue_id == -1) {
            printf("Impossible de créer file pour salon '%s', salon ignoré\n", name);
            continue;
        }
        
        // Initialiser sans utilisateurs connectés (ils se reconnecteront)
        s->user_count = 0;
        
        salon_list->count++;
        printf("Salon '%s' rechargé avec nouvelle file (ID: %d)\n", name, s->message_queue_id);
    }
    fclose(fp);
    
    printf("Chargé %d salons depuis le fichier\n", salon_list->count);
}

void init_salon(){
    // Fonction vide pour compatibilité
}
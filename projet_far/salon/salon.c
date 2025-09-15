#include "salon.h"
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <sys/file.h>
#include <semaphore.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>

bool salonExiste(ListSalons *listSalons, const char *salonName) {
    Salon *currentSalon = listSalons->first;
    bool trouve;
    while(currentSalon != NULL && !trouve) {
        if (strcmp(currentSalon->name, salonName) == 0){
            trouve = true;
        }
        currentSalon= currentSalon->next;  
    }
    if(trouve){
        return true;
    }
    return false;
}
/*
Mettre à jour le fichier salons.txt après une modification (rejoindre, quitter)
*/
void updateFileSalon(const ListSalons *listSalons){

    FILE *tmpfile = fopen("tmpfile.txt","w");

    if (!tmpfile) {
        perror("Erreur fichier");
        return;
    }
    Salon *currentSalon = listSalons->first;
    while( currentSalon!=NULL){
        printf(tmpfile, "name : %s",currentSalon->name);
        printf(tmpfile, "creator : %s", currentSalon->nameCreator);
        printf(tmpfile, "members : ");
        for(int j = 0; j<currentSalon->count; j++){
            printf(tmpfile, "%s ", currentSalon->members[j]);
        }
        printf(tmpfile, "\n");
        printf(tmpfile, "-------------------------\n");
    }
    fclose(tmpfile);
    remove("salons.txt");
    rename("tmpfile.txt", "salons.txt");

}

//Créer une liste de salon partager entre le processus
ListSalons* initSharedList() {
    int fd = shm_open("/salon_list", O_CREAT | O_RDWR, 0666);
    ftruncate(fd, sizeof(ListSalons)); // Taille fixe
    ListSalons *list = mmap(NULL, sizeof(ListSalons), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    list->count = 0;
    return list;
}

bool createSalon(ListSalons *list, const char *name, const char *creator) {
printf("DEBUG: Entrée dans createSalon\n");

    if (salonExiste(list, name)) {
        printf("Le salon '%s' existe déjà.\n", name);
        return false;
    }

    Salon *newSalon = malloc(sizeof(Salon));
    if (!newSalon) {
        perror("Erreur malloc dans createSalon");
        return false;
    }

    strncpy(newSalon->name, name, 49);
    newSalon->name[49] = '\0';
    strncpy(newSalon->nameCreator, creator, 49);
    newSalon->nameCreator[49] = '\0';
    strncpy(newSalon->members[0], creator, 49);
    newSalon->members[0][49] = '\0';

    newSalon->count = 1;
    newSalon->next = list->first;  
    list->first = newSalon;
    list->count++;
    updateFileSalon(list);
    return true;
}

bool joinSalon(ListSalons *list, const char *salonName, const char *userName) {
    Salon *currentSalon = list->first;
    bool salonTrouve = false;
    bool utilisateurDejaPresent = false;
    bool utilisateurAjoute = false;

    while (currentSalon != NULL) {
        if (strcmp(currentSalon->name, salonName) == 0) {
            salonTrouve = true;
            for (int i = 0; i < currentSalon->count; i++) {
                if (strcmp(currentSalon->members[i], userName) == 0) {
                    utilisateurDejaPresent = true;
                }
            }
            if (!utilisateurDejaPresent && currentSalon->count < MAX_MEMBER) {
                strncpy(currentSalon->members[currentSalon->count], userName, 49);
                currentSalon->members[currentSalon->count][49] = '\0';
                currentSalon->count++;
                utilisateurAjoute = true;
            }
        }
        currentSalon = currentSalon->next;
    }
    if (!salonTrouve) {
        printf("Salon introuvable : %s\n", salonName);
        return false;
    }

    if (utilisateurDejaPresent) {
        printf("Vous êtes déjà membre du salon %s\n", salonName);
    } else if (!utilisateurAjoute) {
        printf("Le salon %s est plein (max : %d)\n", salonName, MAX_MEMBER);
    } else {
        printf("%s a rejoint le salon %s\n", userName, salonName);
    }
    return true;
}


//quitter le salon
bool leaveSalon(ListSalons *list, const char *salonName, const char *userName) {

    Salon *currentSalon = list->first;
    bool salonTrouve = false;
    bool utilisateurRetire = false;

    while (currentSalon != NULL) {
        if (strcmp(currentSalon->name, salonName) == 0) {
            salonTrouve = true;

            int memberIndex = -1;
            for (int i = 0; i < currentSalon->count; i++) {
                if (strcmp(currentSalon->members[i], userName) == 0) {
                    memberIndex = i;
                }
            }

            if (memberIndex != -1) {

                for (int j = memberIndex; j < currentSalon->count - 1; j++) {
                    strncpy(currentSalon->members[j], currentSalon->members[j + 1], 49);
                    currentSalon->members[j][49] = '\0';
                }
                currentSalon->count--;
                utilisateurRetire = true;
            }
        }
        currentSalon = currentSalon->next;
    }
    if(salonTrouve && utilisateurRetire){
        printf("%s a quitté le salon %s\n", userName, salonName);
        updateFileSalon(list);
        return true;
    }
    printf("Salon introuvable : %s\n", salonName);
    return false;
}


//supprimmer un salon unique possible si c'est le créateur
bool removeSalon(ListSalons *list, const char *salonName, const char *nameUser) {
    Salon *current = list->first;
    Salon *previous = NULL;
    bool salonSupprime = false;

    while (current != NULL) {
        if (strcmp(current->name, salonName) == 0 && current->nameCreator == nameUser) {
            if (previous == NULL ) {
                list->first = current->next;

            } else {
                previous->next = current->next;
            }
            free(current);
            list->count--;
            salonSupprime = true;
        }
        current = current->next;
    }

    if (!salonSupprime) {
        printf("Salon '%s' introuvable, impossible à supprimer\n", salonName);
        return false;
    }

    printf("Salon '%s' supprimé avec succès\n", salonName);
    updateFileSalon(list);
    return true;
}

/*
Recharger les salons déjà créer à partir du fichier salon.txt
*/
void loadSalons(ListSalons *list) {
    FILE *file = fopen("salons.txt", "r");
    if (!file) {
        printf("Aucun fichier de salons existant, création d'une nouvelle liste.\n");
        return;
    }

    char line[256];
    Salon *currentSalon = NULL;
    
    while (fgets(line, sizeof(line), file)) {
        // Supprimer le saut de ligne à la fin
        line[strcspn(line, "\n")] = 0;
        
        if (strstr(line, "name : ")) {

            Salon *newSalon = malloc(sizeof(Salon));
            newSalon->next = NULL;
            newSalon->count = 0;
            

            sscanf(line, "name : %49s", newSalon->name);
            currentSalon = newSalon;
        }
        else if (strstr(line, "creator : ") && currentSalon) {
            sscanf(line, "creator : %49s", currentSalon->nameCreator);
        }
        else if (strstr(line, "members : ") && currentSalon) {
            char *member = line + strlen("members : ");
            char *token = strtok(member, " ");
            
            while (token != NULL && currentSalon->count < MAX_MEMBER) {
                strncpy(currentSalon->members[currentSalon->count], token, 49);
                currentSalon->count++;
                token = strtok(NULL, " ");
            }
        }
        else if (strstr(line, "-------------------------") && currentSalon) {
            currentSalon->next = list->first;
            list->first = currentSalon;
            list->count++;
            currentSalon = NULL;
        }
    }
    
    fclose(file);
    printf("Chargement de %d salons depuis le fichier.\n", list->count);
}

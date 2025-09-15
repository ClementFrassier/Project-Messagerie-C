#ifndef SALON_H
#define SALON_H

#include <stdbool.h>
#include <semaphore.h>
#include <unistd.h>    
#include <fcntl.h>      


#define MAX_SALON 256
#define MAX_MEMBER 50



typedef struct {
    char commande[50];           
    char name[50];               
    char members[MAX_MEMBER][50];
    char nameCreator[50];
    struct Salon *next;
    int count;                   
} Salon;

typedef struct {
    Salon *first;         
    int count;                 
} ListSalons;

bool salonExiste(ListSalons *listSalons, const char *salonName);

ListSalons* initSharedList();

bool createSalon(ListSalons *list, const char *name, const char *creator);

bool joinSalon(ListSalons *list, const char *salonName, const char *userName);

bool leaveSalon(ListSalons *list, const char *salonName, const char *userName);

bool removeSalon(ListSalons *list, const char *salonName, const char *nameUser);

void CommandSalon(ListSalons *list, const char *command, const char *userName);

void loadSalons(ListSalons *list);

#endif // SALON_H

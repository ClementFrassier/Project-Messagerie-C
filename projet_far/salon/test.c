#include <stdio.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#include "salon.h"
#define PORT 8080
#define SA struct sockaddr
#define MAX 100

void func(int connfd) {
    char buff[MAX];
    int n;
    ListSalons *list =  initSharedList();

    while (1) {
        bzero(buff, MAX);
        read(connfd, buff, sizeof(buff));
        printf("Message du client (PID %d): %s", getpid(), buff);

        if (strncmp(buff, "exit", 4) == 0) {
            printf("Client (PID %d) déconnecté.\n", getpid());
            break;
        }

        // Réponse automatique (optionnel)
        write(connfd, "Message reçu par le serveur\n", 28);
    }
    close(connfd);
    exit(0);  // Termine le processus enfant
}

int main() {
    // Création socket TCP
    int connfd, len;
    int dSock = socket(PF_INET, SOCK_STREAM, 0);
    struct sockaddr_in servaddr, cli;

    if (dSock == -1)
    {
        printf("Création de socket echouée!\n");
        exit(0);
    }
    else
    {
        printf("Création de socket faite\n");
    }

    bzero(&servaddr, sizeof(servaddr));
    servaddr.sin_family = AF_INET;
    servaddr.sin_addr.s_addr = htonl(INADDR_ANY);
    servaddr.sin_port = htons(PORT);

    if (bind(dSock, (SA*)&servaddr, sizeof(servaddr)) != 0){
        printf("Socket bind failed !\n");
        exit(0);
    } else {
        printf("Socket successfully binded!\n");
    }

    if ((listen(dSock, 5)) != 0){
        printf("Listen failed \n");
        exit(0);
    } else {
        printf("Server listening\n");
    }

    len = sizeof(cli);

    while (1) {
        printf("En attente de clients...\n");
        connfd = accept(dSock, (SA*)&cli, &len);
        if (connfd < 0) {
            perror("accept");
            continue;
        }

        pid_t pid = fork();
        if (pid == 0) {  // Processus enfant
            close(dSock);  // Ferme le socket d'écoute dans l'enfant
            func(connfd);
        } else if (pid > 0) {  // Processus parent
            close(connfd);  // Ferme le socket client dans le parent
            waitpid(-1, NULL, WNOHANG);  // Nettoie les processus zombies
        } else {
            perror("fork");
        }
    }

    close(dSock);
    return 0;
}
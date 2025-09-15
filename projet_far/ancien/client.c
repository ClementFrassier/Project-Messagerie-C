#include <stdio.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <wait.h>

#define PORT 8080
#define SA struct sockaddr
#define MAX 100

void func (int dSock) {
    char buff[MAX];
    int n;
    int bytes_sent;
    int bytes_received;

    for (;;){
        bzero(buff, sizeof(buff));
        printf("\nEcrivez votre message: ");
        n = 0;
        while ((buff[n++] = getchar()) != '\n');

        bytes_sent = write(dSock, buff, n);
        printf("Message envoyé (%d octets)\n", bytes_sent);

        bzero(buff, sizeof(buff));
        bytes_received = read(dSock, buff, sizeof(buff));

        printf("Depuis le serveur (%d octets)\n: %s", bytes_received, buff);

        if ((strncmp(buff, "exit", 4)) == 0){
            printf("Deconnexion du client \n");
            break;
        }
    }
}

int main() {
    // Création socket TCP
    int connfd;
    int dSock = socket(PF_INET, SOCK_STREAM, 0);
    struct sockaddr_in servaddr;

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

    if (connect(dSock, (SA*)&servaddr, sizeof(servaddr)) != 0){
        printf("La connexion avec le serveur a échoué !\n");
    } else {
        printf("Connexion avec le serveur établie!\n");
    }

    func(dSock);

    close(dSock);
}
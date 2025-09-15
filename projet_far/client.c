#include <stdio.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <sys/stat.h>  // For stat and mkdir
#include <sys/select.h>  // For fd_set and struct timeval
#include "protocol.h"
#include "file_manager.h" // Include file manager header

#define PORT        8080
#define SA          struct sockaddr
#define MAX_INPUT   MAX_CMD_LEN
#define UPLOAD_DIR "upload"
#define DOWNLOAD_DIR "download"


void print_header(const char* username, const char* salon) {
    // Efface l'écran et affiche un titre simple
    printf("\033[2J\033[H");
    printf("--------------------------------------------------------\n");
    printf("Utilisateur : %-45s\n", username[0] ? username : "Non connecté");
    printf("Salon       : %-45s\n", salon[0]   ? salon    : "Aucun salon");
    printf("--------------------------------------------------------\n\n");
}

// Function to handle file upload command
void handle_upload_command(int dSock, const char* filepath) {
    // Check if file exists
    struct stat st;
    if (stat(filepath, &st) == -1) {
        printf("Erreur: Fichier '%s' introuvable\n", filepath);
        return;
    }
    
    // Extract filename from path
    const char* filename = strrchr(filepath, '/');
    if (filename) {
        filename++; // Skip the '/'
    } else {
        filename = filepath; // The filepath is just a filename
    }
    
    // Send upload command to server
    char command[512];
    snprintf(command, sizeof(command), "@upload %s", filename);
    
    printf("Envoi de la commande: %s\n", command);
    if (write(dSock, command, strlen(command)) < 0) {
        perror("Erreur d'envoi de la commande");
        return;
    }
    
    // Read server response
    Message response;
    if (read(dSock, &response, sizeof(response)) <= 0) {
        printf("Pas de réponse du serveur\n");
        return;
    }
    
    // Check if server is ready
    if (strcmp(response.data, "READY_TO_RECEIVE") != 0) {
        printf("[%s] %s\n", response.sender, response.data);
        return;
    }
    
    printf("Le serveur est prêt à recevoir le fichier. Envoi en cours...\n");
    
    // Send the file
    if (send_file(dSock, filepath)) {
        printf("Fichier envoyé avec succès\n");
    } else {
        printf("Erreur lors de l'envoi du fichier\n");
        return;
    }
    
    // Read final confirmation from server
    if (read(dSock, &response, sizeof(response)) > 0) {
        printf("[%s] %s\n", response.sender, response.data);
    }
}

// Improved function to handle file download command
void handle_download_command(int dSock, const char* filename) {
    // Create download directory if it doesn't exist
    struct stat st = {0};
    if (stat(DOWNLOAD_DIR, &st) == -1) {
        if (mkdir(DOWNLOAD_DIR, 0700) != 0) {
            perror("Impossible de créer le répertoire download");
            return;
        }
    }
    
    // Prepare destination path
    char filepath[512];
    snprintf(filepath, sizeof(filepath), "%s/%s", DOWNLOAD_DIR, filename);
    
    // Send download command to server
    char command[512];
    snprintf(command, sizeof(command), "@download %s", filename);
    
    printf("Envoi de la commande: %s\n", command);
    if (write(dSock, command, strlen(command)) < 0) {
        perror("Erreur d'envoi de la commande");
        return;
    }
    
    // Wait for initial server response
    Message response;
    if (read(dSock, &response, sizeof(response)) <= 0) {
        printf("Pas de réponse du serveur\n");
        return;
    }
    
    // Check for errors in response
    if (strstr(response.data, "Erreur")) {
        printf("[%s] %s\n", response.sender, response.data);
        return;
    }
    
    printf("Réception du fichier '%s' en cours...\n", filename);
    
    // Receive the file
    if (receive_file(dSock, filepath)) {
        printf("\nFichier téléchargé avec succès dans %s/%s\n", DOWNLOAD_DIR, filename);
    } else {
        printf("\nErreur lors de la réception du fichier\n");
        // Clean up failed download
        unlink(filepath);
        return;
    }
    
    // Try to read final confirmation from server
    // Use non-blocking approach to handle servers that might not send confirmation
    fd_set readfds;
    struct timeval timeout;
    
    FD_ZERO(&readfds);
    FD_SET(dSock, &readfds);
    timeout.tv_sec = 2;  // Wait up to 2 seconds
    timeout.tv_usec = 0;
    
    if (select(dSock + 1, &readfds, NULL, NULL, &timeout) > 0) {
        if (read(dSock, &response, sizeof(response)) > 0) {
            printf("[%s] %s\n", response.sender, response.data);
        }
    }
}

void func(int dSock) {
    char  input[MAX_INPUT];
    char  raw[MAX_INPUT];
    Message response;
    char  username[50]      = "";
    char  current_salon[50] = "";
    fd_set readfds;
    struct timeval tv;
    int stdin_fd = fileno(stdin);

    print_header(username, current_salon);
    printf("Tapez @help pour voir les commandes disponibles\n\n");
    printf("> ");
    fflush(stdout);

    while (1) {
        // Initialiser les ensembles de descripteurs de fichiers
        FD_ZERO(&readfds);
        FD_SET(stdin_fd, &readfds); // Surveiller l'entrée standard
        FD_SET(dSock, &readfds);    // Surveiller le socket serveur
        
        // Configuration du timeout
        tv.tv_sec = 1;  // Timeout de 1 seconde
        tv.tv_usec = 0;
        
        // Utiliser select pour surveiller les deux descripteurs
        int activity = select(dSock + 1, &readfds, NULL, NULL, &tv);
        
        if (activity < 0) {
            perror("select()");
            break;
        }
        
        // Vérifier si des données sont disponibles sur le socket du serveur
        if (FD_ISSET(dSock, &readfds)) {
            if (read(dSock, &response, sizeof(response)) <= 0) {
                printf("\nServeur déconnecté ou erreur de lecture.\n");
                break;
            }
            
            // Gérer la réponse du serveur
            const char* who;
            if (strcmp(response.sender, username) == 0) {
                who = "me";                             // votre propre message
            } else if (response.sender[0]) {
                who = response.sender;                  // message d'un autre
            } else {
                who = "serveur";                        // message du serveur
            }
            
            // Effacer la ligne d'entrée actuelle
            printf("\r                                                            \r");
            
            // Afficher le message
            printf("[%s] %s\n", who, response.data);
            
            // Mettre à jour les variables d'état si nécessaire
            if (response.type == CMD_AUTH && strstr(response.data, "Authentifié")) {
                char login[50];
                if (sscanf(response.data, "Authentifié en tant que '%49[^']'", login) == 1) {
                    strncpy(username, login, sizeof(username)-1);
                    print_header(username, current_salon);
                }
            }
            
            if (response.type == CMD_JOIN && strstr(response.data, "rejoint")) {
                char salon[50];
                if (sscanf(response.data, "Vous avez rejoint le salon '%49[^']'", salon) == 1) {
                    strncpy(current_salon, salon, sizeof(current_salon)-1);
                }
                print_header(username, current_salon);
            }
            
            if (response.type == CMD_LEAVE && strstr(response.data, "quitté le salon")) {
                char salon[50];
                if (sscanf(response.data, "Vous avez quitté le salon '%49[^']'", salon) == 1) {
                    if (strcmp(current_salon, salon) == 0) {
                        current_salon[0] = '\0';
                    }
                }
                print_header(username, current_salon);
            }
            
            if (response.type == CMD_SHUTDOWN) {
                if(strstr(response.data, "Vous avez été déconnecté")) {
                    printf("Déconnexion réussie.\n");
                } else {
                    printf("Erreur de déconnexion.\n");
                }
                break;
            }
            
            if (response.type == CMD_CREATE_SALON) {
                if(strstr(response.data, "créé avec succès")) {
                    char salon[50];
                    if (sscanf(response.data, "Salon '%49[^']' créé avec succès par '%*[^']'", salon) == 1) {
                        strncpy(current_salon, salon, sizeof(current_salon)-1);
                    }
                    print_header(username, current_salon);
                }
                else {
                    printf("Erreur de creation\n");
                }
            }
            
            // Réafficher l'invite après avoir reçu un message
            printf("> ");
            fflush(stdout);
        }
        
        // Vérifier si l'utilisateur a entré quelque chose
        if (FD_ISSET(stdin_fd, &readfds)) {
            if (fgets(input, sizeof(input), stdin) == NULL) {
                break;
            }
            input[strcspn(input, "\n")] = '\0'; 
            
            // Traiter les commandes spéciales
            if (strncmp(input, "@upload ", 8) == 0) {
                handle_upload_command(dSock, input + 8);
                printf("> ");
                fflush(stdout);
                continue;
            }
            
            if (strncmp(input, "@download ", 10) == 0) {
                handle_download_command(dSock, input + 10);
                printf("> ");
                fflush(stdout);
                continue;
            }
            
            // Effacer la ligne d'entrée pour préparer l'affichage de la réponse
            printf("\r                                                            \r");
            
            strncpy(raw, input, sizeof(raw)-1);
            raw[sizeof(raw)-1] = '\0';
            
            if (write(dSock, raw, strlen(raw)) < 0) {
                perror("write()");
                break;
            }
            
            // Note: on ne lit pas immédiatement la réponse ici car select() le fera
            printf("> ");
            fflush(stdout);
        }
    }
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <server_ip>, <port>\n", argv[0]);
        exit(EXIT_FAILURE);
    }
    int dSock;
    struct sockaddr_in servaddr;

    if ((dSock = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        perror("socket()");
        exit(EXIT_FAILURE);
    }

    memset(&servaddr, 0, sizeof(servaddr));
    servaddr.sin_family = AF_INET;
    servaddr.sin_port = htons(atoi(argv[2]));
    if (inet_pton(AF_INET, argv[1], &servaddr.sin_addr) <= 0) {
        perror("inet_pton()");
        close(dSock);
        exit(EXIT_FAILURE);
    }

    if (connect(dSock, (SA*)&servaddr, sizeof(servaddr)) != 0) {
        perror("connect()");
        close(dSock);
        exit(EXIT_FAILURE);
    }
    printf("Connexion au serveur établie !\n\n");

    func(dSock);

    close(dSock);
    return 0;
}

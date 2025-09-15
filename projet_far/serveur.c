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
#include <stdbool.h>
#include <sys/stat.h>  // For mkdir operation
#include "protocol.h"
#include "utilisateur.h"
#include "command.h"
#include "salon.h"
#include "file_manager.h"
#include "ipc_messages.h"
#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/select.h>
#include "ipc_salon.h"  // NOUVEAU
#include <time.h>       // pour time() si pas déjà inclus


#define DEFAULT_PORT 8080
#define SA struct sockaddr
#define UPLOAD_DIR "upload"
#define DOWNLOAD_DIR "download"

int server_socket; 
int message_queue_id;

extern SalonList* salon_list;  
extern UserList *connected_users;



// Gestionnaire de signal pour la fermeture propre
void handle_signal(int sig) {
    if (sig == SIGINT) {
        printf("\nFermeture du serveur...\n");
        
        // Nettoyer les files de messages des salons
        cleanup_all_salon_queues(salon_list);
        
        // Nettoyer la file de messages IPC globale
        if (msgctl(message_queue_id, IPC_RMID, NULL) == -1) {
            perror("msgctl");
        }
        
        close(server_socket);
        exit(0);
    }
} 

void broadcast_message_in_salon(User* sender, const char* text) {
    if (!sender || !sender->current_salon[0]) {
        printf("DEBUG: Pas de salon défini pour %s\n", sender->username);
        return;
    }
    
    // Utiliser la nouvelle fonction d'envoi vers la file du salon
    if (send_message_to_salon(sender->current_salon, sender->username, text) == -1) {
        fprintf(stderr, "Erreur lors de l'envoi du message au salon %s\n", sender->current_salon);
    }
}



// Create necessary directories for file operations
void init_file_dirs() {
    struct stat st = {0};
    
    // Create upload directory if it doesn't exist
    if (stat(UPLOAD_DIR, &st) == -1) {
        mkdir(UPLOAD_DIR, 0700);
        printf("Dossier 'upload' créé\n");
    }
    
    // Create download directory if it doesn't exist
    if (stat(DOWNLOAD_DIR, &st) == -1) {
        mkdir(DOWNLOAD_DIR, 0700);
        printf("Dossier 'download' créé\n");
    }
}

// Handle file upload request from client
void handle_upload_request(int connfd, const char* filename, User* user) {
    char filepath[256];
    snprintf(filepath, sizeof(filepath), "%s/%s", UPLOAD_DIR, filename);
    
    // Send ready message to client
    Message response;
    memset(&response, 0, sizeof(response));
    response.type = CMD_FILE;
    strncpy(response.sender, "serveur", sizeof(response.sender)-1);
    strncpy(response.data, "READY_TO_RECEIVE", sizeof(response.data)-1);
    write(connfd, &response, sizeof(response));
    
    // Receive the file
    printf("Réception du fichier '%s' depuis %s...\n", filename, user->username);
    if (receive_file(connfd, filepath)) {
        // Send success message
        memset(&response, 0, sizeof(response));
        response.type = CMD_FILE;
        strncpy(response.sender, "serveur", sizeof(response.sender)-1);
        snprintf(response.data, sizeof(response.data), 
                "Fichier '%s' téléversé avec succès", filename);
        write(connfd, &response, sizeof(response));
        printf("Fichier '%s' téléversé avec succès par %s\n", filename, user->username);
    } else {
        // Send error message
        memset(&response, 0, sizeof(response));
        response.type = CMD_FILE;
        strncpy(response.sender, "serveur", sizeof(response.sender)-1);
        snprintf(response.data, sizeof(response.data), 
                "Erreur lors de la réception du fichier '%s'", filename);
        write(connfd, &response, sizeof(response));
        printf("Erreur lors de la réception du fichier '%s' depuis %s\n", filename, user->username);
    }
}

// Handle file download request from client
void handle_download_request(int connfd, const char* filename, User* user) {
    char filepath[256];
    snprintf(filepath, sizeof(filepath), "%s/%s", UPLOAD_DIR, filename);
    
    // Check if file exists
    struct stat st;
    if (stat(filepath, &st) == -1) {
        // File does not exist
        Message response;
        memset(&response, 0, sizeof(response));
        response.type = CMD_FILE;
        strncpy(response.sender, "serveur", sizeof(response.sender)-1);
        snprintf(response.data, sizeof(response.data), 
                "Erreur: Fichier '%s' introuvable", filename);
        write(connfd, &response, sizeof(response));
        printf("Téléchargement échoué: fichier '%s' introuvable (demandé par %s)\n", filename, user->username);
        return;
    }
    
    // Copy file to download directory for tracking
    char download_path[256];
    snprintf(download_path, sizeof(download_path), "%s/%s", DOWNLOAD_DIR, filename);
    
    FILE *src = fopen(filepath, "rb");
    FILE *dst = fopen(download_path, "wb");
    
    if (src && dst) {
        char buffer[4096];
        size_t bytes;
        while ((bytes = fread(buffer, 1, sizeof(buffer), src)) > 0) {
            fwrite(buffer, 1, bytes, dst);
        }
    }
    
    if (src) fclose(src);
    if (dst) fclose(dst);
    
    // Send file to client
    printf("Envoi du fichier '%s' à %s...\n", filename, user->username);
    if (send_file(connfd, filepath)) {
        printf("Fichier '%s' envoyé avec succès à %s\n", filename, user->username);
    } else {
        // Send error message if send_file doesn't handle it
        Message response;
        memset(&response, 0, sizeof(response));
        response.type = CMD_FILE;
        strncpy(response.sender, "serveur", sizeof(response.sender)-1);
        snprintf(response.data, sizeof(response.data), 
                "Erreur lors de l'envoi du fichier '%s'", filename);
        write(connfd, &response, sizeof(response));
        printf("Erreur lors de l'envoi du fichier '%s' à %s\n", filename, user->username);
    }
}

// Fonction pour traiter un client connecté
void handle_client(int connfd) {
    char    raw[MAX_CMD_LEN];
    Message msg, response;
    bool    authenticated = false;    
    User*   currentuser = NULL;
    ssize_t n;
    char login[MAX_LOGIN_LEN], pwd[MAX_PWD_LEN];
    fd_set readfds;
    struct timeval tv;
    UnifiedIpcMessage ipc_msg;  // Utiliser la nouvelle structure

    while (1) {
        // Configuration pour select() avec timeout plus court pour réactivité
        FD_ZERO(&readfds);
        FD_SET(connfd, &readfds);
        tv.tv_sec = 0;
        tv.tv_usec = 50000;  // 50ms pour meilleure réactivité

        int activity = select(connfd + 1, &readfds, NULL, NULL, &tv);
        
        if (activity < 0) {
            perror("select");
            break;
        }
        
        // Vérifier les messages IPC si l'utilisateur est authentifié
        if (authenticated && currentuser) {
            // Vérifier les messages de salon via la file dédiée
            if (currentuser->current_salon[0] != '\0') {
                SalonMessage salon_msg;
                ssize_t result = receive_message_from_salon(currentuser->current_salon, 
                                                          currentuser->username, &salon_msg);
                if (result > 0) {
                    Message broadcast_msg;
                    memset(&broadcast_msg, 0, sizeof(broadcast_msg));
                    broadcast_msg.type = CMD_MSG;
                    strncpy(broadcast_msg.sender, salon_msg.sender, sizeof(broadcast_msg.sender) - 1);
                    strncpy(broadcast_msg.data, salon_msg.content, sizeof(broadcast_msg.data) - 1);
                    
                    printf("DEBUG: Envoi à %s: [%s] %s\n", 
                           currentuser->username, salon_msg.sender, salon_msg.content);
                    
                    if (write(connfd, &broadcast_msg, sizeof(broadcast_msg)) < 0) {
                        perror("write salon message");
                        break;
                    }
                }
            }
            
            // Vérifier les messages privés (utiliser l'ancien système IPC)
            UnifiedIpcMessage private_msg;
            ssize_t private_result = receive_private_message(message_queue_id, &private_msg, currentuser->username);
            if (private_result > 0) {
                Message pm;
                memset(&pm, 0, sizeof(pm));
                pm.type = CMD_MSG;
                strncpy(pm.sender, private_msg.sender, sizeof(pm.sender) - 1);
                strncpy(pm.data, private_msg.content, sizeof(pm.data) - 1);
                
                if (write(connfd, &pm, sizeof(pm)) < 0) {
                    perror("write private message");
                    break;
                }
            }
        }
        
        // Traiter les données du client si disponibles
        if (activity == 0 || !FD_ISSET(connfd, &readfds)) {
            continue;
        }
        
        n = read(connfd, raw, sizeof(raw) - 1);
        if (n <= 0) {
            printf("Client déconnecté (read returned %zd)\n", n);
            break;
        }
        
        raw[n] = '\0';

        // Gestion des commandes de fichiers (inchangée)
        if (strncmp(raw, "@upload ", 8) == 0) {
            if (!authenticated) {
                memset(&response, 0, sizeof(response));
                response.type = CMD_FILE;
                strncpy(response.sender, "serveur", sizeof(response.sender)-1);
                strncpy(response.data, "Erreur: Vous devez être connecté pour téléverser un fichier", sizeof(response.data)-1);
                write(connfd, &response, sizeof(response));
                continue;
            }
            
            char filename[128] = {0};
            sscanf(raw + 8, "%127s", filename);
            if (filename[0] == '\0') {
                memset(&response, 0, sizeof(response));
                response.type = CMD_FILE;
                strncpy(response.sender, "serveur", sizeof(response.sender)-1);
                strncpy(response.data, "Erreur: Format incorrect. Utilisez @upload <nom_fichier>", sizeof(response.data)-1);
                write(connfd, &response, sizeof(response));
                continue;
            }
            
            handle_upload_request(connfd, filename, currentuser);
            continue;
        }
        
        if (strncmp(raw, "@download ", 10) == 0) {
            if (!authenticated) {
                memset(&response, 0, sizeof(response));
                response.type = CMD_FILE;
                strncpy(response.sender, "serveur", sizeof(response.sender)-1);
                strncpy(response.data, "Erreur: Vous devez être connecté pour télécharger un fichier", sizeof(response.data)-1);
                write(connfd, &response, sizeof(response));
                continue;
            }
            
            char filename[128] = {0};
            sscanf(raw + 10, "%127s", filename);
            if (filename[0] == '\0') {
                memset(&response, 0, sizeof(response));
                response.type = CMD_FILE;
                strncpy(response.sender, "serveur", sizeof(response.sender)-1);
                strncpy(response.data, "Erreur: Format incorrect. Utilisez @download <nom_fichier>", sizeof(response.data)-1);
                write(connfd, &response, sizeof(response));
                continue;
            }
            
            handle_download_request(connfd, filename, currentuser);
            continue;
        }

        // Gestion des messages privés corrigée
        if (strncmp(raw, "@mp ", 4) == 0) {
            if (!authenticated || !currentuser) {
                memset(&response, 0, sizeof(response));
                response.type = CMD_MSG;
                strncpy(response.sender, "serveur", sizeof(response.sender)-1);
                strncpy(response.data, "Erreur: Vous devez être connecté pour envoyer des messages privés", 
                       sizeof(response.data)-1);
                write(connfd, &response, sizeof(response));
                continue;
            }
            
            if (!parse_message(raw, &msg)) {
                msg.type = CMD_UNKNOWN;
            }
            
            strncpy(msg.sender, currentuser->username, sizeof(msg.sender) - 1);
            
            bool ok = dispatch_command(&msg, &response);
            write(connfd, &response, sizeof(response));
            continue;
        }

        // Parser le message
        if (!parse_message(raw, &msg)) {
            msg.type = CMD_UNKNOWN;
        }
        
        // Renseigner l'expéditeur
        if (authenticated && currentuser) {
            strncpy(msg.sender, currentuser->username, sizeof(msg.sender) - 1);
            msg.sender[sizeof(msg.sender) - 1] = '\0';
        } else {
            msg.sender[0] = '\0';
        }

        // Vérifier l'authentification pour les commandes nécessitant une connexion
        if (!authenticated && msg.type != CMD_AUTH && msg.type != CMD_REGISTER && 
            msg.type != CMD_SHUTDOWN && msg.type != CMD_HELP && msg.type != CMD_CREDITS) {
            memset(&response, 0, sizeof(response));
            response.type = CMD_MSG;
            strncpy(response.sender, "serveur", sizeof(response.sender)-1);
            strncpy(response.data, "Erreur : vous devez d'abord vous connecter (@connect).", sizeof(response.data)-1);
            write(connfd, &response, sizeof(response));
            continue;  
        }

        // Traitement des messages de salon
        if (msg.type == CMD_MSG) {
            if (!authenticated || !currentuser) {
                response.type = CMD_MSG;
                strncpy(response.sender, "serveur", sizeof(response.sender)-1);
                strncpy(response.data, "Erreur : vous devez vous connecter d'abord.", sizeof(response.data)-1);
                write(connfd, &response, sizeof(response));
                continue;
            }
            
            if (currentuser->current_salon[0] == '\0') {
                response.type = CMD_MSG;
                strncpy(response.sender, "serveur", sizeof(response.sender)-1);
                strncpy(response.data, "Erreur : vous n'êtes dans aucun salon.", sizeof(response.data)-1);
                write(connfd, &response, sizeof(response));
                continue;
            }
            
            // Afficher le message localement pour l'expéditeur
            Message self_msg;
            memset(&self_msg, 0, sizeof(self_msg));
            self_msg.type = CMD_MSG;
            strncpy(self_msg.sender, currentuser->username, sizeof(self_msg.sender)-1);
            strncpy(self_msg.data, msg.data, sizeof(self_msg.data)-1);
            write(connfd, &self_msg, sizeof(self_msg));
            
            // Diffuser aux autres via IPC
            broadcast_message_in_salon(currentuser, msg.data);
            continue; 
        }

        // Traitement des autres commandes
        bool ok = dispatch_command(&msg, &response);

        // Gestion de l'authentification
        if (!authenticated && msg.type == CMD_AUTH && ok) {
            authenticated = true;
            sscanf(msg.data, "%49s %49s", login, pwd);
            currentuser = find_connected_user(login);
            if (currentuser) {
                currentuser->socket = connfd;
            }
            write(connfd, &response, sizeof(response));
            continue;
        }

        // Gestion de la déconnexion
        if (msg.type == CMD_SHUTDOWN) {
            write(connfd, &response, sizeof(response));
            break;
        }

        write(connfd, &response, sizeof(response));
    }
    
    // Nettoyage lors de la déconnexion
    if (authenticated && currentuser) {
        disconnect_user(currentuser->username);
        printf("Utilisateur %s déconnecté\n", currentuser->username);
    }
    
    close(connfd);
    exit(0);
}




int main(int argc, char *argv[]) {
    int port = DEFAULT_PORT;
    
    // Parse command line arguments
    if (argc > 1) {
        port = atoi(argv[1]);
        if (port <= 0 || port > 65535) {
            fprintf(stderr, "Erreur: port invalide. Utilisation du port par défaut %d\n", DEFAULT_PORT);
            port = DEFAULT_PORT;
        } else {
            printf("Port utilisé: %d\n", port);
        }
    }
    
    // Installation du gestionnaire de signal
    signal(SIGINT, handle_signal);
    
    // Initialisation des structures partagées
    connected_users = init_connected_users_list();
    salon_list = init_salon_list();
    load_salons_from_file();
    
    // Initialisation de la file de messages IPC
    message_queue_id = create_message_queue();
    if (message_queue_id == -1) {
        fprintf(stderr, "Erreur lors de la création de la file de messages IPC\n");
        exit(EXIT_FAILURE);
    }
    printf("File de messages IPC initialisée avec ID: %d\n", message_queue_id);
    
    // Initialize file directories
    init_file_dirs();

    // Création du socket serveur
    server_socket = socket(PF_INET, SOCK_STREAM, 0);
    struct sockaddr_in servaddr, cli;

    if (server_socket == -1) {
        printf("Création de socket echouée!\n");
        exit(0);
    } else {
        printf("Création de socket réussie\n");
    }

    // Enable address reuse
    int opt = 1;
    if (setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt(SO_REUSEADDR) failed");
    }

    bzero(&servaddr, sizeof(servaddr));
    servaddr.sin_family = AF_INET;
    servaddr.sin_addr.s_addr = htonl(INADDR_ANY);  // Listen on all interfaces
    servaddr.sin_port = htons(port);

    if (bind(server_socket, (SA*)&servaddr, sizeof(servaddr)) != 0) {
        printf("Socket bind failed !\n");
        exit(0);
    } else {
        printf("Socket successfully binded on port %d!\n", port);
    }

    if ((listen(server_socket, 5)) != 0) {
        printf("Listen failed \n");
        exit(0);
    } else {
        printf("Server listening on all interfaces, port %d\n", port);
    }

    // Fix the socklen_t type for len
    socklen_t len = sizeof(cli);

    // Boucle principale d'acceptation des connexions
    while (1) {
        printf("En attente de clients...\n");
        int connfd = accept(server_socket, (SA*)&cli, &len);
        if (connfd < 0) {
            perror("accept");
            continue;
        }
        
        // Extract and print client's address
        char client_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &(cli.sin_addr), client_ip, INET_ADDRSTRLEN);
        int client_port = ntohs(cli.sin_port);
        printf("Nouvelle connexion acceptée depuis %s:%d\n", client_ip, client_port);
        
        pid_t pid = fork();
        if (pid == 0) {  // Processus enfant
            close(server_socket);  // Ferme le socket d'écoute dans l'enfant
            handle_client(connfd);
            // Le processus se termine dans handle_client
        } else if (pid > 0) {  // Processus parent
            close(connfd);  // Ferme le socket client dans le parent
            // Nettoie les processus zombies sans bloquer
            signal(SIGCHLD, SIG_IGN);
        } else {
            perror("fork");
        }
    }
    
    // Nettoyage au cas où la boucle se termine
    close(server_socket);
    
    // Nettoyer la file de messages IPC
    if (msgctl(message_queue_id, IPC_RMID, NULL) == -1) {
        perror("msgctl");
    }
    
    return 0;
}

#include "command.h"
#include "utilisateur.h"
#include "salon.h"
#include "ipc_messages.h"  
#define USER_FILE "save_users.txt"
#define MAX_CREDITS_LEN 10000  
#define README_FILE "README.md"
#define CREDITS_FILE "Credits.txt"
#define UPLOAD_DIR "upload"
#define DOWNLOAD_DIR "download"
#define MAX_FILE_SIZE 1048576  // 1MB max file size

extern int message_queue_id;


char* help() {
    static char help_buffer[MAX_CREDITS_LEN];
    FILE *file = fopen(README_FILE, "r");
    if (file == NULL) {
        return "Erreur: Impossible de lire le fichier README";
    }
    
    size_t bytes_read = fread(help_buffer, 1, MAX_CREDITS_LEN - 1, file);
    fclose(file);
    
    if (bytes_read == 0) {
        return "Erreur: Le fichier README est vide";
    }
    
    help_buffer[bytes_read] = '\0';
    return help_buffer;
}

char* credits() {
    static char credits_buffer[MAX_CREDITS_LEN];
    FILE *file = fopen(CREDITS_FILE, "r");
    if (file == NULL) {
        return "Erreur: Impossible de lire le fichier credits";
    }
    
    size_t bytes_read = fread(credits_buffer, 1, MAX_CREDITS_LEN - 1, file);
    fclose(file);
    
    if (bytes_read == 0) {
        return "Erreur: Le fichier credits est vide";
    }
    
    credits_buffer[bytes_read] = '\0';
    return credits_buffer;
}

bool handle_ping(const Message* in, Message* out) {
    out->type = CMD_PING;
    strncpy(out->data, "pong", sizeof(out->data)-1);
    return true;
}

// Implementation for handle_credits function
bool handle_credits(const Message* in, Message* out) {
    (void)in; // Unused parameter
    
    memset(out, 0, sizeof(Message));
    out->type = CMD_CREDITS;
    strncpy(out->sender, "serveur", sizeof(out->sender) - 1);
    
    // Use the existing credits() function to get content from Credits.txt
    const char* content = credits();
    strncpy(out->data, content, sizeof(out->data) - 1);
    out->data[sizeof(out->data) - 1] = '\0';
    
    return true;
}

// Implementation for handle_help function
bool handle_help(const Message* in, Message* out) {
    (void)in; // Unused parameter
    
    memset(out, 0, sizeof(Message));
    out->type = CMD_HELP;
    strncpy(out->sender, "serveur", sizeof(out->sender) - 1);
    
    // Use the existing help() function to get content from README.md
    const char* content = help();
    
    // Copy the entire content into message
    strncpy(out->data, content, sizeof(out->data) - 1);
    out->data[sizeof(out->data) - 1] = '\0';
    
    return true;
}

bool dispatch_command(const Message* in, Message* out) {
    memset(out, 0, sizeof(*out));
    out->type = in->type;                            // on part du même type
    strncpy(out->sender, "serveur", sizeof(out->sender)-1);

    for (int i = 0; handle_table[i].handler != NULL; i++) {
        if (handle_table[i].type == in->type) {
            return handle_table[i].handler(in, out);
        }
    }

    out->type = CMD_MSG;
    strncpy(out->data,
            "Commande non reconnue. Tapez @help pour la liste.",
            sizeof(out->data)-1);
    return false;
}

bool parse_message(const char* raw, Message* out) {
    memset(out, 0, sizeof(*out));

    // Si ce n'est pas une commande (ne commence pas par @), c'est un message normal
    if (raw[0] != '@') {
        out->type = CMD_MSG;
        strncpy(out->data, raw, sizeof(out->data) - 1);
        return true;
    }

    // Debug pour voir ce qui est parsé
    printf("DEBUG parse: raw = '%s'\n", raw);

    // Créer une copie pour le tokenizing
    char tmp[MAX_CMD_LEN];
    strncpy(tmp, raw, MAX_CMD_LEN - 1);
    tmp[MAX_CMD_LEN - 1] = '\0';

    // Extraire la commande (premier token)
    char* token = strtok(tmp, " ");
    if (!token) {
        out->type = CMD_UNKNOWN;
        return false;
    }

    printf("DEBUG parse: token = '%s'\n", token);

    // Cas spécial pour @mp - traitement direct pour éviter les problèmes de tokenizing
    if (strcmp(token, "@mp") == 0) {
        out->type = CMD_MP;
        strncpy(out->cmd, "@mp", sizeof(out->cmd) - 1);
        
        // Pour @mp, on prend tout après "@mp "
        const char* rest = raw + 3; // Sauter "@mp"
        if (*rest == ' ') rest++;   // Sauter l'espace
        strncpy(out->data, rest, sizeof(out->data) - 1);
        
        printf("DEBUG parse MP: data = '%s'\n", out->data);
        return true;
    }

    // Pour les autres commandes, chercher dans la table
    for (int i = 0; cmd_table[i].name; i++) {
        if (strcmp(token, cmd_table[i].name) == 0) {
            out->type = cmd_table[i].type;
            strncpy(out->cmd, token, sizeof(out->cmd) - 1);
            
            // Récupérer le reste de la ligne (après la commande)
            const char* rest = raw + strlen(token);
            if (*rest == ' ') rest++; // Sauter l'espace après la commande
            strncpy(out->data, rest, sizeof(out->data) - 1);
            
            printf("DEBUG parse: type = %d, data = '%s'\n", out->type, out->data);
            return true;
        }
    }

    out->type = CMD_UNKNOWN;
    printf("DEBUG parse: commande inconnue\n");
    return false;
}


bool parse_mp_command(const char* text, Message* m) {
    m->type = CMD_MP;
    
    // Format: @mp <username> <message>
    const char* p = text + 3;  // Skip past "@mp"
    
    // Skip whitespace
    while (*p && isspace(*p)) p++;
    
    // Copy the remaining text
    strncpy(m->data, p, sizeof(m->data) - 1);
    m->data[sizeof(m->data) - 1] = '\0';
    
    return true;
}

bool handle_connect(const Message* in, Message* out) {
   
    char login[MAX_LOGIN_LEN];
    char password[MAX_PWD_LEN];
    int args = sscanf(in->data, "%49s %49s", login, password);
    if (args != 2) {
        out->type = CMD_AUTH;
        strncpy(out->data,
                "Usage : @connect <login> <password>",
                sizeof(out->data)-1);
        return false;
    }

    if (connect_user(login, password)) {
        out->type = CMD_AUTH;
        snprintf(out->data, sizeof(out->data), "Authentifié en tant que '%s'", login);
        print_connected_users();
        return true;
    } else {
        out->type = CMD_AUTH;
        strncpy(out->data,
                "Échec d'authentification. Vérifiez login/mot de passe.",
                sizeof(out->data)-1);
        return false;
    }
}

bool handle_register(const Message* in, Message* out) {
    // 1) Parser login et mot de passe (inchangé)
    char login[MAX_LOGIN_LEN];
    char password[MAX_PWD_LEN];
    int args = sscanf(in->data, "%49s %49s", login, password);
    if (args != 2) {
        out->type = CMD_REGISTER;
        strncpy(out->data,
                "Usage : @register <login> <password>",
                sizeof(out->data)-1);
        return false;
    }

    // 2) Vérifier si déjà inscrit (NOUVEAU)
    if (user_exists(login)) {                // MODIF: vérification d'existence
        out->type = CMD_REGISTER;
        snprintf(out->data, sizeof(out->data),
                 "Erreur : l'utilisateur '%s' existe déjà.", login);  // message spécifique
        return false;
    }

    // 3) Appel métier pour enregistrer l’utilisateur (toujours void)
    register_user(login, password);          // MODIF: on appelle sans tester le retour

    // 4) Réponse succès
    out->type = CMD_REGISTER;
    snprintf(out->data, sizeof(out->data),
             "Utilisateur '%s' enregistré avec succès.", login);
    return true;
}

bool handle_shutdown(const Message* in, Message* out) {
    // 1) Type de la réponse
    out->type = CMD_SHUTDOWN;

    // 2) Message personnalisé : "<username> déconnecté"
    snprintf(out->data,
             sizeof(out->data),
             "Vous avez été déconnecté",
             in->sender[0] ? in->sender : "Utilisateur");

    // 3) Suppression de l'utilisateur de la liste des connectés
    // MODIF: on appelle disconnect_user() pour nettoyer la liste partagée
    if (!disconnect_user(in->sender)) {
        // En cas d'erreur (utilisateur introuvable), on loggue et continue
        fprintf(stderr, "Warning: échec de la déconnexion de '%s'\n", in->sender);
    }

    // 4) Succès du handler
    return true;
}

bool handle_create_salon(const Message* in, Message* out) {
    char salon_name[MAX_NAME_LEN];

    if (sscanf(in->data, "%31s", salon_name) != 1) { 
        out->type = CMD_CREATE_SALON;
        snprintf(out->data, sizeof out->data,"Usage : @create <nomSalon>");
        return false;
    }

    User* creator = find_connected_user(in->sender);
    if (!creator) {
        out->type = CMD_CREATE_SALON;
        snprintf(out->data, sizeof out->data,"Erreur : vous n'êtes pas connecté.");
        return false;
    }

    if (get_salon(salon_list, salon_name)) {
        out->type = CMD_CREATE_SALON;
        snprintf(out->data, sizeof out->data,"Erreur : le salon '%s' existe déjà.", salon_name);
        return false;
    }

    Salon* s = create_salon(salon_list, salon_name, creator);
    if (!s) {
        out->type = CMD_CREATE_SALON;
        snprintf(out->data, sizeof out->data,"Erreur : impossible de créer le salon '%s'.", salon_name);
        return false;
    }

    strncpy(creator->current_salon, salon_name, MAX_NAME_LEN-1);
    creator->current_salon[MAX_NAME_LEN-1] = '\0';

    out->type = CMD_CREATE_SALON;
    snprintf(out->data, sizeof out->data,"Salon '%s' créé avec succès par '%s'.",salon_name, creator->username);
    list_salons(salon_list);
    return true;
}

bool handle_join(const Message* in, Message* out) {
    char salon_name[MAX_NAME_LEN];

    if (sscanf(in->data, "%31s", salon_name) != 1) {
        out->type = CMD_JOIN;
        snprintf(out->data, sizeof out->data,
                 "Usage : @join <nomSalon>");
        return false;
    }

    User* user = find_connected_user(in->sender);
    if (!user) {
        out->type = CMD_JOIN;
        snprintf(out->data, sizeof out->data,
                 "Erreur : vous n'êtes pas connecté.");
        return false;
    }

    // DEBUG: Afficher l'état actuel
    printf("DEBUG JOIN: utilisateur=%s, salon_actuel='%s', salon_demandé='%s'\n", 
           user->username, user->current_salon, salon_name);

    // IMPORTANT: Vérifier si l'utilisateur est déjà dans un salon
    if (user->current_salon[0] != '\0') {
        // L'utilisateur est dans un salon, il faut d'abord le faire sortir
        printf("DEBUG: Utilisateur %s déjà dans salon '%s', sortie automatique\n", 
               user->username, user->current_salon);
        
        int leave_result = leave_salon(salon_list, user);
        if (leave_result != 0) {
            printf("DEBUG: Échec sortie automatique du salon '%s'\n", user->current_salon);
        }
    }

    int rc = join_salon(salon_list, salon_name, user);
    out->type = CMD_JOIN;
    switch (rc) {
      case -1: // salon inexistant
        printf("DEBUG: Salon '%s' inexistant\n", salon_name);
        snprintf(out->data, sizeof out->data,
                 "Erreur : le salon '%s' n'existe pas.", salon_name);
        return false;

      case -2: // déjà membre
        printf("DEBUG: Utilisateur %s déjà membre du salon '%s'\n", user->username, salon_name);
        snprintf(out->data, sizeof out->data,
                 "Erreur : vous êtes déjà dans le salon '%s'.", salon_name);
        return false;

      case -3: // plein
        printf("DEBUG: Salon '%s' plein\n", salon_name);
        snprintf(out->data, sizeof out->data,
                 "Erreur : le salon '%s' est plein.", salon_name);
        return false;

      case 0:  // succès
        printf("DEBUG: Succès - %s a rejoint '%s'\n", user->username, salon_name);
        
        // IMPORTANT: Mettre à jour le salon actuel de l'utilisateur
        strncpy(user->current_salon, salon_name, MAX_NAME_LEN-1);
        user->current_salon[MAX_NAME_LEN-1] = '\0';

        snprintf(out->data, sizeof out->data,
                 "Vous avez rejoint le salon '%s'", salon_name);

        list_salons(salon_list);
        return true;

      default:
        printf("DEBUG: Erreur inconnue (%d) pour salon '%s'\n", rc, salon_name);
        snprintf(out->data, sizeof out->data,
                 "Erreur inconnue lors de la jointure.");
        return false;
    }
}


bool handle_leave_salon(const Message* in, Message* out) {
    User* user = find_connected_user(in->sender);
    if (!user) {
        out->type = CMD_LEAVE;
        snprintf(out->data, sizeof out->data,
                 "Erreur : vous n'êtes pas connecté.");
        return false;
    }

    char old_salon[MAX_NAME_LEN];
    strncpy(old_salon, user->current_salon, MAX_NAME_LEN-1);
    old_salon[MAX_NAME_LEN-1] = '\0';

    int rc = leave_salon(salon_list, user);
    out->type = CMD_LEAVE;
    switch (rc) {
      case -1:
        snprintf(out->data, sizeof out->data,
                 "Erreur : le salon '%s' n'existe pas.", old_salon);
        return false;

      case -2:
        snprintf(out->data, sizeof out->data,
                 "Erreur : vous n'étiez pas dans le salon '%s'.",
                 old_salon);
        return false;

      case 0:
        snprintf(out->data, sizeof out->data,
                 "Vous avez quitté le salon '%s'", old_salon);
        list_salons(salon_list);
        return true;

      default:
        snprintf(out->data, sizeof out->data,
                 "Erreur inconnue lors de la sortie du salon '%s'.",
                 old_salon);
        return false;
    }
}

bool handle_list_salon(const Message* in, Message* out){
    out->type = CMD_LIST_SALON; 
    int written = snprintf(out->data, sizeof(out->data),"Liste des salons (%d) :\n",salon_list->count);
    for(int i = 0; i<salon_list->count; i++){
        Salon* s = &salon_list->salons[i];
        char line[128];
        int n = snprintf(line, sizeof(line), " - %s (%d membre%s)\n", s->name, s->user_count,s->user_count > 1 ? "s" : "");
    }
    return true;
}

// Add implementations for the file handling functions
bool handle_upload(const Message* in, Message* out) {
    char filename[128];
    
    // Parse the filename from the command data
    if (sscanf(in->data, "%127s", filename) != 1) {
        out->type = CMD_FILE;
        strncpy(out->sender, "serveur", sizeof(out->sender)-1);
        strncpy(out->data, "Usage: @upload <filename>", sizeof(out->data)-1);
        return false;
    }
    
    // The actual file upload is handled in serveur.c
    // Here we just return success to continue the process
    out->type = CMD_FILE;
    strncpy(out->sender, "serveur", sizeof(out->sender)-1);
    strncpy(out->data, "Préparation de l'upload...", sizeof(out->data)-1);
    return true;
}

bool handle_download(const Message* in, Message* out) {
    char filename[128];
    
    // Parse the filename from the command data
    if (sscanf(in->data, "%127s", filename) != 1) {
        out->type = CMD_FILE;
        strncpy(out->sender, "serveur", sizeof(out->sender)-1);
        strncpy(out->data, "Usage: @download <filename>", sizeof(out->data)-1);
        return false;
    }
    
    // The actual file download is handled in serveur.c
    // Here we just return success to continue the process
    out->type = CMD_FILE;
    strncpy(out->sender, "serveur", sizeof(out->sender)-1);
    strncpy(out->data, "Préparation du téléchargement...", sizeof(out->data)-1);
    return true;
}

extern int message_queue_id;  // Add this to access the message queue ID

// Fixed implementation of the private message handler
bool handle_private_message(const Message* in, Message* out) {
    char recipient[MAX_LOGIN_LEN] = {0};
    char message[MAX_DATA_LEN] = {0};
    
    // Debug: afficher ce qui est reçu
    printf("DEBUG MP: données reçues = '%s'\n", in->data);
    
    // Format: @mp username message
    // Utiliser un parsing plus robuste
    const char* data = in->data;
    
    // Ignorer les espaces en début
    while (*data && isspace(*data)) data++;
    
    // Lire le nom d'utilisateur jusqu'au premier espace
    int i = 0;
    while (*data && !isspace(*data) && i < MAX_LOGIN_LEN - 1) {
        recipient[i++] = *data++;
    }
    recipient[i] = '\0';
    
    // Ignorer les espaces entre le nom et le message
    while (*data && isspace(*data)) data++;
    
    // Le reste est le message
    strncpy(message, data, sizeof(message) - 1);
    message[sizeof(message) - 1] = '\0';
    
    printf("DEBUG MP: destinataire = '%s', message = '%s'\n", recipient, message);
    
    // Vérifications
    if (strlen(recipient) == 0 || strlen(message) == 0) {
        out->type = CMD_MP;
        strncpy(out->sender, "serveur", sizeof(out->sender) - 1);
        strncpy(out->data, "Usage: @mp <utilisateur> <message>", sizeof(out->data) - 1);
        return false;
    }
    
    // Vérifier que l'expéditeur est connecté
    User* sender = find_connected_user(in->sender);
    if (!sender) {
        out->type = CMD_MP;
        strncpy(out->sender, "serveur", sizeof(out->sender) - 1);
        strncpy(out->data, "Erreur: Vous devez être connecté pour envoyer des messages privés", 
                sizeof(out->data) - 1);
        return false;
    }
    
    // Vérifier que le destinataire existe et est connecté
    User* recv = find_connected_user(recipient);
    if (!recv) {
        out->type = CMD_MP;
        strncpy(out->sender, "serveur", sizeof(out->sender) - 1);
        snprintf(out->data, sizeof(out->data), 
                "Erreur: Utilisateur '%s' introuvable ou non connecté", recipient);
        return false;
    }

    // Envoyer le message privé via la nouvelle fonction IPC
    if (send_private_message(message_queue_id, sender->username, recipient, message) == -1) {
        out->type = CMD_MP;
        strncpy(out->sender, "serveur", sizeof(out->sender) - 1);
        strncpy(out->data, "Erreur: Impossible d'envoyer le message privé", sizeof(out->data) - 1);
        return false;
    }
    
    // Confirmation pour l'expéditeur
    out->type = CMD_MP;
    strncpy(out->sender, "serveur", sizeof(out->sender) - 1);
    snprintf(out->data, sizeof(out->data), 
            "Message privé envoyé à %s: %s", recipient, message);
    
    printf("Message privé: %s -> %s: %s\n", sender->username, recipient, message);
    
    return true;
}

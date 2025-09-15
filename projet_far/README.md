# Projet FAR - Application de Chat

## Fonctionnalités
- Authentification des utilisateurs (@connect, @register)
- Gestion des salons de discussion (@join, @leave, @create)
- Échange de messages (@msg)
- Transfert de fichiers (@upload, @download)
- Déconnexion (@exit)

## Commandes disponibles
- `@connect <login> <password>` - Se connecter
- `@register <login> <password>` - S'inscrire
- `@msg <message>` - Envoyer un message dans le salon actuel
- `@create <salon>` - Créer un nouveau salon
- `@join <salon>` - Rejoindre un salon existant
- `@leave` - Quitter le salon actuel
- `@upload <filename>` - Envoyer un fichier au serveur
- `@download <filename>` - Télécharger un fichier du serveur
- `@credits` - Afficher les informations sur les auteurs
- `@exit` - Se déconnecter
- `@help` - Afficher cette aide

## Utilisation
1. Lancez le serveur : `./serveur [port]`
2. Lancez le client : `./client <server_ip> <port>`
3. Utilisez les commandes ci-dessus pour interagir avec l'application

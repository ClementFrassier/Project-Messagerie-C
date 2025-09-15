# Dockerfile pour client de chat
FROM ubuntu:20.04

# Éviter les questions interactives lors de l'installation
ENV DEBIAN_FRONTEND=noninteractive

# Installer les outils de compilation
RUN apt-get update && \
    apt-get install -y gcc make libc6-dev && \
    apt-get clean && \
    rm -rf /var/lib/apt/lists/*

# Créer le répertoire de travail
WORKDIR /app

# Copier tous les fichiers source
COPY . .

# Compiler le projet
RUN make clean && make

# Commande par défaut (sera remplacée au runtime)
CMD ["./client", "172.17.0.1", "8080"]

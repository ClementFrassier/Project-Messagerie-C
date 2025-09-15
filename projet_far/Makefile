CC = gcc
CFLAGS = -Wall -Wextra -g

# Serveur - AJOUTER ipc_salon.o
SERVER_OBJS = serveur.o command.o file_manager.o utilisateur.o salon.o ipc_messages.o ipc_salon.o

# Client - Add file_manager.o to client objects
CLIENT_OBJS = client.o file_manager.o

# Targets
all: serveur client

# Serveur executable - AJOUTER -lrt pour les fonctions shm_*
serveur: $(SERVER_OBJS)
	$(CC) $(CFLAGS) -o serveur $(SERVER_OBJS) -lrt

# Client executable
client: $(CLIENT_OBJS)
	$(CC) $(CFLAGS) -o client $(CLIENT_OBJS)

# Compilation rules
serveur.o: serveur.c protocol.h file_manager.h utilisateur.h command.h salon.h ipc_salon.h
	$(CC) $(CFLAGS) -c serveur.c

client.o: client.c protocol.h file_manager.h
	$(CC) $(CFLAGS) -c client.c

command.o: command.c command.h protocol.h ipc_messages.h
	$(CC) $(CFLAGS) -c command.c

file_manager.o: file_manager.c file_manager.h protocol.h
	$(CC) $(CFLAGS) -c file_manager.c

utilisateur.o: utilisateur.c utilisateur.h protocol.h
	$(CC) $(CFLAGS) -c utilisateur.c

salon.o: salon.c salon.h protocol.h
	$(CC) $(CFLAGS) -c salon.c

# Compilation rule for ipc_messages.c
ipc_messages.o: ipc_messages.c ipc_messages.h
	$(CC) $(CFLAGS) -c ipc_messages.c

# NOUVEAU: Compilation rule for ipc_salon.c
ipc_salon.o: ipc_salon.c ipc_salon.h protocol.h salon.h
	$(CC) $(CFLAGS) -c ipc_salon.c

# Clean up
clean:
	rm -f *.o serveur client
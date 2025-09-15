#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <stdbool.h>
#include "file_manager.h"
#include "protocol.h"

#define BUFFER_SIZE 4096
#define MAX_FILE_SIZE (10 * 1024 * 1024)  // 10MB limit

// Debug function to trace file operations
void debug_log(const char* msg) {
    fprintf(stderr, "[FILE_DEBUG] %s\n", msg);
}

/* Send file content to a client */
void send_file_content(int connfd, const char *filename) {
    FILE *file = fopen(filename, "rb");
    if (file == NULL) {
        write(connfd, "Error opening file\n", 19);
        return;
    }

    char buffer[MAX_BUFFER];
    while (fgets(buffer, MAX_BUFFER, file) != NULL) {
        write(connfd, buffer, strlen(buffer));
    }  
    fclose(file);
}

/* Upload a file from a client to the server */
void upload_file(int connfd, const char *filename, char *file_data, size_t data_size) {
    FILE *file = fopen(filename, "wb");
    if (file == NULL) {
        write(connfd, "Error opening file\n", 19);
        return;
    }

    fwrite(file_data, sizeof(char), data_size, file);
    fclose(file);
    write(connfd, "File received successfully\n", 27);    
}

/* Download a file from the server to a client */
void download_file(int connfd, char *filename) {
    FILE *file = fopen(filename, "rb");
    if (file == NULL) {
        write(connfd, "Error opening file\n", 19);
        return;
    }

    fseek(file, 0, SEEK_END);
    size_t file_size = ftell(file);
    fseek(file, 0, SEEK_SET);

    char *buffer = malloc(file_size);
    if (!buffer) {
        write(connfd, "Memory allocation error\n", 24);
        fclose(file);
        return;
    }

    fread(buffer, sizeof(char), file_size, file);
    fclose(file);

    // Send file size to client
    write(connfd, &file_size, sizeof(file_size));
    // Send file content to client
    write(connfd, buffer, file_size);
    free(buffer);
}

bool receive_file(int sockfd, const char* filepath) {
    // Read file size
    long filesize;
    ssize_t n = read(sockfd, &filesize, sizeof(long));
    if (n <= 0) {
        fprintf(stderr, "Error receiving file size (%zd bytes read)\n", n);
        return false;
    }
    
    fprintf(stderr, "Debug: Receiving file of size %ld bytes\n", filesize);
    
    // Check file size limit
    if (filesize > MAX_FILE_SIZE || filesize <= 0) {
        fprintf(stderr, "Invalid file size: %ld\n", filesize);
        return false;
    }
    
    // Send acknowledgment
    char ack = 1;
    if (write(sockfd, &ack, 1) != 1) {
        perror("Failed to send acknowledgment");
        return false;
    }
    
    // Open file for writing
    FILE* file = fopen(filepath, "wb");
    if (!file) {
        perror("Failed to create file");
        return false;
    }
    
    // Receive file data in chunks
    char buffer[BUFFER_SIZE];
    long remaining = filesize;
    int retries = 0;
    const int MAX_RETRIES = 5;
    
    fprintf(stderr, "Starting file transfer...\n");
    
    while (remaining > 0 && retries < MAX_RETRIES) {
        size_t to_read = remaining > BUFFER_SIZE ? BUFFER_SIZE : remaining;
        ssize_t bytes_read = read(sockfd, buffer, to_read);
        
        if (bytes_read <= 0) {
            if (bytes_read == 0) {
                fprintf(stderr, "Connection closed by peer\n");
                retries++;
                usleep(100000); // Wait 100ms before retrying
                continue;
            }
            perror("Failed to read data");
            fclose(file);
            unlink(filepath);  // Delete partial file
            return false;
        }
        
        if (fwrite(buffer, 1, bytes_read, file) != bytes_read) {
            perror("Failed to write data to file");
            fclose(file);
            unlink(filepath);  // Delete partial file
            return false;
        }
        
        remaining -= bytes_read;
        retries = 0; // Reset retry counter on successful read
        
        // Progress indicator
        fprintf(stderr, "\rReceived: %ld/%ld bytes (%.1f%%)", 
                filesize - remaining, filesize, 
                100.0 * (filesize - remaining) / filesize);
    }
    
    fprintf(stderr, "\nFile transfer complete.\n");
    fclose(file);
    
    if (retries >= MAX_RETRIES) {
        fprintf(stderr, "Too many retries, download failed\n");
        unlink(filepath);
        return false;
    }
    
    return true;
}

bool send_file(int sockfd, const char* filepath) {
    debug_log("Starting send_file");
    
    FILE* file = fopen(filepath, "rb");
    if (!file) {
        perror("Erreur lors de l'ouverture du fichier");
        return false;
    }
    
    // Get file size
    fseek(file, 0, SEEK_END);
    long filesize = ftell(file);
    rewind(file);
    
    char debug_msg[100];
    snprintf(debug_msg, sizeof(debug_msg), "Sending file size: %ld bytes", filesize);
    debug_log(debug_msg);
    
    if (filesize > MAX_FILE_SIZE) {
        fclose(file);
        debug_log("File too large");
        return false;
    }
    
    // Send file size first
    if (write(sockfd, &filesize, sizeof(long)) < 0) {
        perror("Erreur lors de l'envoi de la taille du fichier");
        fclose(file);
        return false;
    }
    
    // Wait for acknowledgment
    char ack;
    if (read(sockfd, &ack, 1) <= 0) {
        perror("Client a fermé la connexion");
        fclose(file);
        return false;
    }
    
    debug_log("Got acknowledgment, sending file data");
    
    // Send file data
    char buffer[BUFFER_SIZE];
    size_t bytes_read;
    long total_sent = 0;
    
    while ((bytes_read = fread(buffer, 1, BUFFER_SIZE, file)) > 0) {
        ssize_t sent = write(sockfd, buffer, bytes_read);
        if (sent != bytes_read) {
            snprintf(debug_msg, sizeof(debug_msg), 
                    "Error: sent %zd bytes instead of %zu", sent, bytes_read);
            debug_log(debug_msg);
            fclose(file);
            return false;
        }
        total_sent += bytes_read;
        
        if (total_sent % (BUFFER_SIZE * 10) == 0) {
            snprintf(debug_msg, sizeof(debug_msg), "Progress: %ld/%ld bytes", total_sent, filesize);
            debug_log(debug_msg);
        }
    }
    
    fclose(file);
    debug_log("File sent successfully");
    return true;
}

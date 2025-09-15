#ifndef FILE_MANAGER_H
#define FILE_MANAGER_H

#include <stdbool.h>
#include <stddef.h>
#include "protocol.h"

/* Send file content to a client */
void send_file_content(int connfd, const char *filename);

/* Upload a file from a client to the server */
void upload_file(int connfd, const char *filename, char *file_data, size_t data_size);

/* Download a file from the server to a client */
void download_file(int connfd, char *filename);

/* Function to send a file over a socket */
bool send_file(int sockfd, const char* filepath);

/* Function to receive a file from a socket */
bool receive_file(int sockfd, const char* filepath);

#endif 


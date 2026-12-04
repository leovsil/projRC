#ifndef FUNCTIONS_H
#define FUNCTIONS_H

// BIBLIOTECAS
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <sys/time.h>
#include <errno.h>
#include <signal.h>

// CONSTANTES
#define MAXSIZE 2048      
#define UID_SIZE 6
#define PASSWORD_SIZE 8
#define PEERPORT 65535
#define FILENAMESIZE 24
#define FSIZE_MIN 0
#define FSIZE_MAX 10000000
#define LABELSIZE 20
#define LABEL_MIN 1
#define VERSIONS_MAXSIZE 1000000

// USER STRUCTURE
typedef struct { 
    int logged_in;
    char uid[UID_SIZE + 1];
    char password[PASSWORD_SIZE + 1];
    int peerport;
} User;

extern volatile sig_atomic_t ctrl_c;

// VALIDAÇÕES
int valid_uid(const char *uid);
int valid_password(const char *password);
int valid_peerport(int peerport);
int valid_filename(char *filename);
int valid_publish(char *filename, int Fsize, char *label);
int valid_input(char *uid, char *password);

// FUNÇÕES AUXILIARES
void clear_user(User *user);
int open_file(char *filename);
void set_timeout(int fd, int secs);
void print_list(char *response);
void print_versions(char *response);

// COMUNICAÇÃO ENTRE PEERS
int select_peer(char *response, char *peer_uid, User *user);
int send_get(int fd_get, char *filename);
int receive_file(int fd_get, char *filename);
int send_response(int fd_client, char *message, int size);
void peer_request(int fd_client);
int connect_peer(char *peer_ip, int peer_tcpport);

// COMUNICAÇÃO COM O DS
void convert_ds(char *command, User *user, char *ds_command,char *filename, int Fsize, char *label, char *peer_uid);
int ds_communication(int fd, char *message, char *response, struct addrinfo *res);
int ds_tcp_communication(char *message, char *response, struct addrinfo *res_tcp, int capacity);
void ds_reply(char *response, User *user, char *peer_ip, int *peer_tcpport);

// SIGNALS
void handle_sigint(int sig);

#endif
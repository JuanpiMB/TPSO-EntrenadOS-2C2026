#include "conexiones.h"
 
int crearConexionCliente(char* ip, char* puerto) {
    struct addrinfo hints;
    struct addrinfo *server_info;
 
    memset(&hints, 0, sizeof(hints));
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
 
    getaddrinfo(ip, puerto, &hints, &server_info);
    int socket_cliente = 0;
    socket_cliente = socket(server_info->ai_family, server_info->ai_socktype, server_info->ai_protocol);
 
    connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen);
 
    freeaddrinfo(server_info);
    return socket_cliente;
}
 
int crearConexionServidor(char* puerto) {
    int socket_servidor;
    struct addrinfo hints, *servinfo;
 
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;
 
    getaddrinfo(NULL, puerto, &hints, &servinfo);
 
    socket_servidor = socket(servinfo->ai_family, servinfo->ai_socktype, servinfo->ai_protocol);
 
    setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEADDR, &(int){1}, sizeof(int));
    bind(socket_servidor, servinfo->ai_addr, servinfo->ai_addrlen);
    listen(socket_servidor, SOMAXCONN);
 
    freeaddrinfo(servinfo);
    return socket_servidor;
}
 
int esperarCliente(int socket_servidor) {
    int socket_cliente;
    socket_cliente = accept(socket_servidor, NULL, NULL);
    return socket_cliente;
}
 
void liberar_conexion(int socket_cliente) {
    close(socket_cliente);
}
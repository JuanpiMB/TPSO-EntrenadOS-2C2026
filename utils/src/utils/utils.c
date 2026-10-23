/*

// ----- Utils TP 1C2026 - Juanpi y Coni -----

#include <utils/utils.h>

// Funciones de conexión

int iniciar_servidor(t_log* logger, char* puerto) {
    int socket_servidor;
    struct addrinfo hints, *servinfo;
    int resultado;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    resultado = getaddrinfo(NULL, puerto, &hints, &servinfo);
    if (resultado != 0) {
        log_error(logger, "Error al obtener la dirección del servidor: %s", gai_strerror(resultado));
        return -1;
    }

    socket_servidor = socket(servinfo->ai_family, servinfo->ai_socktype, servinfo->ai_protocol);
    if (socket_servidor == -1) {
        log_error(logger, "Error al crear el socket del servidor");
        freeaddrinfo(servinfo);
        return -1;
    }

    int activo = 1;
    if (setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEADDR, &activo, sizeof(activo)) == -1) {
        log_error(logger, "Error al configurar el socket del servidor");
        close(socket_servidor);
        freeaddrinfo(servinfo);
        return -1;
    }

    if (bind(socket_servidor, servinfo->ai_addr, servinfo->ai_addrlen) == -1) {
        log_error(logger, "Error al hacer bind del socket del servidor");
        close(socket_servidor);
        freeaddrinfo(servinfo);
        return -1;
    }

    if (listen(socket_servidor, SOMAXCONN) != 0) {
        log_error(logger, "Fallo el listen del socket_servidor");
        close(socket_servidor);
        freeaddrinfo(servinfo);
        return -1;
    }

    freeaddrinfo(servinfo);
    log_debug(logger, "Servidor iniciado en el puerto %s", puerto);

    return socket_servidor;
}

int crear_conexion(char* ip, char* puerto, t_log* logger) {
    int socket_cliente;
    struct addrinfo hints, *servinfo;
    int resultado;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    resultado = getaddrinfo(ip, puerto, &hints, &servinfo);
    if (resultado != 0) {
        log_error(logger, "Error al obtener la dirección del servidor: %s", gai_strerror(resultado));
        return -1;
    }

    socket_cliente = socket(servinfo->ai_family, servinfo->ai_socktype, servinfo->ai_protocol);
    if (socket_cliente == -1) {
        log_error(logger, "Error al crear el socket del cliente");
        freeaddrinfo(servinfo);
        return -1;
    }

    if (connect(socket_cliente, servinfo->ai_addr, servinfo->ai_addrlen) == -1) {
        log_error(logger, "Error al conectar con el servidor");
        close(socket_cliente);
        freeaddrinfo(servinfo);
        return -1;
    }

    freeaddrinfo(servinfo);
    log_debug(logger, "Conexión establecida con el servidor %s:%s", ip, puerto);

    return socket_cliente;
}

void liberar_conexion(int socket_cliente) {
    log_debug(NULL, "Cerrando la conexión del socket %d", socket_cliente);
    close(socket_cliente);
}

void liberar_servidor(int socket_servidor) {
    log_debug(NULL, "Cerrando el socket del servidor %d", socket_servidor);
    close(socket_servidor);
}

int esperar_cliente(int socket_servidor, t_log* logger) {
    int socket_cliente = accept(socket_servidor, NULL, NULL);
    if (socket_cliente == -1) {
        log_error(logger, "Error al aceptar la conexión entrante");
        return -1;
    }

    return socket_cliente;
}

// Funciones de envío y recepción

uint8_t* serializar_paquete(const Paquete* paquete, size_t* tamano_buffer, t_log* logger) {
    *tamano_buffer = 0;
    for (size_t i = 0; i < paquete->num_campos; i++) {
        *tamano_buffer += sizeof(paquete->campos[i].tipo) + sizeof(paquete->campos[i].tamano) + paquete->campos[i].tamano;
    }
    uint8_t *buffer = malloc(*tamano_buffer);
    size_t offset = 0;
    for (size_t i = 0; i < paquete->num_campos; i++) {
        CampoDato campo = paquete->campos[i];
        // Primero serializamos el tipo de datos como un entero
        memcpy(buffer + offset, &(campo.tipo), sizeof(campo.tipo));
        offset += sizeof(campo.tipo);
        
        switch (campo.tipo) {
            case CHAR_PTR: {
                // Para CHAR_PTR, primero serializamos la longitud de la cadena
                size_t len = strlen((char*)campo.dato) + 1;  // +1 para incluir el null terminator
                memcpy(buffer + offset, &len, sizeof(len));
                offset += sizeof(len);
                // Luego serializamos la cadena misma
                memcpy(buffer + offset, campo.dato, len);
                offset += len;
                break;
            }
            case UINT32:
                memcpy(buffer + offset, campo.dato, sizeof(uint32_t));
                offset += sizeof(uint32_t);
                break;
            case UINT8:
                memcpy(buffer + offset, campo.dato, sizeof(uint8_t));
                offset += sizeof(uint8_t);
                break;
            case INT:
                memcpy(buffer + offset, campo.dato, sizeof(int));
                offset += sizeof(int);
                break;
            case RAW_BUFFER:
                size_t len = campo.tamano;
                memcpy(buffer + offset, &len, sizeof(len));
                offset += sizeof(len);
                memcpy(buffer + offset, campo.dato, len);
                offset += len;
                break;
            default:
                log_error(logger, "serializar_paquete: tipo de dato desconocido (%d), campo omitido", campo.tipo);
                break;
        }
    }
    *tamano_buffer = offset;
    return buffer;  // Retornamos el buffer serializado
}

void deserializar_paquete(const uint8_t* buffer, size_t tamano_buffer, Paquete* paquete) {
    size_t offset = 0;
    size_t num_campos = 0;

    // --- PASO 1: Contar campos (con validación de límites) ---
    while (offset < tamano_buffer) {
        // Validar que podemos leer el tipo
        if (offset + sizeof(TipoDato) > tamano_buffer) break;

        TipoDato tipo;
        memcpy(&tipo, buffer + offset, sizeof(tipo));
        offset += sizeof(tipo);
        
        switch (tipo) {
            case CHAR_PTR:
                // Validar que podemos leer el tamaño del string
                if (offset + sizeof(size_t) > tamano_buffer) break;
                
                size_t len;
                memcpy(&len, buffer + offset, sizeof(len));
                offset += sizeof(len);

                // Validar que el string entero cabe en el buffer
                if (offset + len > tamano_buffer) break;

                offset += len; 
                break;
            case UINT32:
                if (offset + sizeof(uint32_t) > tamano_buffer) break;
                offset += sizeof(uint32_t);
                break;
            case UINT8:
                if (offset + sizeof(uint8_t) > tamano_buffer) break;
                offset += sizeof(uint8_t);
                break;
            case INT:
                if (offset + sizeof(int) > tamano_buffer) break;
                offset += sizeof(int);
                break;
            case RAW_BUFFER:
                if (offset + sizeof(size_t) > tamano_buffer) break;
                size_t raw_len;
                memcpy(&raw_len, buffer + offset, sizeof(raw_len));
                offset += sizeof(raw_len);
                if (offset + raw_len > tamano_buffer) break;
                offset += raw_len;
                break;
            default:
                // Si el tipo es desconocido, no sabemos cuánto avanzar. 
                // Abortamos para evitar leer basura.
                offset = tamano_buffer + 1; // Forzar salida
                break;
        }
        // Si el offset se pasó o hubo error, dejamos de contar
        if (offset > tamano_buffer) break;
        
        num_campos++;
    }

    // Reservamos memoria para los campos encontrados
    paquete->campos = (CampoDato*)malloc(num_campos * sizeof(CampoDato));
    paquete->num_campos = num_campos;

    // --- PASO 2: Extraer datos (con validación de límites nuevamente) ---
    offset = 0;
    for (size_t i = 0; i < num_campos; i++) {
        CampoDato campo = {0}; // Tu inicialización correcta

        // Validar lectura de tipo
        if (offset + sizeof(campo.tipo) > tamano_buffer) break;

        memcpy(&campo.tipo, buffer + offset, sizeof(campo.tipo));
        offset += sizeof(campo.tipo);

        switch (campo.tipo) {
            case CHAR_PTR:
                if (offset + sizeof(size_t) > tamano_buffer) break;

                size_t len;
                memcpy(&len, buffer + offset, sizeof(len));
                offset += sizeof(len);

                if (offset + len > tamano_buffer) break;

                campo.dato = malloc(len);
                if (campo.dato) {
                    memcpy(campo.dato, buffer + offset, len);
                }
                offset += len;
                campo.tamano = len;
                break;

            case UINT32:
                if (offset + sizeof(uint32_t) > tamano_buffer) break;
                
                campo.dato = malloc(sizeof(uint32_t));
                memcpy(campo.dato, buffer + offset, sizeof(uint32_t));
                offset += sizeof(uint32_t);
                campo.tamano = sizeof(uint32_t);
                break;
            
            case UINT8:
                if (offset + sizeof(uint8_t) > tamano_buffer) break;
                
                campo.dato = malloc(sizeof(uint8_t));
                memcpy(campo.dato, buffer + offset, sizeof(uint8_t));
                offset += sizeof(uint8_t);
                campo.tamano = sizeof(uint8_t);
                break;

            case INT:
                if (offset + sizeof(int) > tamano_buffer) break;

                campo.dato = malloc(sizeof(int));
                memcpy(campo.dato, buffer + offset, sizeof(int));
                offset += sizeof(int);
                campo.tamano = sizeof(int);
                break;
            
            case RAW_BUFFER:
                if (offset + sizeof(size_t) > tamano_buffer) break;
                size_t raw_len;
                memcpy(&raw_len, buffer + offset, sizeof(raw_len));
                offset += sizeof(raw_len);
                if (offset + raw_len > tamano_buffer) break;
                campo.dato = malloc(raw_len);
                if (campo.dato) {
                    memcpy(campo.dato, buffer + offset, raw_len);
                }
                offset += raw_len;
                campo.tamano = raw_len;
                break;
            default:
                campo.dato = NULL;
                campo.tamano = 0;
                break;
        }
        paquete->campos[i] = campo;
    }
}

void enviar_datos(int socket_fd, uint8_t* buffer, size_t tamano_buffer) {
    size_t bytes_enviados = 0;
    while (bytes_enviados < tamano_buffer) {
        ssize_t result = send(socket_fd, buffer + bytes_enviados, tamano_buffer - bytes_enviados, 0);
        if (result == -1) {
            // Manejar error
            perror("send");
            break;
        }
        bytes_enviados += result;
    }
}

ssize_t recibir_paquete(int socket, uint8_t* buf, size_t len){
    size_t total_leido = 0;
    while (len > total_leido){
        ssize_t lectura = recv(socket, buf + total_leido, len - total_leido, 0);
        if (lectura <= 0) return lectura; //error en la lectura
        total_leido += lectura;
    }
    return total_leido;
}

Paquete* recibir_datos(int sockfd, t_log * logger) {
    uint32_t tam_buffer;
    ssize_t lectura = recibir_paquete(sockfd, (uint8_t*)&tam_buffer, sizeof(tam_buffer));//lectura del tamaño del paquete
    if (lectura <= 0) {
        if (lectura == 0) log_warning(logger, "No llegaron datos sobre el tamaño del paquete");
        if (lectura < 0) log_error(logger, "Error al recibir datos sobre el tamaño del paquete");
        return NULL;
    }

    uint8_t* buffer = malloc(tam_buffer);
    lectura = recibir_paquete(sockfd, buffer, tam_buffer);
    if (lectura <= 0) {
        if (lectura == 0) log_warning(logger, "No llegaron datos del paquete");
        if (lectura < 0) log_error(logger, "Error al recibir datos del paquete");
        free(buffer);
        return NULL;
    }

    Paquete* paquete = malloc(sizeof(Paquete));
    deserializar_paquete(buffer, tam_buffer, paquete);
    free(buffer);
    return paquete;
}

Paquete* crear_paquete(t_list* datos, t_list* tipos) {
    Paquete* paquete = malloc(sizeof(Paquete));
    paquete->campos = malloc(list_size(datos) * sizeof(CampoDato));
    paquete->num_campos = list_size(datos);
    for (size_t i = 0; i < paquete->num_campos; ++i) {
        TipoDato tipo = *(TipoDato*)list_get(tipos, i);
        paquete->campos[i].tipo = tipo;
        
        switch (tipo) {
        case CHAR_PTR: {
            char* src = list_get(datos, i);
            size_t len = strlen(src) + 1;
            paquete->campos[i].dato = malloc(len);
            memcpy(paquete->campos[i].dato, src, len);
            paquete->campos[i].tamano = len;
            break;
        }
        case INT: {
            paquete->campos[i].tamano = sizeof(int);
            paquete->campos[i].dato = malloc(sizeof(int));
            memcpy(paquete->campos[i].dato, list_get(datos, i), sizeof(int));
            break;
        }
        case UINT32: {
            paquete->campos[i].tamano = sizeof(uint32_t);
            paquete->campos[i].dato = malloc(sizeof(uint32_t));
            memcpy(paquete->campos[i].dato, list_get(datos, i), sizeof(uint32_t));
            break;
        }
        case UINT8: {
            paquete->campos[i].tamano = sizeof(uint8_t);
            paquete->campos[i].dato = malloc(sizeof(uint8_t));
            memcpy(paquete->campos[i].dato, list_get(datos, i), sizeof(uint8_t));
            break;
        }
        case RAW_BUFFER: {
            t_raw_buffer* raw = (t_raw_buffer*) list_get(datos, i);
            paquete->campos[i].tamano = raw->tam;
            paquete->campos[i].dato = malloc(raw->tam);
            memcpy(paquete->campos[i].dato, raw->buffer, raw->tam);
            break;
        }
        }
    }
    return paquete;
}

bool enviar_paquete(int socket, t_log* logger, t_list* datos, t_list* tipos) {
    Paquete* paquete = crear_paquete(datos, tipos);
    if (paquete == NULL) {
        log_error(logger, "Error al crear el paquete");
        return false;
    }

    size_t tamano_buffer = 0;
    uint8_t* buffer = serializar_paquete(paquete, &tamano_buffer, logger);
    if (buffer == NULL) {
        log_error(logger, "Error al serializar el paquete");
        eliminar_paquete(paquete);
        return false;
    }
    uint32_t tam = (uint32_t)tamano_buffer;//guarda el valor del tamaño del buffer en un int de 4 bytes siempre
    enviar_datos(socket, (uint8_t*)&tam, sizeof(tam));//envia el tamaño del buffer
    enviar_datos(socket, buffer, tamano_buffer);
    free(buffer);
    eliminar_paquete(paquete);
    return true;
}

void eliminar_paquete(Paquete* paquete) {
    if (paquete == NULL) return;
    for (size_t i = 0; i < paquete->num_campos; i++) {
        free(paquete->campos[i].dato);
    }
    free(paquete->campos);
    free(paquete);
}

void enviar_identificacion_modulo(int socket, TipoConexion tipo, t_log* logger, void* dato_adicional) {
    t_list* datos = list_create();
    t_list* tipos = list_create();

    TipoDato tipo_conexion = INT;
    list_add(datos, &tipo);
    list_add(tipos, &tipo_conexion);

    if (dato_adicional != NULL) {
        switch (tipo) {
            case NUEVA_CPU: {
                int* id_cpu = (int*)dato_adicional;
                list_add(datos, id_cpu);
                TipoDato tipo_id = INT;
                list_add(tipos, &tipo_id);
                break;
            }
            case NUEVA_IO:
                int* tipo_io = (int*)dato_adicional;
                list_add(datos, tipo_io);
                TipoDato tipo_tipo_io = INT;
                list_add(tipos, &tipo_tipo_io);
            default:
                break;
        }
    }

    bool enviado = enviar_paquete(socket, logger, datos, tipos);
    if (!enviado) {
        log_error(logger, "Error al enviar la identificación del módulo");
    } else {
        log_info(logger, "Identificación del módulo enviada correctamente");
    }
}

*/
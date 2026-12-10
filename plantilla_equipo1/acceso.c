/* Archivo: main/main.c */
/* Equipo 1 Julio Acosta Fierro, Jovany Othoniel Islas Barriga, Sergio Alexander Martinez Cordova*/
/* Mision 18: altas en vivo por 10 s con tarjeta admin, InvitadoN con sprintf/strcpy, agregarUsuario(&n), fin_modo_registro_ms en struct Cerradura y procesarTarjeta. */

#include <stdio.h>                  /* Permite usar printf(), sprintf(), snprintf(), fflush(stdout), strcmp() y strlen(). */
#include <string.h>                 /* Habilita strcpy(), strcmp(), strlen() y memset() para cadenas y estructuras. */
#include "driver/gpio.h"            /* Controla pines digitales (GPIO) para LEDs, boton y RST del RC522. */
#include "driver/ledc.h"            /* Controla el modulo PWM (LEDC) para mover el servomotor. */
#include "driver/spi_master.h"      /* Controla el bus SPI maestro para comunicarse con el lector RC522. */
#include "esp_timer.h"              /* Permite leer el tiempo transcurrido en us y ms desde el arranque. */
#include "freertos/FreeRTOS.h"      /* Definiciones base del sistema operativo FreeRTOS. */
#include "freertos/task.h"          /* Permite usar vTaskDelay() y pdMS_TO_TICKS() para pausas en ms. */

#define PIN_LED_VERDE GPIO_NUM_26   /* Pin GPIO del LED verde (indica puerta ABIERTA). */
#define PIN_LED_ROJO  GPIO_NUM_27   /* Pin GPIO del LED rojo (indica puerta CERRADA / fallo / alarma / bloqueo). */
#define PIN_SERVO     GPIO_NUM_13   /* Pin GPIO de senal PWM para el servomotor (evita conflicto con SCK=18). */
#define PIN_BOTON     GPIO_NUM_4    /* Pin GPIO del boton (activo en nivel alto: 1 = presionado, 0 = suelto). */

#define PIN_RC522_SCK  GPIO_NUM_18  /* Pin SPI SCK conectado al lector RC522. */
#define PIN_RC522_MOSI GPIO_NUM_23  /* Pin SPI MOSI conectado al lector RC522. */
#define PIN_RC522_MISO GPIO_NUM_19  /* Pin SPI MISO conectado al lector RC522. */
#define PIN_RC522_CS   GPIO_NUM_5   /* Pin SPI CS/SDA conectado al lector RC522. */
#define PIN_RC522_RST  GPIO_NUM_22  /* Pin RST conectado al lector RC522. */

/* Registros internos del controlador MFRC522 */
#define MFRC522_REG_COMMAND      0x01 /* Registro de comando del RC522. */
#define MFRC522_REG_COM_IEN      0x02 /* Registro de habilitacion de interrupciones. */
#define MFRC522_REG_COM_IRQ      0x04 /* Registro de banderas de interrupcion. */
#define MFRC522_REG_FIFO_DATA    0x09 /* Registro de entrada/salida del buffer FIFO. */
#define MFRC522_REG_FIFO_LEVEL   0x0A /* Registro con la cantidad de bytes en el FIFO. */
#define MFRC522_REG_CONTROL      0x0C /* Registro de control (incluye limpieza de FIFO). */
#define MFRC522_REG_BIT_FRAMING  0x0D /* Registro de ajuste de bits para tramas RF. */
#define MFRC522_REG_MODE         0x11 /* Registro de modo de transmisor/receptor. */
#define MFRC522_REG_TX_CONTROL   0x14 /* Registro de control de antenas TX1/TX2. */
#define MFRC522_REG_TX_AUTO      0x15 /* Registro para forzar modulacion 100% ASK. */
#define MFRC522_REG_T_MODE       0x2A /* Registro de configuracion del temporizador interno. */
#define MFRC522_REG_T_PRESCALER  0x2B /* Registro de preescalador del temporizador interno. */
#define MFRC522_REG_T_RELOAD_HI  0x2C /* Byte alto de recarga del temporizador. */
#define MFRC522_REG_T_RELOAD_LO  0x2D /* Byte bajo de recarga del temporizador. */
#define MFRC522_REG_VERSION      0x37 /* Registro de version del chip MFRC522 (tipicamente 0x91 o 0x92). */

/* Comandos y codigos PICC (tarjetas MIFARE) del RC522 */
#define MFRC522_CMD_IDLE         0x00 /* Cancela el comando actual. */
#define MFRC522_CMD_TRANSCEIVE   0x0C /* Transmite datos por antena y recibe respuesta. */
#define MFRC522_CMD_SOFT_RESET   0x0F /* Reinicia internamente el chip RC522. */
#define PICC_CMD_REQA            0x26 /* Solicita tarjetas en campo RF que no estan en HALT. */
#define PICC_CMD_ANTICOLL_CL1    0x93 /* Comando de anticolision nivel 1 para leer UID. */

#define CLAVE_PULSOS           3        /* Cantidad de pulsaciones requeridas para abrir la cerradura. */
#define PULSOS_BITACORA        5        /* Cantidad de pulsaciones que muestra la bitacora en vez de contar fallo. */
#define MAX_BITACORA           10       /* Capacidad maxima de la bitacora circular (indices 0 a 9). */
#define MAX_USUARIOS           8        /* Capacidad maxima de usuarios registrados en el sistema. */
#define TAM_UID                15       /* Tamano maximo de cadena UID (incluyendo caracter nulo '\0'). */
#define TAM_NOMBRE             24       /* Tamano maximo de cadena para el nombre del usuario. */
#define TAM_FECHA              12       /* Tamano maximo de cadena para fecha de alta (YYYY-MM-DD). */
#define VENTANA_CLAVE_MS       3000     /* Duracion en ms de la ventana para completar la clave (3 segundos). */
#define VENTANA_REGISTRO_MS    10000    /* Duracion en ms del modo registro tras pasar tarjeta admin (10 segundos). */
#define SEGUNDOS_ABIERTA       3        /* Segundos que permanece abierta la puerta antes de cerrar. */
#define SEGUNDOS_BLOQUEO       10       /* Segundos de bloqueo temporal. */
#define RONDAS_ALARMA          3        /* Rondas de alarma de 3 destellos rapidos antes del bloqueo. */
#define DESTELLOS_RONDA        3        /* Destellos rapidos por ronda de alarma. */
#define PAUSA_ALARMA_MS        80       /* Duracion en ms de cada encendido/apagado de alarma rapida. */

#define PASO_GRADOS            10       /* Incremento/decremento escalonado del servo en cada paso (10 grados). */
#define PAUSA_ABRIR_MS         40       /* Pausa por paso al abrir (0 -> 90 deg). */
#define PAUSA_CERRAR_MS        90       /* Pausa por paso al cerrar (90 -> 0 deg), mas lenta que al abrir. */

/* ============================================================================
 * ESTRUCTURAS DE DATOS (MISION 15 / MISION 16 / MISION 17 / MISION 18)
 * ============================================================================ */

/* Estructura que agrupa los datos de cada usuario autorizado de la cerradura. */
struct Usuario {                    /* Inicio de definicion de struct Usuario. */
    char uid[TAM_UID];              /* Identificador unico de tarjeta NFC en mayusculas. */
    char nombre[TAM_NOMBRE];        /* Nombre visible del usuario para saludar y mostrar en bitacora. */
    int accesos;                    /* Numero acumulado de accesos exitosos de este usuario. */
    int es_admin;                   /* Indica si el usuario es administrador (1 = si, 0 = no). */
    char fecha_alta[TAM_FECHA];     /* Fecha de alta del usuario (ej. "2026-12-08"). */
};                                  /* Fin de struct Usuario (lleva punto y coma obligatorio). */

/* Estructura que agrupa los datos de cada evento registrado en la bitacora. */
struct Registro {                   /* Inicio de definicion de struct Registro. */
    long hora_ms;                   /* Marca de tiempo en milisegundos al ocurrir el evento. */
    char uid[TAM_UID];              /* UID de tarjeta usado o etiqueta de origen ("BOTON"). */
    int resultado;                  /* Resultado del intento: 1 = EXITO, 0 = FALLO. */
};                                  /* Fin de struct Registro (lleva punto y coma obligatorio). */

/* Estructura que concentra el estado global de la cerradura y el modo registro en un solo lugar. */
struct Cerradura {                  /* Inicio de definicion de struct Cerradura. */
    int fallidos;                   /* Fallos consecutivos actuales (se reinicia al abrir o tras bloquear). */
    int bloqueos;                   /* Cantidad total de bloqueos temporales activados. */
    int aperturas;                  /* Cantidad total de aperturas exitosas realizadas. */
    char ultimo_uid_fallido[TAM_UID]; /* UID del ultimo intento fallido. */
    long fin_modo_registro_ms;      /* Hora en ms hasta la que permanece activo el modo registro (0 = inactivo). */
};                                  /* Fin de struct Cerradura (lleva punto y coma obligatorio). */

/* ============================================================================
 * PROTOTIPOS DE FUNCIONES (ANTES DE app_main)
 * ============================================================================ */
static void mostrarLetreroInicial(struct Cerradura *c, struct Usuario usuarios[], int totalUsuarios); /* Prototipo: inicializa hardware, muestra %p y lista usuarios. */
static void aMayusculas(char cadena[]);                /* Prototipo: convierte letras minusculas a mayusculas usando 'a' - 'A'. */
static int leer_tarjeta(char uid[], int tamMax);       /* Prototipo: lee UID de tarjeta RC522 en mayusculas; devuelve 1 si hay o 0 si no. */
static int buscarUsuario(const char uid[], struct Usuario usuarios[], int totalUsuarios); /* Prototipo: devuelve indice en usuarios[] o -1. */
static int agregarUsuario(struct Usuario lista[], int *n, const char uid[], const char nombre[]); /* Prototipo: agrega usuario usando strcpy y aumenta *n. */
static void procesarTarjeta(const char uidLeido[], long horaMs, struct Cerradura *c, struct Usuario usuarios[], int *totalUsuarios, struct Registro bitacora[], int *totalIntentos); /* Prototipo: concentra logica de tarjeta, modo registro y fallo/bloqueo. */
static void mostrarUsuario(struct Usuario u);          /* Prototipo: recibe un struct Usuario (por copia) y muestra sus datos. */
static void mostrarUsuarios(struct Usuario usuarios[], int totalUsuarios); /* Prototipo: recorre y muestra todos los usuarios activos. */
static void mostrarUsuarioMasAccesos(struct Usuario usuarios[], int totalUsuarios); /* Prototipo: muestra usuario con mas accesos. */
static int esperarTarjetaOBoton(char uid[], int tamMax); /* Prototipo: revisa si hay tarjeta; si no, espera y lee el boton. */
static int contarPulsos(int ventanaMs);                /* Prototipo: cuenta pulsos en ventanaMs y devuelve el total. */
static void registrarEvento(struct Registro bitacora[], int totalIntentos, long horaMs, const char uid[], int resultado); /* Prototipo: guarda struct Registro en bitacora[totalIntentos % 10]. */
static void mostrarEstadoCerradura(const struct Cerradura *c); /* Prototipo: imprime direccion %p, fallidos, bloqueos, aperturas, ultimo UID fallido y modo registro. */
static void mostrarBitacora(struct Registro bitacora[], int totalIntentos, const struct Cerradura *c, struct Usuario usuarios[], int totalUsuarios); /* Prototipo: muestra estado de cerradura, bitacora con nombres y total de aperturas. */
static void registrarApertura(struct Cerradura *c, struct Usuario *u); /* Prototipo: suma acceso al usuario y apertura a la cerradura; saluda y abre/cierra. */
static void registrarFallo(struct Cerradura *c, const char uidFallo[]); /* Prototipo: guarda ultimo UID fallido, suma fallo y bloquea al tercero. */
static void bloquear(struct Cerradura *c, int segundosBloqueo, int rondasAlarma); /* Prototipo: suma bloqueo a *c, da rondasAlarma de 3 destellos y cuenta regresiva. */
static void imprimirHora(long ms);                     /* Prototipo: imprime ms en formato [hh:mm:ss]. */

static int pulsoDesdeAngulo(int angulo);               /* Prototipo: UNICA formula de grados (0..180) a us (500..2500). */
static void moverMotor(int angulo);                    /* Prototipo: usa pulsoDesdeAngulo(angulo) para mover el servo. */
static void parpadearRojo(int veces, int ms);          /* Prototipo: parpadea el LED rojo "veces" con duracion "ms". */
static void parpadearVerde(int veces, int ms);         /* Prototipo: parpadea el LED verde "veces" con duracion "ms". */

static void esperar_ms(int ms);                        /* Prototipo auxiliar: pausa la tarea ms milisegundos. */
static long tiempo_ms(void);                           /* Prototipo auxiliar: devuelve milisegundos desde el encendido. */
static void iniciar_leds(void);                        /* Prototipo auxiliar: configura pines de LEDs (verde=26, rojo=27). */
static void iniciar_boton(void);                       /* Prototipo auxiliar: configura pin de boton (GPIO 4) con pull-down. */
static int leer_boton(void);                           /* Prototipo auxiliar: lee boton (1 presionado, 0 suelto). */
static void iniciar_servo(void);                       /* Prototipo auxiliar: configura canal PWM a 50 Hz. */
static void iniciar_rc522(void);                       /* Prototipo auxiliar: inicializa bus SPI y lector RC522. */
static void rc522_escribir_reg(uint8_t reg, uint8_t val); /* Prototipo auxiliar: escribe byte en registro del RC522. */
static uint8_t rc522_leer_reg(uint8_t reg);            /* Prototipo auxiliar: lee byte de registro del RC522. */
static int rc522_transceive(const uint8_t send_data[], int send_len, uint8_t back_data[], int *back_len_bytes, int tx_last_bits); /* Prototipo auxiliar: intercambia trama RF. */
static void barridoAbrirSuaveConBarra(void);           /* Prototipo auxiliar: barre 0->90 deg con barra de '#' y %. */
static void barridoCerrarSuave(void);                   /* Prototipo auxiliar: barre 90->0 deg mas lento. */

/* Manejador SPI y estado de inicializacion del lector RC522. */
static spi_device_handle_t g_rc522_spi = NULL; /* Manejador del dispositivo SPI del lector RC522. */
static int g_rc522_listo = 0;       /* Indica si el lector RC522 se inicializo correctamente (1 = si, 0 = no). */

/* ============================================================================
 * FUNCION PRINCIPAL (SE LEE COMO UN INDICE)
 * ============================================================================ */
void app_main(void)                 /* Punto de entrada principal en ESP-IDF. */
{
    /* --- Declaracion de variables y estructuras al inicio de app_main (regla C89) --- */
    char uid[TAM_UID];              /* Cadena para guardar el UID leido de la tarjeta NFC. */

    struct Cerradura cerradura = { 0, 0, 0, "NINGUNO", 0L }; /* Estado centralizado de la cerradura incluyendo fin_modo_registro_ms. */

    struct Usuario usuarios[MAX_USUARIOS] = { /* Arreglo de usuarios registrados con capacidad MAX_USUARIOS. */
        { "73A653F6", "Llop", 0, 1, "2026-12-08" }, /* Usuario principal autorizado con tarjeta 73A653F6 (admin). */
        { "8804B1ED", "Ana",  0, 0, "2026-12-09" }, /* Usuario secundario autorizado con tarjeta 8804B1ED. */
        { "C3CE28DD", "Luis", 0, 0, "2026-12-10" }  /* Usuario secundario autorizado con tarjeta C3CE28DD. */
    };                              /* Fin de inicializacion de usuarios[]. */
    int total_usuarios = 3;         /* Cantidad de usuarios activos en usuarios[] (pasado por referencia como &total_usuarios). */

    struct Registro bitacora[MAX_BITACORA]; /* Arreglo circular de eventos con hora_ms, uid y resultado. */
    int total_intentos = 0;         /* Cantidad total de intentos registrados en la cerradura. */

    int hay_tarjeta = 0;            /* Vale 1 si se detecto tarjeta NFC en el ciclo; 0 si no hubo tarjeta. */
    int pulsos_intento = 0;         /* Total de pulsos detectados cuando se usa el boton. */
    long hora_intento = 0;          /* Marca de tiempo en ms tomada al iniciar el intento. */

    memset(usuarios + total_usuarios, 0, sizeof(struct Usuario) * (size_t)(MAX_USUARIOS - total_usuarios)); /* Limpia los espacios libres de usuarios[]. */
    memset(bitacora, 0, sizeof(bitacora)); /* Limpia el arreglo de bitacora antes de iniciar. */
    mostrarLetreroInicial(&cerradura, usuarios, total_usuarios); /* 1. Inicializa hardware, imprime %p y lista usuarios. */

    while (1) {                     /* 2. Bucle infinito: la cerradura nunca se apaga. */
        uid[0] = '\0';              /* Limpia la cadena uid asegurando terminador nulo '\0'. */
        hay_tarjeta = esperarTarjetaOBoton(uid, TAM_UID); /* 3. Revisa primero si hay tarjeta; si no, revisa el boton. */

        hora_intento = tiempo_ms(); /* 4. Captura la hora del intento en milisegundos. */
        printf("[INTENTO] ");       /* Prefijo del intento actual. */
        imprimirHora(hora_intento); /* 5. Imprime la hora del intento en formato [hh:mm:ss]. */
        printf("\n");               /* Salto de linea tras imprimir la hora. */
        fflush(stdout);             /* Muestra la hora de inmediato. */

        if (hay_tarjeta == 1) {     /* 6. Si se leyo una tarjeta NFC: */
            procesarTarjeta(uid, hora_intento, &cerradura, usuarios, &total_usuarios, bitacora, &total_intentos); /* 7. Delega toda la logica de tarjeta a procesarTarjeta(). */
        } else {                    /* 8. Si no hubo tarjeta, se evaluo la pulsacion inicial del boton: */
            pulsos_intento = contarPulsos(VENTANA_CLAVE_MS); /* 9. Cuenta pulsaciones restantes en la ventana de 3 s. */

            if (pulsos_intento == PULSOS_BITACORA) { /* 10. Con 5 pulsos muestra estado de cerradura y bitacora sin contar fallo: */
                printf("[COMANDO] %d pulsos detectados: mostrando estado y bitacora.\n", PULSOS_BITACORA); /* Informa comando de bitacora. */
                fflush(stdout);     /* Imprime de inmediato. */
                mostrarBitacora(bitacora, total_intentos, &cerradura, usuarios, total_usuarios); /* Muestra estado de cerradura y bitacora con nombres. */
                mostrarUsuarioMasAccesos(usuarios, total_usuarios); /* Muestra al usuario con mas accesos. */
            } else if (pulsos_intento == CLAVE_PULSOS) { /* 11. Con 3 pulsos abre la puerta: */
                registrarEvento(bitacora, total_intentos, hora_intento, "BOTON", 1); /* Registra exito por boton. */
                total_intentos++;   /* Incrementa total de intentos. */
                registrarApertura(&cerradura, NULL); /* Suma apertura a cerradura sin usuario NFC asociado. */
            } else {                /* 12. Con otro numero de pulsos (ej. 2 o 4) registra fallo por apuntador: */
                registrarEvento(bitacora, total_intentos, hora_intento, "BOTON", 0); /* Registra fallo por boton. */
                total_intentos++;   /* Incrementa total de intentos. */
                printf("[DENEGADO] Acceso negado por boton (pulsos: %d).\n", pulsos_intento); /* Informa pulsos recibidos. */
                fflush(stdout);     /* Imprime de inmediato. */
                registrarFallo(&cerradura, "BOTON"); /* Pasa direccion de cerradura (&cerradura) para sumar fallo y bloquear al 3ro. */
            }                       /* Fin del condicional de pulsos. */
        }                           /* Fin del condicional tarjeta vs boton. */
    }                               /* Fin del bucle infinito while (1). */
}                                   /* Fin de app_main. */

/* ============================================================================
 * FUNCIONES DE ALTAS EN VIVO, PROCESAMIENTO DE TARJETA Y STRUCT (MISION 18)
 * ============================================================================ */

/*
 * Ficha de funcion: agregarUsuario
 * Proposito : Agrega un nuevo usuario en lista[*n] usando strcpy y aumenta *n por referencia si hay espacio.
 * Entradas  : struct Usuario lista[], int *n, const char uid[], const char nombre[].
 * Salidas   : int (1 si se agrego correctamente; 0 si la lista esta llena o hay datos invalidos).
 * Efectos   : Modifica lista[*n] y aumenta *n en 1 a traves de su direccion.
 */
static int agregarUsuario(struct Usuario lista[], int *n, const char uid[], const char nombre[]) /* Agrega usuario y aumenta *n por referencia. */
{
    char uid_limpio[TAM_UID];       /* Buffer temporal para UID normalizado (declarado al inicio). */
    char nombre_limpio[TAM_NOMBRE]; /* Buffer temporal para nombre validado. */

    if (lista == NULL || n == NULL || uid == NULL || nombre == NULL) { /* Valida punteros antes de operar: */
        return 0;                   /* Retorna 0 si algun parametro es nulo. */
    }                               /* Fin de validacion de punteros. */

    if (*n >= MAX_USUARIOS || *n < 0) { /* Comprueba si la lista ya alcanzo su capacidad maxima: */
        printf("[REGISTRO] Aviso: lista de usuarios llena (%d/%d). No se puede dar de alta a %s.\n",
               *n,
               MAX_USUARIOS,
               nombre);             /* Informa que la lista esta llena sin desbordar el arreglo. */
        fflush(stdout);             /* Imprime de inmediato. */
        return 0;                   /* Retorna 0 indicando que no hubo espacio disponible. */
    }                               /* Fin de comprobacion de capacidad. */

    memset(&lista[*n], 0, sizeof(struct Usuario)); /* Limpia la posicion destino antes de copiar campos. */
    snprintf(uid_limpio, TAM_UID, "%s", uid); /* Copia UID con limite de tamano. */
    aMayusculas(uid_limpio);        /* Normaliza UID a mayusculas. */
    snprintf(nombre_limpio, TAM_NOMBRE, "%s", nombre); /* Copia nombre con limite de tamano. */

    strcpy(lista[*n].uid, uid_limpio); /* Copia el UID al campo uid del nuevo usuario usando strcpy. */
    strcpy(lista[*n].nombre, nombre_limpio); /* Copia el nombre al campo nombre del nuevo usuario usando strcpy. */
    lista[*n].accesos = 0;          /* Inicializa contador de accesos del nuevo usuario en 0. */
    lista[*n].es_admin = 0;         /* Los usuarios dados de alta en vivo inician como usuarios normales (no admin). */
    strcpy(lista[*n].fecha_alta, "2026-12-10"); /* Registra fecha de alta actual. */

    (*n)++;                         /* Aumenta el contador total de usuarios a traves de su direccion (*n). */

    printf("[REGISTRO] Alta exitosa -> Nombre: %s | UID: %s | Total usuarios: %d/%d\n",
           lista[*n - 1].nombre,
           lista[*n - 1].uid,
           *n,
           MAX_USUARIOS);           /* Confirma el alta y muestra el nuevo conteo. */
    fflush(stdout);                 /* Imprime de inmediato. */
    return 1;                       /* Retorna 1 indicando alta exitosa. */
}                                   /* Fin de agregarUsuario. */

/*
 * Ficha de funcion: procesarTarjeta
 * Proposito : Normaliza UID, busca usuario, activa modo registro si es admin, registra InvitadoN si esta en ventana, o niega/bloquea.
 * Entradas  : const char uidLeido[], long horaMs, struct Cerradura *c, struct Usuario usuarios[], int *totalUsuarios, struct Registro bitacora[], int *totalIntentos.
 * Salidas   : Ninguna (void).
 * Efectos   : Actualiza bitacora, *totalIntentos, *totalUsuarios y *c segun el estado y tipo de tarjeta.
 */
static void procesarTarjeta(const char uidLeido[], long horaMs, struct Cerradura *c, struct Usuario usuarios[], int *totalUsuarios, struct Registro bitacora[], int *totalIntentos) /* Concentra la logica de lectura y procesamiento de tarjeta NFC. */
{
    char uid_norm[TAM_UID];         /* UID normalizado en mayusculas (declarado al inicio). */
    char nombre_invitado[TAM_NOMBRE]; /* Nombre generado con sprintf ("Invitado%d"). */
    int idx_usuario = -1;           /* Indice de usuario encontrado en usuarios[], o -1 si no existe. */
    int modo_registro_activo = 0;   /* Vale 1 si horaMs <= c->fin_modo_registro_ms; 0 en caso contrario. */
    int numero_invitado = 1;        /* Numero correlativo para InvitadoN. */
    int alta_ok = 0;                /* Resultado de agregarUsuario(). */

    if (uidLeido == NULL || c == NULL || usuarios == NULL || totalUsuarios == NULL || bitacora == NULL || totalIntentos == NULL) { /* Verifica punteros: */
        return;                     /* Sale de forma segura si falta algun puntero. */
    }                               /* Fin de validacion de punteros. */

    snprintf(uid_norm, TAM_UID, "%s", uidLeido); /* Copia UID leido a buffer local. */
    aMayusculas(uid_norm);          /* Normaliza letras minusculas a mayusculas usando 'a' - 'A'. */

    printf("[NFC] Tarjeta detectada -> UID: %s | Longitud: %u caracteres\n",
           uid_norm,
           (unsigned int)strlen(uid_norm)); /* Muestra UID y longitud. */
    fflush(stdout);                 /* Imprime de inmediato. */

    if (c->fin_modo_registro_ms > 0 && horaMs <= c->fin_modo_registro_ms) { /* Comprueba si estamos dentro de la ventana de 10 s: */
        modo_registro_activo = 1;   /* Marca modo registro activo. */
    } else {                        /* Si ya vencio el tiempo o nunca se activo: */
        c->fin_modo_registro_ms = 0L; /* Limpia marca de tiempo expirada. */
        modo_registro_activo = 0;   /* Marca modo registro inactivo. */
    }                               /* Fin de comprobacion de ventana de registro. */

    idx_usuario = buscarUsuario(uid_norm, usuarios, *totalUsuarios); /* Busca si el UID ya existe en usuarios[]. */

    if (idx_usuario >= 0) {         /* Si el UID pertenece a un usuario registrado: */
        registrarEvento(bitacora, *totalIntentos, horaMs, uid_norm, 1); /* Registra evento exitoso con UID en bitacora. */
        (*totalIntentos)++;         /* Incrementa total de intentos por referencia. */

        if (usuarios[idx_usuario].es_admin == 1) { /* Si la tarjeta tiene permisos de administrador: */
            c->fin_modo_registro_ms = horaMs + (long)VENTANA_REGISTRO_MS; /* Activa modo registro por 10 segundos desde horaMs. */
            printf("[ADMIN] Modo registro ACTIVADO por %d s (hasta %ld ms) para dar de alta una tarjeta nueva.\n",
                   VENTANA_REGISTRO_MS / 1000,
                   c->fin_modo_registro_ms); /* Informa activacion de ventana de 10 s. */
            fflush(stdout);         /* Imprime de inmediato. */
            parpadearVerde(2, 120); /* Senal visual rapida de confirmacion de modo registro. */
        }                           /* Fin de activacion de modo registro para admin. */

        registrarApertura(c, &usuarios[idx_usuario]); /* Suma acceso al usuario, suma apertura a cerradura y abre/cierra. */
        return;                     /* Termina procesamiento de tarjeta conocida. */
    }                               /* Fin de tarjeta registrada. */

    /* Si la tarjeta es desconocida: revisa si el modo registro esta activo. */
    if (modo_registro_activo == 1) { /* En modo registro, una tarjeta desconocida se registra como InvitadoN: */
        numero_invitado = *totalUsuarios + 1; /* Calcula numero correlativo basado en la cantidad actual de usuarios. */
        sprintf(nombre_invitado, "Invitado%d", numero_invitado); /* Formatea "Invitado<numero>" con sprintf. */

        alta_ok = agregarUsuario(usuarios, totalUsuarios, uid_norm, nombre_invitado); /* Intenta agregar pasando &totalUsuarios. */
        if (alta_ok == 1) {         /* Si se registro correctamente: */
            c->fin_modo_registro_ms = 0L; /* Cierra la ventana de registro tras completar el alta. */
            registrarEvento(bitacora, *totalIntentos, horaMs, uid_norm, 1); /* Registra el alta/acceso inicial en bitacora. */
            (*totalIntentos)++;     /* Incrementa total de intentos por referencia. */
            idx_usuario = buscarUsuario(uid_norm, usuarios, *totalUsuarios); /* Localiza al usuario recien creado. */
            if (idx_usuario >= 0) { /* Si se encontro el nuevo usuario: */
                registrarApertura(c, &usuarios[idx_usuario]); /* Saluda como InvitadoN, suma acceso y abre la puerta. */
            }                       /* Fin de apertura tras alta. */
            return;                 /* Termina procesamiento tras alta exitosa. */
        }                           /* Fin de alta exitosa. */
    }                               /* Fin de rama de modo registro activo. */

    /* Si no es usuario conocido y no se registro (fuera de ventana de 10 s o lista llena): */
    printf("[NFC] Tarjeta DESCONOCIDA (%s). Registrando fallo e iniciando bloqueo temporal...\n", uid_norm); /* Informa fallo. */
    fflush(stdout);                 /* Imprime de inmediato. */
    registrarEvento(bitacora, *totalIntentos, horaMs, uid_norm, 0); /* Registra fallo (0) con el UID leido. */
    (*totalIntentos)++;             /* Incrementa total de intentos por referencia. */
    snprintf(c->ultimo_uid_fallido, TAM_UID, "%s", uid_norm); /* Guarda el ultimo UID fallido en la cerradura. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Asegura LED verde apagado. */
    gpio_set_level(PIN_LED_ROJO, 1); /* Mantiene LED rojo encendido. */
    moverMotor(0);                  /* Asegura posicion cerrada en 0 grados. */
    bloquear(c, SEGUNDOS_BLOQUEO, RONDAS_ALARMA); /* Suma bloqueo y ejecuta alarma + cuenta regresiva. */
    c->fallidos = 0;                /* Reinicia fallidos consecutivos tras cumplir el bloqueo. */
}                                   /* Fin de procesarTarjeta. */

/* ============================================================================
 * FUNCIONES CON APUNTADORES Y STRUCT (MISION 17 / MISION 16)
 * ============================================================================ */

/*
 * Ficha de funcion: registrarFallo
 * Proposito : Guarda el UID del ultimo fallo, suma 1 a fallidos via apuntador y dispara bloquear() al 3er fallo seguido.
 * Entradas  : struct Cerradura *c (direccion de la cerradura), const char uidFallo[] (UID o "BOTON" del fallo).
 * Salidas   : Ninguna (void).
 * Efectos   : Modifica c->ultimo_uid_fallido, c->fallidos y posiblemente c->bloqueos en la estructura original.
 */
static void registrarFallo(struct Cerradura *c, const char uidFallo[]) /* Suma fallo por apuntador y bloquea al tercero. */
{
    if (c == NULL) {                /* Protege contra puntero nulo. */
        return;                     /* Sale de forma segura. */
    }                               /* Fin de validacion de puntero nulo. */

    if (uidFallo != NULL && uidFallo[0] != '\0') { /* Si hay UID o etiqueta del intento fallido: */
        snprintf(c->ultimo_uid_fallido, TAM_UID, "%s", uidFallo); /* Guarda el ultimo UID fallido en la cerradura. */
    }                               /* Fin de registro de ultimo UID fallido. */

    c->fallidos++;                  /* Incrementa fallidos en la estructura original (equivale a (*c).fallidos++). */
    printf("[ESTADO] Fallos consecutivos: %d/3 | Ultimo UID fallido: %s\n\n",
           (*c).fallidos,
           c->ultimo_uid_fallido);  /* Muestra tanto -> como (*c). para ilustrar ambas notaciones. */
    fflush(stdout);                 /* Imprime de inmediato. */

    gpio_set_level(PIN_LED_VERDE, 0); /* Asegura LED verde apagado. */
    gpio_set_level(PIN_LED_ROJO, 1); /* Mantiene LED rojo encendido. */
    moverMotor(0);                  /* Mantiene el servo en 0 grados. */

    if (c->fallidos >= 3) {         /* Al tercer fallo consecutivo: */
        bloquear(c, SEGUNDOS_BLOQUEO, RONDAS_ALARMA); /* Ejecuta bloqueo pasando la direccion c. */
        c->fallidos = 0;            /* Reinicia fallidos consecutivos a 0 tras completar el bloqueo. */
    }                               /* Fin del bloque de 3 fallos. */
}                                   /* Fin de registrarFallo. */

/*
 * Ficha de funcion: registrarApertura
 * Proposito : Suma 1 acceso al usuario (si u != NULL), suma 1 apertura a *c, reinicia fallidos a 0, saluda y abre/cierra.
 * Entradas  : struct Cerradura *c (direccion de la cerradura), struct Usuario *u (direccion del usuario o NULL).
 * Salidas   : Ninguna (void).
 * Efectos   : Actualiza c->aperturas, c->fallidos y u->accesos en memoria original; opera LEDs y servo.
 */
static void registrarApertura(struct Cerradura *c, struct Usuario *u) /* Suma acceso al usuario y apertura a la cerradura. */
{
    char estado = 'A';              /* Estado inicial al abrir: 'A' (declarada al inicio del bloque). */

    if (c != NULL) {                /* Si se recibio direccion valida de cerradura: */
        c->aperturas++;             /* Suma 1 apertura a la cerradura en su direccion original. */
        c->fallidos = 0;            /* Un acceso exitoso reinicia los fallos consecutivos a 0. */
    }                               /* Fin de actualizacion de cerradura. */

    if (u != NULL) {                /* Si el acceso vino de un usuario registrado: */
        u->accesos++;               /* Suma 1 acceso al usuario en su direccion original. */
        printf("[ACCESO] Hola, %s! Acceso #%d concedido (aperturas cerradura: %d | rol: %s | alta: %s).\n",
               u->nombre,
               u->accesos,
               (c != NULL) ? c->aperturas : 0,
               (u->es_admin == 1) ? "ADMIN" : "USUARIO",
               u->fecha_alta);      /* Saluda por nombre y muestra contadores actualizados. */
    } else {                        /* Si el acceso vino por clave de boton: */
        printf("[ACCESO] Acceso concedido por boton! Total aperturas cerradura: %d.\n",
               (c != NULL) ? c->aperturas : 0); /* Muestra total de aperturas de la cerradura. */
    }                               /* Fin de saludo personalizado. */
    fflush(stdout);                 /* Imprime de inmediato. */

    printf("[ACCION] Abriendo cerradura...\n"); /* Informa apertura. */
    fflush(stdout);                 /* Imprime de inmediato. */
    gpio_set_level(PIN_LED_ROJO, 0); /* Apaga el LED rojo. */
    printf("[LED] Parpadeo 1 del LED VERDE al abrir...\n"); /* Avisa parpadeo verde. */
    fflush(stdout);                 /* Imprime de inmediato. */
    parpadearVerde(1, 250);         /* Parpadea el LED verde 1 vez con pausa de 250 ms. */
    barridoAbrirSuaveConBarra();    /* Barrido suave de 0 a 90 deg con barra de '#' y porcentaje. */
    gpio_set_level(PIN_LED_VERDE, 1); /* Deja el LED verde encendido fijo. */
    printf("[ESTADO] Cerradura en '%c' (ABIERTA) - 90 grados, LED VERDE encendido.\n", estado); /* Muestra estado abierto. */
    fflush(stdout);                 /* Imprime de inmediato. */

    esperar_ms(SEGUNDOS_ABIERTA * 1000); /* Espera los segundos indicados en SEGUNDOS_ABIERTA. */

    estado = 'C';                   /* Actualiza estado a cerrada ('C'). */
    printf("[ACCION] Cerrando cerradura...\n"); /* Informa cierre. */
    fflush(stdout);                 /* Imprime de inmediato. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde. */
    printf("[LED] 2 parpadeos del LED ROJO al cerrar...\n"); /* Avisa 2 parpadeos rojos. */
    fflush(stdout);                 /* Imprime de inmediato. */
    parpadearRojo(2, 250);          /* Parpadea el LED rojo 2 veces con pausa de 250 ms. */
    barridoCerrarSuave();           /* Barrido suave mas lento de 90 a 0 deg. */
    gpio_set_level(PIN_LED_ROJO, 1); /* Deja el LED rojo encendido fijo. */
    printf("[ESTADO] Cerradura en '%c' (CERRADA) - 0 grados, LED ROJO encendido.\n\n", estado); /* Muestra estado cerrado. */
    fflush(stdout);                 /* Imprime de inmediato. */
}                                   /* Fin de registrarApertura. */

/*
 * Ficha de funcion: mostrarEstadoCerradura
 * Proposito : Imprime la direccion de memoria (%p) de la cerradura y sus campos (fallidos, bloqueos, aperturas, ultimo_uid_fallido, fin_modo_registro_ms).
 * Entradas  : const struct Cerradura *c (apuntador de solo lectura a struct Cerradura).
 * Salidas   : Ninguna (void).
 * Efectos   : Escribe el estado de la cerradura y su direccion %p en stdout.
 */
static void mostrarEstadoCerradura(const struct Cerradura *c) /* Imprime direccion %p y estado actual de la cerradura. */
{
    if (c == NULL) {                /* Protege contra puntero nulo. */
        return;                     /* Sale de forma segura. */
    }                               /* Fin de validacion de puntero nulo. */

    printf("Direccion de cerradura (%%p): %p\n", (const void *)c); /* Imprime la direccion de memoria donde vive la estructura. */
    printf("Estado -> Aperturas: %d | Bloqueos: %d | Fallidos seguidos: %d | Ultimo UID fallido: %s | Fin registro: %ld ms\n",
           c->aperturas,
           c->bloqueos,
           c->fallidos,
           c->ultimo_uid_fallido,
           c->fin_modo_registro_ms); /* Imprime contadores, ultimo UID fallido y fin del modo registro. */
    fflush(stdout);                 /* Imprime de inmediato. */
}                                   /* Fin de mostrarEstadoCerradura. */

/*
 * Ficha de funcion: buscarUsuario
 * Proposito : Busca un UID normalizado dentro del arreglo de struct Usuario usando strcmp.
 * Entradas  : const char uid[], struct Usuario usuarios[], int totalUsuarios.
 * Salidas   : int (indice del usuario en usuarios[] si coincide; -1 si no existe).
 * Efectos   : Ninguno (solo consulta y compara cadenas).
 */
static int buscarUsuario(const char uid[], struct Usuario usuarios[], int totalUsuarios) /* Devuelve la posicion del usuario o -1. */
{
    int i = 0;                      /* Indice del arreglo de usuarios (declarado al inicio). */
    char uid_usuario[TAM_UID];      /* Copia temporal para comparar en mayusculas. */

    if (uid == NULL || usuarios == NULL) { /* Protege contra punteros nulos. */
        return -1;                  /* Devuelve -1 si faltan datos validos. */
    }                               /* Fin de validacion de punteros. */

    for (i = 0; i < totalUsuarios; i++) { /* Revisa cada usuario registrado. */
        if (usuarios[i].uid[0] != '\0') { /* Verifica que el usuario tenga UID cargado. */
            snprintf(uid_usuario, TAM_UID, "%s", usuarios[i].uid); /* Copia el UID del usuario. */
            aMayusculas(uid_usuario); /* Normaliza a mayusculas. */
            if (strcmp(uid, uid_usuario) == 0) { /* Compara cadenas con strcmp. */
                return i;           /* Devuelve el indice encontrado en usuarios[]. */
            }                       /* Fin de coincidencia. */
        }                           /* Fin de comprobacion de UID no vacio. */
    }                               /* Fin del bucle de busqueda. */

    return -1;                      /* Devuelve -1 si el UID no corresponde a ningun usuario. */
}                                   /* Fin de buscarUsuario. */

/*
 * Ficha de funcion: mostrarUsuario
 * Proposito : Recibe un struct Usuario por valor (copia) e imprime sus campos principales.
 * Entradas  : struct Usuario u (copia de la estructura de usuario a imprimir).
 * Salidas   : Ninguna (void).
 * Efectos   : Escribe en stdout una linea con nombre, UID, rol, accesos y fecha de alta.
 */
static void mostrarUsuario(struct Usuario u) /* Recibe un struct Usuario (por copia) y lo imprime. */
{
    printf("  - Nombre: %-10s | UID: %s | Rol: %-7s | Accesos: %d | Alta: %s\n",
           u.nombre,
           u.uid,
           (u.es_admin == 1) ? "ADMIN" : "USUARIO",
           u.accesos,
           u.fecha_alta);           /* Imprime los campos de la copia recibida usando el operador punto. */
    fflush(stdout);                 /* Imprime de inmediato. */
}                                   /* Fin de mostrarUsuario. */

/*
 * Ficha de funcion: mostrarUsuarios
 * Proposito : Recorre el arreglo de struct Usuario y muestra cada usuario activo llamando a mostrarUsuario().
 * Entradas  : struct Usuario usuarios[], int totalUsuarios.
 * Salidas   : Ninguna (void).
 * Efectos   : Imprime el listado completo de usuarios registrados en stdout.
 */
static void mostrarUsuarios(struct Usuario usuarios[], int totalUsuarios) /* Recorre la lista de usuarios y los muestra. */
{
    int i = 0;                      /* Contador de usuarios (declarado al inicio). */

    printf("\n=== USUARIOS REGISTRADOS (%d/%d) ===\n", totalUsuarios, MAX_USUARIOS); /* Encabezado del listado. */
    fflush(stdout);                 /* Imprime de inmediato. */

    for (i = 0; i < totalUsuarios; i++) { /* Recorre el arreglo de usuarios. */
        if (usuarios[i].uid[0] != '\0') { /* Solo muestra entradas activas con UID. */
            mostrarUsuario(usuarios[i]); /* Pasa una copia del struct Usuario a mostrarUsuario(). */
        }                           /* Fin de comprobacion de usuario activo. */
    }                               /* Fin del ciclo. */

    printf("====================================\n\n"); /* Cierre del listado. */
    fflush(stdout);                 /* Imprime de inmediato. */
}                                   /* Fin de mostrarUsuarios. */

/*
 * Ficha de funcion: mostrarUsuarioMasAccesos
 * Proposito : Busca y muestra al usuario con mayor numero de accesos registrados.
 * Entradas  : struct Usuario usuarios[], int totalUsuarios.
 * Salidas   : Ninguna (void).
 * Efectos   : Imprime en stdout el usuario con mas accesos (si hay al menos 1 acceso registrado).
 */
static void mostrarUsuarioMasAccesos(struct Usuario usuarios[], int totalUsuarios) /* Muestra usuario con mas accesos. */
{
    int i = 0;                      /* Indice para recorrer usuarios[] (declarado al inicio). */
    int idx_max = -1;               /* Indice del usuario con mayor cantidad de accesos. */
    int max_accesos = 0;            /* Mayor cantidad de accesos encontrada hasta el momento. */

    for (i = 0; i < totalUsuarios; i++) { /* Recorre usuarios activos. */
        if (usuarios[i].uid[0] != '\0' && usuarios[i].accesos > max_accesos) { /* Si supera el maximo actual: */
            max_accesos = usuarios[i].accesos; /* Actualiza maximo de accesos. */
            idx_max = i;            /* Guarda el indice del usuario lider. */
        }                           /* Fin de comparacion. */
    }                               /* Fin del bucle. */

    if (idx_max >= 0) {             /* Si algun usuario tiene accesos mayores a 0: */
        printf("[RANKING] Usuario con mas accesos: %s (%d accesos)\n\n",
               usuarios[idx_max].nombre,
               usuarios[idx_max].accesos); /* Muestra nombre y total de accesos del lider. */
    } else {                        /* Si nadie ha entrado aun: */
        printf("[RANKING] Usuario con mas accesos: ninguno todavia (0 accesos).\n\n"); /* Avisa que aun no hay accesos. */
    }                               /* Fin de impresion de ranking. */
    fflush(stdout);                 /* Imprime de inmediato. */
}                                   /* Fin de mostrarUsuarioMasAccesos. */

/*
 * Ficha de funcion: registrarEvento
 * Proposito : Guarda un struct Registro con hora_ms, uid y resultado en bitacora[totalIntentos % MAX_BITACORA].
 * Entradas  : struct Registro bitacora[], int totalIntentos, long horaMs, const char uid[], int resultado.
 * Salidas   : Ninguna (void).
 * Efectos   : Modifica directamente el elemento en totalIntentos % MAX_BITACORA de bitacora[].
 */
static void registrarEvento(struct Registro bitacora[], int totalIntentos, long horaMs, const char uid[], int resultado) /* Guarda un struct Registro en la bitacora. */
{
    int indice = totalIntentos % MAX_BITACORA; /* Calcula indice circular entre 0 y 9; sobrescribe el mas viejo. */

    bitacora[indice].hora_ms = horaMs; /* Guarda la hora en ms del evento. */
    if (uid != NULL) {              /* Si se proporciono UID o etiqueta de origen: */
        snprintf(bitacora[indice].uid, TAM_UID, "%s", uid); /* Copia el UID de forma segura en el registro. */
    } else {                        /* Si el puntero uid es NULL: */
        snprintf(bitacora[indice].uid, TAM_UID, "N/A"); /* Guarda "N/A" por seguridad. */
    }                               /* Fin de asignacion de UID. */
    bitacora[indice].resultado = resultado; /* Guarda 1 (EXITO) o 0 (FALLO). */

    printf("[BITACORA] Guardado en indice %d -> UID: %s (total registrados: %d).\n", indice, bitacora[indice].uid, totalIntentos + 1); /* Confirma registro. */
    fflush(stdout);                 /* Imprime de inmediato. */
}                                   /* Fin de registrarEvento. */

/*
 * Ficha de funcion: mostrarBitacora
 * Proposito : Muestra el estado de la cerradura y los ultimos 10 eventos con nombre de usuario (via buscarUsuario).
 * Entradas  : struct Registro bitacora[], int totalIntentos, const struct Cerradura *c, struct Usuario usuarios[], int totalUsuarios.
 * Salidas   : Ninguna (void).
 * Efectos   : Escribe estado de la cerradura y listado de bitacora con nombres en stdout.
 */
static void mostrarBitacora(struct Registro bitacora[], int totalIntentos, const struct Cerradura *c, struct Usuario usuarios[], int totalUsuarios) /* Muestra estado de cerradura y bitacora con nombres. */
{
    int cantidad_a_mostrar = 0;     /* Cantidad de registros validos a imprimir (maximo 10). */
    int indice_mas_viejo = 0;       /* Indice inicial del elemento mas antiguo dentro de la ventana de 10. */
    int k = 0;                      /* Contador de pasos del ciclo (0 hasta cantidad_a_mostrar - 1). */
    int idx_actual = 0;             /* Indice real dentro de bitacora[] de tamano 10. */
    int idx_usuario = -1;           /* Resultado de buscarUsuario() para el UID del registro. */

    printf("\n=== BITACORA DE INTENTOS (ULTIMOS %d) ===\n", MAX_BITACORA); /* Encabezado. */
    if (c != NULL) {                /* Si se recibio puntero valido a struct Cerradura: */
        mostrarEstadoCerradura(c);  /* Imprime direccion %p y estado de la cerradura junto con la bitacora. */
    }                               /* Fin de impresion de estado. */
    fflush(stdout);                 /* Imprime de inmediato. */

    if (totalIntentos <= 0) {       /* Si no hay intentos registrados aun: */
        printf("  (Sin intentos registrados todavia)\n"); /* Avisa bitacora vacia. */
        printf("=========================================\n\n"); /* Cierre. */
        fflush(stdout);             /* Imprime de inmediato. */
        return;                     /* Sale de mostrarBitacora. */
    }                               /* Fin del caso vacio. */

    if (totalIntentos < MAX_BITACORA) { /* Si hay menos de 10 intentos: */
        cantidad_a_mostrar = totalIntentos; /* Muestra todos los existentes. */
        indice_mas_viejo = 0;       /* Empieza desde el indice 0. */
    } else {                        /* Si ya hubo 10 o mas intentos (por ejemplo 12): */
        cantidad_a_mostrar = MAX_BITACORA; /* Muestra los ultimos 10. */
        indice_mas_viejo = totalIntentos % MAX_BITACORA; /* El mas viejo de los ultimos 10 es el proximo a sobrescribirse. */
    }                               /* Fin del calculo de rango. */

    for (k = 0; k < cantidad_a_mostrar; k++) { /* Recorre en orden cronologico del mas viejo al mas reciente. */
        idx_actual = (indice_mas_viejo + k) % MAX_BITACORA; /* Avanza circularmente en 0..9. */
        idx_usuario = buscarUsuario(bitacora[idx_actual].uid, usuarios, totalUsuarios); /* Reutiliza buscarUsuario() para localizar al usuario. */

        printf("  #%d [slot %d] ", k + 1, idx_actual); /* Muestra posicion en lista y slot. */
        imprimirHora(bitacora[idx_actual].hora_ms); /* Imprime hora [hh:mm:ss] desde el struct Registro. */

        if (idx_usuario >= 0) {     /* Si se encontro el usuario en usuarios[]: */
            printf(" | Usuario: %s", usuarios[idx_usuario].nombre); /* Imprime el nombre del usuario en vez del UID. */
        } else if (strcmp(bitacora[idx_actual].uid, "BOTON") == 0) { /* Si el evento fue por boton: */
            printf(" | Usuario: Boton"); /* Etiqueta amigable para eventos de boton. */
        } else {                    /* Si es un UID desconocido no registrado: */
            printf(" | UID desconocido: %s", bitacora[idx_actual].uid); /* Muestra el UID cuando no corresponde a un usuario conocido. */
        }                           /* Fin de seleccion de etiqueta/nombre. */

        if (bitacora[idx_actual].resultado == 1) { /* Si el resultado fue exito (1): */
            printf(" -> EXITO\n");  /* Indica exito. */
        } else {                    /* Si el resultado fue fallo (0): */
            printf(" -> FALLO\n");   /* Indica fallo. */
        }                           /* Fin del condicional de resultado. */
        fflush(stdout);             /* Imprime cada fila al instante. */
    }                               /* Fin del ciclo. */

    printf("=========================================\n\n"); /* Cierre de bitacora. */
    fflush(stdout);                 /* Imprime de inmediato. */
}                                   /* Fin de mostrarBitacora. */

/* ============================================================================
 * FUNCIONES DE CADENAS, NFC, CONTROL, SERVO, LEDS Y HARDWARE
 * ============================================================================ */

/*
 * Ficha de funcion: aMayusculas
 * Proposito : Convierte todas las letras minusculas ('a'..'z') de una cadena a mayusculas restando 'a' - 'A'.
 * Entradas  : char cadena[] (cadena terminada en '\0' a modificar en su lugar).
 * Salidas   : Ninguna (void).
 * Efectos   : Modifica directamente los caracteres minusculos de cadena[] hasta encontrar '\0'.
 */
static void aMayusculas(char cadena[]) /* Normaliza minusculas a mayusculas usando la distancia ASCII 'a' - 'A'. */
{
    int i = 0;                      /* Indice para recorrer la cadena caracter por caracter (declarado al inicio). */
    int diferencia = 'a' - 'A';     /* Distancia numerica entre minuscula y mayuscula en ASCII (32). */

    if (cadena == NULL) {           /* Protege contra puntero nulo. */
        return;                     /* Sale de la funcion si no hay cadena valida. */
    }                               /* Fin de validacion de puntero nulo. */

    while (cadena[i] != '\0') {     /* Recorre hasta el caracter terminador nulo '\0'. */
        if (cadena[i] >= 'a' && cadena[i] <= 'z') { /* Si el caracter actual es una letra minuscula: */
            cadena[i] = (char)(cadena[i] - diferencia); /* Resta 'a' - 'A' para convertirlo a mayuscula. */
        }                           /* Fin del condicional de minuscula. */
        i++;                        /* Avanza al siguiente caracter. */
    }                               /* Fin del bucle while. */
}                                   /* Fin de aMayusculas. */

/*
 * Ficha de funcion: esperarTarjetaOBoton
 * Proposito : Revisa primero si hay tarjeta NFC; si no hay tarjeta, espera y lee la primera pulsacion del boton.
 * Entradas  : char uid[], int tamMax.
 * Salidas   : int (1 si se detecto tarjeta NFC y quedo guardada en uid; 0 si se uso el boton).
 * Efectos   : Escribe el UID en uid[] si hay tarjeta, o espera a que presionen y suelten el boton si no hay tarjeta.
 */
static int esperarTarjetaOBoton(char uid[], int tamMax) /* Revisa tarjeta primero; si no hay, espera boton. */
{
    int boton_actual = 0;           /* Lectura actual del boton (declarada al inicio del bloque). */

    printf("[ESPERA] Acerca tarjeta NFC o presiona el boton (%d pulsos = abrir, %d = bitacora)...\n", CLAVE_PULSOS, PULSOS_BITACORA); /* Avisa espera. */
    fflush(stdout);                 /* Imprime de inmediato. */

    while (1) {                     /* Espera hasta detectar una tarjeta o una pulsacion del boton. */
        if (leer_tarjeta(uid, tamMax) == 1) { /* 1ro: revisa si hay tarjeta presente en el lector RC522. */
            return 1;               /* Devuelve 1 indicando que el evento vino por tarjeta NFC. */
        }                           /* Fin de comprobacion de tarjeta. */

        boton_actual = leer_boton(); /* 2do: si no hay tarjeta, revisa el estado del boton. */
        if (boton_actual == 1) {    /* Si el boton fue presionado (nivel 1): */
            esperar_ms(30);         /* Antirrebote tras pulsar. */
            while (leer_boton() == 1) { /* Espera a que suelten el boton para no contar una pulsacion larga varias veces. */
                esperar_ms(20);     /* Pausa breve mientras sigue presionado. */
            }                       /* Fin de espera a soltar. */
            esperar_ms(30);         /* Antirrebote tras soltar. */
            return 0;               /* Devuelve 0 indicando que se inicio por boton (pulso 1 ya hecho). */
        }                           /* Fin de deteccion de boton. */

        esperar_ms(40);             /* Pausa breve entre sondeos de tarjeta y boton. */
    }                               /* Fin de while (1). */
}                                   /* Fin de esperarTarjetaOBoton. */

/*
 * Ficha de funcion: bloquear
 * Proposito : Suma 1 a c->bloqueos, da rondasAlarma rondas de 3 destellos rapidos y luego cuenta regresiva de segundosBloqueo a 1.
 * Entradas  : struct Cerradura *c (direccion de la cerradura), int segundosBloqueo, int rondasAlarma.
 * Salidas   : Ninguna (void).
 * Efectos   : Incrementa c->bloqueos en la estructura original, parpadea LED rojo y muestra alarma/cuenta regresiva.
 */
static void bloquear(struct Cerradura *c, int segundosBloqueo, int rondasAlarma) /* Suma bloqueo por apuntador + alarma + cuenta regresiva. */
{
    int ronda = 0;                  /* Contador del ciclo externo de rondas (declarado al inicio). */
    int destello = 0;               /* Contador del ciclo interno de 3 destellos rapidos. */
    int seg = 0;                    /* Contador regresivo de segundos. */

    if (c != NULL) {                /* Si se recibio direccion valida de cerradura: */
        c->bloqueos++;              /* Suma 1 bloqueo a la estructura original. */
    }                               /* Fin de actualizacion de bloqueos. */

    gpio_set_level(PIN_LED_VERDE, 0); /* Asegura LED verde apagado. */
    moverMotor(0);                  /* Mantiene el servo en 0 grados. */

    printf("[ALARMA] Activando alarma (bloqueo #%d | %d rondas x %d destellos rapidos)...\n",
           (c != NULL) ? c->bloqueos : 0,
           rondasAlarma,
           DESTELLOS_RONDA);        /* Avisa alarma y numero de bloqueo. */
    fflush(stdout);                 /* Imprime de inmediato. */

    for (ronda = 1; ronda <= rondasAlarma; ronda++) { /* Ciclo externo: "rondasAlarma" rondas. */
        printf("  [ALARMA] Ronda %d/%d: ", ronda, rondasAlarma); /* Muestra numero de ronda. */
        fflush(stdout);             /* Imprime de inmediato. */

        for (destello = 1; destello <= DESTELLOS_RONDA; destello++) { /* Ciclo interno: 3 destellos rapidos por ronda. */
            printf("!");            /* Marca visual en monitor serie. */
            fflush(stdout);         /* Imprime de inmediato. */
            parpadearRojo(1, PAUSA_ALARMA_MS); /* Usa parpadearRojo con pausa rapida para el destello. */
        }                           /* Fin del ciclo interno. */

        printf("\n");               /* Salto de linea al terminar la ronda. */
        fflush(stdout);             /* Imprime de inmediato. */
        esperar_ms(300);            /* Pausa breve entre rondas. */
    }                               /* Fin del ciclo externo. */

    printf("[BLOQUEO] Iniciando cuenta regresiva de bloqueo (%d a 1):\n", segundosBloqueo); /* Avisa cuenta regresiva. */
    fflush(stdout);                 /* Imprime de inmediato. */

    for (seg = segundosBloqueo; seg >= 1; seg--) { /* Cuenta regresiva desde segundosBloqueo hasta 1. */
        gpio_set_level(PIN_LED_ROJO, 1); /* Enciende LED rojo durante el segundo. */
        printf("[BLOQUEO] Restan %2d s...\n", seg); /* Muestra segundo restante. */
        fflush(stdout);             /* Fuerza impresion inmediata. */
        esperar_ms(500);            /* Mantiene encendido 500 ms. */

        gpio_set_level(PIN_LED_ROJO, 0); /* Apaga LED rojo para parpadear cada segundo. */
        esperar_ms(500);            /* Completa 1 segundo por cada valor de la cuenta regresiva. */
    }                               /* Fin de cuenta regresiva. */

    gpio_set_level(PIN_LED_ROJO, 1); /* Deja el LED rojo encendido al terminar el bloqueo. */
    printf("[BLOQUEO] Bloqueo finalizado. Cerradura lista nuevamente.\n\n"); /* Informa fin del bloqueo. */
    fflush(stdout);                 /* Imprime de inmediato. */
}                                   /* Fin de bloquear. */

/*
 * Ficha de funcion: pulsoDesdeAngulo
 * Proposito : Convierte un angulo en grados (0 a 180) a ancho de pulso en microsegundos (500 a 2500).
 * Entradas  : int angulo (angulo en grados).
 * Salidas   : int (pulso en microsegundos calculado con la formula de la hora 4).
 * Efectos   : Ninguno (unica formula de conversion en todo el programa).
 */
static int pulsoDesdeAngulo(int angulo) /* UNICA formula del servo en todo el programa. */
{
    return 500 + angulo * 2000 / 180; /* Multiplica antes de dividir para evitar truncamiento entero a 0. */
}                                   /* Fin de pulsoDesdeAngulo. */

/*
 * Ficha de funcion: moverMotor
 * Proposito : Calcula el pulso con pulsoDesdeAngulo(angulo) y mueve el servo al angulo indicado.
 * Entradas  : int angulo (angulo objetivo en grados).
 * Salidas   : Ninguna (void).
 * Efectos   : Actualiza el ciclo de trabajo PWM en PIN_SERVO.
 */
static void moverMotor(int angulo)  /* Mueve el servomotor usando exclusivamente pulsoDesdeAngulo(angulo). */
{
    int pulso_us = pulsoDesdeAngulo(angulo); /* Obtiene microsegundos con la formula unificada. */
    uint32_t duty = (uint32_t)pulso_us * 16383U / 20000U; /* Convierte microsegundos a ciclo de trabajo de 14 bits. */
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty); /* Carga el pulso en el canal PWM. */
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0); /* Aplica el pulso en el pin del servo. */
}                                   /* Fin de moverMotor. */

/*
 * Ficha de funcion: parpadearRojo
 * Proposito : Hace parpadear el LED rojo una cantidad dada de veces con una duracion por estado.
 * Entradas  : int veces (cantidad de parpadeos), int ms (duracion en ms de encendido y de apagado).
 * Salidas   : Ninguna (void).
 * Efectos   : Alterna PIN_LED_ROJO entre 1 y 0 "veces" repitiendo pausas de "ms" milisegundos.
 */
static void parpadearRojo(int veces, int ms) /* Parpadea el LED rojo "veces" con pausa de "ms" ms. */
{
    int i = 0;                      /* Contador de parpadeos (declarado al inicio del bloque). */
    for (i = 1; i <= veces; i++) {  /* Repite el ciclo de encendido/apagado "veces" veces. */
        gpio_set_level(PIN_LED_ROJO, 1); /* Enciende el LED rojo. */
        esperar_ms(ms);             /* Mantiene encendido "ms" milisegundos. */
        gpio_set_level(PIN_LED_ROJO, 0); /* Apaga el LED rojo. */
        esperar_ms(ms);             /* Mantiene apagado "ms" milisegundos. */
    }                               /* Fin del bucle for. */
}                                   /* Fin de parpadearRojo. */

/*
 * Ficha de funcion: parpadearVerde
 * Proposito : Hace parpadear el LED verde una cantidad dada de veces con una duracion por estado.
 * Entradas  : int veces (cantidad de parpadeos), int ms (duracion en ms de encendido y de apagado).
 * Salidas   : Ninguna (void).
 * Efectos   : Alterna PIN_LED_VERDE entre 1 y 0 "veces" repitiendo pausas de "ms" milisegundos.
 */
static void parpadearVerde(int veces, int ms) /* Parpadea el LED verde "veces" con pausa de "ms" ms. */
{
    int i = 0;                      /* Contador de parpadeos (declarado al inicio del bloque). */
    for (i = 1; i <= veces; i++) {  /* Repite el ciclo de encendido/apagado "veces" veces. */
        gpio_set_level(PIN_LED_VERDE, 1); /* Enciende el LED verde. */
        esperar_ms(ms);             /* Mantiene encendido "ms" milisegundos. */
        gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde. */
        esperar_ms(ms);             /* Mantiene apagado "ms" milisegundos. */
    }                               /* Fin del bucle for. */
}                                   /* Fin de parpadearVerde. */

/*
 * Ficha de funcion: contarPulsos
 * Proposito : Cuenta las pulsaciones restantes durante ventanaMs milisegundos (contando la primera ya hecha).
 * Entradas  : int ventanaMs (duracion de la ventana en milisegundos).
 * Salidas   : int (total de pulsaciones registradas en el intento).
 * Efectos   : Lee el boton con antirrebote e imprime cada pulsacion en el monitor serie.
 */
static int contarPulsos(int ventanaMs) /* Cuenta pulsaciones en ventanaMs y devuelve el total. */
{
    int pulsos = 1;                 /* Inicia en 1 porque la primera pulsacion ya fue detectada y soltada. */
    long inicio = tiempo_ms();      /* Marca el instante de inicio de la ventana en milisegundos. */
    int boton_actual = 0;           /* Lectura instantanea del boton. */
    int boton_anterior = 0;         /* Lectura previa del boton para detectar flanco de subida (0 -> 1). */

    printf("[CLAVE] Pulso 1 detectado. Ventana de %d ms activa...\n", ventanaMs); /* Avisa inicio de ventana. */
    fflush(stdout);                 /* Imprime de inmediato. */

    while ((tiempo_ms() - inicio) < (long)ventanaMs) { /* Mientras no haya vencido ventanaMs: */
        boton_actual = leer_boton(); /* Lee el estado actual del boton. */

        if (boton_actual == 1 && boton_anterior == 0) { /* Detecta flanco de subida (nueva pulsacion). */
            esperar_ms(30);         /* Antirrebote mecanico. */
            if (leer_boton() == 1) { /* Confirma que sigue presionado. */
                pulsos++;           /* Incrementa el contador local de pulsos. */
                printf("[CLAVE] Pulso %d detectado (tiempo: %ld ms).\n", pulsos, tiempo_ms() - inicio); /* Informa pulso. */
                fflush(stdout);     /* Muestra el pulso de inmediato. */
            }                       /* Fin de confirmacion antirrebote. */
        }                           /* Fin de deteccion de flanco. */

        boton_anterior = boton_actual; /* Actualiza lectura anterior. */
        esperar_ms(15);             /* Pausa breve de muestreo. */
    }                               /* Fin de ventana de tiempo. */

    printf("[RESUMEN] Pulsaciones recibidas: %d (clave: %d | bitacora: %d).\n", pulsos, CLAVE_PULSOS, PULSOS_BITACORA); /* Muestra resumen. */
    fflush(stdout);                 /* Imprime de inmediato. */
    return pulsos;                  /* Devuelve el total de pulsos contados. */
}                                   /* Fin de contarPulsos. */

/*
 * Ficha de funcion: imprimirHora
 * Proposito : Convierte milisegundos transcurridos a horas, minutos y segundos e imprime [hh:mm:ss].
 * Entradas  : long ms (milisegundos transcurridos desde el arranque).
 * Salidas   : Ninguna (void).
 * Efectos   : Imprime [hh:mm:ss] en stdout y llama a fflush(stdout).
 */
static void imprimirHora(long ms)   /* Formatea "ms" en [hh:mm:ss] y lo imprime. */
{
    long total_seg = ms / 1000L;    /* Convierte milisegundos a segundos totales. */
    int horas = (int)(total_seg / 3600L); /* Calcula horas completas. */
    int minutos = (int)((total_seg % 3600L) / 60L); /* Calcula minutos restantes. */
    int segundos = (int)(total_seg % 60L); /* Calcula segundos restantes. */

    printf("[%02d:%02d:%02d]", horas, minutos, segundos); /* Imprime en formato [hh:mm:ss] con dos digitos. */
    fflush(stdout);                 /* Asegura salida inmediata en pantalla. */
}                                   /* Fin de imprimirHora. */

/*
 * Ficha de funcion: mostrarLetreroInicial
 * Proposito : Imprime el letrero de la mision, la direccion %p de la cerradura, inicializa hardware y lista usuarios.
 * Entradas  : struct Cerradura *c, struct Usuario usuarios[], int totalUsuarios.
 * Salidas   : Ninguna (void).
 * Efectos   : Configura perifericos, muestra direccion %p y estado inicial, lista usuarios y deja cerrada en 0 deg.
 */
static void mostrarLetreroInicial(struct Cerradura *c, struct Usuario usuarios[], int totalUsuarios) /* Inicializa hardware, muestra %p y lista usuarios. */
{
    printf("=== CERRADURA NFC - MISION 18 (ALTAS EN VIVO) ===\n"); /* Letrero inicial. */
    if (c != NULL) {                /* Si se recibio direccion valida de cerradura: */
        printf("Direccion de cerradura (%%p): %p\n", (const void *)c); /* Imprime direccion de memoria de la cerradura. */
    }                               /* Fin de impresion de direccion. */
    fflush(stdout);                 /* Imprime de inmediato. */

    iniciar_leds();                 /* Configura LED verde (26) y LED rojo (27). */
    iniciar_boton();                /* Configura el boton (4). */
    iniciar_servo();                /* Configura el servomotor PWM (13). */
    iniciar_rc522();                /* Configura bus SPI y lector RC522. */

    mostrarUsuarios(usuarios, totalUsuarios); /* Lista los usuarios registrados al arrancar. */

    gpio_set_level(PIN_LED_ROJO, 1); /* Enciende LED rojo indicando estado inicial cerrado. */
    moverMotor(0);                  /* Mueve servo a 0 grados usando moverMotor(). */
}                                   /* Fin de mostrarLetreroInicial. */

/*
 * Ficha de funcion: esperar_ms
 * Proposito : Pausa la tarea de FreeRTOS durante ms milisegundos.
 * Entradas  : int ms (milisegundos a esperar).
 * Salidas   : Ninguna (void).
 * Efectos   : Suspende la tarea actual si ms > 0.
 */
static void esperar_ms(int ms)      /* Pausa en milisegundos usando vTaskDelay. */
{
    if (ms > 0) {                   /* Verifica que la duracion sea positiva. */
        vTaskDelay(pdMS_TO_TICKS((uint32_t)ms)); /* Convierte ms a ticks y espera. */
    }                               /* Fin del if. */
}                                   /* Fin de esperar_ms. */

/*
 * Ficha de funcion: tiempo_ms
 * Proposito : Devuelve los milisegundos transcurridos desde que arranco el ESP32.
 * Entradas  : Ninguna (void).
 * Salidas   : long (milisegundos transcurridos).
 * Efectos   : Lee el temporizador de alta resolucion de ESP-IDF.
 */
static long tiempo_ms(void)         /* Obtiene milisegundos transcurridos desde el encendido. */
{
    return (long)(esp_timer_get_time() / 1000LL); /* Convierte microsegundos a milisegundos. */
}                                   /* Fin de tiempo_ms. */

/*
 * Ficha de funcion: iniciar_leds
 * Proposito : Configura los pines GPIO del LED verde (26) y del LED rojo (27) como salida y los apaga.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Inicializa PIN_LED_VERDE y PIN_LED_ROJO en 0.
 */
static void iniciar_leds(void)      /* Configura pines de LEDs (verde=26, rojo=27). */
{
    gpio_reset_pin(PIN_LED_VERDE);  /* Limpia configuracion previa del LED verde (GPIO 26). */
    gpio_set_direction(PIN_LED_VERDE, GPIO_MODE_OUTPUT); /* Configura como salida. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga al inicio. */

    gpio_reset_pin(PIN_LED_ROJO);   /* Limpia configuracion previa del LED rojo (GPIO 27). */
    gpio_set_direction(PIN_LED_ROJO, GPIO_MODE_OUTPUT); /* Configura como salida. */
    gpio_set_level(PIN_LED_ROJO, 0);  /* Apaga al inicio. */
}                                   /* Fin de iniciar_leds. */

/*
 * Ficha de funcion: iniciar_boton
 * Proposito : Configura el pin del boton (GPIO 4) como entrada con resistencia pull-down interna.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Deja PIN_BOTON listo para leer 0 en reposo y 1 al presionar a VCC.
 */
static void iniciar_boton(void)     /* Configura pin del boton (GPIO 4). */
{
    gpio_reset_pin(PIN_BOTON);      /* Limpia configuracion previa del boton (GPIO 4). */
    gpio_set_direction(PIN_BOTON, GPIO_MODE_INPUT); /* Configura como entrada digital. */
    gpio_pullup_dis(PIN_BOTON);     /* Desactiva pull-up interna. */
    gpio_pulldown_en(PIN_BOTON);    /* Activa pull-down interna. */
}                                   /* Fin de iniciar_boton. */

/*
 * Ficha de funcion: leer_boton
 * Proposito : Lee el nivel logico del boton y devuelve 1 si esta presionado o 0 si esta suelto.
 * Entradas  : Ninguna (void).
 * Salidas   : int (1 presionado, 0 suelto).
 * Efectos   : Lee el estado digital de PIN_BOTON.
 */
static int leer_boton(void)         /* Devuelve 1 si el boton esta presionado (nivel 1) o 0 si no. */
{
    if (gpio_get_level(PIN_BOTON) == 1) { /* Comprueba nivel alto (1). */
        return 1;                   /* Retorna 1 cuando esta presionado. */
    }                               /* Fin del if. */
    return 0;                       /* Retorna 0 cuando no esta presionado. */
}                                   /* Fin de leer_boton. */

/*
 * Ficha de funcion: iniciar_servo
 * Proposito : Configura el temporizador y canal PWM (LEDC) a 50 Hz para el servomotor.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Prepara PIN_SERVO para recibir pulsos PWM.
 */
static void iniciar_servo(void)     /* Configura PWM a 50 Hz para el servo. */
{
    ledc_timer_config_t timer_conf = { /* Configuracion del temporizador PWM. */
        .speed_mode = LEDC_LOW_SPEED_MODE, /* Modo de baja velocidad. */
        .duty_resolution = LEDC_TIMER_14_BIT, /* Resolucion de 14 bits (0..16383). */
        .timer_num = LEDC_TIMER_0,  /* Temporizador 0. */
        .freq_hz = 50,              /* Frecuencia de 50 Hz (periodo de 20 ms). */
        .clk_cfg = LEDC_AUTO_CLK    /* Reloj automatico. */
    };                              /* Fin de timer_conf. */
    ledc_timer_config(&timer_conf); /* Aplica configuracion de temporizador. */

    ledc_channel_config_t canal_conf = { /* Configuracion del canal PWM. */
        .gpio_num = PIN_SERVO,      /* Pin del servo. */
        .speed_mode = LEDC_LOW_SPEED_MODE, /* Modo de baja velocidad. */
        .channel = LEDC_CHANNEL_0,  /* Canal 0. */
        .timer_sel = LEDC_TIMER_0,  /* Enlazado al temporizador 0. */
        .duty = 0,                  /* Duty inicial 0. */
        .hpoint = 0                 /* Punto inicial 0. */
    };                              /* Fin de canal_conf. */
    ledc_channel_config(&canal_conf); /* Aplica configuracion de canal. */
}                                   /* Fin de iniciar_servo. */

/*
 * Ficha de funcion: rc522_escribir_reg
 * Proposito : Escribe un byte en un registro interno del lector MFRC522 por SPI.
 * Entradas  : uint8_t reg (direccion de registro), uint8_t val (valor de 8 bits a escribir).
 * Salidas   : Ninguna (void).
 * Efectos   : Envia una trama SPI de escritura hacia el chip RC522.
 */
static void rc522_escribir_reg(uint8_t reg, uint8_t val) /* Escribe valor en registro del RC522. */
{
    uint8_t tx[2];                  /* Buffer de 2 bytes: direccion formateada y dato (declarado al inicio). */
    spi_transaction_t trans;        /* Estructura de transaccion SPI. */

    tx[0] = (uint8_t)((reg << 1) & 0x7E); /* En RC522, bit 0 en 0 indica escritura y bits 6..1 son la direccion. */
    tx[1] = val;                    /* Byte de datos a escribir. */

    memset(&trans, 0, sizeof(trans)); /* Limpia estructura de transaccion. */
    trans.length = 16;              /* Longitud de la transaccion en bits (2 bytes * 8 bits). */
    trans.tx_buffer = tx;           /* Apunta al buffer de transmision. */

    if (g_rc522_spi != NULL) {      /* Verifica que el dispositivo SPI este inicializado. */
        spi_device_polling_transmit(g_rc522_spi, &trans); /* Ejecuta transferencia SPI sincrona. */
    }                               /* Fin de verificacion de manejador SPI. */
}                                   /* Fin de rc522_escribir_reg. */

/*
 * Ficha de funcion: rc522_leer_reg
 * Proposito : Lee un byte de un registro interno del lector MFRC522 por SPI.
 * Entradas  : uint8_t reg (direccion de registro a leer).
 * Salidas   : uint8_t (byte leido del registro, o 0x00 si no hay comunicacion).
 * Efectos   : Envia direccion de lectura por SPI y recibe el byte de respuesta.
 */
static uint8_t rc522_leer_reg(uint8_t reg) /* Lee un byte de registro del RC522. */
{
    uint8_t tx[2];                  /* Buffer de salida: direccion con bit 0 en 1 (lectura) y byte dummy (declarado al inicio). */
    uint8_t rx[2];                  /* Buffer de entrada para recibir la respuesta del RC522. */
    spi_transaction_t trans;        /* Estructura de transaccion SPI. */

    tx[0] = (uint8_t)(((reg << 1) & 0x7E) | 0x80); /* Bit 7 en 1 indica lectura en el protocolo SPI del RC522. */
    tx[1] = 0x00;                   /* Byte dummy para generar los pulsos de reloj de lectura. */
    rx[0] = 0x00;                   /* Inicializa byte recibido 0. */
    rx[1] = 0x00;                   /* Inicializa byte recibido 1. */

    memset(&trans, 0, sizeof(trans)); /* Limpia estructura de transaccion. */
    trans.length = 16;              /* 16 bits (2 bytes). */
    trans.tx_buffer = tx;           /* Buffer de envio. */
    trans.rx_buffer = rx;           /* Buffer de recepcion. */

    if (g_rc522_spi != NULL) {      /* Si el dispositivo SPI esta listo: */
        if (spi_device_polling_transmit(g_rc522_spi, &trans) == ESP_OK) { /* Transmite y recibe por SPI: */
            return rx[1];           /* Devuelve el byte leido del registro. */
        }                           /* Fin de comprobacion ESP_OK. */
    }                               /* Fin de verificacion de manejador SPI. */
    return 0x00;                    /* Devuelve 0x00 si falla la comunicacion. */
}                                   /* Fin de rc522_leer_reg. */

/*
 * Ficha de funcion: iniciar_rc522
 * Proposito : Configura el bus SPI, el pin RST, lee VersionReg (0x37) y prepara los registros del lector RC522.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Inicializa bus SPI2_HOST, g_rc522_spi, antena RF y g_rc522_listo.
 */
static void iniciar_rc522(void)     /* Inicializa bus SPI, verifica version del chip y configura RC522. */
{
    spi_bus_config_t bus_cfg;       /* Configuracion del bus SPI (declarada al inicio). */
    spi_device_interface_config_t dev_cfg; /* Configuracion del esclavo RC522. */
    uint8_t tx_ctrl = 0;            /* Valor actual del registro TX_CONTROL. */
    uint8_t version = 0;            /* Valor leido del registro de version 0x37. */

    gpio_reset_pin(PIN_RC522_RST);  /* Reinicia pin RST del RC522. */
    gpio_set_direction(PIN_RC522_RST, GPIO_MODE_OUTPUT); /* Configura RST como salida. */
    gpio_set_level(PIN_RC522_RST, 0); /* Mantiene RST en bajo brevemente para reset fisico. */
    esperar_ms(20);                 /* Espera 20 ms. */
    gpio_set_level(PIN_RC522_RST, 1); /* Saca al RC522 de reset fisico. */
    esperar_ms(50);                 /* Espera estabilizacion del chip. */

    memset(&bus_cfg, 0, sizeof(bus_cfg)); /* Limpia configuracion del bus SPI. */
    bus_cfg.mosi_io_num = PIN_RC522_MOSI; /* Pin MOSI. */
    bus_cfg.miso_io_num = PIN_RC522_MISO; /* Pin MISO. */
    bus_cfg.sclk_io_num = PIN_RC522_SCK; /* Pin SCK. */
    bus_cfg.quadwp_io_num = -1;     /* No se usa QuadWP. */
    bus_cfg.quadhd_io_num = -1;     /* No se usa QuadHD. */
    bus_cfg.max_transfer_sz = 64;   /* Tamano maximo de transferencia en bytes. */

    if (spi_bus_initialize(SPI2_HOST, &bus_cfg, SPI_DMA_DISABLED) != ESP_OK) { /* Inicializa bus SPI2: */
        printf("[NFC] Aviso: no se pudo iniciar bus SPI para RC522.\n"); /* Informa si fallo el bus. */
        fflush(stdout);             /* Imprime de inmediato. */
        g_rc522_listo = 0;          /* Marca lector como no listo. */
        return;                     /* Sale de iniciar_rc522. */
    }                               /* Fin de comprobacion de bus SPI. */

    memset(&dev_cfg, 0, sizeof(dev_cfg)); /* Limpia configuracion del dispositivo RC522. */
    dev_cfg.clock_speed_hz = 1000000; /* Velocidad segura de 1 MHz para RC522. */
    dev_cfg.mode = 0;               /* Modo SPI 0 (CPOL=0, CPHA=0) requerido por MFRC522. */
    dev_cfg.spics_io_num = PIN_RC522_CS; /* Pin CS/SDA del RC522. */
    dev_cfg.queue_size = 1;         /* Cola de 1 transaccion. */

    if (spi_bus_add_device(SPI2_HOST, &dev_cfg, &g_rc522_spi) != ESP_OK) { /* Registra RC522 en bus SPI: */
        printf("[NFC] Aviso: no se pudo registrar dispositivo RC522.\n"); /* Informa fallo. */
        fflush(stdout);             /* Imprime de inmediato. */
        g_rc522_listo = 0;          /* Marca como no listo. */
        return;                     /* Sale de iniciar_rc522. */
    }                               /* Fin de registro de dispositivo. */

    rc522_escribir_reg(MFRC522_REG_COMMAND, MFRC522_CMD_SOFT_RESET); /* Envia soft reset al MFRC522. */
    esperar_ms(50);                 /* Espera a que termine el reset interno. */

    version = rc522_leer_reg(MFRC522_REG_VERSION); /* Lee registro de version 0x37 para comprobar enlace SPI. */
    printf("[NFC] VersionReg (0x37) = 0x%02X\n", (unsigned int)version); /* Muestra version detectada. */
    fflush(stdout);                 /* Imprime de inmediato. */

    if (version == 0x00 || version == 0xFF) { /* Si devuelve 0x00 o 0xFF, no hay respuesta valida por SPI/RST/3.3V: */
        printf("[NFC] Aviso: RC522 no responde en SPI (revisa 3.3V, GND, SDA=5, SCK=18, MOSI=23, MISO=19, RST=22).\n"); /* Diagnostico de conexion. */
        fflush(stdout);             /* Imprime de inmediato. */
        g_rc522_listo = 0;          /* Evita sondeos RF inutiles si el chip no responde. */
        return;                     /* Sale de iniciar_rc522. */
    }                               /* Fin de verificacion de version. */

    rc522_escribir_reg(MFRC522_REG_T_MODE, 0x8D); /* Configura temporizador automatico del RC522. */
    rc522_escribir_reg(MFRC522_REG_T_PRESCALER, 0x3E); /* Preescalador del temporizador. */
    rc522_escribir_reg(MFRC522_REG_T_RELOAD_LO, 30); /* Byte bajo de recarga del timer. */
    rc522_escribir_reg(MFRC522_REG_T_RELOAD_HI, 0); /* Byte alto de recarga del timer. */
    rc522_escribir_reg(MFRC522_REG_TX_AUTO, 0x40); /* Fuerza modulacion 100% ASK. */
    rc522_escribir_reg(MFRC522_REG_MODE, 0x3D); /* Valor inicial de CRC 0x6363. */

    tx_ctrl = rc522_leer_reg(MFRC522_REG_TX_CONTROL); /* Lee estado actual de las antenas. */
    if ((tx_ctrl & 0x03) != 0x03) { /* Si las antenas TX1 y TX2 no estan activas: */
        rc522_escribir_reg(MFRC522_REG_TX_CONTROL, (uint8_t)(tx_ctrl | 0x03)); /* Enciende antenas TX1 y TX2. */
    }                               /* Fin de activacion de antena. */

    g_rc522_listo = 1;              /* Marca el lector RC522 como listo para leer tarjetas. */
    printf("[NFC] Lector RC522 listo en SPI (CS=%d, RST=%d).\n", (int)PIN_RC522_CS, (int)PIN_RC522_RST); /* Confirma inicio. */
    fflush(stdout);                 /* Imprime de inmediato. */
}                                   /* Fin de iniciar_rc522. */

/*
 * Ficha de funcion: rc522_transceive
 * Proposito : Envia una trama de bytes por la antena RF del RC522 y espera respuesta usando esp_timer_get_time().
 * Entradas  : const uint8_t send_data[], int send_len, uint8_t back_data[], int *back_len_bytes, int tx_last_bits.
 * Salidas   : int (1 si recibio respuesta valida sin error; 0 si no hubo tarjeta o hubo timeout).
 * Efectos   : Escribe y lee registros FIFO y de interrupcion del MFRC522.
 */
static int rc522_transceive(const uint8_t send_data[], int send_len, uint8_t back_data[], int *back_len_bytes, int tx_last_bits) /* Intercambia trama RF con espera en us. */
{
    int i = 0;                      /* Contador de bucle (declarado al inicio). */
    int64_t inicio_us = 0;          /* Marca de tiempo en microsegundos al iniciar la espera. */
    int respondio = 0;              /* Vale 1 si llego interrupcion de recepcion o fin de comando. */
    uint8_t irq = 0;                /* Bandera de interrupcion del RC522. */
    uint8_t n = 0;                  /* Cantidad de bytes en FIFO. */
    uint8_t last_bits = 0;          /* Bits validos en el ultimo byte recibido. */

    if (g_rc522_listo == 0 || back_len_bytes == NULL) { /* Verifica que el lector este listo y puntero valido: */
        return 0;                   /* Retorna 0 si no se puede transmitir. */
    }                               /* Fin de validacion previa. */

    *back_len_bytes = 0;            /* Inicializa bytes recibidos en 0. */

    rc522_escribir_reg(MFRC522_REG_COM_IEN, 0x80 | 0x20 | 0x10); /* Habilita interrupciones RxIRq y IdleIRq. */
    rc522_escribir_reg(MFRC522_REG_COM_IRQ, 0x7F); /* Limpia banderas de interrupcion pendientes. */
    rc522_escribir_reg(MFRC522_REG_CONTROL, 0x80); /* FlushFIFO: limpia el buffer FIFO del RC522. */
    rc522_escribir_reg(MFRC522_REG_COMMAND, MFRC522_CMD_IDLE); /* Pone el chip en estado IDLE. */

    for (i = 0; i < send_len; i++) { /* Carga cada byte a transmitir en el FIFO: */
        rc522_escribir_reg(MFRC522_REG_FIFO_DATA, send_data[i]); /* Escribe byte en FIFO. */
    }                               /* Fin de carga de FIFO. */

    rc522_escribir_reg(MFRC522_REG_BIT_FRAMING, (uint8_t)(tx_last_bits & 0x07)); /* Configura bits del ultimo byte (7 para REQA, 0 para completo). */
    rc522_escribir_reg(MFRC522_REG_COMMAND, MFRC522_CMD_TRANSCEIVE); /* Inicia transmision y recepcion RF. */
    rc522_escribir_reg(MFRC522_REG_BIT_FRAMING, (uint8_t)(0x80 | (tx_last_bits & 0x07))); /* StartSend=1 para disparar el envio. */

    inicio_us = esp_timer_get_time(); /* Captura instante inicial en microsegundos. */
    while ((esp_timer_get_time() - inicio_us) < 25000LL) { /* Espera hasta 25 ms con temporizador de alta precision: */
        irq = rc522_leer_reg(MFRC522_REG_COM_IRQ); /* Lee registro de interrupciones. */
        if ((irq & 0x30) != 0) {    /* RxIRq (0x20) o IdleIRq (0x10) indican respuesta recibida: */
            respondio = 1;          /* Marca que hubo respuesta. */
            break;                  /* Sale del bucle de espera. */
        }                           /* Fin de comprobacion de interrupcion. */
    }                               /* Fin de espera en microsegundos. */

    rc522_escribir_reg(MFRC522_REG_BIT_FRAMING, 0x00); /* Restaura TxLastBits a 0 para siguientes tramas. */

    if (respondio == 0 || (irq & 0x01) != 0) { /* Si no respondio en 25 ms o hubo timeout del timer interno: */
        return 0;                   /* Indica que no hay tarjeta respondiendo. */
    }                               /* Fin de verificacion de respuesta. */

    n = rc522_leer_reg(MFRC522_REG_FIFO_LEVEL); /* Lee cuantos bytes llegaron al FIFO. */
    last_bits = (uint8_t)(rc522_leer_reg(MFRC522_REG_CONTROL) & 0x07); /* Lee bits validos del ultimo byte. */

    if (n > 0) {                    /* Si hay bytes disponibles en el FIFO: */
        int bytes_a_leer = (int)n;  /* Cantidad de bytes a extraer. */
        if (bytes_a_leer > 16) {    /* Limita al tamano maximo de back_data. */
            bytes_a_leer = 16;      /* Evita desbordamiento de buffer. */
        }                           /* Fin de limite de tamano. */
        for (i = 0; i < bytes_a_leer; i++) { /* Extrae cada byte del FIFO: */
            back_data[i] = rc522_leer_reg(MFRC522_REG_FIFO_DATA); /* Lee byte de respuesta. */
        }                           /* Fin de lectura de FIFO. */
        if (last_bits != 0) {       /* Calcula cantidad total de bits recibidos si aplica. */
            *back_len_bytes = ((int)n - 1) * 8 + (int)last_bits; /* Convierte bytes y bits parciales a bits. */
        } else {                    /* Si todos los bytes estan completos: */
            *back_len_bytes = (int)n * 8; /* Convierte bytes a bits. */
        }                           /* Fin de calculo de longitud. */
        return 1;                   /* Indica respuesta recibida correctamente. */
    }                               /* Fin de lectura con n > 0. */

    return 0;                       /* Devuelve 0 si no hubo bytes en FIFO. */
}                                   /* Fin de rc522_transceive. */

/*
 * Ficha de funcion: leer_tarjeta
 * Proposito : Detecta si hay una tarjeta NFC en el RC522, obtiene su UID en mayusculas y lo guarda en uid[].
 * Entradas  : char uid[] (buffer de salida), int tamMax (capacidad maxima de uid[], ej. 15).
 * Salidas   : int (1 si se leyo una tarjeta y se guardo su UID; 0 si no hay tarjeta presente).
 * Efectos   : Escribe el UID hexadecimal en mayusculas (con '\0' al final) en uid[] cuando hay tarjeta.
 */
static int leer_tarjeta(char uid[], int tamMax) /* Lee UID de tarjeta RC522 en mayusculas; devuelve 1 si hay tarjeta o 0 si no. */
{
    uint8_t reqa[1];                /* Comando REQA de 1 byte (declarado al inicio). */
    uint8_t tag_type[2];            /* Respuesta ATQA de la tarjeta. */
    int back_bits = 0;              /* Bits recibidos en la respuesta. */
    uint8_t anticoll[2];            /* Comando de anticolision CL1 (0x93, 0x20). */
    uint8_t ser_num[5];             /* 4 bytes de UID + 1 byte BCC (XOR de verificacion). */
    int pos = 0;                    /* Posicion actual en la cadena uid[]. */
    int i = 0;                      /* Contador de bytes del UID. */

    if (uid == NULL || tamMax <= 1 || g_rc522_listo == 0) { /* Verifica parametros y estado del lector: */
        return 0;                   /* Retorna 0 si no es posible leer. */
    }                               /* Fin de validacion. */

    reqa[0] = PICC_CMD_REQA;        /* Prepara comando REQA (0x26) para detectar tarjetas. */
    if (rc522_transceive(reqa, 1, tag_type, &back_bits, 7) == 0) { /* REQA usa 7 bits; si no responde, no hay tarjeta: */
        return 0;                   /* Retorna 0 (sin tarjeta en campo RF). */
    }                               /* Fin de comprobacion REQA. */

    anticoll[0] = PICC_CMD_ANTICOLL_CL1; /* Comando anticolision nivel 1 (0x93). */
    anticoll[1] = 0x20;             /* NVB = 0x20 (solicita el UID completo de 4 bytes). */
    if (rc522_transceive(anticoll, 2, ser_num, &back_bits, 0) == 0 || back_bits < 40) { /* Lee UID + BCC (40 bits): */
        printf("[NFC] Aviso: tarjeta detectada en REQA pero fallo anticolision (bits=%d).\n", back_bits); /* Diagnostico de anticolision. */
        fflush(stdout);             /* Imprime de inmediato. */
        return 0;                   /* Retorna 0 si no se pudo leer el UID completo. */
    }                               /* Fin de anticolision. */

    if ((uint8_t)(ser_num[0] ^ ser_num[1] ^ ser_num[2] ^ ser_num[3]) != ser_num[4]) { /* Verifica byte BCC: */
        printf("[NFC] Aviso: error de checksum BCC al leer UID.\n"); /* Diagnostico de checksum. */
        fflush(stdout);             /* Imprime de inmediato. */
        return 0;                   /* Descarta lectura si el checksum BCC no coincide. */
    }                               /* Fin de verificacion BCC. */

    uid[0] = '\0';                  /* Inicia cadena vacia. */
    for (i = 0; i < 4 && (pos + 2) < tamMax; i++) { /* Convierte los 4 bytes del UID a texto hexadecimal: */
        pos += snprintf(&uid[pos], (size_t)(tamMax - pos), "%02X", ser_num[i]); /* Escribe 2 caracteres hex por byte. */
    }                               /* Fin de formateo hexadecimal. */
    uid[tamMax - 1] = '\0';         /* Garantiza terminador nulo '\0' dentro de tamMax. */
    aMayusculas(uid);               /* Asegura que el UID quede en mayusculas. */

    return 1;                       /* Retorna 1 indicando que se leyo una tarjeta valida. */
}                                   /* Fin de leer_tarjeta. */

/*
 * Ficha de funcion: barridoAbrirSuaveConBarra
 * Proposito : Mueve el servo de 0 a 90 grados de 10 en 10 usando moverMotor() e imprime barra con '#' y %.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Mueve el servo progresivamente e imprime en monitor serie con fflush(stdout).
 */
static void barridoAbrirSuaveConBarra(void) /* Barrido de apertura con barra y porcentaje. */
{
    int angulo = 0;                 /* Angulo actual del ciclo externo. */
    int bloques = 0;                /* Cantidad de '#' a imprimir (angulo / 10). */
    int b = 0;                      /* Contador del ciclo interno. */
    int porcentaje = 0;             /* Porcentaje de apertura (0..100). */

    printf("[SERVO] Apertura suave con barra de progreso (0 -> 90 deg):\n"); /* Encabezado. */
    fflush(stdout);                 /* Imprime de inmediato. */

    for (angulo = 0; angulo <= 90; angulo += PASO_GRADOS) { /* Recorre de 0 a 90 de 10 en 10. */
        moverMotor(angulo);         /* Mueve servo usando la funcion unificada moverMotor(). */
        bloques = angulo / 10;      /* Calcula cantidad de '#'. */
        porcentaje = angulo * 100 / 90; /* Calcula porcentaje de apertura. */

        printf("  %2d deg: ", angulo); /* Imprime angulo. */
        for (b = 0; b < bloques; b++) { /* Imprime "bloques" caracteres '#'. */
            printf("#");            /* Caracter de barra. */
        }                           /* Fin del ciclo interno. */
        printf(" %3d%%\n", porcentaje); /* Imprime porcentaje al final. */
        fflush(stdout);             /* Fuerza salida inmediata. */
        esperar_ms(PAUSA_ABRIR_MS); /* Pausa corta entre pasos. */
    }                               /* Fin del ciclo externo. */
}                                   /* Fin de barridoAbrirSuaveConBarra. */

/*
 * Ficha de funcion: barridoCerrarSuave
 * Proposito : Mueve el servo de 90 a 0 grados de 10 en 10 usando moverMotor() con cierre mas lento.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Mueve el servo de 90 a 0 grados e imprime cada paso en monitor serie.
 */
static void barridoCerrarSuave(void) /* Barrido de cierre suave mas lento. */
{
    int angulo = 90;                /* Angulo inicial del cierre. */
    printf("[SERVO] Cierre suave (90 -> 0 deg, pausa %d ms por paso)...\n", PAUSA_CERRAR_MS); /* Aviso cierre. */
    fflush(stdout);                 /* Imprime de inmediato. */

    for (angulo = 90; angulo >= 0; angulo -= PASO_GRADOS) { /* Retrocede de 90 a 0 de 10 en 10. */
        moverMotor(angulo);         /* Mueve servo usando moverMotor(). */
        printf("  -> Angulo: %2d deg (%d us)\n", angulo, pulsoDesdeAngulo(angulo)); /* Usa pulsoDesdeAngulo para mostrar us. */
        fflush(stdout);             /* Imprime de inmediato. */
        esperar_ms(PAUSA_CERRAR_MS); /* Pausa mayor para cierre mas lento. */
    }                               /* Fin del for. */
}                                   /* Fin de barridoCerrarSuave. */

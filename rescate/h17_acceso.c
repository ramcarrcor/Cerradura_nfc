/*
 * Archivo:     acceso.c          Punto de rescate: hora 17
 * Proyecto:    Cerradura inteligente NFC
 * Descripcion: Apuntadores: el estado de la cerradura es una struct
 *              que las funciones modifican a traves de su direccion
 *              (&cerradura) usando el operador ->.
 */
#include <stdio.h>
#include <string.h>
#include "hardware.h"

#define CLAVE_PULSOS    3
#define VENTANA_MS      3000
#define MAX_FALLIDOS    3
#define ANGULO_ABIERTO  90
#define PULSOS_BITACORA 5
#define MAX_BITACORA    10
#define MAX_USUARIOS    10
#define UID_LEN         15

struct Usuario {
    char uid[UID_LEN];
    char nombre[30];
    int accesos;
    int esAdmin;                       /* 1 = puede registrar tarjetas */
};

struct Registro {
    long tiempo;
    char uid[UID_LEN];                 /* "PULSOS" si fue con el boton */
    int permitido;
};

struct Cerradura {
    int fallidos;                      /* intentos fallidos seguidos */
    int bloqueos;                      /* veces que se ha bloqueado */
    int aperturas;                     /* veces que ha abierto */
};

void mostrarBanner(void);
int contarPulsos(int ventanaMs);
int pulsoDesdeAngulo(int angulo);
void moverMotor(int angulo);
void abrirPuerta(int segundosAbierta);
void parpadearRojo(int veces, int ms);
void bloquear(int segundos);
void imprimirHora(long ms);
void aMayusculas(char texto[]);
int buscarUsuario(struct Usuario lista[], int n, const char uid[]);
void registrarEvento(struct Registro bit[], int *total, const char uid[], int permitido);
void registrarFallo(struct Cerradura *c);
void registrarApertura(struct Cerradura *c, struct Usuario *u);
void mostrarEstado(struct Cerradura c);
void mostrarUsuario(struct Usuario u);
void mostrarUsuarios(struct Usuario lista[], int n);
void mostrarBitacora(struct Registro bit[], int total, struct Usuario lista[], int n);

int main(void)
{
    int pulsos, pos;
    char uid[UID_LEN];
    struct Usuario usuarios[MAX_USUARIOS] = {
        {"A1B2C3D4", "Profesor", 0, 1},
        {"04A3B2C1", "Laboratorio", 0, 0}
    };
    int nUsuarios = 2;
    struct Registro bitacora[MAX_BITACORA];
    int total = 0;
    struct Cerradura cerradura = {0, 0, 0};

    iniciarHardware();
    mostrarBanner();
    mostrarUsuarios(usuarios, nUsuarios);
    printf("La cerradura vive en la direccion %p\n", (void *)&cerradura);
    moverMotor(0);

    while (1) {
        if (leerTarjeta(uid)) {
            aMayusculas(uid);
            imprimirHora(tiempoMs());
            pos = buscarUsuario(usuarios, nUsuarios, uid);
            registrarEvento(bitacora, &total, uid, pos != -1);
            if (pos != -1) {
                registrarApertura(&cerradura, &usuarios[pos]);
            } else {
                printf("Tarjeta %s no registrada\n", uid);
                registrarFallo(&cerradura);
            }
        } else if (leerBoton()) {
            while (leerBoton()) {
                esperar(10);
            }
            pulsos = contarPulsos(VENTANA_MS);
            if (pulsos == PULSOS_BITACORA) {
                mostrarBitacora(bitacora, total, usuarios, nUsuarios);
                mostrarEstado(cerradura);
            } else {
                registrarEvento(bitacora, &total, "PULSOS", pulsos == CLAVE_PULSOS);
                if (pulsos == CLAVE_PULSOS) {
                    registrarApertura(&cerradura, NULL);
                } else {
                    registrarFallo(&cerradura);
                }
            }
        }
        esperar(20);
    }
    return 0;
}

/*
 * registrarEvento: guarda un intento en la bitacora circular.
 * Recibe el total por referencia (int *) y lo incrementa ella misma.
 */
void registrarEvento(struct Registro bit[], int *total, const char uid[], int permitido)
{
    int k = *total % MAX_BITACORA;

    bit[k].tiempo = tiempoMs();
    strcpy(bit[k].uid, uid);
    bit[k].permitido = permitido;
    *total = *total + 1;
}

/*
 * registrarFallo: actualiza el estado de la cerradura A TRAVES de su
 * direccion. c->fallidos es lo mismo que (*c).fallidos.
 */
void registrarFallo(struct Cerradura *c)
{
    c->fallidos = c->fallidos + 1;
    printf("Acceso negado (%d de %d)\n", c->fallidos, MAX_FALLIDOS);
    parpadearRojo(1, 1000);
    if (c->fallidos >= MAX_FALLIDOS) {
        c->bloqueos = c->bloqueos + 1;
        bloquear(10);
        c->fallidos = 0;
    }
}

/*
 * registrarApertura: suma el acceso al usuario (si lo hay) y a la
 * cerradura, y abre. u puede ser NULL cuando se abre con pulsos.
 */
void registrarApertura(struct Cerradura *c, struct Usuario *u)
{
    if (u != NULL) {
        u->accesos = u->accesos + 1;
        printf("Hola, %s (acceso %d)\n", u->nombre, u->accesos);
    }
    c->aperturas = c->aperturas + 1;
    c->fallidos = 0;
    abrirPuerta(3);
}

/* mostrarEstado: resumen de la cerradura. */
void mostrarEstado(struct Cerradura c)
{
    printf("Aperturas: %d | Bloqueos: %d | Fallidos seguidos: %d\n",
           c.aperturas, c.bloqueos, c.fallidos);
}

/* mostrarUsuario: recibe una COPIA del usuario y la imprime. */
void mostrarUsuario(struct Usuario u)
{
    printf("%-12s %-10s accesos: %2d %s\n", u.nombre, u.uid, u.accesos, u.esAdmin ? "(admin)" : "");
}

void mostrarUsuarios(struct Usuario lista[], int n)
{
    int i;

    printf("--- %d usuarios registrados ---\n", n);
    for (i = 0; i < n; i++) {
        mostrarUsuario(lista[i]);
    }
}

/* mostrarBitacora: ultimos eventos, con el nombre si la tarjeta existe. */
void mostrarBitacora(struct Registro bit[], int total, struct Usuario lista[], int n)
{
    int i, k, pos;

    printf("--- Bitacora ---\n");
    for (i = total > MAX_BITACORA ? total - MAX_BITACORA : 0; i < total; i++) {
        k = i % MAX_BITACORA;
        pos = buscarUsuario(lista, n, bit[k].uid);
        imprimirHora(bit[k].tiempo);
        printf("%-12s %s\n", pos != -1 ? lista[pos].nombre : bit[k].uid,
               bit[k].permitido ? "ABRIO" : "negado");
    }
}

/*
 * buscarUsuario: busca una tarjeta en la lista de usuarios.
 * Recibe:   lista de usuarios, cantidad n, UID a buscar.
 * Devuelve: posicion del usuario, o -1 si no esta registrado.
 */
int buscarUsuario(struct Usuario lista[], int n, const char uid[])
{
    int i;

    for (i = 0; i < n; i++) {
        if (strcmp(lista[i].uid, uid) == 0) {
            return i;
        }
    }
    return -1;
}

/*
 * aMayusculas: convierte 'a'..'f' (y toda letra minuscula) a mayuscula.
 * Un char es un numero: 'a' - 'A' es la distancia entre ambos alfabetos.
 */
void aMayusculas(char texto[])
{
    int i;

    for (i = 0; texto[i] != '\0'; i++) {
        if (texto[i] >= 'a' && texto[i] <= 'z') {
            texto[i] = (char)(texto[i] - ('a' - 'A'));
        }
    }
}

void mostrarBanner(void)
{
    printf("==============================\n");
    printf("   CERRADURA NFC  v1.7\n");
    printf("==============================\n");
}

/*
 * contarPulsos: cuenta las presiones del boton durante ventanaMs.
 * Recibe:   duracion de la ventana en milisegundos.
 * Devuelve: pulsos contados, incluida la primera presion.
 */
int contarPulsos(int ventanaMs)
{
    int pulsos = 1;
    long inicio = tiempoMs();

    while (tiempoMs() - inicio < ventanaMs) {
        if (leerBoton()) {
            pulsos = pulsos + 1;
            while (leerBoton()) {
                esperar(10);
            }
        }
        esperar(20);
    }
    return pulsos;
}

/*
 * pulsoDesdeAngulo: traduce grados (0 a 180) a microsegundos
 * (500 a 2500) para el servo SG90.
 */
int pulsoDesdeAngulo(int angulo)
{
    return 500 + angulo * 2000 / 180;
}

void moverMotor(int angulo)
{
    servoPulso(pulsoDesdeAngulo(angulo));
}

/* abrirPuerta: abre con barrido, espera los segundos indicados y cierra. */
void abrirPuerta(int segundosAbierta)
{
    int angulo;

    printf("Acceso permitido\n");
    ledVerde(1);
    for (angulo = 0; angulo <= ANGULO_ABIERTO; angulo += 10) {
        moverMotor(angulo);
        esperar(50);
    }
    esperar(segundosAbierta * 1000);
    for (angulo = ANGULO_ABIERTO; angulo >= 0; angulo -= 10) {
        moverMotor(angulo);
        esperar(50);
    }
    ledVerde(0);
}

/* parpadearRojo: 'veces' destellos de 'ms' milisegundos. */
void parpadearRojo(int veces, int ms)
{
    int i;

    for (i = 0; i < veces; i++) {
        ledRojo(1);
        esperar(ms);
        ledRojo(0);
        esperar(ms / 2);
    }
}

/* bloquear: alarma y cuenta regresiva de 'segundos'. */
void bloquear(int segundos)
{
    int i, ronda;

    for (ronda = 0; ronda < 3; ronda++) {
        parpadearRojo(3, 100);
        esperar(400);
    }
    printf("BLOQUEADA: ");
    for (i = segundos; i > 0; i--) {
        printf("%d ", i);
        fflush(stdout);
        parpadearRojo(1, 600);
        esperar(100);
    }
    printf("\nDesbloqueada\n");
}

/* imprimirHora: muestra ms como [hh:mm:ss] desde el encendido. */
void imprimirHora(long ms)
{
    long s = ms / 1000;

    printf("[%02ld:%02ld:%02ld] ", s / 3600, s % 3600 / 60, s % 60);
}

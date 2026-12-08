/*
 * Archivo:     acceso.c
 * Equipo:      (Manuel Alejandro Ibarra Flores -  David Alejandro Gomez Perez )
 * Fecha:       (2026-12-08)
 * Descripcion: Cerradura inteligente NFC. Este es el UNICO archivo que
 *              escribe el equipo; se prueba en Dev-C++ y se carga en
 *              el ESP32 sin cambiar una coma.
 */
#include <stdio.h>

/* Variables con los pines del ESP32 */
int led_Verde = 25;
int led_Rojo  = 26;
int pin_Senñal = 27;

/* Si se sube al ESP32 usa sus pines; si es en Dev-C++ lo simula en pantalla */
#ifdef ESP32
    #include <Arduino.h>
    void iniciarHardware() { pinMode(led_Verde, OUTPUT); pinMode(led_Rojo, OUTPUT); pinMode(pin_Señal, INPUT); }
    int leer() { return digitalRead(pin_Señal); }
    void prender(int pin) { digitalWrite(pin, HIGH); }
#else
    void iniciarHardware() {}
    int leer() { int s; printf("Escribe 1 para mandar senal: "); scanf("%d", &s); return s; }
    void prender(int pin) { printf("LED en pin %d ENCENDIDO\n", pin); }
#endif

int main(void)
{
    iniciarHardware();
    printf("=== CERRADURA NFC ===\n");

    while (1)
    {
        if (leer() == 1)      /* Si llega cualquier señal */
        {
            prender(led_Verde); /* Prende LED verde */
            prender(led_Rojo);  /* Prende LED rojo  */
            break;
        }
    }

    return 0;
}

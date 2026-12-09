/*
 * Archivo:     acceso.c          Punto de rescate: hora 5
 * Proyecto:    Cerradura inteligente NFC
 * Descripcion: La cerradura evalua una condicion de acceso con
 *              operadores relacionales y logicos (resultado 0 o 1).
 */
#include <stdio.h>
#include "hardware.h"

int main(void)
{
    int presionado, sistemaActivo, enHorario, acceso;
    int horaSimulada = 9;              /* luego vendra de un reloj */

    iniciarHardware();
    printf("=== CERRADURA NFC v0.5 ===\n");
    printf("Manten presionado el boton (o tecla b en la PC)...\n");
    esperar(3000);

    presionado = leerBoton();
    sistemaActivo = 1;
    enHorario = horaSimulada >= 7 && horaSimulada < 21;
    acceso = presionado && sistemaActivo && enHorario;

    printf("presionado    = %d\n", presionado);
    printf("enHorario     = %d\n", enHorario);
    printf("acceso        = %d\n", acceso);
    printf("!acceso       = %d\n", !acceso);
    return 0;
}

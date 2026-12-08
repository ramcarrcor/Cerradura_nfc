# Misión 2: Primer parpadeo

*Versión 1.5 (2026-12-08)*

**Requisito** 1: al encender, la cerradura muestra un letrero.

**Objetivo:** Escribir su primer programa, probarlo en Dev-C++ y verlo funcionar en la placa.

**Lo que necesitan:** `printf`, `iniciarHardware()`, `ledVerde()`, `ledRojo()`, `esperar()`. Conecten los dos LEDs con su resistencia.

## Pasos sugeridos

1. Agreguen el encabezado de documentación al inicio de `acceso.c`.
2. Llamen a `iniciarHardware();` como primera instrucción de `main`.
3. Muestren un letrero con `printf`.
4. Hagan parpadear tres veces el LED verde (encender, esperar, apagar, esperar) y dejen el rojo encendido al final.
5. Prueben en Dev-C++, suban a GitHub y lleven la placa a la estación.

## Pistas

- Todavía no conocen los ciclos: está bien repetir las líneas.
- Si el LED no enciende en la placa, revisen la pata larga y el pin en `pines.h` antes de tocar el código.

## Listo cuando

- [ ] Compila sin errores en Dev-C++.
- [ ] En la placa se ven tres parpadeos verdes y el rojo queda encendido.

## Reto opcional

Hagan una secuencia que alterne verde y rojo como semáforo.

## Al terminar

Suban `acceso.c` a GitHub con el mensaje:

```
hora 2: letrero y tres parpadeos
```

Después, en un commit aparte, el piloto sube a `ejercicios/` el ejercicio rápido de cada integrante, con el nombre `h02_hola_nombre.c` (por ejemplo `h02_hola_ana.c`). Mensaje sugerido: `hora 2: ejercicios rapidos`.

Si se atrasaron, al empezar la siguiente hora encontrarán la versión oficial en `rescate/h02_acceso.c`.

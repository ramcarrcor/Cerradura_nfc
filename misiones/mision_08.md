# Misión 8: La clave de pulsos

*Versión 1.3 (2026-12-08)*

**Requisitos** 4 y 5: clave de pulsos y bloqueo tras tres fallos.

**Objetivo:** Que la cerradura nunca se apague y abra con una clave de 3 pulsaciones en 3 segundos.

**Lo que necesitan:** `while`, `do-while`, `tiempoMs()`, contadores.

## Pasos sugeridos

1. Envuelvan todo en `while (1)`: la cerradura queda siempre atenta.
2. Con un `do-while`, esperen la primera pulsación; luego esperen a que suelten el botón.
3. Cuenten las pulsaciones durante los 3 segundos siguientes.
4. Si fueron 3, abran. Si no, sumen un fallo; al tercer fallo seguido, bloqueen 10 segundos con el rojo encendido.

## Pistas

- Si no esperan a que suelten el botón, una sola pulsación larga cuenta muchas veces.
- `tiempoMs() - inicio` dice cuánto tiempo ha pasado.

## Listo cuando

- [ ] Con 3 pulsos abre; con 2 o 4, niega.
- [ ] Tres fallos seguidos bloquean; un acierto reinicia la cuenta.

## Reto opcional

Hagan que la clave sea de 4 pulsos y que cambiarla sea modificar un `#define`.

## Al terminar

Suban `acceso.c` a GitHub con el mensaje:

```
hora 8: clave de pulsos y bloqueo
```

Si se atrasaron, al empezar la siguiente hora encontrarán la versión oficial en `rescate/h08_acceso.c`.

# Misión 17: El estado de la cerradura

*Versión 1.3 (2026-12-08)*

**Requisitos** 4 y 8 con el estado guardado en un solo lugar.

**Objetivo:** Modificar el estado de la cerradura a través de su dirección.

**Lo que necesitan:** Apuntadores, `&`, `*`, `->`.

## Pasos sugeridos

1. Definan `struct Cerradura` con fallidos, bloqueos y aperturas.
2. `registrarFallo(struct Cerradura *c)` suma el fallo y bloquea al tercero.
3. `registrarApertura(struct Cerradura *c, struct Usuario *u)` suma un acceso al usuario y una apertura a la cerradura.
4. Impriman la dirección de la cerradura con `%p` y muestren su estado junto con la bitácora.

## Pistas

- `c->fallidos` es lo mismo que `(*c).fallidos`.
- Si la función recibe una copia en lugar de la dirección, el contador nunca sube.

## Listo cuando

- [ ] Los contadores de la cerradura suben correctamente.
- [ ] Pueden explicar qué es lo que imprime `%p`.

## Reto opcional

Agreguen a la cerradura el UID del último intento fallido.

## Al terminar

Suban `acceso.c` a GitHub con el mensaje:

```
hora 17: estado de la cerradura con apuntadores
```

Si se atrasaron, al empezar la siguiente hora encontrarán la versión oficial en `rescate/h17_acceso.c`.

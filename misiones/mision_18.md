# Misión 18: Altas en vivo

*Versión 1.3 (2026-12-08)*

**Requisito** 9: dar de alta tarjetas sin reprogramar.

**Objetivo:** Que la tarjeta de administrador permita registrar una tarjeta nueva en los 10 segundos siguientes.

**Lo que necesitan:** Paso por referencia, `sprintf`, `strcpy`.

## Pasos sugeridos

1. `agregarUsuario(lista, &n, uid, nombre)` agrega un usuario y aumenta `n` a través de su dirección.
2. Agreguen a `struct Cerradura` un campo con la hora hasta la que dura el modo registro.
3. Al pasar una tarjeta admin, activen el modo registro por 10 segundos.
4. En modo registro, una tarjeta desconocida se registra como `Invitado` más un número.
5. Junten la lógica de la tarjeta en una función `procesarTarjeta`.

## Pistas

- `sprintf(nombre, "Invitado%d", n)` escribe en una cadena como `printf` escribe en pantalla.
- ¿Qué pasa si la lista ya está llena?

## Listo cuando

- [ ] Con la tarjeta admin y luego una nueva, la nueva queda registrada y abre después.
- [ ] Pasados 10 segundos, una tarjeta desconocida vuelve a contar como fallo.

## Reto opcional

Permitan dar de baja una tarjeta con otro gesto del administrador.

## Al terminar

Suban `acceso.c` a GitHub con el mensaje:

```
hora 18: altas de tarjetas en vivo
```

Si se atrasaron, al empezar la siguiente hora encontrarán la versión oficial en `rescate/h18_acceso.c`.

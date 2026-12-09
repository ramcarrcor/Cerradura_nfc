# Misión 15: Usuarios con nombre

*Versión 1.3 (2026-12-08)*

**Requisito** 8: la cerradura sabe quién entra.

**Objetivo:** Agrupar los datos de cada usuario y de cada registro en `struct`.

**Lo que necesitan:** `struct`, el operador punto, arreglos de `struct`.

## Pasos sugeridos

1. Definan `struct Usuario` con UID, nombre, número de accesos y si es administrador.
2. Definan `struct Registro` con hora, UID y resultado.
3. Cambien la lista de UIDs por un arreglo de `struct Usuario` y la bitácora por un arreglo de `struct Registro`.
4. Al abrir, saluden al usuario por su nombre y súmenle un acceso.

## Pistas

- Un `struct` necesita `;` después de su llave final.
- `usuarios[pos].nombre` se lee de afuera hacia adentro.

## Listo cuando

- [ ] La cerradura saluda por nombre.
- [ ] La bitácora guarda el UID de cada intento.

## Reto opcional

Agreguen un campo con la fecha de alta del usuario.

## Al terminar

Suban `acceso.c` a GitHub con el mensaje:

```
hora 15: usuarios y registros con struct
```

Si se atrasaron, al empezar la siguiente hora encontrarán la versión oficial en `rescate/h15_acceso.c`.

# Misión 16: Funciones con struct

*Versión 1.3 (2026-12-08)*

**Requisitos** 7 y 8: ver usuarios y bitácora con nombres.

**Objetivo:** Escribir funciones que reciben `struct` y arreglos de `struct`.

**Lo que necesitan:** Paso de `struct` a funciones.

## Pasos sugeridos

1. `buscarUsuario` devuelve la posición del usuario o -1.
2. `mostrarUsuario` recibe un `struct Usuario` y lo imprime; `mostrarUsuarios` recorre la lista.
3. `registrarEvento` guarda un `struct Registro` en la bitácora.
4. `mostrarBitacora` imprime el nombre del usuario en vez del UID cuando lo encuentra.

## Pistas

- Una función que recibe un `struct` trabaja con una copia: si lo cambia, el original no cambia.
- Reutilicen `buscarUsuario` en la bitácora.

## Listo cuando

- [ ] Al arrancar se listan los usuarios.
- [ ] La bitácora muestra nombres.

## Reto opcional

Muestren al usuario con más accesos.

## Al terminar

Suban `acceso.c` a GitHub con el mensaje:

```
hora 16: funciones con struct
```

Si se atrasaron, al empezar la siguiente hora encontrarán la versión oficial en `rescate/h16_acceso.c`.

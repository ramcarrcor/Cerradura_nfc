# Misión 3: Todo en variables

*Versión 1.5 (2026-12-08)*

**Requisito** 1: la cerradura conoce su estado.

**Objetivo:** Que los tiempos y datos de la cerradura vivan en variables con el tipo correcto.

**Lo que necesitan:** `int`, `float`, `char`, `printf` con `%d`, `%f` y `%c`, `sizeof`.

## Pasos sugeridos

1. Declaren al inicio de `main` las variables: versión, milisegundos encendido, milisegundos apagado, estado (`'C'` o `'A'`) y segundos de apertura.
2. Muestren esos datos en el letrero con su formato correcto.
3. Cambien los números fijos del parpadeo por las variables.
4. Impriman `sizeof(int)` en Dev-C++ y en la placa, y comparen.

## Pistas

- En C89 todas las declaraciones van antes de cualquier instrucción.
- Un `float` se imprime con `%.1f` para ver un decimal.

## Listo cuando

- [ ] Cambiar el ritmo del parpadeo requiere cambiar un solo número.
- [ ] El letrero muestra estado y tiempo de apertura.

## Reto opcional

Agreguen una variable `char` con la inicial del equipo e imprimanla también como número con `%d`. ¿Qué número sale?

## Al terminar

Suban `acceso.c` a GitHub con el mensaje:

```
hora 3: tiempos y estado en variables
```

Después, en un commit aparte, el piloto sube a `ejercicios/` el ejercicio rápido de cada integrante, con el nombre `h03_variables_nombre.c` (por ejemplo `h03_variables_ana.c`). Mensaje sugerido: `hora 3: ejercicios rapidos`.

Si se atrasaron, al empezar la siguiente hora encontrarán la versión oficial en `rescate/h03_acceso.c`.

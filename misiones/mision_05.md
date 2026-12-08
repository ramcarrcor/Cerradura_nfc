# Misión 5: ¿Quién puede pasar?

*Versión 1.3 (2026-12-08)*

**Requisito** 2: solo se abre cuando se cumplen las condiciones.

**Objetivo:** Escribir la condición de acceso con operadores relacionales y lógicos.

**Lo que necesitan:** `== != < > <= >=`, `&& || !`, `leerBoton()`.

## Pasos sugeridos

1. Avisen en pantalla que hay 3 segundos para mantener presionado el botón, y esperen.
2. Lean el botón y guárdenlo en una variable.
3. Definan `sistemaActivo` y una hora simulada; calculen `enHorario` (de 7 a 21 h).
4. Calculen `acceso` combinando las tres condiciones e impriman cada valor.

## Pistas

- En C, verdadero es 1 y falso es 0.
- En la PC, la tecla `b` simula el botón; en la placa hay que mantenerlo presionado.

## Listo cuando

- [ ] Con botón y en horario, `acceso` vale 1.
- [ ] Cambiando la hora simulada a 22, `acceso` vale 0.

## Reto opcional

Escriban la condición para un horario que cruza la medianoche (de 22 a 6 h).

## Al terminar

Suban `acceso.c` a GitHub con el mensaje:

```
hora 5: condicion de acceso con boton y horario
```

Si se atrasaron, al empezar la siguiente hora encontrarán la versión oficial en `rescate/h05_acceso.c`.

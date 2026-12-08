# Cerradura inteligente NFC — repositorio de la clase

Cada equipo trabaja **solo en su carpeta** (`equipo1/`, `equipo2/`, ...).

| Carpeta | Contenido | ¿Quién la modifica? |
| --- | --- | --- |
| `hardware/` | `hardware.h` y `hardware_pc.c` | Nadie (solo el profesor) |
| `equipoN/` | `acceso.c`, `pines.h`, `placa.md` y la carpeta `ejercicios/` (un ejercicio rápido por integrante cada hora) | El equipo N |
| `misiones/` | La misión de cada hora (`mision_06.md`, ...) | El profesor, al inicio de cada hora |
| `rescate/` | Versión oficial de cada hora (`h06_acceso.c`, ...) | El profesor, al inicio de cada hora |

El manual completo, con todos los pasos de GitHub, está en el *Manual del alumno* que compartió el profesor.

## Cómo subir su trabajo (desde el navegador)

1. Entren a su carpeta `equipoN/` en GitHub.
2. Para cambiar un archivo: ábranlo y usen el lápiz (*Edit*), o arrastren el archivo nuevo con *Add file → Upload files*.
3. En el mensaje del commit escriban qué hicieron y en qué hora, por ejemplo: `hora 6: la puerta abre con el botón`.
4. Presionen *Commit changes*. Avisen al profesor para pasar a la estación de carga.

## Si se atrasaron

Copien `rescate/hNN_acceso.c` (la hora anterior) sobre su `acceso.c` y continúen desde ahí. No es trampa: es ingeniería.

## Reglas

- Solo se toca la carpeta del propio equipo.
- Cada commit lleva un mensaje que explique el cambio.
- Antes de subir, el programa debe compilar en Dev-C++.

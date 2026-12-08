# Manual del alumno: Cerradura inteligente NFC

Dec 8, 2026 · @rami

## Qué vamos a construir

En 20 horas tu equipo va a programar en C una cerradura inteligente: un ESP32 que lee tarjetas NFC, mueve un servomotor como cerrojo y avisa con LEDs. Cada hora aprendes un tema de C y lo usas de inmediato en la cerradura.

Así debe comportarse la cerradura al final del curso. No tienes que saber hacerlo hoy: cada hora tu profesor publica una misión que te acerca a una de estas metas.

| # | Requisito | Lo pide |
| --- | --- | --- |
| 1 | Al encender, la cerradura muestra un letrero y queda cerrada | Cualquier usuario |
| 2 | Con una tarjeta autorizada, el LED verde enciende y la puerta abre unos segundos | Usuario registrado |
| 3 | Con una tarjeta desconocida, el LED rojo avisa que no hay acceso | Encargado del laboratorio |
| 4 | Tras tres intentos fallidos seguidos, la cerradura se bloquea unos segundos con una alarma | Encargado del laboratorio |
| 5 | Si no hay tarjeta a la mano, una clave de pulsos en el botón abre la puerta | Encargado del laboratorio |
| 6 | La puerta abre y cierra con un movimiento suave, no de golpe | Cualquier usuario |
| 7 | La cerradura guarda una bitácora de los últimos intentos, con hora y resultado | Encargado del laboratorio |
| 8 | La cerradura sabe el nombre de cada usuario y cuántas veces ha entrado | Encargado del laboratorio |
| 9 | Con la tarjeta de administrador se puede dar de alta una tarjeta nueva sin reprogramar | Administrador |
| 10 | El mismo programa funciona en la computadora (simulado) y en la placa | El equipo |

**Cómo es cada hora:** 15 minutos de explicación con un ejemplo, 40 minutos de misión con tu equipo y 5 minutos de descanso. La misión de cada hora aparece en la carpeta `misiones/` del repositorio al empezar la hora.

## Cómo trabaja tu equipo

Cada hora el equipo reparte tres papeles y los rota a la siguiente hora, para que todos pasen por todos.

| Papel | Qué hace |
| --- | --- |
| Piloto | Escribe el código en Dev-C++ y es **el único que sube cambios a GitHub** esa hora |
| Navegante | Lee la misión en voz alta, revisa cada línea que escribe el piloto y busca errores |
| Documentador | Redacta los comentarios del código y el mensaje del commit; lleva la placa a la estación de carga y escribe ahí el comando de carga |

Que solo el piloto suba cambios evita que dos personas editen el mismo archivo a la vez y se pisen el trabajo.

**Los archivos de tu equipo** viven en tu carpeta del repositorio (`equipo1/`, `equipo2/`, ...):

| Archivo | Para qué sirve | ¿Lo modificas? |
| --- | --- | --- |
| `acceso.c` | El programa de la cerradura | Sí, cada hora |
| `pines.h` | Los pines de **su** placa | Sí, en la hora 1 y al conectar algo nuevo |
| `placa.md` | La ficha técnica de su placa | Sí, en la hora 1 |
| `diagrama_flujo.jpg` | La foto del diagrama de flujo que dibujan en papel | Sí, en la hora 1 |
| `ejercicios/` | El ejercicio rápido de cada integrante, cada hora | Sí, desde la hora 2 |
| `hardware/hardware.h` | La lista de funciones para LEDs, botón, servo y tarjeta | No: solo se lee |
| `hardware/hardware_pc.c` | La simulación en la computadora | No: se lee en la hora 11 |
| `misiones/` | La misión de cada hora | No |
| `rescate/` | La versión oficial de cada hora, por si se atrasan | No: se copia si hace falta |

La versión que vale es **la que está en GitHub**, no la de la computadora del laboratorio. Las computadoras pueden cambiar de una clase a otra; GitHub no.

## Dev-C++: escribir y probar en la computadora

En el laboratorio hay un proyecto de Dev-C++ ya preparado que simula la placa: los LEDs y el servo aparecen como texto, y el teclado hace de botón y de tarjeta. Todo lo que funcione aquí funcionará igual en el ESP32.

**Al empezar cada clase**

1. Abre la carpeta del proyecto `cerradura` en el escritorio y ábrelo con doble clic en el archivo `.dev`.
2. Descarga de GitHub la última versión de tu `acceso.c` y tu `pines.h` (sección *Descargar un archivo* de GitHub, más abajo) y guárdalos en esa misma carpeta, reemplazando los que estén ahí.

**Compilar y probar**

1. Presiona **F11** (compilar y ejecutar). Si aparecen errores, lee **el primero** de la lista: los demás suelen ser consecuencia de ese.
2. En la ventana negra, prueba tu programa con el teclado:

| Tecla | Simula |
| --- | --- |
| `b` | Presionar y soltar el botón |
| `bbb` rápido | Tres pulsaciones seguidas |
| `t` | Acercar una tarjeta: después escribes su UID (por ejemplo `A1B2C3D4`) y Enter |

3. Para detener un programa que no termina (desde la hora 8 la cerradura nunca se apaga), cierra la ventana negra.

**Al terminar la misión:** sube tu `acceso.c` a GitHub (sección siguiente) y lleva la placa a la estación de carga.

**Reglas de C de este curso** (las pide el compilador en modo ANSI C89):

- Comentarios solo con `/* */`, nunca con `//`.
- Todas las variables se declaran al inicio de cada bloque, antes de cualquier instrucción.
- `int main(void)` y `return 0;` al final.
- Los archivos se guardan con extensión `.c`, nunca `.cpp`.

## Git y GitHub en cinco minutos

**Git** es un programa que guarda la historia de tus archivos: cada vez que le pides, toma una "foto" del proyecto con un mensaje. **GitHub** es un sitio web donde vive una copia de esa historia, compartida por toda la clase. Si Git es la cámara, GitHub es el álbum en la nube.

Un mismo **repositorio** (el proyecto con toda su historia) puede tener varias copias: la de GitHub, que es la oficial, y copias en otras computadoras, como la de la estación de carga. Los comandos de Git sirven para mover fotos entre esas copias.

| Concepto | Qué es | Analogía | En este curso |
| --- | --- | --- | --- |
| Commit | Una foto de los archivos en un momento, con un mensaje que explica qué cambió | Guardar una partida de un videojuego con nombre | El botón **Commit changes** en GitHub |
| Push (empujar) | Enviar tus commits de una computadora a GitHub | Subir tus fotos del celular a la nube | No lo necesitas: en el navegador el commit ya se guarda en GitHub |
| Pull (jalar) | Traer a una computadora los commits nuevos que hay en GitHub | Descargar al celular las fotos nuevas del álbum compartido | Lo hace la estación en cada carga (`git pull` dentro de `cargar.sh`) |
| Clone (clonar) | Hacer la primera copia completa de un repositorio en una computadora | Descargar el álbum completo por primera vez | Lo hizo el profesor una vez en la estación |
| Historial | La lista de todos los commits | El álbum ordenado por fecha | El botón **History** de cada archivo |
| Rama `main` | La línea principal del historial | La partida principal del juego | La única que usamos |

&#91;embedded content: Commit, push y pull entre el laboratorio, GitHub y la estación\]

**Cómo viaja tu código en una hora de clase:** el piloto prueba en Dev-C++, sube `acceso.c` y hace commit en GitHub (eso equivale a un push, pero sin terminal). Después, en la estación, `cargar.sh` hace un pull para traer ese commit y lo carga en la placa. Al empezar la siguiente clase, descargar tu `acceso.c` a Dev-C++ es como hacer un pull a mano.

Cuando más adelante trabajes con Git desde la terminal o desde VS Code, el ciclo será el mismo: **pull** para traer lo nuevo, editar, **commit** para guardar la foto y **push** para compartirla. En este curso el navegador hace esos pasos por ti, pero ya sabes qué ocurre detrás.

## GitHub paso a paso desde el navegador

GitHub es el lugar donde vive el código de tu equipo y donde queda guardada cada versión que suban. En este curso todo se hace desde el navegador: no hay que instalar nada ni escribir comandos. GitHub está en inglés, así que cada botón aparece aquí con su nombre original y su traducción.

### Las cinco palabras que necesitas

| Palabra | Qué significa |
| --- | --- |
| Repositorio | La carpeta compartida de toda la clase en GitHub |
| Commit | Guardar un cambio con un mensaje que explica qué hiciste. Es como una foto del archivo en ese momento |
| Historial (*History*) | La lista de todas las fotos: quién cambió qué y cuándo |
| Raw | El archivo como texto puro, sin decoración; sirve para copiarlo o descargarlo |
| Colaborador | Alguien con permiso para hacer commits en el repositorio |

Nada de lo que hagas en GitHub se pierde: cada commit queda en el historial y siempre se puede volver a una versión anterior. Equivocarse aquí tiene arreglo.

### Antes de la primera clase (tarea)

**Crear tu cuenta**

1. Entra a `github.com` y presiona **Sign up** (registrarse).
2. Escribe tu correo, una contraseña y un nombre de usuario. Elige un nombre de usuario serio: lo verán tus profesores y, quizá, futuros empleadores.
3. Confirma tu correo con el código que te llega.

**Activar la verificación en dos pasos.** GitHub la exige para poder subir código.

1. Instala en tu celular una app de autenticación (por ejemplo, Google Authenticator o Microsoft Authenticator).
2. En GitHub, abre tu foto (arriba a la derecha) → **Settings** (configuración) → **Password and authentication** (contraseña y autenticación) → **Enable two-factor authentication** (activar verificación en dos pasos).
3. Escanea con la app el código QR que aparece y escribe el número de 6 dígitos que te muestra.
4. **Guarda los códigos de recuperación** (*recovery codes*) en un lugar seguro. Si pierdes el celular, son la única forma de entrar a tu cuenta.

**Aceptar la invitación.** Envía tu nombre de usuario al profesor. Te llegará un correo de invitación al repositorio de la clase: ábrelo y presiona **Accept invitation** (aceptar invitación). También aparece en la campana de notificaciones de GitHub.

### Encontrar tu carpeta

1. Entra al repositorio de la clase con el enlace que te dio el profesor.
2. Verás una lista de carpetas. Haz clic en la de tu equipo (por ejemplo `equipo3`).
3. Guarda esa página en los favoritos del navegador: la usarás todas las clases.

### Subir tu acceso.c (lo harás cada hora)

Hazlo solo después de que tu programa compile y funcione en Dev-C++. Solo el piloto de la hora sube.

1. Entra a la carpeta de tu equipo. Revisa en la parte de arriba que diga `equipoN`: subir a la carpeta equivocada es el error más común.
2. Presiona **Add file** (agregar archivo) → **Upload files** (subir archivos).
3. Arrastra tu `acceso.c` desde la carpeta del proyecto de Dev-C++ a la zona punteada, o usa **choose your files** (elegir archivos). Como ya existe un `acceso.c` en tu carpeta, GitHub lo reemplaza por el nuevo.
4. Baja hasta **Commit changes** (guardar cambios) y escribe el mensaje del commit en la primera caja (ver abajo cómo escribirlo).
5. Deja marcada la opción **Commit directly to the main branch** (guardar directamente en la rama principal) y presiona el botón verde **Commit changes**.
6. Abre el archivo en GitHub y revisa que se vea tu versión nueva. Avisa al profesor que están listos para la estación de carga.

### Subir tus ejercicios rápidos (cada hora, desde la hora 2)

El ejercicio rápido de los primeros 15 minutos también se sube: es la evidencia de lo que aprendiste tú, no solo tu equipo. Cada integrante hace el suyo y el piloto los sube todos juntos.

1. En Dev-C++, crea un archivo aparte con **Archivo → Nuevo → Archivo fuente**, fuera del proyecto de la cerradura: cada ejercicio es un programa con su propio `main`, y dos `main` en un proyecto no compilan.
2. Guárdalo como `.c` (no `.cpp`) con el nombre `hNN_tema_nombre.c`, por ejemplo `h06_if_ana.c`. La misión de cada hora te dice el nombre exacto.
3. Compila y ejecuta con F11. Se sube aunque no esté perfecto, pero debe compilar.
4. Al terminar la misión, el piloto entra a `ejercicios/` dentro de la carpeta del equipo, usa **Add file → Upload files**, arrastra los archivos de todos y hace commit con un mensaje como `hora 6: ejercicios rapidos`.

Antes de subir, revisa que arriba diga `equipoN/ejercicios`: si el archivo cae en la carpeta del equipo, la estación de carga no se confunde, pero tu carpeta se desordena.

### Escribir un buen mensaje de commit

El mensaje dice **en qué hora** van y **qué hace ahora** la cerradura, en una línea corta:

| Bien | Mal |
| --- | --- |
| `hora 6: la puerta abre con el boton y niega sin el` | `cambios` |
| `hora 9: barrido suave del servo de 10 en 10 grados` | `ya quedo` |
| `hora 12: arreglo del calculo del pulso (orden de operaciones)` | `asdf` |

Dentro de un mes, ese historial será la mejor prueba de todo lo que aprendieron.

### Hacer un cambio pequeño sin salir del navegador

Para corregir una línea (por ejemplo, un número en `pines.h`) no hace falta Dev-C++.

1. Abre el archivo en GitHub y presiona el lápiz ✏️ **Edit this file** (editar este archivo), arriba a la derecha del contenido.
2. Haz el cambio en el editor.
3. Presiona el botón verde **Commit changes...** (arriba a la derecha), escribe el mensaje y presiona **Commit changes** en la ventana que aparece.

Si el cambio fue en `acceso.c`, recuerda descargarlo después a Dev-C++ para que tu computadora tenga la misma versión.

**Subir una foto (hora 1).** Tu primer commit es en la hora 1. Sube `diagrama_flujo.jpg` a tu carpeta con **Add file → Upload files**, igual que un `acceso.c`. La sección 6 de `placa.md` ya trae la línea `![Diagrama de flujo](diagrama_flujo.jpg)`, que muestra la foto dentro de la ficha. El nombre del archivo debe coincidir letra por letra, minúsculas y extensión incluidas; si no, GitHub muestra un ícono roto.

### Dibujar el diagrama de flujo con Mermaid (reto opcional)

Mermaid permite escribir un diagrama de flujo como texto, y GitHub lo dibuja al mostrar el archivo. No lee la foto: ustedes traducen a mano su dibujo de papel, símbolo por símbolo. La foto se queda en la ficha; el diagrama de Mermaid va debajo de ella.

Este ejemplo es el de abrir una puerta con llave, no el de la cerradura (ese les toca a ustedes). Así se escribe dentro de `placa.md`:

````markdown
```mermaid
flowchart TD
    A([Inicio]) --> B[/Sacar la llave/]
    B --> C{¿Es la llave correcta?}
    C -- No --> D[Probar otra llave]
    D --> C
    C -- Sí --> E[Girar y abrir]
    E --> F([Fin])
```
````

| Se escribe | Símbolo del diagrama de flujo |
| --- | --- |
| `([Inicio])` | Óvalo: inicio o fin |
| `[Girar y abrir]` | Rectángulo: proceso |
| `[/Sacar la llave/]` | Paralelogramo: entrada o salida |
| `{¿Es la llave correcta?}` | Rombo: decisión |
| `-->` | Flecha |
| `-- Sí -->` | Flecha con etiqueta, para las salidas del rombo |
| `flowchart TD` | Dibuja de arriba hacia abajo (`LR`: de izquierda a derecha) |

Cada caja tiene una letra (`A`, `B`, `C`...) que funciona como su nombre. Repetir la letra significa volver a esa caja: así se dibujan los ciclos, como `D --> C`.

1. Abre `placa.md` en GitHub y presiona el lápiz.
2. Al final de la sección 6, debajo de la foto, escribe el bloque: la primera línea son tres comillas invertidas seguidas de `mermaid`, y la última, otras tres comillas invertidas.
3. Presiona la pestaña **Preview** (vista previa): si aparece el dibujo, haz commit; si aparece un aviso de error, revisa la tabla de abajo.

| Te pasa esto | Haz esto |
| --- | --- |
| Aparece el texto en lugar del dibujo | Revisa que el bloque abra con tres comillas invertidas y la palabra `mermaid`, y que cierre con tres comillas invertidas |
| Error al usar paréntesis dentro de una caja | Encierra el texto entre comillas: `["Abrir (con cuidado)"]` |
| Un rombo tiene una sola salida | Toda decisión necesita dos flechas con etiqueta: `-- Sí -->` y `-- No -->` |
| Dos cajas distintas se dibujan como una sola | Usaste la misma letra para las dos: cada caja nueva lleva su propia letra |

### Descargar un archivo

1. Abre el archivo en GitHub.
2. Presiona el ícono de descarga **Download raw file** (descargar archivo), arriba a la derecha del contenido.
3. Guárdalo en la carpeta del proyecto de Dev-C++, reemplazando el que esté ahí.

### Ver el historial y qué cambió

1. Abre el archivo y presiona **History** (historial), con un ícono de reloj, arriba a la derecha.
2. Verás cada commit con su mensaje, autor y fecha. Haz clic en el mensaje de uno.
3. Las líneas en **verde** se agregaron y las líneas en **rojo** se quitaron en ese commit.

Es la mejor herramienta para responder "¿qué cambiamos que ya no funciona?".

### Volver a una versión anterior

1. En el historial del archivo, busca el último commit en el que funcionaba y ábrelo.
2. Junto al nombre del archivo, presiona los tres puntos **…** → **View file** (ver archivo): ves el archivo tal como estaba en ese momento.
3. Presiona el ícono **Copy raw file** (copiar archivo) para copiar todo su texto.
4. Abre tu `acceso.c` actual, presiona el lápiz, selecciona todo con **Ctrl + A**, pega con **Ctrl + V** y haz commit con un mensaje como `hora 10: regreso a la version de la hora 9`.

### Usar un punto de rescate

Si tu equipo se atrasó, al empezar cada hora el profesor sube a `rescate/` la versión oficial de la hora anterior. Usarla no es trampa: es lo que hace un equipo de ingeniería cuando hay que seguir avanzando.

1. Abre `rescate/` y el archivo de la hora que necesitas (por ejemplo `h06_acceso.c`).
2. Presiona **Copy raw file** (copiar archivo).
3. Abre el `acceso.c` de tu equipo, presiona el lápiz, selecciona todo con **Ctrl + A** y pega con **Ctrl + V**.
4. Haz commit con un mensaje como `hora 7: continuamos desde el rescate h06`.
5. Descarga tu `acceso.c` a Dev-C++ y continúa con la misión.

### Si algo sale raro

| Te pasa esto | Haz esto |
| --- | --- |
| Subiste el archivo a la carpeta de otro equipo | No lo borres tú: avisa al profesor; con el historial se arregla en un minuto |
| GitHub dice que alguien más cambió el archivo mientras editabas | Copia tu texto con **Ctrl + A** y **Ctrl + C**, recarga la página, vuelve a abrir el editor y pégalo. Y recuerda: solo sube el piloto |
| No aparece el botón del lápiz o **Add file** | No has aceptado la invitación o no iniciaste sesión |
| Te pide un código al iniciar sesión | Es la verificación en dos pasos: abre la app del celular |
| El archivo se subió con otro nombre (`acceso (1).c`) | Avisa al profesor; la estación de carga solo lee `acceso.c` |

**Reglas de oro:** solo se toca la carpeta del propio equipo, solo el piloto sube cambios, el código se sube cuando compila, y cada commit lleva un mensaje que explica qué cambió.

## La estación de carga: de GitHub a la placa con ESP-IDF

Desde la hora 2, tu código llega a la placa en la estación de carga: una laptop con Ubuntu y **ESP-IDF**, el framework en C con el que Espressif programa sus chips y el que se usa en la industria. El documentador de tu equipo escribe el comando con el profesor al lado, así que todos lo harán varias veces durante el curso.

### Qué es cada pieza

| Pieza | Qué es |
| --- | --- |
| ESP-IDF | El framework oficial de Espressif en C: compilador, bibliotecas y herramientas para el ESP32 |
| `idf.py` | La herramienta de ESP-IDF que compila (*build*), carga (*flash*) y muestra la salida (*monitor*) |
| `cargar.sh` | Un script del curso que hace todos los pasos en orden con un solo comando |
| Puerto serie | La conexión USB por la que la laptop habla con la placa, por ejemplo `/dev/ttyUSB0` o `/dev/ttyACM0` |
| Monitor serie | La ventana donde aparecen tus `printf` cuando el programa corre en la placa |

### Qué hace cargar.sh, paso a paso

1. `git pull`: trae de GitHub el último commit de la clase. Por eso primero se sube y después se carga.
2. Copia el `acceso.c` y el `pines.h` de tu carpeta al proyecto ESP-IDF de la estación.
3. `idf.py build`: compila tu `acceso.c` junto con la capa de hardware del ESP32, para el chip de tu placa.
4. `idf.py flash`: escribe el programa en la memoria flash de la placa.
5. `idf.py monitor`: muestra tus `printf` mientras el programa corre.

Es el mismo camino que en Dev-C++ (compilar y ejecutar), con un paso nuevo en medio: llevar el programa a otro procesador.

### Tu turno en la estación

1. Llega con el commit ya hecho, la placa conectada a su cable y el chip anotado en `placa.md`.
2. Escribe `ls /dev/tty*`, conecta la placa y vuelve a escribirlo: el nombre que apareció es tu puerto. Las placas con convertidor CH340 o CP2102 suelen ser `/dev/ttyUSB0`; las de USB nativo, `/dev/ttyACM0`.
3. Escribe el comando con tu equipo, tu chip y tu puerto: `./cargar.sh equipo3 esp32s3 /dev/ttyACM0`. Los chips válidos son `esp32`, `esp32s3` y `esp32c3`.
4. Lee la salida: primero compila, luego carga; cuando aparece `Hard resetting`, la placa ya tiene tu programa y empiezan a salir tus `printf`.
5. Sal del monitor con **Ctrl + \]** y deja el lugar al siguiente equipo.

Un turno dura un minuto. Si la carga falla por el código, regresan a su lugar a corregir; la fila no espera.

### Leer los errores de la estación

| Si aparece | Significa | Haz esto |
| --- | --- | --- |
| `error:` con `acceso.c` y un número de línea | Error de compilación | Igual que en Dev-C++: el primer error manda. Corrige en tu lugar, prueba y haz commit |
| `This chip is ... not ...` o `Wrong --chip argument` | Escribiste un chip distinto al de tu placa | Repite con el chip que dice el mensaje y corrige `placa.md`: esa es la prueba definitiva de qué placa tienen |
| `Could not open port` o `Permission denied` | Puerto equivocado o placa desconectada | Repite `ls /dev/tty*`; prueba otro cable, porque algunos solo cargan batería |
| `Failed to connect` o `Wrong boot mode` | La placa no entró en modo de carga | Mantén presionado BOOT mientras empieza a cargar y suéltalo al ver los porcentajes |
| `No existe .../equipo3/acceso.c` | El archivo no está en GitHub con ese nombre o en esa carpeta | Revisa tu carpeta en GitHub: el nombre debe ser exactamente `acceso.c` |
| `Falta activar ESP-IDF` | La terminal no tiene ESP-IDF activo | Escribe `. $HOME/esp/esp-idf/export.sh` y repite el comando |

### Reto opcional: ESP-IDF en tu computadora

Puedes instalar ESP-IDF en casa y programar tu placa sin la estación. En Windows o Mac, instala VS Code y la extensión **ESP-IDF** de Espressif, y desde ella la versión que indique el profesor; en Ubuntu, sigue la [guía oficial de ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/stable/). Como primera prueba, carga el ejemplo `blink` o `hello_world` que trae ESP-IDF: elige tu chip, y usa los botones *Build*, *Flash* y *Monitor* de la barra inferior de VS Code.

## Funciones de la cerradura (hardware.h)

Estas funciones ya existen y las usas desde la hora 2, igual que usas `printf` sin saber cómo está hecho. Para usarlas, tu `acceso.c` empieza con `#include "hardware.h"` y lo primero que hace `main` es llamar a `iniciarHardware();`.

| Función | Qué hace | En la computadora | Desde la hora |
| --- | --- | --- | --- |
| `iniciarHardware()` | Prepara pines, servo y lector | Muestra un aviso | 2 |
| `ledVerde(1)` / `ledVerde(0)` | Enciende o apaga el LED verde | Imprime el estado | 2 |
| `ledRojo(1)` / `ledRojo(0)` | Enciende o apaga el LED rojo | Imprime el estado | 2 |
| `esperar(ms)` | Pausa el programa `ms` milisegundos | Pausa real | 2 |
| `tiempoMs()` | Devuelve un `long` con los milisegundos desde el encendido | Igual | 4 |
| `servoPulso(us)` | Manda al servo un pulso de 500 a 2500 microsegundos | Imprime el pulso | 4 |
| `leerBoton()` | Devuelve 1 si el botón está presionado, 0 si no | Tecla `b` | 5 |
| `leerTarjeta(uid)` | Si hay tarjeta nueva, guarda su UID en `uid` y devuelve 1; si no, 0 | Tecla `t` y escribir el UID | 14 |

**Ejemplo mínimo**

```c
#include <stdio.h>
#include "hardware.h"

int main(void)
{
    iniciarHardware();          /* siempre lo primero */
    ledVerde(1);                /* enciende */
    esperar(500);               /* medio segundo */
    ledVerde(0);                /* apaga */
    return 0;
}
```

**El servo y sus grados.** `servoPulso` recibe microsegundos, no grados: 500 µs son 0 grados y 2500 µs son 180 grados. Convertir de grados a microsegundos es tu primera misión de aritmética (hora 4).

**El UID de una tarjeta** es su número de identificación escrito en hexadecimal, por ejemplo `"A1B2C3D4"`. El arreglo donde lo recibes necesita al menos 15 casillas: `char uid[15];`.

**Una línea curiosa:** en `hardware.h` hay un `#define main programa_principal`. No la borres; en la hora 19 descubrirás por qué está ahí.

## Cómo documentar tu código

La regla es una sola: **el código dice qué hace; el comentario dice por qué.** Un comentario como `i++; /* suma uno a i */` no aporta nada; uno como `/* al llenarse, sobrescribe el registro mas viejo */` sí.

**Encabezado del archivo** (desde la hora 2, al inicio de `acceso.c`):

```c
/*
 * Archivo:     acceso.c
 * Equipo:      equipo3 - Ana, Luis, Marta
 * Fecha:       2026-12-08
 * Descripcion: Cerradura NFC. Abre con tarjeta autorizada o
 *              con la clave de pulsos; se bloquea tras 3 fallos.
 */
```

**Ficha de cada función** (desde la hora 11, encima de cada función que escriban):

```c
/*
 * contarPulsos: cuenta las presiones del boton durante una ventana.
 * Recibe:   ventanaMs, duracion de la ventana en milisegundos.
 * Devuelve: numero de pulsos, incluida la primera presion.
 */
int contarPulsos(int ventanaMs)
```

**Comentarios dentro del código:** solo donde hay una decisión que no se ve a simple vista, como un número mágico, un orden de operaciones o una trampa evitada.

```c
pulso = 500 + angulo * 2000 / 180;   /* multiplicar antes: si se divide primero, da 0 */
```

Y no olvides que el mensaje de cada commit también es documentación: es el diario del proyecto.

## Cuando algo sale mal

Equivocarse es parte del trabajo. Antes de pedir ayuda, busca tu síntoma en esta tabla; si no aparece, el navegante lee en voz alta el **primer** error del compilador y entonces llaman al profesor.

| Síntoma | Causa probable | Qué hacer |
| --- | --- | --- |
| `'for' loop initial declarations are only allowed in C99 mode` | Declaraste la variable dentro del `for` | Declara `int i;` al inicio del bloque |
| Error en una línea con `//` | Ese comentario es de C99 | Usa `/* */` |
| `undefined reference to ledVerde` | El proyecto no incluye `hardware_pc.c` | Abre el proyecto `.dev`, no solo el archivo |
| `expected ';' before ...` | Falta un `;` en la línea **anterior** | Revisa la línea de arriba |
| El servo no se mueve o el cálculo da 0 | División entera antes de multiplicar | Multiplica primero, divide después |
| El `if` siempre entra | Usaste `=` en vez de `==` | Compara con `==` |
| El `switch` ejecuta varios casos | Falta un `break` | Cierra cada `case` con `break` |
| El programa se queda "pegado" | Un ciclo cuya condición nunca cambia | Revisa qué variable debería hacerlo terminar |
| La placa se reinicia sola o aparece `Guru Meditation` | Te saliste de un arreglo o usaste un apuntador sin dirección | Revisa que los índices vayan de 0 a N - 1 |
| El LED no enciende en la placa | LED al revés, pin equivocado o `-1` en `pines.h` | Revisa la ficha de la placa y la pata larga |
| La tarjeta no se lee | Cables del lector o alimentación | Revisa que el lector esté en 3.3 V y los pines coincidan con `pines.h` |
| Funciona en la PC pero no en la placa | Casi siempre es un cable o un pin | Revisen la ficha y el monitor serie antes de tocar el código |

## Cómo te evalúan

La calificación final es de 100 puntos y se toma en la hora 20 con la placa funcionando frente al grupo. Todos los integrantes deben poder explicar cualquier parte del código.

| Criterio | Puntos | Qué se revisa |
| --- | --- | --- |
| Ficha de la placa | 10 | `placa.md` completa y pines justificados |
| Compila en C89 | 10 | `acceso.c` sin errores en Dev-C++ |
| Lógica de acceso | 20 | Tarjeta autorizada abre, desconocida niega, tres fallos bloquean, clave de pulsos funciona |
| Funciones | 15 | Funciones con prototipo, parámetros y retorno; `main` se lee como un índice |
| Arreglos, cadenas y `struct` | 15 | Bitácora, UID comparado con `strcmp`, `struct Usuario` y `struct Registro` |
| Apuntadores | 10 | Funciones que modifican datos con `->` y `&` |
| Documentación e historial | 10 | Encabezado, ficha de cada función y un commit claro por hora |
| Funciona en el ESP32 | 10 | LEDs, servo, botón y lector responden en la demostración |

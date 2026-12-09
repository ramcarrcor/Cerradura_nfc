# Ficha técnica de nuestra placa

**Equipo:** 
**Integrantes:** 

## 1. Identificación

| Dato | Lo que encontramos | Cómo lo supimos |
| --- | --- | --- |
| Texto impreso en el módulo metálico |esp-32D |Hay que revisar la impresión del chip del esp |
| Familia del chip (ESP32, ESP32-S3, ESP32-C3) |Esp32 | El ESP-32D es el blindaje metálico del módulo comercial ESP32-WROOM-32D, que en su interior lleva el microcontrolador ESP32-D0WD de la familia base.|
| Conector USB |USB c con convertidor USB-URAT |Junto a el puerto USB c hay un chip que dice CH340C |
| Chip convertidor USB-serie (CH340, CP2102 o USB nativo) |CH340C |Junto a el puerto USB c hay un chip que dice CH340C |
| Número de pines de la placa |38 |Busca el código impreso junto a el CH3450C (HW-394) |
| Pin del botón BOOT |GPIO 02 |Consulte la datasheet |

## 2. Diagrama de pines

Enlace o foto del diagrama de pines (pinout) de nuestra placa:
[[https://docs.sunfounder.com/projects/umsk/es/latest/_images/esp32_pinout.jpg](https://cdnx.jumpseller.com/electrosenaelectronica/image/68824817/resize/610/610?1760800179)](https://cdn.espboards.net/boards/esp32-hw-394/downloads/pinout-high-resolution.45b2eb15.pdf)
## 3. Pines que vamos a usar

| Función | Pin | Por qué elegimos ese pin |
| --- | --- | --- |
| LED verde |GPIO 26|Es un pin digital estándar de entrada/salida (GPIO) sin funciones especiales de arranque ni conflictos internos|
| LED rojo |GPIO 27|Funciona de forma estable como salida digital estándar y está físicamente cerca del GPIO 26, lo que ordena el cableado|
| Servo |GPIO 13|Soporta señales PWM por hardware de alta precisión y no emite pulsos erráticos al encender la placa|
| SPI SCK |GPIO 18|Es el pin nativo de reloj del bus VSPI de hardware del ESP32, lo que garantiza máxima velocidad y estabilidad|
| SPI MOSI |GPIO 23|Es el pin nativo de transmisión de datos del bus VSPI de hardware|
| SPI MISO |GPIO 19|Es el pin nativo de recepción de datos del bus VSPI de hardware|
| RC522 SS (SDA) |GPIO 5|Es el pin nativo Chip Select (CS) del bus VSPI; aunque es un pin de arranque, funciona perfecto con módulos SPI|
| RC522 RST |GPIO 22|Es un pin digital seguro y libre que permite reiniciar el módulo RFID por software sin interferir con el bus SPI|

## 4. Pines que NO debemos usar y por qué

Pines de la memoria Flash interna (GPIO 6, 7, 8, 9, 10 y 11): Están conectados directamente al chip de memoria donde se guarda tu programa. Si conectas un LED, servo o sensor aquí, la placa se bloqueará o se reiniciará en bucle (boot loop).
Pines de comunicación serial USB (GPIO 1 / TX y GPIO 3 / RX): Se usan para programar la placa y ver mensajes en el Monitor Serie. Conectar componentes aquí puede impedir que subas tu código o generar señales basura en los LEDs y servos.

## 5. Visto bueno del profesor

- [ ] Revisado antes de conectar

## 6. Diagrama de flujo de la cerradura (requisitos 1 a 4)

![Diagrama de flujo](diagrama_flujo.jpg)
flowchart TD
    Inicio(["Inicio"]) --> Cerrado[/"cerrado"/]
    Cerrado --> Vars["Led verde; Led rojo; servo; Boton; tarjeta; Falla;"]
    Vars --> Cerrar["Cerrar puerta"]

    %% Rama del botón
    Cerrar --> Boton{"boton"}
    Boton -- "No" --> Cerrar
    Boton -- "Si" --> Correcto{"Correcto"}
    Correcto -- "No" --> Cerrar
    Correcto -- "Si" --> Abrir1["abrir puerta; Led verde ON;"]

    %% Rama de la tarjeta
    Cerrar --> Tarjeta{"Tarjeta"}
    Tarjeta -- "No" --> Cerrar
    Tarjeta -- "Si" --> Llave{"Es la llave"}
    Llave -- "Si (a sig. pág.)" --> Abrir2["abrir puerta; encender led verde;"]
    Llave -- "No" --> Error["Encender led rojo; Falla = Falla + 1;"]

    %% Control de fallas
    Error --> Falla3{"Falla = 3"}
    Falla3 -- "No" --> Cerrar
    Falla3 -- "Si" --> Delay["Delay 35s"]
    Delay --> Cerrar

    %% Conector de regreso desde la página 2
    C33(("33")) --> Cerrar
Foto 2: Validación y bitácora
Mermaid


flowchart TD
    PagAnt(["Pág. anterior"]) --> Llave2{"Es la llave"}

    Llave2 -- "No" --> Hora["hora;"]
    Hora --> Bitacora["Bitacora"]

    Llave2 -- "Si" --> HoraAbierto["hora; abierto;"]
    HoraAbierto --- Bitacora
    HoraAbierto --> Maestra{"Es la maestra"}

    Maestra -- "No" --> C33(("33"))
    Maestra -- "Si" --> DarAltaQ{"dar de alta"}

    DarAltaQ -- "No" --> C33
    DarAltaQ -- "Si" --> DarAlta["Dar de alta"]
<img width="899" height="1599" alt="WhatsApp Image 2026-12-08 at 3 52 25 PM" src="https://github.com/user-attachments/assets/36fc62fb-b23e-4cbb-85b9-b25addf073dc" />
<img width="899" height="1599" alt="WhatsApp Image 2026-12-08 at 3 52 41 PM" src="https://github.com/user-attachments/assets/f98efec0-f691-4f90-9f64-0f751ce4f46c" />


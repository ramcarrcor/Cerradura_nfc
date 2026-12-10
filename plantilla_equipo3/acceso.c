/*
 * Archivo:      acceso.c
 * Equipo:       (Manuel Alejandro Ibarra Flores - David Alejandro Gomez Perez)
 * Fecha:        (2026-12-08)
 
/*
 * Archivo:     blink_example_main.c (Cerradura inteligente con RC522 por SPI)
 * Proyecto:    Cerradura inteligente NFC
 * Descripcion: Integra lectura del lector RC522 por SPI en ESP32,
 *              simulacion en PC, normalizacion a mayusculas ('a' - 'A'),
 *              validacion con strcmp, clave de pulsos y bitacora de 10.
 */

#define _DEFAULT_SOURCE   /* necesario para usleep con -std=c99 en Linux/Mac */

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

static int led_Verde = 25;
static int led_Rojo  = 26;
static int pin_Servo = 27; /* liberado GPIO 18 para SCK SPI */
static int pin_Boton = 4;

/* Pines SPI del RC522 en ESP32 */
#define RC522_PIN_MOSI  23
#define RC522_PIN_MISO  19
#define RC522_PIN_SCLK  18
#define RC522_PIN_CS     5
#define RC522_PIN_RST   22

#define US_MIN 500        /* 0 grados   */
#define US_MAX 2500       /* 180 grados */
#define PERIODO_US 20000  /* 20 ms = 50 Hz */

#define CLAVE_PULSOS      3    /* pulsos que abren */
#define PULSOS_BITACORA   5    /* pulsos especiales para mostrar bitacora */
#define VENTANA_MS        3000 /* tiempo para contar pulsos */
#define MAX_FALLIDOS      3    /* fallos seguidos para bloquear */
#define BLOQUEO_S         10   /* segundos de bloqueo */
#define SEGUNDOS_ABIERTA  3    /* segundos que permanece abierta */
#define ANTIRREBOTE_MS    50   /* filtro de rebote del boton */
#define DESTELLOS_FALLO   3    /* parpadeos del LED rojo por clave incorrecta */
#define PAUSA_FALLO_MS    200  /* duracion de cada encendido/apagado en fallo */
#define BITACORA_CAP      10   /* capacidad maxima de la bitacora */

#define UID_LEN           15   /* longitud maxima de cadena UID (incluye '\0') */
#define MAX_AUTORIZADAS   5    /* capacidad de la lista de tarjetas autorizadas */

/* Codigos de resultado en la bitacora */
#define RES_DENEGADO        0
#define RES_PERMITIDO       1
#define RES_FUERA_HORARIO   2
#define RES_VER_BITACORA    3

/* Barrido suave del servo */
#define ANGULO_ABIERTO 90   /* grados con la puerta abierta */
#define PASO_GRADOS    10   /* de cuantos grados en cuantos */
#define PULSOS_PASO    5    /* pulsos PWM por paso (5 x 20 ms = 100 ms) */
#define PAUSA_PASO_MS  50   /* pausa extra entre pasos */
#define PULSOS_FIJO    25   /* pulsos para mover y sostener (~500 ms) */

/* Alarma con ciclos for anidados */
#define RONDAS_ALARMA      3
#define DESTELLOS_ALARMA   3
#define PAUSA_DESTELLO_MS  80
#define PAUSA_RONDA_MS     250

/* Estado del sistema y hora simulada (cambiar a 22 para probar fuera de horario) */
static int sistemaActivo = 1;
static int horaSimulada  = 10;

/* Estado del lector RC522 */
static int rc522_listo = 0;

/* Fallos seguidos (un acierto lo reinicia) */
static int fallidos = 0;

/* Buffer de UID leido y lista de tarjetas autorizadas */
static char uid[UID_LEN];
static char autorizadas[MAX_AUTORIZADAS][UID_LEN] = {
    "A1B2C3D4",
    "11223344"
};
static int num_autorizadas = 2;

/* Bitacora circular de los ultimos 10 intentos */
static long bitacora_horas[BITACORA_CAP];
static int  bitacora_resultados[BITACORA_CAP];
static int  total_intentos = 0;

/* ---------- Prototipos ---------- */
static void iniciarHardware(void);
static int pulsoDesdeAngulo(int angulo);
static void moverMotor(int angulo);
static void parpadearRojo(int veces, int ms);
static int leerTarjeta(char *uidOut, int maxLen);
static void aMayusculas(char *cadena);
static int uidAutorizado(const char *uidCandidato);
static int hayPulsosPendientes(void);
static int contarPulsos(int ventanaMs);
static void abrirPuerta(int segundos);
static void cerrarPuerta(void);
static void bloquear(int segundos, int rondasAlarma);
static void imprimirHora(long ms);
static void imprimirMarca(long ms);
static void registrarIntento(long horas[], int resultados[], int total,
                             long hora, int resultado);
static void mostrarBitacora(long horas[], int resultados[], int total);
static void mostrarLetrero(void);
static void negarAcceso(void);
static void evaluarIntento(int pulsos, int tarjetaPresente, const char *uidLeido);
static void cicloPrincipalNFCYBoton(void);
static void pruebasCalculo(void);
static void secuenciaMision3(void);
static void secuenciaServo(void);

#ifdef ESP_PLATFORM
    #include "freertos/FreeRTOS.h"
    #include "freertos/task.h"
    #include "driver/gpio.h"
    #include "driver/spi_master.h"
    #include "esp_timer.h"

    /* Casteo a gpio_num_t: necesario si el archivo es .cpp */
    #define PIN(p) ((gpio_num_t)(p))

    /* Registros y comandos basicos del MFRC522 */
    #define MFRC522_REG_COMMAND     0x01
    #define MFRC522_REG_COM_IEN     0x02
    #define MFRC522_REG_COM_IRQ     0x04
    #define MFRC522_REG_ERROR       0x06
    #define MFRC522_REG_FIFO_DATA   0x09
    #define MFRC522_REG_FIFO_LEVEL  0x0A
    #define MFRC522_REG_CONTROL     0x0C
    #define MFRC522_REG_BIT_FRAMING 0x0D
    #define MFRC522_REG_MODE        0x11
    #define MFRC522_REG_TX_CONTROL  0x14
    #define MFRC522_REG_TX_ASK      0x15
    #define MFRC522_REG_T_MODE      0x2A
    #define MFRC522_REG_T_PRESCALER 0x2B
    #define MFRC522_REG_T_RELOAD_HI 0x2C
    #define MFRC522_REG_T_RELOAD_LO 0x2D

    #define MFRC522_CMD_IDLE        0x00
    #define MFRC522_CMD_TRANSCEIVE  0x0C
    #define MFRC522_CMD_SOFT_RESET  0x0F

    #define PICC_CMD_REQA           0x26
    #define PICC_CMD_SEL_CL1        0x93

    static spi_device_handle_t rc522_spi = NULL;

    static void rc522_escribir_reg(uint8_t reg, uint8_t valor) {
        if (rc522_spi == NULL) return;
        uint8_t tx[2] = { (uint8_t)((reg << 1) & 0x7E), valor };
        spi_transaction_t t;
        memset(&t, 0, sizeof(t));
        t.length = 16;
        t.tx_buffer = tx;
        spi_device_transmit(rc522_spi, &t);
    }

    static uint8_t rc522_leer_reg(uint8_t reg) {
        if (rc522_spi == NULL) return 0;
        uint8_t tx[2] = { (uint8_t)(((reg << 1) & 0x7E) | 0x80), 0x00 };
        uint8_t rx[2] = { 0, 0 };
        spi_transaction_t t;
        memset(&t, 0, sizeof(t));
        t.length = 16;
        t.tx_buffer = tx;
        t.rx_buffer = rx;
        if (spi_device_transmit(rc522_spi, &t) != ESP_OK) return 0;
        return rx[1];
    }

    static void rc522_set_bits(uint8_t reg, uint8_t mask) {
        rc522_escribir_reg(reg, rc522_leer_reg(reg) | mask);
    }

    static void rc522_clr_bits(uint8_t reg, uint8_t mask) {
        rc522_escribir_reg(reg, rc522_leer_reg(reg) & (uint8_t)(~mask));
    }

    static int rc522_transceive(const uint8_t *sendData, size_t sendLen,
                                uint8_t *backData, size_t *backLen,
                                uint8_t validBits) {
        rc522_escribir_reg(MFRC522_REG_COM_IEN, 0x80 | 0x20 | 0x10);
        rc522_clr_bits(MFRC522_REG_COM_IRQ, 0x80);
        rc522_set_bits(MFRC522_REG_FIFO_LEVEL, 0x80);
        rc522_escribir_reg(MFRC522_REG_COMMAND, MFRC522_CMD_IDLE);

        for (size_t i = 0; i < sendLen; i++) {
            rc522_escribir_reg(MFRC522_REG_FIFO_DATA, sendData[i]);
        }

        rc522_escribir_reg(MFRC522_REG_BIT_FRAMING, validBits);
        rc522_escribir_reg(MFRC522_REG_COMMAND, MFRC522_CMD_TRANSCEIVE);
        rc522_set_bits(MFRC522_REG_BIT_FRAMING, 0x80);

        int ok = 0;
        for (int i = 0; i < 25; i++) {
            uint8_t irq = rc522_leer_reg(MFRC522_REG_COM_IRQ);
            if (irq & 0x30) {
                ok = 1;
                break;
            }
            if (irq & 0x01) {
                break;
            }
            vTaskDelay(pdMS_TO_TICKS(1));
        }

        rc522_clr_bits(MFRC522_REG_BIT_FRAMING, 0x80);
        if (!ok) return 0;

        uint8_t err = rc522_leer_reg(MFRC522_REG_ERROR);
        if (err & 0x13) return 0;

        uint8_t n = rc522_leer_reg(MFRC522_REG_FIFO_LEVEL);
        if (backData != NULL && backLen != NULL) {
            if (n > *backLen) n = (uint8_t)(*backLen);
            *backLen = n;
            for (uint8_t i = 0; i < n; i++) {
                backData[i] = rc522_leer_reg(MFRC522_REG_FIFO_DATA);
            }
        }
        return 1;
    }

    static void iniciarRC522(void) {
        gpio_reset_pin(PIN(RC522_PIN_RST));
        gpio_set_direction(PIN(RC522_PIN_RST), GPIO_MODE_OUTPUT);
        gpio_set_level(PIN(RC522_PIN_RST), 0);
        vTaskDelay(pdMS_TO_TICKS(50));
        gpio_set_level(PIN(RC522_PIN_RST), 1);
        vTaskDelay(pdMS_TO_TICKS(50));

        spi_bus_config_t buscfg;
        memset(&buscfg, 0, sizeof(buscfg));
        buscfg.mosi_io_num = RC522_PIN_MOSI;
        buscfg.miso_io_num = RC522_PIN_MISO;
        buscfg.sclk_io_num = RC522_PIN_SCLK;
        buscfg.quadwp_io_num = -1;
        buscfg.quadhd_io_num = -1;
        buscfg.max_transfer_sz = 64;

        if (spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO) != ESP_OK) {
            printf("Aviso: no se pudo iniciar bus SPI para RC522\n");
            rc522_listo = 0;
            return;
        }

        spi_device_interface_config_t devcfg;
        memset(&devcfg, 0, sizeof(devcfg));
        devcfg.clock_speed_hz = 4000000;
        devcfg.mode = 0;
        devcfg.spics_io_num = RC522_PIN_CS;
        devcfg.queue_size = 4;

        if (spi_bus_add_device(SPI2_HOST, &devcfg, &rc522_spi) != ESP_OK) {
            printf("Aviso: no se pudo agregar dispositivo RC522 en SPI\n");
            rc522_listo = 0;
            return;
        }

        rc522_escribir_reg(MFRC522_REG_COMMAND, MFRC522_CMD_SOFT_RESET);
        vTaskDelay(pdMS_TO_TICKS(50));
        rc522_escribir_reg(MFRC522_REG_T_MODE, 0x8D);
        rc522_escribir_reg(MFRC522_REG_T_PRESCALER, 0x3E);
        rc522_escribir_reg(MFRC522_REG_T_RELOAD_LO, 30);
        rc522_escribir_reg(MFRC522_REG_T_RELOAD_HI, 0);
        rc522_escribir_reg(MFRC522_REG_TX_ASK, 0x40);
        rc522_escribir_reg(MFRC522_REG_MODE, 0x3D);
        rc522_set_bits(MFRC522_REG_TX_CONTROL, 0x03);
        rc522_listo = 1;
        printf("Lector RC522 listo por SPI (CS=%d, SCK=%d, MOSI=%d, MISO=%d, RST=%d)\n",
               RC522_PIN_CS, RC522_PIN_SCLK, RC522_PIN_MOSI, RC522_PIN_MISO, RC522_PIN_RST);
    }

    static void prender(int pin) { gpio_set_level(PIN(pin), 1); }
    static void apagar(int pin)  { gpio_set_level(PIN(pin), 0); }

    static void esperar_ms(int ms) {
        vTaskDelay(pdMS_TO_TICKS(ms));
    }

    static long tiempoMs(void) {
        return (long)(esp_timer_get_time() / 1000LL);
    }

    static void servo_escribir_us(int us, int pulsos) {
        if (us < US_MIN) us = US_MIN;
        if (us > US_MAX) us = US_MAX;

        for (int i = 0; i < pulsos; i++) {
            int64_t inicio = esp_timer_get_time();
            gpio_set_level(PIN(pin_Servo), 1);
            while ((esp_timer_get_time() - inicio) < us) {
            }
            gpio_set_level(PIN(pin_Servo), 0);
            while ((esp_timer_get_time() - inicio) < PERIODO_US) {
            }
        }
    }

    static int leerBoton(void) {
        return gpio_get_level(PIN(pin_Boton)) == 0;
    }

    static void limpiarBoton(void) { }

    /* leerTarjeta (ESP32): lee UID de tarjeta MIFARE via RC522 y devuelve 1 si hay exito. */
    static int leerTarjeta(char *uidOut, int maxLen) {
        if (!rc522_listo || uidOut == NULL || maxLen <= 2) return 0;
        uidOut[0] = '\0';

        rc522_clr_bits(MFRC522_REG_BIT_FRAMING, 0x80);
        uint8_t reqa = PICC_CMD_REQA;
        uint8_t atqa[2] = { 0, 0 };
        size_t atqaLen = sizeof(atqa);
        if (!rc522_transceive(&reqa, 1, atqa, &atqaLen, 0x07)) {
            return 0;
        }

        uint8_t anticoll[2] = { PICC_CMD_SEL_CL1, 0x20 };
        uint8_t resp[5] = { 0 };
        size_t respLen = sizeof(resp);
        if (!rc522_transceive(anticoll, 2, resp, &respLen, 0x00) || respLen < 4) {
            return 0;
        }

        uint8_t bcc = (uint8_t)(resp[0] ^ resp[1] ^ resp[2] ^ resp[3]);
        if (respLen >= 5 && resp[4] != bcc) {
            return 0;
        }

        uidOut[0] = '\0';
        for (int i = 0; i < 4; i++) {
            size_t actual = strlen(uidOut);
            if ((int)actual + 2 >= maxLen) break;
            snprintf(uidOut + actual, (size_t)maxLen - actual, "%02X", resp[i]);
        }
        return (uidOut[0] != '\0') ? 1 : 0;
    }

    /* iniciarHardware: configura LEDs, servo, boton con pull-up y lector RC522. */
    static void iniciarHardware(void) {
        gpio_reset_pin(PIN(led_Verde));
        gpio_set_direction(PIN(led_Verde), GPIO_MODE_OUTPUT);
        gpio_set_level(PIN(led_Verde), 0);

        gpio_reset_pin(PIN(led_Rojo));
        gpio_set_direction(PIN(led_Rojo), GPIO_MODE_OUTPUT);
        gpio_set_level(PIN(led_Rojo), 0);

        gpio_reset_pin(PIN(pin_Servo));
        gpio_set_direction(PIN(pin_Servo), GPIO_MODE_OUTPUT);
        gpio_set_level(PIN(pin_Servo), 0);

        gpio_reset_pin(PIN(pin_Boton));
        gpio_set_direction(PIN(pin_Boton), GPIO_MODE_INPUT);
        gpio_set_pull_mode(PIN(pin_Boton), GPIO_PULLUP_ONLY);

        iniciarRC522();
    }
#else
    #include <stdlib.h>
    #include <signal.h>

    #ifdef _WIN32
        #include <windows.h>
        #include <conio.h>
        static void esperar_ms_real(int ms) { Sleep(ms); }
        static void terminal_raw(int on) { (void)on; }

        static int tecla_b_pendiente = 0;
        static int tarjeta_sim_pendiente = 0;

        static void sondear_teclado(void) {
            while (_kbhit()) {
                int c = _getch();
                if (c == 'b' || c == 'B') tecla_b_pendiente = 1;
                if (c == 't' || c == 'T') tarjeta_sim_pendiente = 1;
            }
        }
    #else
        #include <unistd.h>
        #include <termios.h>
        #include <sys/select.h>
        static void esperar_ms_real(int ms) { usleep((useconds_t)ms * 1000U); }

        static struct termios term_orig;
        static void terminal_raw(int on) {
            if (on) {
                struct termios t;
                tcgetattr(0, &term_orig);
                t = term_orig;
                t.c_lflag &= ~(ICANON | ECHO);
                tcsetattr(0, TCSANOW, &t);
            } else {
                tcsetattr(0, TCSANOW, &term_orig);
            }
        }

        static int tecla_b_pendiente = 0;
        static int tarjeta_sim_pendiente = 0;

        static void sondear_teclado(void) {
            fd_set f;
            struct timeval tv = {0, 0};
            FD_ZERO(&f);
            FD_SET(0, &f);
            while (select(1, &f, NULL, NULL, &tv) > 0) {
                char c;
                if (read(0, &c, 1) == 1) {
                    if (c == 'b' || c == 'B') tecla_b_pendiente = 1;
                    if (c == 't' || c == 'T') tarjeta_sim_pendiente = 1;
                }
                FD_ZERO(&f);
                FD_SET(0, &f);
            }
        }
    #endif

    static long tiempo_sim = 0;
    static int ciclo_tarjeta_sim = 0;

    static void esperar_ms(int ms) {
        esperar_ms_real(ms);
        tiempo_sim += (long)ms;
    }

    static long tiempoMs(void) { return tiempo_sim; }

    static void finalizarHardware(void) { terminal_raw(0); }
    static void al_interrumpir(int s) { (void)s; exit(0); }

    static void prender(int pin) { printf("[SIMULACION] Prende pin %d\n", pin); }
    static void apagar(int pin)  { printf("[SIMULACION] Apaga pin %d\n", pin); }

    static void servo_escribir_us(int us, int pulsos) {
        printf("[SIMULACION] Servo pulso = %d us (%d pulsos)\n", us, pulsos);
        esperar_ms(pulsos * 20);
    }

    static int leerBoton(void) {
        sondear_teclado();
        if (tecla_b_pendiente) {
            tecla_b_pendiente = 0;
            return 1;
        }
        return 0;
    }

    static void limpiarBoton(void) {
        sondear_teclado();
        tecla_b_pendiente = 0;
    }

    /*
     * leerTarjeta (PC): al pulsar 't', alterna entre una tarjeta autorizada en
     * minusculas ("a1b2c3d4") y una desconocida ("deadbeef").
     */
    static int leerTarjeta(char *uidOut, int maxLen) {
        sondear_teclado();
        if (!tarjeta_sim_pendiente || uidOut == NULL || maxLen <= 1) {
            return 0;
        }
        tarjeta_sim_pendiente = 0;
        const char *muestra = (ciclo_tarjeta_sim % 2 == 0) ? "a1b2c3d4" : "deadbeef";
        ciclo_tarjeta_sim++;
        snprintf(uidOut, (size_t)maxLen, "%s", muestra);
        return 1;
    }

    /* iniciarHardware: prepara simulacion en consola con teclas 'b' (boton) y 't' (NFC). */
    static void iniciarHardware(void) {
        rc522_listo = 1;
        printf("[SIMULACION] Pines listos: Verde=%d, Rojo=%d, Servo=%d, Boton=%d\n",
               led_Verde, led_Rojo, pin_Servo, pin_Boton);
        printf("[SIMULACION] 'b' = pulsacion boton | 't' = leer tarjeta NFC | Ctrl+C = salir.\n");
        terminal_raw(1);
        atexit(finalizarHardware);
        signal(SIGINT, al_interrumpir);
    }
#endif

/* aMayusculas: convierte letras minusculas a mayusculas usando 'a' - 'A'. */
static void aMayusculas(char *cadena) {
    if (cadena == NULL) return;
    int diff = 'a' - 'A';
    size_t len = strlen(cadena);
    for (size_t i = 0; i < len; i++) {
        if (cadena[i] >= 'a' && cadena[i] <= 'z') {
            cadena[i] = (char)(cadena[i] - diff);
        }
    }
    cadena[len] = '\0';
}

/* uidAutorizado: devuelve 1 si uidCandidato coincide con alguna tarjeta autorizada. */
static int uidAutorizado(const char *uidCandidato) {
    if (uidCandidato == NULL || uidCandidato[0] == '\0') return 0;
    for (int i = 0; i < num_autorizadas; i++) {
        if (strcmp(uidCandidato, autorizadas[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hayPulsosPendientes(void) {
#ifndef ESP_PLATFORM
    sondear_teclado();
    if (tecla_b_pendiente) return 1;
#endif
    return leerBoton();
}

/* pulsoDesdeAngulo: convierte grados (0..180) a microsegundos PWM (500..2500). */
static int pulsoDesdeAngulo(int angulo) {
    if (angulo < 0)   angulo = 0;
    if (angulo > 180) angulo = 180;
    return US_MIN + angulo * (US_MAX - US_MIN) / 180;
}

/* moverMotor: mueve y sostiene el servo en el angulo indicado usando pulsoDesdeAngulo. */
static void moverMotor(int angulo) {
    int us = pulsoDesdeAngulo(angulo);
    servo_escribir_us(us, PULSOS_FIJO);
}

static void moverMotorPaso(int angulo) {
    int us = pulsoDesdeAngulo(angulo);
    servo_escribir_us(us, PULSOS_PASO);
}

/* parpadearRojo: hace parpadear el LED rojo 'veces' con pausas de 'ms' milisegundos. */
static void parpadearRojo(int veces, int ms) {
    for (int i = 0; i < veces; i++) {
        prender(led_Rojo);
        esperar_ms(ms);
        apagar(led_Rojo);
        esperar_ms(ms);
    }
}

/* imprimirHora: imprime en formato hh:mm:ss el tiempo recibido en milisegundos. */
static void imprimirHora(long ms) {
    if (ms < 0) ms = 0;
    unsigned long totalSeg = (unsigned long)ms / 1000UL;
    unsigned long horas    = totalSeg / 3600UL;
    unsigned long minutos  = (totalSeg % 3600UL) / 60UL;
    unsigned long segundos = totalSeg % 60UL;

    printf("Tiempo: %02d:%02d:%02d\n", (int)horas, (int)minutos, (int)segundos);
}

/* imprimirMarca: imprime [hh:mm:ss] sin salto de linea para cada registro. */
static void imprimirMarca(long ms) {
    if (ms < 0) ms = 0;
    unsigned long totalSeg = (unsigned long)ms / 1000UL;
    unsigned long horas    = totalSeg / 3600UL;
    unsigned long minutos  = (totalSeg % 3600UL) / 60UL;
    unsigned long segundos = totalSeg % 60UL;

    printf("[%02d:%02d:%02d]", (int)horas, (int)minutos, (int)segundos);
}

/* registrarIntento: guarda hora y resultado en total % BITACORA_CAP. */
static void registrarIntento(long horas[], int resultados[], int total,
                             long hora, int resultado) {
    int idx = total % BITACORA_CAP;
    horas[idx] = hora;
    resultados[idx] = resultado;
}

static const char *etiquetaResultado(int resultado) {
    switch (resultado) {
        case RES_PERMITIDO:     return "PERMITIDO";
        case RES_FUERA_HORARIO: return "FUERA_HORARIO";
        case RES_VER_BITACORA:  return "VER_BITACORA";
        default:                return "DENEGADO";
    }
}

/* mostrarBitacora: muestra los ultimos intentos guardados en orden cronologico. */
static void mostrarBitacora(long horas[], int resultados[], int total) {
    int mostrados = (total < BITACORA_CAP) ? total : BITACORA_CAP;
    int inicio = (total > BITACORA_CAP) ? (total - BITACORA_CAP) : 0;

    printf("\n=== BITACORA (ultimos %d de %d intentos) ===\n", mostrados, total);
    for (int i = 0; i < mostrados; i++) {
        int numIntento = inicio + i + 1;
        int idx = (inicio + i) % BITACORA_CAP;
        printf("  #%d  ", numIntento);
        imprimirMarca(horas[idx]);
        printf(" -> %s (%d)\n", etiquetaResultado(resultados[idx]), resultados[idx]);
    }
    printf("============================================\n");
    fflush(stdout);
}

/* pruebasCalculo: comprueba formulas del servo, porcentaje y casteo. */
static void pruebasCalculo(void) {
    int grados = 90;
    int bien_servo = pulsoDesdeAngulo(grados);
    int mal_servo  = US_MIN + (grados / 180) * (US_MAX - US_MIN);
    printf("--- Comparacion de formulas (90 grados) ---\n");
    printf("Multiplicar primero: %d us (correcto)\n", bien_servo);
    printf("Dividir primero:     %d us (falla: 90/180 = 0)\n", mal_servo);

    int negados = 3, intentos = 8;
    float bien_pct = (float)negados / intentos * 100.0f;
    float mal_pct  = (float)(negados / intentos) * 100.0f;
    printf("--- Porcentaje de negados ---\n");
    printf("(float)3 / 8 * 100   = %.1f %% (correcto)\n", bien_pct);
    printf("(float)(3 / 8) * 100 = %.1f %% (falla)\n", mal_pct);

    float x = 3.99f;
    printf("--- Reto casteo ---\n");
    printf("(int)3.99         = %d\n", (int)x);
    printf("(int)(3.99 + 0.5) = %d\n", (int)(x + 0.5f));
    printf("(int)roundf(3.99) = %d\n", (int)roundf(x));
}

/* secuenciaMision3: parpadea 3 veces el LED verde y deja rojo encendido al final. */
static void secuenciaMision3(void) {
    apagar(led_Rojo);
    apagar(led_Verde);

    for (int i = 0; i < 3; i++) {
        prender(led_Verde);
        esperar_ms(400);
        apagar(led_Verde);
        esperar_ms(400);
    }

    prender(led_Rojo);
}

/* secuenciaServo: prueba el servo a 0, 90 y 0 grados con indicadores LED. */
static void secuenciaServo(void) {
    apagar(led_Verde);
    prender(led_Rojo);
    printf("Servo a 0 grados:  %d us\n", pulsoDesdeAngulo(0));
    moverMotor(0);
    esperar_ms(1000);

    apagar(led_Rojo);
    prender(led_Verde);
    printf("Servo a 90 grados: %d us\n", pulsoDesdeAngulo(90));
    moverMotor(90);
    esperar_ms(1000);

    apagar(led_Verde);
    prender(led_Rojo);
    printf("Servo a 0 grados:  %d us\n", pulsoDesdeAngulo(0));
    moverMotor(0);
    esperar_ms(1000);

    apagar(led_Rojo);
}

/* mostrarLetrero: muestra instrucciones de tarjeta NFC o clave de pulsos. */
static void mostrarLetrero(void) {
    printf("\nAcerque tarjeta NFC o ingrese %d pulsos (%d para bitacora) en %d s...\n",
           CLAVE_PULSOS, PULSOS_BITACORA, VENTANA_MS / 1000);
    fflush(stdout);
}

/* contarPulsos: espera la primera pulsacion y cuenta pulsos en ventanaMs. */
static int contarPulsos(int ventanaMs) {
    int pulsos = 0;

    limpiarBoton();
    do {
        esperar_ms(10);
    } while (!leerBoton());

    esperar_ms(ANTIRREBOTE_MS);
    pulsos = 1;
    printf("Pulso %d\n", pulsos);
    fflush(stdout);

    while (leerBoton()) {
        esperar_ms(10);
    }
    esperar_ms(ANTIRREBOTE_MS);

    long inicio = tiempoMs();
    while ((tiempoMs() - inicio) < (long)ventanaMs) {
        if (leerBoton()) {
            esperar_ms(ANTIRREBOTE_MS);
            pulsos++;
            printf("Pulso %d\n", pulsos);
            fflush(stdout);

            while (leerBoton()) {
                esperar_ms(10);
            }
            esperar_ms(ANTIRREBOTE_MS);
        }
        esperar_ms(10);
    }

    return pulsos;
}

/* abrirPuerta: abre suave con barra '#' y mantiene abierta 'segundos' segundos. */
static void abrirPuerta(int segundos) {
    printf("Abriendo:\n");
    for (int grados = 0; grados <= ANGULO_ABIERTO; grados += PASO_GRADOS) {
        int bloques = grados / 10;
        moverMotorPaso(grados);
        printf("%3d deg [", grados);
        for (int b = 0; b < bloques; b++) {
            printf("#");
        }
        printf("]\n");
        fflush(stdout);
        esperar_ms(PAUSA_PASO_MS);
    }
    moverMotor(ANGULO_ABIERTO);
    if (segundos > 0) {
        esperar_ms(segundos * 1000);
    }
}

/* cerrarPuerta: regresa suavemente el servo de ANGULO_ABIERTO a 0 grados. */
static void cerrarPuerta(void) {
    printf("Cerrando: ");
    fflush(stdout);
    for (int grados = ANGULO_ABIERTO; grados >= 0; grados -= PASO_GRADOS) {
        moverMotorPaso(grados);
        printf("%d ", grados);
        fflush(stdout);
        esperar_ms(PAUSA_PASO_MS);
    }
    printf("\n");
    moverMotor(0);
}

/* bloquear: ejecuta 'rondasAlarma' rondas de destellos y cuenta regresiva de 'segundos'. */
static void bloquear(int segundos, int rondasAlarma) {
    printf("BLOQUEADA por %d segundos\n", segundos);
    apagar(led_Verde);
    apagar(led_Rojo);

    printf("ALARMA (%d rondas de %d destellos rapidos):\n",
           rondasAlarma, DESTELLOS_ALARMA);
    for (int ronda = 1; ronda <= rondasAlarma; ronda++) {
        printf("  Ronda %d: ", ronda);
        fflush(stdout);
        parpadearRojo(DESTELLOS_ALARMA, PAUSA_DESTELLO_MS);
        for (int d = 0; d < DESTELLOS_ALARMA; d++) {
            printf("* ");
        }
        printf("\n");
        fflush(stdout);
        esperar_ms(PAUSA_RONDA_MS);
    }

    printf("Cuenta regresiva: ");
    fflush(stdout);
    for (int cuenta = segundos; cuenta >= 1; cuenta--) {
        printf("%d ", cuenta);
        fflush(stdout);
        parpadearRojo(1, 500);
    }
    printf("\n");

    fallidos = 0;
    printf("Bloqueo terminado\n");
}

/* negarAcceso: parpadea 3 veces el LED rojo por fallo y bloquea si aplica. */
static void negarAcceso(void) {
    fallidos++;
    printf("ACCESO DENEGADO (%d de %d)\n", fallidos, MAX_FALLIDOS);
    moverMotor(0);
    parpadearRojo(DESTELLOS_FALLO, PAUSA_FALLO_MS);

    if (fallidos >= MAX_FALLIDOS) {
        bloquear(BLOQUEO_S, RONDAS_ALARMA);
    }
}

/* evaluarIntento: evalua tarjeta NFC o clave de pulsos, registra bitacora y actua. */
static void evaluarIntento(int pulsos, int tarjetaPresente, const char *uidLeido) {
    long horaIntento  = tiempoMs();
    int enHorario     = (horaSimulada >= 7 && horaSimulada <= 21);
    int verBitacora   = (!tarjetaPresente && pulsos == PULSOS_BITACORA);
    int credencialOk  = tarjetaPresente ? uidAutorizado(uidLeido) : (pulsos == CLAVE_PULSOS);
    int acceso        = credencialOk && sistemaActivo && enHorario;

    imprimirHora(horaIntento);
    if (tarjetaPresente) {
        printf("Tarjeta UID=%s autorizada=%d sistemaActivo=%d hora=%d enHorario=%d acceso=%d\n",
               uidLeido, credencialOk, sistemaActivo, horaSimulada, enHorario, acceso);
    } else {
        printf("Pulsos=%d claveOk=%d sistemaActivo=%d hora=%d enHorario=%d acceso=%d\n",
               pulsos, credencialOk, sistemaActivo, horaSimulada, enHorario, acceso);
    }

    apagar(led_Verde);
    apagar(led_Rojo);

    if (verBitacora) {
        registrarIntento(bitacora_horas, bitacora_resultados, total_intentos,
                         horaIntento, RES_VER_BITACORA);
        total_intentos++;
        mostrarBitacora(bitacora_horas, bitacora_resultados, total_intentos);
    } else if (!enHorario) {
        printf("FUERA DE HORARIO (hora %d): solo se permite de 7 a 21 h\n", horaSimulada);
        registrarIntento(bitacora_horas, bitacora_resultados, total_intentos,
                         horaIntento, RES_FUERA_HORARIO);
        total_intentos++;
        moverMotor(0);
        prender(led_Rojo);
        esperar_ms(2000);
        apagar(led_Rojo);
    } else if (acceso) {
        fallidos = 0;
        printf("ACCESO PERMITIDO\n");
        registrarIntento(bitacora_horas, bitacora_resultados, total_intentos,
                         horaIntento, RES_PERMITIDO);
        total_intentos++;
        prender(led_Verde);
        abrirPuerta(SEGUNDOS_ABIERTA);
        cerrarPuerta();
        apagar(led_Verde);
    } else {
        registrarIntento(bitacora_horas, bitacora_resultados, total_intentos,
                         horaIntento, RES_DENEGADO);
        total_intentos++;
        negarAcceso();
    }
}

/* cicloPrincipalNFCYBoton: revisa primero si hay tarjeta; si no, revisa el boton. */
static void cicloPrincipalNFCYBoton(void) {
    while (1) {
        mostrarLetrero();
        uid[0] = '\0';

        while (1) {
            if (leerTarjeta(uid, UID_LEN)) {
                aMayusculas(uid);
                printf("UID detectado: %s\n", uid);
                fflush(stdout);
                evaluarIntento(0, 1, uid);
                break;
            }
            if (hayPulsosPendientes()) {
                int pulsos = contarPulsos(VENTANA_MS);
                evaluarIntento(pulsos, 0, "");
                break;
            }
            esperar_ms(10);
        }
    }
}

#ifdef ESP_PLATFORM
#ifdef __cplusplus
extern "C" {
#endif
void app_main(void) {
    iniciarHardware();
    pruebasCalculo();
    secuenciaServo();
    secuenciaMision3();
    apagar(led_Rojo);
    imprimirHora(tiempoMs());
    cicloPrincipalNFCYBoton();
}
#ifdef __cplusplus
}
#endif
#else
int main(void) {
    iniciarHardware();
    pruebasCalculo();
    secuenciaServo();
    secuenciaMision3();
    apagar(led_Rojo);
    imprimirHora(tiempoMs());
    cicloPrincipalNFCYBoton();
    return 0;
}
#endif

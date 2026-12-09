/*
 * Archivo:     blink_example_main.c (Mision 12: Funciones que reciben y devuelven)
 * Proyecto:    Cerradura inteligente NFC
 * Descripcion: Incorpora parametros y valores de retorno (pulsoDesdeAngulo,
 *              moverMotor, parpadearRojo, contarPulsos, abrirPuerta, bloquear
 *              e imprimirHora) manteniendo soporte ESP-IDF y simulacion en PC.
 */

#define _DEFAULT_SOURCE   /* necesario para usleep con -std=c99 en Linux/Mac */

#include <stdio.h>
#include <stdint.h>
#include <math.h>

static int led_Verde = 25;
static int led_Rojo  = 26;
static int pin_Servo = 18;
static int pin_Boton = 4;

#define US_MIN 500        /* 0 grados   */
#define US_MAX 2500       /* 180 grados */
#define PERIODO_US 20000  /* 20 ms = 50 Hz */

#define CLAVE_PULSOS      3    /* pulsos que abren */
#define VENTANA_MS        3000 /* tiempo para contar pulsos */
#define MAX_FALLIDOS      3    /* fallos seguidos para bloquear */
#define BLOQUEO_S         10   /* segundos de bloqueo */
#define SEGUNDOS_ABIERTA  3    /* segundos que permanece abierta */
#define ANTIRREBOTE_MS    50   /* filtro de rebote del boton */
#define DESTELLOS_FALLO   3    /* parpadeos del LED rojo por clave incorrecta */
#define PAUSA_FALLO_MS    200  /* duracion de cada encendido/apagado en fallo */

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

/* Fallos seguidos (un acierto lo reinicia) */
static int fallidos = 0;

/* ---------- Prototipos (Mision 12) ---------- */
static void iniciarHardware(void);
static int pulsoDesdeAngulo(int angulo);
static void moverMotor(int angulo);
static void parpadearRojo(int veces, int ms);
static int contarPulsos(int ventanaMs);
static void abrirPuerta(int segundos);
static void cerrarPuerta(void);
static void bloquear(int segundos, int rondasAlarma);
static void imprimirHora(long ms);
static void mostrarLetrero(void);
static void negarAcceso(void);
static void evaluarIntento(int pulsos);
static void pruebasCalculo(void);
static void secuenciaMision3(void);
static void secuenciaServo(void);

#ifdef ESP_PLATFORM
    #include "freertos/FreeRTOS.h"
    #include "freertos/task.h"
    #include "driver/gpio.h"
    #include "esp_timer.h"

    /* Casteo a gpio_num_t: necesario si el archivo es .cpp */
    #define PIN(p) ((gpio_num_t)(p))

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

    /* iniciarHardware: configura LEDs, servo y boton con pull-up en ESP32. */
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
    }
#else
    #include <stdlib.h>
    #include <signal.h>

    #ifdef _WIN32
        #include <windows.h>
        #include <conio.h>
        static void esperar_ms_real(int ms) { Sleep(ms); }
        static void terminal_raw(int on) { (void)on; }

        static int hay_tecla_b(void) {
            int encontrada = 0;
            while (_kbhit()) {
                int c = _getch();
                if (c == 'b' || c == 'B') encontrada = 1;
            }
            return encontrada;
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

        static int hay_tecla_b(void) {
            int encontrada = 0;
            fd_set f;
            struct timeval tv = {0, 0};
            FD_ZERO(&f);
            FD_SET(0, &f);
            while (select(1, &f, NULL, NULL, &tv) > 0) {
                char c;
                if (read(0, &c, 1) == 1 && (c == 'b' || c == 'B')) encontrada = 1;
                FD_ZERO(&f);
                FD_SET(0, &f);
            }
            return encontrada;
        }
    #endif

    static long tiempo_sim = 0;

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

    static int leerBoton(void) { return hay_tecla_b(); }
    static void limpiarBoton(void) { (void)hay_tecla_b(); }

    /* iniciarHardware: prepara simulacion en consola y lectura de tecla 'b'. */
    static void iniciarHardware(void) {
        printf("[SIMULACION] Pines listos: Verde=%d, Rojo=%d, Servo=%d, Boton=%d\n",
               led_Verde, led_Rojo, pin_Servo, pin_Boton);
        printf("[SIMULACION] Cada tecla 'b' es una pulsacion. Ctrl+C para salir.\n");
        terminal_raw(1);
        atexit(finalizarHardware);
        signal(SIGINT, al_interrumpir);
    }
#endif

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

/* mostrarLetrero: muestra el aviso para ingresar la clave por pulsaciones. */
static void mostrarLetrero(void) {
    printf("\nEsperando clave: %d pulsaciones en %d segundos...\n",
           CLAVE_PULSOS, VENTANA_MS / 1000);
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

/* negarAcceso: parpadea 3 veces el LED rojo por clave incorrecta y bloquea si aplica. */
static void negarAcceso(void) {
    fallidos++;
    printf("CLAVE INCORRECTA (%d de %d)\n", fallidos, MAX_FALLIDOS);
    moverMotor(0);
    parpadearRojo(DESTELLOS_FALLO, PAUSA_FALLO_MS);

    if (fallidos >= MAX_FALLIDOS) {
        bloquear(BLOQUEO_S, RONDAS_ALARMA);
    }
}

/* evaluarIntento: comprueba horario y clave para abrir la puerta o negar el acceso. */
static void evaluarIntento(int pulsos) {
    int claveOk   = (pulsos == CLAVE_PULSOS);
    int enHorario = (horaSimulada >= 7 && horaSimulada <= 21);
    int acceso    = claveOk && sistemaActivo && enHorario;

    imprimirHora(tiempoMs());
    printf("Pulsos=%d claveOk=%d sistemaActivo=%d hora=%d enHorario=%d acceso=%d\n",
           pulsos, claveOk, sistemaActivo, horaSimulada, enHorario, acceso);

    apagar(led_Verde);
    apagar(led_Rojo);

    if (!enHorario) {
        printf("FUERA DE HORARIO (hora %d): solo se permite de 7 a 21 h\n", horaSimulada);
        moverMotor(0);
        prender(led_Rojo);
        esperar_ms(2000);
        apagar(led_Rojo);
    } else if (acceso) {
        fallidos = 0;
        printf("ACCESO PERMITIDO\n");
        prender(led_Verde);
        abrirPuerta(SEGUNDOS_ABIERTA);
        cerrarPuerta();
        apagar(led_Verde);
    } else {
        negarAcceso();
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

    while (1) {
        mostrarLetrero();
        int pulsos = contarPulsos(VENTANA_MS);
        evaluarIntento(pulsos);
    }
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

    while (1) {
        mostrarLetrero();
        int pulsos = contarPulsos(VENTANA_MS);
        evaluarIntento(pulsos);
    }
    return 0;
}
#endif
#endif

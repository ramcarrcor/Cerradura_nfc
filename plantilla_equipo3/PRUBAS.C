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
#define ANTIRREBOTE_MS    50   /* filtro de rebote del boton */
#define DESTELLOS_FALLO   3    /* parpadeos del LED rojo por clave incorrecta */
#define PAUSA_FALLO_MS    200  /* duracion de cada encendido/apagado en fallo */

/* Requisito 6: barrido suave del servo */
#define ANGULO_ABIERTO 90   /* grados con la puerta abierta */
#define PASO_GRADOS    10   /* de cuantos grados en cuantos */
#define PULSOS_PASO    5    /* pulsos PWM por paso (5 x 20 ms = 100 ms) */
#define PAUSA_PASO_MS  50   /* pausa extra entre pasos (probar 30, 50, 100) */
#define PULSOS_FIJO    25   /* pulsos para mover y sostener (~500 ms) */

/* Mision 10: alarma con ciclos for anidados */
#define RONDAS_ALARMA      3
#define DESTELLOS_ALARMA   3
#define PAUSA_DESTELLO_MS  80
#define PAUSA_RONDA_MS     250

/* Estado del sistema y hora simulada (cambiar a 22 para probar fuera de horario) */
static int sistemaActivo = 1;
static int horaSimulada  = 10;

/* Fallos seguidos (un acierto lo reinicia) */
static int fallidos = 0;

#ifdef ESP_PLATFORM
    #include "freertos/FreeRTOS.h"
    #include "freertos/task.h"
    #include "driver/gpio.h"
    #include "esp_timer.h"

    /* Casteo a gpio_num_t: necesario si el archivo es .cpp */
    #define PIN(p) ((gpio_num_t)(p))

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

        /* Boton: entrada con pull-up interno (presionado = 0) */
        gpio_reset_pin(PIN(pin_Boton));
        gpio_set_direction(PIN(pin_Boton), GPIO_MODE_INPUT);
        gpio_set_pull_mode(PIN(pin_Boton), GPIO_PULLUP_ONLY);
    }

    static void prender(int pin) { gpio_set_level(PIN(pin), 1); }
    static void apagar(int pin)  { gpio_set_level(PIN(pin), 0); }

    static void esperar_ms(int ms) {
        vTaskDelay(pdMS_TO_TICKS(ms));
    }

    /* Milisegundos desde que arranco la placa */
    static unsigned long tiempoMs(void) {
        return (unsigned long)(esp_timer_get_time() / 1000ULL);
    }

    /* Envia 'pulsos' pulsos PWM por software a 50 Hz (cada uno dura 20 ms) */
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

    /* 1 si el boton esta presionado, 0 si no */
    static int leerBoton(void) {
        return gpio_get_level(PIN(pin_Boton)) == 0;
    }

    /* En la placa no hay teclas acumuladas que descartar */
    static void limpiarBoton(void) { }
#else
    #include <stdlib.h>
    #include <signal.h>

    #ifdef _WIN32
        #include <windows.h>
        #include <conio.h>
        static void esperar_ms_real(int ms) { Sleep(ms); }

        static void terminal_raw(int on) { (void)on; }

        /* Revisa si se presiono la tecla 'b' */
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

    static unsigned long tiempo_sim = 0;

    static void esperar_ms(int ms) {
        esperar_ms_real(ms);
        tiempo_sim += (unsigned long)ms;
    }

    static unsigned long tiempoMs(void) { return tiempo_sim; }

    static void finalizarHardware(void) { terminal_raw(0); }

    static void al_interrumpir(int s) { (void)s; exit(0); }

    static void iniciarHardware(void) {
        printf("[SIMULACION] Pines listos: Verde=%d, Rojo=%d, Servo=%d, Boton=%d\n",
               led_Verde, led_Rojo, pin_Servo, pin_Boton);
        printf("[SIMULACION] Cada tecla 'b' es una pulsacion. Ctrl+C para salir.\n");
        terminal_raw(1);
        atexit(finalizarHardware);
        signal(SIGINT, al_interrumpir);
    }

    static void prender(int pin) { printf("[SIMULACION] Prende pin %d\n", pin); }
    static void apagar(int pin)  { printf("[SIMULACION] Apaga pin %d\n", pin); }

    static void servo_escribir_us(int us, int pulsos) {
        printf("[SIMULACION] Servo pulso = %d us (%d pulsos)\n", us, pulsos);
        esperar_ms(pulsos * 20);
    }

    /* En la PC cada 'b' es una pulsacion corta: devuelve 1 una sola vez */
    static int leerBoton(void) { return hay_tecla_b(); }

    /* Descarta teclas acumuladas mientras la cerradura estaba ocupada */
    static void limpiarBoton(void) { (void)hay_tecla_b(); }
#endif

/* ---------- Servo: grados -> microsegundos (formula de la mision 4) ---------- */
static int servoMover(int grados, int pulsos) {
    if (grados < 0)   grados = 0;
    if (grados > 180) grados = 180;

    int us = US_MIN + grados * (US_MAX - US_MIN) / 180;
    servo_escribir_us(us, pulsos);
    return us;
}

/* Mueve y sostiene ~500 ms (para posiciones fijas) */
static int servoPulso(int grados) {
    return servoMover(grados, PULSOS_FIJO);
}

/* Un paso corto del barrido */
static int servoPaso(int grados) {
    return servoMover(grados, PULSOS_PASO);
}

/* ---------- Mision 4: dos ordenes de la formula ---------- */
static void compararFormulas(void) {
    int grados = 90;

    int bien = US_MIN + grados * (US_MAX - US_MIN) / 180;     /* 1500 */
    int mal  = US_MIN + (grados / 180) * (US_MAX - US_MIN);   /* 500: 90/180 = 0 */

    printf("--- Comparacion de formulas (90 grados) ---\n");
    printf("Multiplicar primero: %d us (correcto)\n", bien);
    printf("Dividir primero:     %d us (falla: 90/180 = 0)\n", mal);
}

/* ---------- Mision 4: ms -> hh:mm:ss ---------- */
static void imprimirTiempo(unsigned long ms) {
    unsigned long totalSeg = ms / 1000UL;
    unsigned long horas    = totalSeg / 3600UL;
    unsigned long minutos  = (totalSeg % 3600UL) / 60UL;
    unsigned long segundos = totalSeg % 60UL;

    printf("Tiempo: %02d:%02d:%02d\n", (int)horas, (int)minutos, (int)segundos);
}

/* Imprime [hh:mm:ss] sin salto de linea, para usarlo como prefijo */
static void imprimirMarca(unsigned long ms) {
    unsigned long totalSeg = ms / 1000UL;
    unsigned long horas    = totalSeg / 3600UL;
    unsigned long minutos  = (totalSeg % 3600UL) / 60UL;
    unsigned long segundos = totalSeg % 60UL;

    printf("[%02d:%02d:%02d] ", (int)horas, (int)minutos, (int)segundos);
}

/* ---------- Mision 4: porcentaje de negados ---------- */
static void porcentajeNegados(void) {
    int negados  = 3;
    int intentos = 8;

    float bien = (float)negados / intentos * 100.0f;    /* 37.5 */
    float mal  = (float)(negados / intentos) * 100.0f;  /* 0.0  */

    printf("--- Porcentaje de negados ---\n");
    printf("(float)3 / 8 * 100   = %.1f %% (correcto)\n", bien);
    printf("(float)(3 / 8) * 100 = %.1f %% (falla)\n", mal);
}

/* ---------- Mision 4: reto casteo ---------- */
static void retoCasteo(void) {
    float x = 3.99f;
    int truncado   = (int)x;          /* 3 */
    int redondeado = (int)(x + 0.5f); /* 4 */
    int redond2    = (int)roundf(x);  /* 4 */

    printf("--- Reto casteo ---\n");
    printf("(int)3.99         = %d\n", truncado);
    printf("(int)(3.99 + 0.5) = %d\n", redondeado);
    printf("(int)roundf(3.99) = %d\n", redond2);
}

/* ---------- Mision 3: parpadeo 3 veces verde y rojo encendido al final ---------- */
static void secuencia_mision_3(void) {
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

/* ---------- Mision 4: la puerta se mueve con el servo ---------- */
static void secuencia_servo(void) {
    apagar(led_Verde);
    prender(led_Rojo);
    printf("Servo a 0 grados:  %d us\n", servoPulso(0));
    esperar_ms(1000);

    apagar(led_Rojo);
    prender(led_Verde);
    printf("Servo a 90 grados: %d us\n", servoPulso(90));
    esperar_ms(1000);

    apagar(led_Verde);
    prender(led_Rojo);
    printf("Servo a 0 grados:  %d us\n", servoPulso(0));
    esperar_ms(1000);

    apagar(led_Rojo);
}

static void pruebas_calculo(void) {
    compararFormulas();
    porcentajeNegados();
    retoCasteo();
}

/* ---------- Mision 5: horario permitido de 7 a 21 h ---------- */
static int calcularEnHorario(int hora) {
    return (hora >= 7 && hora <= 21);
}

/* ---------- Requisito 4: clave de pulsos (con antirrebote) ---------- */
static int contarPulsos(int ventanaMs) {
    int pulsos = 0;

    printf("\nEsperando clave: %d pulsaciones en %d segundos...\n",
           CLAVE_PULSOS, ventanaMs / 1000);
    limpiarBoton();   /* descarta teclas acumuladas mientras estuvo ocupada */

    /* 1. do-while: esperar la primera pulsacion */
    do {
        esperar_ms(10);
    } while (!leerBoton());
    esperar_ms(ANTIRREBOTE_MS);          /* antirrebote al PRESIONAR */
    pulsos = 1;
    printf("Pulso %d\n", pulsos);

    /* 2. Esperar a que suelte el boton */
    while (leerBoton()) {
        esperar_ms(10);
    }
    esperar_ms(ANTIRREBOTE_MS);          /* antirrebote al SOLTAR */

    /* 3. Contar pulsaciones durante los 3 segundos siguientes */
    unsigned long inicio = tiempoMs();
    while ((tiempoMs() - inicio) < (unsigned long)ventanaMs) {
        if (leerBoton()) {
            esperar_ms(ANTIRREBOTE_MS);  /* antirrebote al PRESIONAR */
            pulsos++;
            printf("Pulso %d\n", pulsos);

            while (leerBoton()) {
                esperar_ms(10);
            }
            esperar_ms(ANTIRREBOTE_MS);  /* antirrebote al SOLTAR */
        }
        esperar_ms(10);
    }

    return pulsos;
}

/* ---------- Requisito 6 + Mision 10: abrir suave con barra de progreso ---------- */
static void abrirPuerta(void) {
    printf("Abriendo:\n");
    for (int grados = 0; grados <= ANGULO_ABIERTO; grados += PASO_GRADOS) {
        int bloques = grados / 10;
        servoPaso(grados);
        printf("%3d deg [", grados);
        for (int b = 0; b < bloques; b++) {
            printf("#");
        }
        printf("]\n");
        fflush(stdout);
        esperar_ms(PAUSA_PASO_MS);
    }
    servoPulso(ANGULO_ABIERTO);      /* sostener abierto */
}

/* ---------- Requisito 6: la puerta cierra suave (for de 90 a 0) ---------- */
static void cerrarPuerta(void) {
    printf("Cerrando: ");
    fflush(stdout);
    for (int grados = ANGULO_ABIERTO; grados >= 0; grados -= PASO_GRADOS) {
        servoPaso(grados);
        printf("%d ", grados);
        fflush(stdout);
        esperar_ms(PAUSA_PASO_MS);
    }
    printf("\n");
    servoPulso(0);                   /* sostener cerrado */
}

/* ---------- Mision 10: alarma de 3 rondas x 3 destellos rapidos ---------- */
static void sonarAlarma(void) {
    printf("ALARMA (%d rondas de %d destellos rapidos):\n",
           RONDAS_ALARMA, DESTELLOS_ALARMA);
    for (int ronda = 1; ronda <= RONDAS_ALARMA; ronda++) {
        printf("  Ronda %d: ", ronda);
        fflush(stdout);
        for (int destello = 1; destello <= DESTELLOS_ALARMA; destello++) {
            prender(led_Rojo);
            esperar_ms(PAUSA_DESTELLO_MS);
            apagar(led_Rojo);
            esperar_ms(PAUSA_DESTELLO_MS);
            printf("* ");
            fflush(stdout);
        }
        printf("\n");
        esperar_ms(PAUSA_RONDA_MS);
    }
}

/* ---------- Requisito 5 y 6 + Mision 10: alarma y bloqueo con cuenta regresiva ---------- */
static void bloquear(int segundos) {
    printf("BLOQUEADA por %d segundos\n", segundos);
    apagar(led_Verde);
    apagar(led_Rojo);

    /* 1. Alarma antes de la cuenta regresiva */
    sonarAlarma();

    /* 2. Cuenta regresiva */
    printf("Cuenta regresiva: ");
    fflush(stdout);
    for (int cuenta = segundos; cuenta >= 1; cuenta--) {
        printf("%d ", cuenta);
        fflush(stdout);
        prender(led_Rojo);           /* el rojo parpadea cada segundo */
        esperar_ms(500);
        apagar(led_Rojo);
        esperar_ms(500);
    }
    printf("\n");

    fallidos = 0;
    printf("Bloqueo terminado\n");
}

/* ---------- Mision 6: abre o niega (if / else if / else) ---------- */
static void decidirAcceso(void) {
    int pulsos    = contarPulsos(VENTANA_MS);
    int claveOk   = (pulsos == CLAVE_PULSOS);
    int enHorario = calcularEnHorario(horaSimulada);
    int acceso    = claveOk && sistemaActivo && enHorario;

    imprimirMarca(tiempoMs());
    printf("Pulsos = %d\n", pulsos);
    printf("claveOk       = %d\n", claveOk);
    printf("sistemaActivo = %d\n", sistemaActivo);
    printf("horaSimulada  = %d\n", horaSimulada);
    printf("enHorario     = %d\n", enHorario);
    printf("acceso        = %d\n", acceso);

    apagar(led_Verde);
    apagar(led_Rojo);

    /* 1. Primero lo que descarta todo lo demas: fuera de horario */
    if (!enHorario) {
        printf("FUERA DE HORARIO (hora %d): solo se permite de 7 a 21 h\n", horaSimulada);
        servoPulso(0);
        prender(led_Rojo);
        esperar_ms(2000);
        apagar(led_Rojo);
    }
    /* 2. Hay acceso: verde, abrir suave, esperar 3 s, cerrar suave */
    else if (acceso) {
        fallidos = 0;
        printf("ACCESO PERMITIDO\n");
        prender(led_Verde);
        abrirPuerta();
        esperar_ms(3000);
        cerrarPuerta();
        apagar(led_Verde);
    }
    /* 3. Cualquier otro caso: fallo, LED rojo parpadea 3 veces */
    else {
        fallidos++;
        printf("CLAVE INCORRECTA (%d de %d)\n", fallidos, MAX_FALLIDOS);
        servoPulso(0);
        for (int p = 0; p < DESTELLOS_FALLO; p++) {
            prender(led_Rojo);
            esperar_ms(PAUSA_FALLO_MS);
            apagar(led_Rojo);
            esperar_ms(PAUSA_FALLO_MS);
        }

        if (fallidos >= MAX_FALLIDOS) {
            bloquear(BLOQUEO_S);
        }
    }
}

#ifdef ESP_PLATFORM
#ifdef __cplusplus
extern "C" {
#endif
void app_main(void) {
    iniciarHardware();
    pruebas_calculo();
    secuencia_servo();
    secuencia_mision_3();
    apagar(led_Rojo);
    imprimirTiempo(tiempoMs());

    /* Requisito 4: la cerradura nunca se apaga */
    while (1) {
        decidirAcceso();
    }
}
#ifdef __cplusplus
}
#endif
#else
int main(void) {
    iniciarHardware();
    pruebas_calculo();
    secuencia_servo();
    secuencia_mision_3();
    apagar(led_Rojo);
    imprimirTiempo(tiempoMs());

    while (1) {
        decidirAcceso();
    }
    return 0;
}
#endif

#include <stdio.h>
#include <math.h>

static int led_Verde = 25;
static int led_Rojo  = 26;
static int pin_Servo = 18;
static int pin_Boton = 4;

#define US_MIN 500        /* 0 grados   */
#define US_MAX 2500       /* 180 grados */
#define PERIODO_US 20000  /* 20 ms = 50 Hz */

/* Estado del sistema y hora simulada (cambiar a 22 para probar fuera de horario) */
static int sistemaActivo = 1;
static int horaSimulada  = 10;

#ifdef ESP_PLATFORM
    #include "freertos/FreeRTOS.h"
    #include "freertos/task.h"
    #include "driver/gpio.h"
    #include "esp_timer.h"

    static void iniciarHardware(void) {
        gpio_reset_pin(led_Verde);
        gpio_set_direction(led_Verde, GPIO_MODE_OUTPUT);
        gpio_set_level(led_Verde, 0);

        gpio_reset_pin(led_Rojo);
        gpio_set_direction(led_Rojo, GPIO_MODE_OUTPUT);
        gpio_set_level(led_Rojo, 0);

        gpio_reset_pin(pin_Servo);
        gpio_set_direction(pin_Servo, GPIO_MODE_OUTPUT);
        gpio_set_level(pin_Servo, 0);

        /* Boton: entrada con pull-up interno (presionado = 0) */
        gpio_reset_pin(pin_Boton);
        gpio_set_direction(pin_Boton, GPIO_MODE_INPUT);
        gpio_set_pull_mode(pin_Boton, GPIO_PULLUP_ONLY);
    }

    static void prender(int pin) { gpio_set_level(pin, 1); }
    static void apagar(int pin)  { gpio_set_level(pin, 0); }

    static void esperar_ms(int ms) {
        vTaskDelay(pdMS_TO_TICKS(ms));
    }

    /* Milisegundos desde que arranco la placa */
    static unsigned long tiempoMs(void) {
        return (unsigned long)(esp_timer_get_time() / 1000ULL);
    }

    /* Envia pulsos PWM por software a 50 Hz durante ~500 ms */
    static void servo_escribir_us(int us) {
        if (us < US_MIN) us = US_MIN;
        if (us > US_MAX) us = US_MAX;

        for (int i = 0; i < 25; i++) {
            int64_t inicio = esp_timer_get_time();
            gpio_set_level(pin_Servo, 1);
            while ((esp_timer_get_time() - inicio) < us) {
            }
            gpio_set_level(pin_Servo, 0);
            while ((esp_timer_get_time() - inicio) < PERIODO_US) {
            }
        }
    }

    /* En la placa solo se espera; el boton se lee al terminar */
    static void esperar_boton_ms(int ms) { esperar_ms(ms); }

    /* 1 si el boton esta presionado, 0 si no */
    static int leerBoton(void) {
        return gpio_get_level(pin_Boton) == 0;
    }
#else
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
    static int boton_sim = 0;

    static void esperar_ms(int ms) {
        esperar_ms_real(ms);
        tiempo_sim += (unsigned long)ms;
    }

    static unsigned long tiempoMs(void) { return tiempo_sim; }

    static void iniciarHardware(void) {
        printf("[SIMULACION] Pines listos: Verde=%d, Rojo=%d, Servo=%d, Boton=%d\n",
               led_Verde, led_Rojo, pin_Servo, pin_Boton);
    }

    static void prender(int pin) { printf("[SIMULACION] Prende pin %d\n", pin); }
    static void apagar(int pin)  { printf("[SIMULACION] Apaga pin %d\n", pin); }

    static void servo_escribir_us(int us) {
        printf("[SIMULACION] Servo pulso = %d us\n", us);
        esperar_ms(500);
    }

    /* En la PC: durante la espera, la tecla 'b' simula el boton */
    static void esperar_boton_ms(int ms) {
        boton_sim = 0;
        terminal_raw(1);
        for (int t = 0; t < ms; t += 50) {
            if (hay_tecla_b()) boton_sim = 1;
            esperar_ms(50);
        }
        terminal_raw(0);
    }

    static int leerBoton(void) { return boton_sim; }
#endif

/* ---------- Servo: grados -> microsegundos ---------- */
static int servoPulso(int grados) {
    if (grados < 0)   grados = 0;
    if (grados > 180) grados = 180;

    int us = US_MIN + grados * (US_MAX - US_MIN) / 180;
    servo_escribir_us(us);
    return us;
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
    int redond2    = (int)roundf(x); /* 4 */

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

/* ---------- Mision 5: horario permitido de 7 a 21 h ---------- */
static int calcularEnHorario(int hora) {
    return (hora >= 7 && hora <= 21);
}

/* ---------- Mision 5, Requisito 2: condicion de acceso ---------- */
static int requisito2(void) {
    /* 1. Avisar y esperar 3 segundos con el boton */
    printf("\n--- Mision 5 / Requisito 2: condicion de acceso ---\n");
    printf("Mantenga presionado el boton durante 3 segundos...\n");
    esperar_boton_ms(3000);

    /* 2. Leer el boton y guardarlo */
    int boton = leerBoton();
    unsigned long horaIntento = tiempoMs();

    /* 3. Horario permitido */
    int enHorario = calcularEnHorario(horaSimulada);

    /* 4. Acceso = las tres condiciones juntas */
    int acceso = boton && sistemaActivo && enHorario;

    printf("boton         = %d\n", boton);
    printf("sistemaActivo = %d\n", sistemaActivo);
    printf("horaSimulada  = %d\n", horaSimulada);
    printf("enHorario     = %d\n", enHorario);
    printf("acceso        = %d\n", acceso);

    imprimirMarca(horaIntento);
    printf("Intento %s\n", acceso ? "PERMITIDO" : "DENEGADO");

    return acceso;
}

/* ---------- Mision 6: abre o niega (if / else if / else) ---------- */
static void decidirAcceso(void) {
    int acceso    = requisito2();
    int enHorario = calcularEnHorario(horaSimulada);

    printf("\n--- Mision 6: decision ---\n");

    /* Partimos con todo apagado y la puerta cerrada */
    apagar(led_Verde);
    apagar(led_Rojo);

    /* 1. Primero lo que descarta todo lo demas: fuera de horario */
    if (!enHorario) {
        printf("FUERA DE HORARIO (hora %d): solo se permite de 7 a 21 h\n", horaSimulada);
        servoPulso(0);
        prender(led_Rojo);
    }
    /* 2. Hay acceso: verde, abrir, esperar 3 s y cerrar */
    else if (acceso) {
        printf("ACCESO PERMITIDO: abriendo puerta\n");
        prender(led_Verde);
        printf("Servo a 90 grados: %d us\n", servoPulso(90));
        esperar_ms(3000);
        printf("Servo a 0 grados:  %d us\n", servoPulso(0));
        apagar(led_Verde);
    }
    /* 3. Cualquier otro caso: un destello rojo de 1 segundo */
    else {
        printf("ACCESO DENEGADO: la puerta sigue cerrada\n");
        servoPulso(0);
        prender(led_Rojo);
        esperar_ms(1000);
        apagar(led_Rojo);
    }
}

static void pruebas_calculo(void) {
    compararFormulas();
    porcentajeNegados();
    retoCasteo();
}

#ifdef ESP_PLATFORM
void app_main(void) {
    iniciarHardware();
    pruebas_calculo();
    secuencia_servo();
    secuencia_mision_3();
    decidirAcceso();

    while (1) {
        imprimirTiempo(tiempoMs());
        esperar_ms(2000);
    }
}
#else
int main(void) {
    iniciarHardware();
    pruebas_calculo();
    secuencia_servo();
    secuencia_mision_3();
    decidirAcceso();

    for (int i = 0; i < 5; i++) {
        imprimirTiempo(tiempoMs());
        esperar_ms(1000);
    }
    return 0;
}
#endif

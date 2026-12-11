#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_NeoPixel.h>

// =================================================================
// 1. CONFIGURACIÓN DE HARDWARE Y JUEGO
// =================================================================
#define PIN_TIRA_LED     16    // Pin de datos DIN de la tira Steren
#define TOTAL_LEDS_TIRA  150   // Total del rollo de 5 m (se apagan los que no se usan)
#define LEDS_JUEGO       30    // 30 LEDs (~1 m) activos para el juego

#define PIN_JOY_SW       4     // Pin SW del joystick a GND (INPUT_PULLUP -> activo en LOW)
#define DEBOUNCE_MS      35    // Antirrebote para pulsador mecánico del joystick

#define PIN_SDA          8     // OLED I2C SDA
#define PIN_SCL          9     // OLED I2C SCL
#define SCREEN_WIDTH     128
#define SCREEN_HEIGHT    64
#define OLED_RESET       -1
#define OLED_ADDR        0x3C

#define NIVEL_MAXIMO           10
#define PUNTOS_POR_NIVEL       2     // Sube de nivel cada 2 puntos (Niv 1..10)
#define TIEMPO_HOLD_RESET_MS   4000  // Mantener 4 segundos para forzar reinicio al menú
#define TIEMPO_ESPERA_POST_MS  2000  // Esperar 2 segundos tras perder o ganar antes de rejugar

// Porcentajes por nivel (1 a 10), con Nivel 10 en 100%
const int VELOCIDAD_PCT_NIVEL[NIVEL_MAXIMO] = {
  20, 25, 33, 45, 56, 67, 80, 88, 95, 100
};

// Periodos en ms del Software Timer correspondientes a cada nivel (1..10)
const uint32_t PERIODO_MS_NIVEL[NIVEL_MAXIMO] = {
  180, 144, 109, 80, 64, 54, 45, 41, 38, 28
};

Adafruit_NeoPixel tira(TOTAL_LEDS_TIRA, PIN_TIRA_LED, NEO_GRB + NEO_KHZ800);
Adafruit_SSD1306 oled(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// =================================================================
// 2. ESTADOS, EVENTOS Y PRIMITIVAS FREERTOS
// =================================================================
enum EstadoJuego {
  ESTADO_MENU,       // Menú principal: "RTOS PINPONG" / "Presione para iniciar"
  ESTADO_IDA,        // Pelota avanzando hacia el extremo lejano (0 -> LEDS_JUEGO-1)
  ESTADO_REGRESO,    // Pelota regresando hacia el jugador (LEDS_JUEGO-1 -> 0)
  ESTADO_GAME_OVER,  // Derrota por fallo de tiempo o golpe fuera de margen
  ESTADO_VICTORIA    // Juego completado al superar el Nivel 10
};

enum EventoSistema {
  EV_TICK_PELOTA,       // Software Timer periódico: mueve la pelota un paso
  EV_JOY_PULSADO,       // Pulsación corta en SW: iniciar, golpear o rejugar (tras 2s)
  EV_JOY_HOLD_4S,       // Software Timer One-Shot (4s): reiniciar al menú principal
  EV_ESPERA_TERMINADA   // Software Timer One-Shot (2s): habilita volver a jugar
};

struct EstadoPingPong {
  EstadoJuego estado;
  int posPelota;
  int puntaje;
  int record;
  int nivel;          // 1 a 10
  int velocidadPct;   // 20 a 100
  int margenActual;   // 3 LEDs (<2 pts), 2 LEDs (2..6 pts), 1 LED (>=7 pts)
  bool puedeRejugar;  // true una vez que pasan los 2s en GAME_OVER o VICTORIA
  uint32_t periodoMs;
  uint8_t destelloGolpe;
  const char* motivoFin;
};

EstadoPingPong juego;

SemaphoreHandle_t xMutexEstado         = NULL;
QueueHandle_t     xQueueEventos        = NULL;
TimerHandle_t     xTimerPelota         = NULL;
TimerHandle_t     xTimerReset4s        = NULL;
TimerHandle_t     xTimerEsperaReinicio = NULL;

TaskHandle_t hTaskJoystick = NULL;
TaskHandle_t hTaskLogica   = NULL;
TaskHandle_t hTaskSalida   = NULL;

// =================================================================
// 3. FUNCIONES DE DIFICULTAD Y NIVELES (1 A 10)
// =================================================================
int calcularMargenPorPuntaje(int pts) {
  if (pts >= 7) return 1;
  if (pts >= 2) return 2;
  return 3; // Inicio (0 y 1 puntos): 3 LEDs de tolerancia
}

int calcularNivelPorPuntaje(int pts) {
  int niv = 1 + (pts / PUNTOS_POR_NIVEL);
  if (niv < 1) niv = 1;
  if (niv > NIVEL_MAXIMO) niv = NIVEL_MAXIMO;
  return niv;
}

int obtenerVelocidadPctPorNivel(int nivel) {
  int idx = constrain(nivel - 1, 0, NIVEL_MAXIMO - 1);
  return VELOCIDAD_PCT_NIVEL[idx];
}

uint32_t obtenerPeriodoMsPorNivel(int nivel) {
  int idx = constrain(nivel - 1, 0, NIVEL_MAXIMO - 1);
  return PERIODO_MS_NIVEL[idx];
}

// =================================================================
// 4. CALLBACKS DE SOFTWARE TIMERS (SIN BLOQUEOS NI DELAY)
// =================================================================
void vCallbackTimerPelota(TimerHandle_t xTimer) {
  EventoSistema ev = EV_TICK_PELOTA;
  xQueueSend(xQueueEventos, &ev, 0);
}

void vCallbackTimerReset4s(TimerHandle_t xTimer) {
  if (digitalRead(PIN_JOY_SW) == LOW) {
    EventoSistema ev = EV_JOY_HOLD_4S;
    xQueueSend(xQueueEventos, &ev, 0);
  }
}

void vCallbackTimerEsperaReinicio(TimerHandle_t xTimer) {
  EventoSistema ev = EV_ESPERA_TERMINADA;
  xQueueSend(xQueueEventos, &ev, 0);
}

// =================================================================
// 5. AUXILIARES DE ESTADO
// =================================================================
void aplicarParametrosDePuntaje(int pts) {
  juego.nivel        = calcularNivelPorPuntaje(pts);
  juego.velocidadPct = obtenerVelocidadPctPorNivel(juego.nivel);
  juego.periodoMs    = obtenerPeriodoMsPorNivel(juego.nivel);
  juego.margenActual = calcularMargenPorPuntaje(pts);
}

void prepararNuevaPartida() {
  xTimerStop(xTimerEsperaReinicio, 0);
  juego.estado        = ESTADO_IDA;
  juego.posPelota     = 1;
  juego.puntaje       = 0;
  juego.destelloGolpe = 0;
  juego.puedeRejugar  = true;
  juego.motivoFin     = "";
  aplicarParametrosDePuntaje(0);

  xTimerChangePeriod(xTimerPelota, pdMS_TO_TICKS(juego.periodoMs), 0);
  xTimerStart(xTimerPelota, 0);
}

void volverAlMenu(const char* motivo) {
  xTimerStop(xTimerPelota, 0);
  xTimerStop(xTimerEsperaReinicio, 0);
  juego.estado        = ESTADO_MENU;
  juego.posPelota     = 0;
  juego.puntaje       = 0;
  juego.destelloGolpe = 0;
  juego.puedeRejugar  = true;
  juego.motivoFin     = motivo;
  aplicarParametrosDePuntaje(0);
}

void iniciarFinConEspera2s(EstadoJuego estadoFinal, const char* motivo) {
  xTimerStop(xTimerPelota, 0);
  juego.estado       = estadoFinal;
  juego.puedeRejugar = false;
  juego.motivoFin    = motivo;
  xTimerStart(xTimerEsperaReinicio, 0); // Bloquea rejugar durante 2 segundos
}

// =================================================================
// 6. TAREA 1: BOTÓN SW DEL JOYSTICK CON ANTIRREBOTE Y HOLD DE 4s (PRIO 3 - CORE 1)
// =================================================================
void vTaskJoystick(void *pvParameters) {
  bool estadoAnterior = HIGH;

  for (;;) {
    bool actual = digitalRead(PIN_JOY_SW);

    if (estadoAnterior == HIGH && actual == LOW) {
      vTaskDelay(pdMS_TO_TICKS(DEBOUNCE_MS));
      if (digitalRead(PIN_JOY_SW) == LOW) {
        xTimerStart(xTimerReset4s, 0); // Inicia cuenta de 4 segundos para reinicio

        EventoSistema ev = EV_JOY_PULSADO;
        xQueueSend(xQueueEventos, &ev, 0);
      }
    }
    else if (estadoAnterior == LOW && actual == HIGH) {
      vTaskDelay(pdMS_TO_TICKS(15));
      if (digitalRead(PIN_JOY_SW) == HIGH) {
        xTimerStop(xTimerReset4s, 0);
      }
    }

    estadoAnterior = actual;
    vTaskDelay(pdMS_TO_TICKS(15));
  }
}

// =================================================================
// 7. TAREA 2: LÓGICA DEL JUEGO (PRIO 2 - CORE 1)
// =================================================================
void vTaskLogica(void *pvParameters) {
  EventoSistema ev;

  for (;;) {
    if (xQueueReceive(xQueueEventos, &ev, portMAX_DELAY) == pdTRUE) {
      if (xSemaphoreTake(xMutexEstado, portMAX_DELAY) == pdTRUE) {

        if (ev == EV_JOY_HOLD_4S) {
          volverAlMenu("Reinicio 4s");
          Serial.println("[RTOS] Reinicio por mantener SW 4s -> Menu principal");
        }
        else if (ev == EV_ESPERA_TERMINADA) {
          if (juego.estado == ESTADO_GAME_OVER || juego.estado == ESTADO_VICTORIA) {
            juego.puedeRejugar = true;
            Serial.println("[RTOS] Espera de 2s finalizada -> Ya se puede volver a jugar");
          }
        }
        else if (ev == EV_JOY_PULSADO) {
          if (juego.estado == ESTADO_MENU) {
            prepararNuevaPartida();
            Serial.printf("[JUEGO] Nueva partida | Niv=%d | Vel=%d%% | Margen=%d LEDs\n",
                          juego.nivel, juego.velocidadPct, juego.margenActual);
          }
          else if (juego.estado == ESTADO_GAME_OVER || juego.estado == ESTADO_VICTORIA) {
            if (juego.puedeRejugar) {
              prepararNuevaPartida();
              Serial.println("[JUEGO] Reiniciando partida tras espera de 2s");
            } else {
              Serial.println("[ESPERA] Aguarda los 2s antes de volver a jugar");
            }
          }
          else if (juego.estado == ESTADO_REGRESO) {
            if (juego.posPelota < juego.margenActual) {
              juego.puntaje++;
              if (juego.puntaje > juego.record) {
                juego.record = juego.puntaje;
              }

              // Si ya estaba en Nivel 10 y devuelve exitosamente, completa el juego
              if (juego.nivel >= NIVEL_MAXIMO) {
                juego.destelloGolpe = 3;
                iniciarFinConEspera2s(ESTADO_VICTORIA, "Nivel 10 completado");
                Serial.printf("[VICTORIA] ¡Juego completado! Pts=%d | Record=%d (Espera 2s)\n",
                              juego.puntaje, juego.record);
              } else {
                uint32_t periodoAnterior = juego.periodoMs;
                juego.estado        = ESTADO_IDA;
                juego.destelloGolpe = 3;
                aplicarParametrosDePuntaje(juego.puntaje);

                if (juego.periodoMs != periodoAnterior) {
                  xTimerChangePeriod(xTimerPelota, pdMS_TO_TICKS(juego.periodoMs), 0);
                }

                Serial.printf("[GOLPE OK] Pts=%d | Niv=%d/%d | Vel=%d%% | Margen=%d\n",
                              juego.puntaje, juego.nivel, NIVEL_MAXIMO, juego.velocidadPct,
                              juego.margenActual);
              }
            } else {
              iniciarFinConEspera2s(ESTADO_GAME_OVER, "Golpe temprano");
              Serial.printf("[GAME OVER] Golpe en LED %d | Pts=%d (Espera 2s)\n",
                            juego.posPelota, juego.puntaje);
            }
          }
          else if (juego.estado == ESTADO_IDA) {
            iniciarFinConEspera2s(ESTADO_GAME_OVER, "Golpe en ida");
            Serial.printf("[GAME OVER] Golpe en ida | Pts=%d (Espera 2s)\n", juego.puntaje);
          }
        }
        else if (ev == EV_TICK_PELOTA) {
          if (juego.destelloGolpe > 0) {
            juego.destelloGolpe--;
          }

          if (juego.estado == ESTADO_IDA) {
            juego.posPelota++;
            if (juego.posPelota >= LEDS_JUEGO - 1) {
              juego.posPelota = LEDS_JUEGO - 1;
              juego.estado    = ESTADO_REGRESO;
            }
          }
          else if (juego.estado == ESTADO_REGRESO) {
            juego.posPelota--;
            if (juego.posPelota < 0) {
              juego.posPelota = 0;
              iniciarFinConEspera2s(ESTADO_GAME_OVER, "Fuera de tiempo");
              Serial.printf("[GAME OVER] Se paso | Pts=%d (Espera 2s)\n", juego.puntaje);
            }
          }
        }

        xSemaphoreGive(xMutexEstado);
      }
    }
  }
}

// =================================================================
// 8. TAREA 3: TIRA LED Y PANTALLA OLED (PRIO 1 - CORE 0)
// =================================================================
void vTaskSalida(void *pvParameters) {
  EstadoPingPong copia;

  for (;;) {
    if (xSemaphoreTake(xMutexEstado, pdMS_TO_TICKS(20)) == pdTRUE) {
      copia = juego;
      xSemaphoreGive(xMutexEstado);

      // --- 1. TIRA LED ---
      tira.clear();
      if (copia.estado == ESTADO_GAME_OVER) {
        for (int i = 0; i < copia.margenActual; i++) {
          tira.setPixelColor(i, tira.Color(180, 0, 0));
        }
      } else if (copia.estado == ESTADO_VICTORIA) {
        // Ilumina los LEDs del tramo de juego en verde celebrando victoria
        for (int i = 0; i < LEDS_JUEGO; i += 2) {
          tira.setPixelColor(i, tira.Color(0, 180, 50));
        }
      } else {
        uint32_t colorMargen = (copia.destelloGolpe > 0) ? tira.Color(0, 200, 40)
                                                       : tira.Color(0, 40, 100);
        for (int i = 0; i < copia.margenActual; i++) {
          tira.setPixelColor(i, colorMargen);
        }

        tira.setPixelColor(LEDS_JUEGO - 1, tira.Color(70, 0, 90));

        if (copia.estado == ESTADO_IDA || copia.estado == ESTADO_REGRESO) {
          if (copia.posPelota >= 0 && copia.posPelota < LEDS_JUEGO) {
            if (copia.estado == ESTADO_IDA && copia.posPelota > 0) {
              tira.setPixelColor(copia.posPelota - 1, tira.Color(45, 25, 0));
            } else if (copia.estado == ESTADO_REGRESO && copia.posPelota < LEDS_JUEGO - 1) {
              tira.setPixelColor(copia.posPelota + 1, tira.Color(0, 45, 45));
            }
            tira.setPixelColor(copia.posPelota, tira.Color(255, 210, 0));
          }
        }
      }
      tira.show();

      // --- 2. PANTALLA OLED ---
      oled.clearDisplay();
      oled.setTextColor(SSD1306_WHITE);

      if (copia.estado == ESTADO_MENU) {
        oled.setTextSize(2);
        oled.setCursor(6, 4);
        oled.println("RTOS");
        oled.setCursor(6, 22);
        oled.println("PINPONG");

        oled.setTextSize(1);
        oled.setCursor(6, 46);
        oled.println("Presione para iniciar");
        oled.setCursor(6, 56);
        oled.printf("Record: %d", copia.record);
      }
      else if (copia.estado == ESTADO_IDA || copia.estado == ESTADO_REGRESO) {
        oled.setTextSize(1);
        oled.setCursor(0, 0);
        oled.printf("NIV:%d/%d  MARGEN:%d", copia.nivel, NIVEL_MAXIMO, copia.margenActual);
        oled.drawLine(0, 10, 127, 10, SSD1306_WHITE);

        oled.setTextSize(2);
        oled.setCursor(0, 16);
        oled.printf("PTS: %d", copia.puntaje);

        oled.setTextSize(1);
        oled.setCursor(0, 38);
        oled.printf("VELOCIDAD: %d%%", copia.velocidadPct);

        oled.setCursor(0, 52);
        oled.println("SW:Golpear | 4s:Reset");
      }
      else if (copia.estado == ESTADO_GAME_OVER) {
        oled.setTextSize(2);
        oled.setCursor(4, 2);
        oled.println("GAME OVER");

        oled.setTextSize(1);
        oled.setCursor(4, 23);
        oled.printf("Puntaje: %d  Rec:%d", copia.puntaje, copia.record);

        oled.setCursor(4, 36);
        if (!copia.puedeRejugar) {
          oled.println("Espere 2s...");
        } else {
          oled.println("Jugar de nuevo");
        }

        oled.setCursor(4, 49);
        if (!copia.puedeRejugar) {
          oled.println("Bloqueo temporal");
        } else {
          oled.println("(Presione el boton)");
        }
      }
      else if (copia.estado == ESTADO_VICTORIA) {
        oled.setTextSize(2);
        oled.setCursor(4, 2);
        oled.println("FELICIDADES");

        oled.setTextSize(1);
        oled.setCursor(4, 23);
        oled.printf("Puntaje: %d  Rec:%d", copia.puntaje, copia.record);

        oled.setCursor(4, 36);
        if (!copia.puedeRejugar) {
          oled.println("Espere 2s...");
        } else {
          oled.println("Jugar de nuevo");
        }

        oled.setCursor(4, 49);
        if (!copia.puedeRejugar) {
          oled.println("Juego completado");
        } else {
          oled.println("(Presione el boton)");
        }
      }

      oled.display();
    }

    vTaskDelay(pdMS_TO_TICKS(25));
  }
}

// =================================================================
// 9. SETUP
// =================================================================
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("=== RTOS PINPONG FINAL (10 NIVELES | VEL 20%-100% | ESPERA 2s | RESET 4s) ===");

  pinMode(PIN_JOY_SW, INPUT_PULLUP);

  tira.begin();
  tira.setBrightness(70);
  tira.clear();
  tira.show();

  Wire.begin(PIN_SDA, PIN_SCL);
  if (!oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("Error: no se detecto la pantalla OLED en 0x3C");
    for (;;);
  }

  xMutexEstado         = xSemaphoreCreateMutex();
  xQueueEventos        = xQueueCreate(12, sizeof(EventoSistema));

  xTimerPelota         = xTimerCreate("TimerPelota",
                                      pdMS_TO_TICKS(obtenerPeriodoMsPorNivel(1)),
                                      pdTRUE,
                                      NULL,
                                      vCallbackTimerPelota);

  xTimerReset4s        = xTimerCreate("TimerReset4s",
                                      pdMS_TO_TICKS(TIEMPO_HOLD_RESET_MS),
                                      pdFALSE,
                                      NULL,
                                      vCallbackTimerReset4s);

  xTimerEsperaReinicio = xTimerCreate("TimerEspera2s",
                                      pdMS_TO_TICKS(TIEMPO_ESPERA_POST_MS),
                                      pdFALSE,
                                      NULL,
                                      vCallbackTimerEsperaReinicio);

  if (xMutexEstado != NULL && xQueueEventos != NULL &&
      xTimerPelota != NULL && xTimerReset4s != NULL && xTimerEsperaReinicio != NULL) {
    juego.record = 0;
    volverAlMenu("Inicio");

    xTaskCreatePinnedToCore(vTaskJoystick, "TaskJoy",    2048, NULL, 3, &hTaskJoystick, 1);
    xTaskCreatePinnedToCore(vTaskLogica,   "TaskLogica", 3072, NULL, 2, &hTaskLogica,   1);
    xTaskCreatePinnedToCore(vTaskSalida,   "TaskSalida", 4096, NULL, 1, &hTaskSalida,   0);
  }
}

void loop() {
  vTaskDelete(NULL);
}

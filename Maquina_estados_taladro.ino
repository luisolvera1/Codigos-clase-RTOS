#include <Arduino.h>

// Pines de prueba (GPIO 10 a 13)
#define BTN_INI   10
#define BTN_A0    11
#define BTN_A1_A2 12
#define BTN_A3    13

#define LED_BAJA   4
#define LED_SUBE   5
#define LED_RAPIDO 6
#define LED_GIRA   7

enum EstadoTaladro {
  P0_ESPERA,
  P1_BAJA_RAPIDO,
  P2_BAJA_LENTO_GIRA,
  P3_SUBE_LENTO_GIRA,
  P4_SUBE_RAPIDO
};

EstadoTaladro estadoActual = P0_ESPERA;
EstadoTaladro estadoAnterior = (EstadoTaladro)-1;

bool leerBoton(int pin) {
  return digitalRead(pin) == LOW;
}

void TaskMaquinaEstados(void *pvParameters) {
  pinMode(BTN_INI, INPUT_PULLUP);
  pinMode(BTN_A0, INPUT_PULLUP);
  pinMode(BTN_A1_A2, INPUT_PULLUP);
  pinMode(BTN_A3, INPUT_PULLUP);

  pinMode(LED_BAJA, OUTPUT);
  pinMode(LED_SUBE, OUTPUT);
  pinMode(LED_RAPIDO, OUTPUT);
  pinMode(LED_GIRA, OUTPUT);

  for (;;) {
    if (estadoActual != estadoAnterior) {
      estadoAnterior = estadoActual;
      
      // Impresión de depuración con volcado forzado de búfer
      Serial.println("--------------------------------------------------");
      switch (estadoActual) {
        case P0_ESPERA:
          Serial.println("[P0 ESPERA]: Esperando INI + a0");
          break;
        case P1_BAJA_RAPIDO:
          Serial.println("[P1 BAJA RAPIDO]: Bajando...");
          break;
        case P2_BAJA_LENTO_GIRA:
          Serial.println("[P2 PERFORANDO]: Perforando pieza...");
          break;
        case P3_SUBE_LENTO_GIRA:
          Serial.println("[P3 SUBE LENTO]: Retornando perforacion...");
          break;
        case P4_SUBE_RAPIDO:
          Serial.println("[P4 SUBE RAPIDO]: Subiendo a origen...");
          break;
      }
      Serial.flush(); // Forzar la transmisión de datos por USB CDC
    }

    switch (estadoActual) {
      case P0_ESPERA:
        digitalWrite(LED_BAJA, LOW);
        digitalWrite(LED_SUBE, LOW);
        digitalWrite(LED_RAPIDO, LOW);
        digitalWrite(LED_GIRA, LOW);

        if (leerBoton(BTN_INI) && leerBoton(BTN_A0)) {
          estadoActual = P1_BAJA_RAPIDO;
        }
        break;

      case P1_BAJA_RAPIDO:
        digitalWrite(LED_BAJA, HIGH);
        digitalWrite(LED_SUBE, LOW);
        digitalWrite(LED_RAPIDO, HIGH);
        digitalWrite(LED_GIRA, LOW);

        if (leerBoton(BTN_A1_A2)) {
          estadoActual = P2_BAJA_LENTO_GIRA;
        }
        break;

      case P2_BAJA_LENTO_GIRA:
        digitalWrite(LED_BAJA, HIGH);
        digitalWrite(LED_SUBE, LOW);
        digitalWrite(LED_RAPIDO, LOW);
        digitalWrite(LED_GIRA, HIGH);

        if (leerBoton(BTN_A3)) {
          estadoActual = P3_SUBE_LENTO_GIRA;
        }
        break;

      case P3_SUBE_LENTO_GIRA:
        digitalWrite(LED_BAJA, LOW);
        digitalWrite(LED_SUBE, HIGH);
        digitalWrite(LED_RAPIDO, LOW);
        digitalWrite(LED_GIRA, HIGH);

        if (leerBoton(BTN_A1_A2)) {
          estadoActual = P4_SUBE_RAPIDO;
        }
        break;

      case P4_SUBE_RAPIDO:
        digitalWrite(LED_BAJA, LOW);
        digitalWrite(LED_SUBE, HIGH);
        digitalWrite(LED_RAPIDO, HIGH);
        digitalWrite(LED_GIRA, LOW);

        if (leerBoton(BTN_A0)) {
          estadoActual = P0_ESPERA;
        }
        break;
    }

    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

void setup() {
  // Inicialización explícita del puerto serie para ESP32-S3
  Serial.begin(115200);
  
  // Si la tarjeta usa USBSerial nativo de Arduino ESP32 core
  #if CONFIG_IDF_TARGET_ESP32S3
    HWCDCSerial.begin(115200);
  #endif

  delay(2000); // Espera para la sincronización del puerto COM con Windows

  Serial.println("\n=== MAQUINA DE ESTADOS ESP32-S3 ===");
  Serial.flush();

  xTaskCreatePinnedToCore(
    TaskMaquinaEstados,
    "TaskTaladro",
    4096,
    NULL,
    1,
    NULL,
    1
  );
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}

#include <Arduino.h>

// Definición de Pines
#define LED_ROJO      4
#define LED_AMARILLO  5
#define LED_VERDE     6
#define LED_PARPADEO  7

// Handles de las tareas para su administración
TaskHandle_t Handle_Tarea1 = NULL;
TaskHandle_t Handle_Tarea2 = NULL;
TaskHandle_t Handle_Tarea3 = NULL;
TaskHandle_t Handle_Tarea4 = NULL;

// Variables de estado para seguimiento
bool t1_suspendida = false;
bool t2_suspendida = false;

// -------------------------------------------------------------
// TAREA 1: Secuencia de Semáforo
// -------------------------------------------------------------
void Tarea1_Semaforo(void *pvParameters) {
  pinMode(LED_ROJO, OUTPUT);
  pinMode(LED_AMARILLO, OUTPUT);
  pinMode(LED_VERDE, OUTPUT);

  for (;;) {
    // Rojo (2000 ms)
    digitalWrite(LED_ROJO, HIGH);
    digitalWrite(LED_AMARILLO, LOW);
    digitalWrite(LED_VERDE, LOW);
    vTaskDelay(pdMS_TO_TICKS(2000));

    // Amarillo (500 ms)
    digitalWrite(LED_ROJO, LOW);
    digitalWrite(LED_AMARILLO, HIGH);
    digitalWrite(LED_VERDE, LOW);
    vTaskDelay(pdMS_TO_TICKS(500));

    // Verde (2000 ms)
    digitalWrite(LED_ROJO, LOW);
    digitalWrite(LED_AMARILLO, LOW);
    digitalWrite(LED_VERDE, HIGH);
    vTaskDelay(pdMS_TO_TICKS(2000));
  }
}

// -------------------------------------------------------------
// TAREA 2: Parpadeo de LED a 20ms (Periodo total 20ms: 10ms ON / 10ms OFF)
// -------------------------------------------------------------
void Tarea2_Parpadeo(void *pvParameters) {
  pinMode(LED_PARPADEO, OUTPUT);

  for (;;) {
    digitalWrite(LED_PARPADEO, HIGH);
    vTaskDelay(pdMS_TO_TICKS(10));
    digitalWrite(LED_PARPADEO, LOW);
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

// -------------------------------------------------------------
// TAREA 3: Control Serial de Tareas
// -------------------------------------------------------------
void Tarea3_Control(void *pvParameters) {
  for (;;) {
    if (Serial.available() > 0) {
      char comando = Serial.read();

      switch (comando) {
        // Control Tarea 1
        case 'A':
          if (Handle_Tarea1 != NULL && !t1_suspendida) {
            vTaskSuspend(Handle_Tarea1);
            t1_suspendida = true;
            Serial.println("[CONTROL]: Tarea 1 (Semáforo) SUSPENDIDA");
          }
          break;

        case 'a':
          if (Handle_Tarea1 != NULL && t1_suspendida) {
            vTaskResume(Handle_Tarea1);
            t1_suspendida = false;
            Serial.println("[CONTROL]: Tarea 1 (Semáforo) REANUDADA");
          }
          break;

        // Control Tarea 2
        case 'B':
          if (Handle_Tarea2 != NULL && !t2_suspendida) {
            vTaskSuspend(Handle_Tarea2);
            t2_suspendida = true;
            Serial.println("[CONTROL]: Tarea 2 (Parpadeo) SUSPENDIDA");
          }
          break;

        case 'b':
          if (Handle_Tarea2 != NULL && t2_suspendida) {
            vTaskResume(Handle_Tarea2);
            t2_suspendida = false;
            Serial.println("[CONTROL]: Tarea 2 (Parpadeo) REANUDADA");
          }
          break;

        // Eliminación de Tareas
        case '1':
          if (Handle_Tarea1 != NULL) {
            vTaskDelete(Handle_Tarea1);
            Handle_Tarea1 = NULL;
            // Apagar LEDs de Tarea 1 al eliminarla
            digitalWrite(LED_ROJO, LOW);
            digitalWrite(LED_AMARILLO, LOW);
            digitalWrite(LED_VERDE, LOW);
            Serial.println("[CONTROL]: Tarea 1 ELIMINADA");
          }
          break;

        case '2':
          if (Handle_Tarea2 != NULL) {
            vTaskDelete(Handle_Tarea2);
            Handle_Tarea2 = NULL;
            digitalWrite(LED_PARPADEO, LOW);
            Serial.println("[CONTROL]: Tarea 2 ELIMINADA");
          }
          break;

        case 'M':
        case 'm':
          // Notificar petición a Tarea 4 si se solicita vía teclado
          Serial.println("\n--- ESTADO ACTUAL DE TAREAS ---");
          Serial.print("Tarea 1 (Semáforo): ");
          if (Handle_Tarea1 == NULL) Serial.println("ELIMINADA");
          else if (t1_suspendida) Serial.println("SUSPENDIDA");
          else Serial.println("EJECUTANDO");

          Serial.print("Tarea 2 (Parpadeo): ");
          if (Handle_Tarea2 == NULL) Serial.println("ELIMINADA");
          else if (t2_suspendida) Serial.println("SUSPENDIDA");
          else Serial.println("EJECUTANDO");
          Serial.println("--------------------------------\n");
          break;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("==================================================");
  Serial.println("      ACTIVIDAD: ADMINISTRACIÓN DE TAREAS         ");
  Serial.println(" Comandos: ");
  Serial.println("   'A' -> Suspender Tarea 1 | 'a' -> Reanudar Tarea 1");
  Serial.println("   'B' -> Suspender Tarea 2 | 'b' -> Reanudar Tarea 2");
  Serial.println("   '1' -> Eliminar Tarea 1  | '2' -> Eliminar Tarea 2");
  Serial.println("   'M' -> Ver Estado de las Tareas");
  Serial.println("==================================================");

  // Crear Tarea 1 (Semáforo)
  xTaskCreatePinnedToCore(
    Tarea1_Semaforo, "Tarea1_Semaforo", 2048, NULL, 1, &Handle_Tarea1, 1);

  // Crear Tarea 2 (Parpadeo 20ms)
  xTaskCreatePinnedToCore(
    Tarea2_Parpadeo, "Tarea2_Parpadeo", 1024, NULL, 1, &Handle_Tarea2, 1);

  // Crear Tarea 3 (Control Serial)
  xTaskCreatePinnedToCore(
    Tarea3_Control, "Tarea3_Control", 2048, NULL, 2, &Handle_Tarea3, 1);
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}

// Pines recomendados para ESP32-S3
const int LED_ROJO = 4;
const int LED_AMARILLO = 5;
const int LED_VERDE = 6;

TaskHandle_t TaskSemaforoHandle = NULL;

void TaskSemaforo(void *pvParameters) {
  pinMode(LED_ROJO, OUTPUT);
  pinMode(LED_AMARILLO, OUTPUT);
  pinMode(LED_VERDE, OUTPUT);

  for (;;) {
    // 1. ROJO (2 segundos)
    Serial.println("Estado: ROJO");
    digitalWrite(LED_ROJO, HIGH);
    digitalWrite(LED_AMARILLO, LOW);
    digitalWrite(LED_VERDE, LOW);
    vTaskDelay(pdMS_TO_TICKS(2000));

    // 2. AMARILLO (0.5 segundos)
    Serial.println("Estado: AMARILLO");
    digitalWrite(LED_ROJO, LOW);
    digitalWrite(LED_AMARILLO, HIGH);
    digitalWrite(LED_VERDE, LOW);
    vTaskDelay(pdMS_TO_TICKS(500));

    // 3. VERDE (2 segundos)
    Serial.println("Estado: VERDE");
    digitalWrite(LED_ROJO, LOW);
    digitalWrite(LED_AMARILLO, LOW);
    digitalWrite(LED_VERDE, HIGH);
    vTaskDelay(pdMS_TO_TICKS(2000));
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000); // Tiempo para estabilizar la conexión serie
  Serial.println("Iniciando tarea FreeRTOS...");

  xTaskCreatePinnedToCore(
    TaskSemaforo,
    "Tarea_Semaforo",
    2048,
    NULL,
    1,
    &TaskSemaforoHandle,
    1
  );
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}

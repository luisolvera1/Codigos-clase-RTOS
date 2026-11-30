#include <Arduino.h>

int contador = 80;

SemaphoreHandle_t semaforo[5];

void tarea1(void *param) {
  while(1) {

    xSemaphoreTake(semaforo[0], portMAX_DELAY);

    Serial.print("Tarea 1 : ");
    Serial.println(contador);
    contador++;

    xSemaphoreGive(semaforo[1]);

    Serial.println("+");
    vTaskDelay(3000 / portTICK_PERIOD_MS);
  }
}

void tarea2(void *param) {
  while(1) {
    xSemaphoreTake(semaforo[1], portMAX_DELAY);

    Serial.print("Tarea 2 : ");
    Serial.println(contador);
    contador++;

    xSemaphoreGive(semaforo[2]);

    Serial.println("-");
    vTaskDelay(3000 / portTICK_PERIOD_MS);
  }
}

void tarea3(void *param) {
  while(1) {
    xSemaphoreTake(semaforo[2], portMAX_DELAY);

    Serial.print("Tarea 3 : ");
    Serial.println(contador);
    contador++;

    xSemaphoreGive(semaforo[3]);

    Serial.println("*");
    vTaskDelay(3000 / portTICK_PERIOD_MS);
  }
}

void tarea4(void *param) {
  while(1) {
    xSemaphoreTake(semaforo[3], portMAX_DELAY);

    Serial.print("Tarea 4 : ");
    Serial.println(contador);
    contador++;

    xSemaphoreGive(semaforo[4]);

    Serial.println("#");
    vTaskDelay(3000 / portTICK_PERIOD_MS);
  }
}

void tarea5(void *param) {
  while(1) {
    xSemaphoreTake(semaforo[4], portMAX_DELAY);

    Serial.print("Tarea 5 : ");
    Serial.println(contador);
    contador++;-

    xSemaphoreGive(semaforo[0]);

    Serial.println("%");
    vTaskDelay(3000 / portTICK_PERIOD_MS);
  }
}

void setup() {
  Serial.begin(115200);

  for(int i = 0; i < 5; i++) {
    semaforo[i] = xSemaphoreCreateBinary();
  }

  xSemaphoreGive(semaforo[0]);

  xTaskCreate(tarea1, "Tarea1", 2048, NULL, 1, NULL);
  xTaskCreate(tarea2, "Tarea2", 2048, NULL, 1, NULL);
  xTaskCreate(tarea3, "Tarea3", 2048, NULL, 1, NULL);
  xTaskCreate(tarea4, "Tarea4", 2048, NULL, 1, NULL);
  xTaskCreate(tarea5, "Tarea5", 2048, NULL, 1, NULL);
}

void loop() {

}

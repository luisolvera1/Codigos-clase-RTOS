#include <Arduino.h>

int contador = 80;
int turno = 1; 

SemaphoreHandle_t mutex;

void tarea1(void *param) {
  while(1) {
    xSemaphoreTake(mutex, portMAX_DELAY);
    

    if (turno == 1) {
      Serial.print("Tarea 1 : ");
      Serial.println(contador);
      contador++;
      turno = 2; 
      xSemaphoreGive(mutex);

      Serial.println("+");
      vTaskDelay(3000 / portTICK_PERIOD_MS);
    } else {
      xSemaphoreGive(mutex);
      vTaskDelay(100 / portTICK_PERIOD_MS); 
    }
  }
}

void tarea2(void *param) {
  while(1) {
    xSemaphoreTake(mutex, portMAX_DELAY);
    
    if (turno == 2) {
      Serial.print("Tarea 2 : ");
      Serial.println(contador);
      contador++;
      turno = 3;
      xSemaphoreGive(mutex); 

      Serial.println("-");
      vTaskDelay(3000 / portTICK_PERIOD_MS);
    } else {
      xSemaphoreGive(mutex);
      vTaskDelay(100 / portTICK_PERIOD_MS);
    }
  }
}

void tarea3(void *param) {
  while(1) {
    xSemaphoreTake(mutex, portMAX_DELAY);
    
    if (turno == 3) {
      Serial.print("Tarea 3 : ");
      Serial.println(contador);
      contador++;
      turno = 4;
      xSemaphoreGive(mutex);

      Serial.println("*");
      vTaskDelay(3000 / portTICK_PERIOD_MS);
    } else {
      xSemaphoreGive(mutex);
      vTaskDelay(100 / portTICK_PERIOD_MS);
    }
  }
}

void tarea4(void *param) {
  while(1) {
    xSemaphoreTake(mutex, portMAX_DELAY);
    
    if (turno == 4) {
      Serial.print("Tarea 4 : ");
      Serial.println(contador);
      contador++;
      turno = 5; 
      xSemaphoreGive(mutex); 

      Serial.println("#");
      vTaskDelay(3000 / portTICK_PERIOD_MS);
    } else {
      xSemaphoreGive(mutex);
      vTaskDelay(100 / portTICK_PERIOD_MS);
    }
  }
}

void tarea5(void *param) {
  while(1) {
    xSemaphoreTake(mutex, portMAX_DELAY);
    
    if (turno == 5) {
      Serial.print("Tarea 5 : ");
      Serial.println(contador);
      contador++;
      turno = 1; 
      xSemaphoreGive(mutex); 

      Serial.println("%");
      vTaskDelay(3000 / portTICK_PERIOD_MS);
    } else {
      xSemaphoreGive(mutex);
      vTaskDelay(100 / portTICK_PERIOD_MS);
    }
  }
}

void setup() {
  Serial.begin(115200);

  mutex = xSemaphoreCreateMutex();

  xTaskCreate(tarea1, "Tarea1", 2048, NULL, 1, NULL);
  xTaskCreate(tarea2, "Tarea2", 2048, NULL, 1, NULL);
  xTaskCreate(tarea3, "Tarea3", 2048, NULL, 1, NULL);
  xTaskCreate(tarea4, "Tarea4", 2048, NULL, 1, NULL);
  xTaskCreate(tarea5, "Tarea5", 2048, NULL, 1, NULL);
}

void loop() {

}

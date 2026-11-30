#include <Arduino.h>

// Selección automática del núcleo según la arquitectura (Uni-core vs Dual-core)
#if CONFIG_FREERTOS_UNICORE
  static const BaseType_t app_cpu = 0;
#else
  static const BaseType_t app_cpu = 1;
#endif

// Handles para la comunicación por notificación entre tareas
TaskHandle_t hTask2 = NULL;
TaskHandle_t hTask3 = NULL;

// =================================================================
// TAREA 1: RECEPCIÓN SERIAL Y ASIGNACIÓN EN HEAP
// =================================================================
void vTask1_RecepcionSerial(void *pvParameters) {
  static char bufferTemporal[128];
  static size_t index = 0;

  for (;;) {
    while (Serial.available() > 0) {
      char c = Serial.read();

      if (c == '\n') {
        // Eliminar retorno de carro '\r' si está presente
        if (index > 0 && bufferTemporal[index - 1] == '\r') {
          index--;
        }
        bufferTemporal[index] = '\0'; // Finalizar la cadena de texto

        if (index > 0) {
          size_t tamanoRequerido = index + 1; // Incluye el caracter nulo '\0'
          size_t heapDisponible = xPortGetFreeHeapSize();

          // Comprobar disponibilidad de memoria Heap
          if (heapDisponible > (tamanoRequerido + 512)) {
            // Reserva dinámica de memoria en el Heap
            char *ptrMensaje = (char *)pvPortMalloc(tamanoRequerido);

            if (ptrMensaje == NULL) {
              Serial.println("Sin espacio en memoria (pvPortMalloc devolvió NULL)");
            } else {
              // Copiar el mensaje a la memoria del Heap
              memcpy(ptrMensaje, bufferTemporal, tamanoRequerido);

              // Enviar la dirección de memoria (puntero) en el valor de la notificación
              xTaskNotify(
                hTask2,
                (uint32_t)(uintptr_t)ptrMensaje,
                eSetValueWithOverwrite
              );
            }
          } else {
            Serial.println("[ERROR T1]: Memoria Heap insuficiente. Cadena descartada.");
          }
        }
        index = 0; // Reiniciar buffer para la siguiente lectura
      } else if (index < sizeof(bufferTemporal) - 1) {
        bufferTemporal[index++] = c;
      }
    }
    vTaskDelay(10 / portTICK_PERIOD_MS);
  }
}

// =================================================================
// TAREA 2: PROCESAMIENTO (INVERSIÓN DE CADENA)
// =================================================================
void vTask2_Procesamiento(void *pvParameters) {
  uint32_t ulValorNotificado = 0;

  for (;;) {
    // Esperar notificación con Timeout de 5 segundos
    BaseType_t xResultado = xTaskNotifyWait(
      0x00,
      ULONG_MAX,
      &ulValorNotificado,
      5000 / portTICK_PERIOD_MS
    );

    if (xResultado == pdTRUE) {
      // Extraer la dirección de memoria del puntero
      char *ptrMensaje = (char *)(uintptr_t)ulValorNotificado;

      if (ptrMensaje != NULL) {
        // Invertir el orden de la cadena directamente en el Heap
        size_t longitud = strlen(ptrMensaje);
        for (size_t i = 0; i < longitud / 2; i++) {
          char temp = ptrMensaje[i];
          ptrMensaje[i] = ptrMensaje[longitud - 1 - i];
          ptrMensaje[longitud - 1 - i] = temp;
        }

        // Notificar a la Tarea 3 pasando el puntero modificado
        xTaskNotify(
          hTask3,
          (uint32_t)(uintptr_t)ptrMensaje,
          eSetValueWithOverwrite
        );
      }
    } else {
      // Timeout de 5 segundos sin recibir comandos
      Serial.println("Estado: Sistema inactivo, esperando comandos...");
    }
  }
}

// =================================================================
// TAREA 3: TRANSMISIÓN Y LIBERACIÓN DE HEAP
// =================================================================
void vTask3_Transmision(void *pvParameters) {
  uint32_t ulValorNotificado = 0;

  for (;;) {
    // Esperar indefinidamente (portMAX_DELAY)
    xTaskNotifyWait(
      0x00,
      ULONG_MAX,
      &ulValorNotificado,
      portMAX_DELAY
    );

    // Extraer el puntero recibido
    char *ptrMensaje = (char *)(uintptr_t)ulValorNotificado;

    if (ptrMensaje != NULL) {
      // Imprimir cadena modificada
      Serial.print("Cadena modificada: ");
      Serial.println(ptrMensaje);

      // Liberar el bloque de memoria del Heap
      vPortFree(ptrMensaje);

      // Monitoreo de memoria libre
      Serial.print("----------Heap Libre--------- ");
      Serial.print(xPortGetFreeHeapSize());
      Serial.println(" bytes\n");
    }
  }
}

// =================================================================
// SETUP
// =================================================================
void setup() {
  Serial.begin(115200);
  vTaskDelay(100 / portTICK_PERIOD_MS);
  Serial.println();
  Serial.println("--- Sistema de 3 Tareas Encadenadas (FreeRTOS) ---");

  // Creación e interconexión de las tareas usando app_cpu
  xTaskCreatePinnedToCore(
    vTask3_Transmision,
    "Tarea 3 TX",
    2048,
    NULL,
    2,
    &hTask3,
    app_cpu
  );

  xTaskCreatePinnedToCore(
    vTask2_Procesamiento,
    "Tarea 2 Proc",
    2048,
    NULL,
    2,
    &hTask2,
    app_cpu
  );

  xTaskCreatePinnedToCore(
    vTask1_RecepcionSerial,
    "Tarea 1 RX",
    2048,
    NULL,
    2,
    NULL,
    app_cpu
  );

  // Eliminar hilo principal de setup para liberar recursos
  vTaskDelete(NULL);
}

void loop() {
  // Vacío: control cedido totalmente al kernel de FreeRTOS
}

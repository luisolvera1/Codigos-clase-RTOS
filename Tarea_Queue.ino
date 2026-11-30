#include <Arduino.h>

#if CONFIG_FREERTOS_UNICORE
  static const BaseType_t app_cpu = 0;
#else 
  static const BaseType_t app_cpu = 1; // Core 1 para tareas de usuario
#endif

// Longitud de las colas sugerida en el diagrama (x2)
static const uint8_t queue_len = 2;

// Declaración de las dos Colas (Queues)
static QueueHandle_t q_cruda;
static QueueHandle_t q_filtrada;

// Declaración del Mutex para proteger el Monitor Serie
static SemaphoreHandle_t xMutexPrint;

// Parámetro para el filtro EMA (entre 0 y 1)
const float ALPHA_EMA = 0.2;

void TareaA(void* parameters) {
  float lectura_sensor;
  float dato_filtrado;

  while(1) {
    // 1. Simulación de lectura del Sensor 1 (Añadimos ruido aleatorio)
    lectura_sensor = 50.0 + random(-10, 10); 

    // 2. Enviar dato crudo a la Cola 1 (espera máxima de 100ms si está llena)
    if(xQueueSend(q_cruda, (void*)&lectura_sensor, pdMS_TO_TICKS(100)) == pdTRUE) {
      
      // 3. Esperar a recibir el dato filtrado desde la Cola 2
      if(xQueueReceive(q_filtrada, (void*)&dato_filtrado, portMAX_DELAY) == pdTRUE) {
        
        // 4. Imprimir dato filtrado protegiendo el puerto serie con el Mutex
        if(xSemaphoreTake(xMutexPrint, portMAX_DELAY) == pdTRUE) {
          Serial.print("Tarea A -> Print Filtrado: ");
          Serial.println(dato_filtrado);
          xSemaphoreGive(xMutexPrint);
        }
      }
    }
    
    // Retardo para establecer la frecuencia de muestreo del sensor
    vTaskDelay(pdMS_TO_TICKS(500)); 
  }
}

void TareaB(void* parameters) {
  float dato_recibido;
  float ema_actual = 0.0;
  bool primera_lectura = true;

  while(1) {
    // 1. Recibir dato crudo desde la Cola 1
    if(xQueueReceive(q_cruda, (void*)&dato_recibido, portMAX_DELAY) == pdTRUE) {
      
      // 2. Imprimir Sensor 1 crudo protegiendo el puerto serie con el Mutex
      if(xSemaphoreTake(xMutexPrint, portMAX_DELAY) == pdTRUE) {
        Serial.print("Tarea B -> Print. Sensor 1: ");
        Serial.println(dato_recibido);
        xSemaphoreGive(xMutexPrint);
      }

      // 3. Aplicar Filtro EMA
      if(primera_lectura) {
        ema_actual = dato_recibido; // Inicializar filtro con el primer valor
        primera_lectura = false;
      } else {
        ema_actual = (ALPHA_EMA * dato_recibido) + ((1.0 - ALPHA_EMA) * ema_actual);
      }

      // 4. Enviar el dato filtrado a la Cola 2
      xQueueSend(q_filtrada, (void*)&ema_actual, portMAX_DELAY);
    }
  }
}

void setup() {
  Serial.begin(115200);
  vTaskDelay(pdMS_TO_TICKS(1000));
  
  Serial.println("\n--- INICIANDO SISTEMA QUEUE PRODUCTOR/CONSUMIDOR CON FILTRO EMA ---");

  // Crear el Mutex
  xMutexPrint = xSemaphoreCreateMutex();

  // Crear las Colas. Almacenarán variables de tipo float
  q_cruda = xQueueCreate(queue_len, sizeof(float));
  q_filtrada = xQueueCreate(queue_len, sizeof(float));

  // Verificar que los objetos del kernel se crearon correctamente
  if(q_cruda != NULL && q_filtrada != NULL && xMutexPrint != NULL) {
    
    xTaskCreatePinnedToCore(TareaA,
                            "Tarea_A",
                            2048,
                            NULL,
                            1,
                            NULL,
                            app_cpu);
                            
    xTaskCreatePinnedToCore(TareaB,
                            "Tarea_B",
                            2048,
                            NULL,
                            1,
                            NULL,
                            app_cpu);
  }
}

void loop() {
  // El loop queda vacío ya que FreeRTOS administra las tareas
  vTaskDelay(pdMS_TO_TICKS(1000));
}

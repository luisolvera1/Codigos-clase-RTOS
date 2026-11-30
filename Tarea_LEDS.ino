#if CONFIG_FREERTOS_UNICORE
static const BaseType_t app_cpu = 0;
#else
static const BaseType_t app_cpu = 1;
#endif

// Pines de salida para los dos LEDs externos
static const int led1 = 12;
static const int led2 = 14;

// Tarea 1: Parpadeo cada 500ms
void toggle_led01(void * parameter){
  while(1){
    digitalWrite(led1, HIGH);
    vTaskDelay(500 / portTICK_PERIOD_MS);
    digitalWrite(led1, LOW);
    vTaskDelay(500 / portTICK_PERIOD_MS); 
  }
}

// Tarea 2: Parpadeo cada 1000ms
void toggle_led02(void * parameter){
  while(1){
    digitalWrite(led2, HIGH);
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    digitalWrite(led2, LOW);
    vTaskDelay(1000 / portTICK_PERIOD_MS);
  }
}

void setup(){
  // Configuración de pines como salida
  pinMode(led1, OUTPUT);
  pinMode(led2, OUTPUT);

  // Creación de Tarea 1 
  xTaskCreatePinnedToCore(
    toggle_led01,   // Función a llamar
    "toggle_led01", // Nombre de la tarea 
    1024,           // Tamaño de la pila (en bytes para ESP32)
    NULL,           // Parámetro para enviar a la función 
    1,              // Prioridad de la tarea (misma prioridad)
    NULL,           // Identificador o manejador (task handle)   
    app_cpu);       // Núcleo 
    
  // Creación de Tarea 2
  xTaskCreatePinnedToCore(
    toggle_led02,   // Función a llamar
    "toggle_led02", // Nombre de la tarea 
    1024,           // Tamaño de la pila 
    NULL,           // Parámetro para enviar a la función 
    1,              // Prioridad de la tarea (misma prioridad)
    NULL,           // Identificador o manejador (task handle)   
    app_cpu);       // Núcleo
}

void loop (){
  // El loop se queda vacío. FreeRTOS toma el control del flujo.
}

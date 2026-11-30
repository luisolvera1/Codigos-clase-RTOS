#if CONFIG_FREERTOS_UNICORE
  static const BaseType_t app_cpu = 0;
#else 
  static const BaseType_t app_cpu = 0;
#endif

// Pines para los componentes físicos
const int led1 = 4;
const int led2 = 5;
const int boton = 15;

// Tarea 1: Encender/Apagar LED 500 ms[cite: 11]
void tareaLED1(void* parameters){
  while(1){
    digitalWrite(led1, HIGH);
    vTaskDelay(500 / portTICK_PERIOD_MS);
    digitalWrite(led1, LOW);
    vTaskDelay(500 / portTICK_PERIOD_MS);
  }
}

// Tarea 2: Encender/Apagar LED2 330 ms[cite: 11]
void tareaLED2(void* parameters){
  while(1){
    digitalWrite(led2, HIGH);
    vTaskDelay(330 / portTICK_PERIOD_MS);
    digitalWrite(led2, LOW);
    vTaskDelay(330 / portTICK_PERIOD_MS);
  }
}

// Tarea 3: Lectura botón, si se presiona. Enviar mensaje "Botón presionado"[cite: 11]
void tareaBoton(void* parameters){
  int estadoAnterior = HIGH; // Guardamos el estado para detectar solo el momento de presión
  
  while(1){
    int estadoActual = digitalRead(boton);
    
    // Si el botón se presiona (pasa a LOW por el PULLUP interno)
    if(estadoActual == LOW && estadoAnterior == HIGH){
      Serial.println("Botón presionado");
    }
    
    estadoAnterior = estadoActual;
    
    // Retardo pequeño para evitar el rebote del botón
    vTaskDelay(50 / portTICK_PERIOD_MS);
  }
}

void setup() {
  Serial.begin(115200);
  vTaskDelay(1000 / portTICK_PERIOD_MS); // Tiempo para que inicialice el puerto serial

  // Configuración de los pines
  pinMode(led1, OUTPUT);
  pinMode(led2, OUTPUT);
  pinMode(boton, INPUT_PULLUP);

  // Creación de la Tarea 1
  xTaskCreatePinnedToCore(tareaLED1,
                          "Tarea_LED1",
                          2048,
                          NULL,
                          1,
                          NULL,
                          app_cpu);

  // Creación de la Tarea 2
  xTaskCreatePinnedToCore(tareaLED2,
                          "Tarea_LED2",
                          2048,
                          NULL,
                          1,
                          NULL,
                          app_cpu);

  // Creación de la Tarea 3
  xTaskCreatePinnedToCore(tareaBoton,
                          "Tarea_Boton",
                          2048,
                          NULL,
                          1,
                          NULL,
                          app_cpu);

  // Borra la tarea de setup de FreeRTOS para liberar memoria
  vTaskDelete(NULL);
}

void loop(){
  // Bucle vacío, el control lo tiene FreeRTOS
}

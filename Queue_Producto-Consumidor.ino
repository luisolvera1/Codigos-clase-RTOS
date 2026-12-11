#if CONFIG_FREERTOS_UNICORE
  static const BaseType_t app_cpu=0;
#else 
  static const BaseType_t app_cpu=0;
#endif

static const uint8_t queue_len = 5;
static QueueHandle_t q_datos;

void tareaProducto(void*parameters){
  int contador = 0;
  while(1){
    //xQueueSend(cola,&dato,ticks), agregar un dato al final de la cola, devuelve pdTRUE si tuvo éxito.
    if(xQueueSend(q_datos, (void*)&contador,0)==pdTRUE){
      Serial.print("Productor ----> Enviando:");
      Serial.println(contador);
      contador++;
    }else{
      Serial.println("Cola llena, dato descartado");
    }
    vTaskDelay(1000/portTICK_PERIOD_MS);
  }
}

void tareaConsumidor(void*parameters){
  int recibido;
  while(1){
    //xQueueSend(cola,&dato,ticks), agregar un dato al final de la cola, devuelve pdTRUE si tuvo éxito.
    if(xQueueReceive(q_datos, (void*)&recibido,portMAX_DELAY)==pdTRUE){
      Serial.print("Consumidor ----> Recibe:");
      Serial.println(recibido);
    }
    vTaskDelay(500/portTICK_PERIOD_MS);
  }
}

void setup() {
  Serial.begin(115200);
  vTaskDelay(1000/portTICK_PERIOD_MS);
  q_datos = xQueueCreate(queue_len,sizeof(int)); //Longitud y tamaño del elemento
  xTaskCreatePinnedToCore(tareaProducto,
                          "Productor",
                          2048,
                          NULL,
                          1,
                          NULL,
                          app_cpu);
  xTaskCreatePinnedToCore(tareaConsumidor,
                          "Consumidor",
                          2048,
                          NULL,
                          1,
                          NULL,
                          app_cpu);
  vTaskDelete(NULL);
}

void loop(){

}

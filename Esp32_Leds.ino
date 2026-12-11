#if CONFIG_FREERTOS_UNICORE
static const BaseType_t app_cpu = 0;
#else
static const BaseType_t app_cpu = 1;
#endif 
static const int led=38;
void toggle_led01(void *parameter){
  while(1){
    digitalWrite(LED_BUILTIN,HIGH);
    vTaskDelay(500/portTICK_PERIODO_MS);
    digitalWrite(led,LOW);

  }
}

void toggle_led01(void *parameter){
  while(1){
    digitalWrite(LED_BUILTIN,HIGH);
    vTaskDelay(500/portTICK_PERIODO_MS);
    digitalWrite(led,LOW);

  }
}


void setup() {
  pinMode(led,OUTPUT);
  // cREACION DE TAREAS
  xTaskCreatePinnedToCore(
                  toggle_led01,   // Funcion llamar
                  "toggle_led01", // Nombre de la tarea
                  1024,           // Tamaño de la pila (stack size0)
                  Null,           // Parametro para enviar a la funcion
                  1,              // Prioridad de la tarea 
                  Null,           // identificador o manejador (task handler)
                  app cpu);       // Nucleo
}
void loop() {
  // put your main code here, to run repeatedly:

}

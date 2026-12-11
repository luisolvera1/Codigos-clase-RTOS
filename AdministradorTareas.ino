#if CONFIG_FREERTOS_UNICORE
  static const BaseType_t app_cpu = 0;
#else
  static const BaseType_t app_cpu = 1;
#endif

//Some string to print
const char msg[] = "Hola Mundo UPIIZ";

//Task handles
static TaskHandle_t tarea_1 = NULL;
static TaskHandle_t tarea_2 = NULL;


void tarea01(void *parameter){

  int msg_len = strlen(msg);
  while (1) {
    Serial.println();
    for (int i = 0; i < msg_len; i++){
        Serial.print(msg[i]);
        vTaskDelay(1 / portTICK_PERIOD_MS);
    }
    Serial.println();
    vTaskDelay(1000 / portTICK_PERIOD_MS);
  }
}

void tarea02(void *parameter){

  int msg_len = strlen(msg);
  while (1) {
    Serial.print('+');
    vTaskDelay(1000 / portTICK_PERIOD_MS);
  }
}

void setup() {
  Serial.begin(300);
  vTaskDelay(1000 / portTICK_PERIOD_MS);
  Serial.println();
  Serial.print("---Mensaje de inicio---");

  xTaskCreatePinnedToCore(tarea01,
                          "tarea01",
                          1024,
                          NULL,
                          1,
                          &tarea_1,
                          app_cpu);

  xTaskCreatePinnedToCore(tarea02,
                          "tarea02",
                          1024,
                          NULL,
                          1,
                          &tarea_2,
                          app_cpu);
}

void loop(){
  for (int i=0; i<3; i++){
    vTaskSuspend(tarea_2);
    vTaskDelay(200/portTICK_PERIOD_MS);
    vTaskResume(tarea_2);
    vTaskDelay(200/portTICK_PERIOD_MS);
  }

  if (tarea_1 != NULL) {
    vTaskDelete(tarea_1);
    tarea_1 = NULL;
  }
}

#if CONFIG_FREERTOS_UNICORE
  static const BaseType_t app_cpu=0;
#else
  static const BaseType_t app_cpu=0;
#endif

#define LED 48

TimerHandle_t xBlink;
void BlinkFc (TimerHandle_t xTimer){
  digitalWrite(LED,!digitalRead(LED));
}

void setup() {
  Serial.begin(115200);
  pinMode(LED,OUTPUT);
  xBlink = xTimerCreate("Blink",
                        pdMS_TO_TICKS(500),
                        pdTRUE,
                        NULL,
                        BlinkFc);
                          
  if(xBlink != NULL) xTimerStart(xBlink,0);
//xTimerStart(xTimer,Tiempo de espera en ticks)
//xTimerStop(xTimer,Tiempo de espera en ticks)
//xTimerReset(xTimer,Tiempo de espera en ticks)
}

void loop(){

}

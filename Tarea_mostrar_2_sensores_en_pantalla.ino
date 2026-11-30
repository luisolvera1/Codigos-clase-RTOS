#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <LiquidCrystal_I2C.h>

// Definición de buses I2C
#define I2C0_SDA 8
#define I2C0_SCL 9

#define I2C1_SDA 11
#define I2C1_SCL 12

// Ambos MPU6050 pueden conservar la dirección por defecto 0x68 al estar en buses físicos distintos
#define MPU_ADDRESS 0x68

// Pantalla LCD en el Bus 0 (Wire)
LiquidCrystal_I2C lcd(0x27, 16, 2);

Adafruit_MPU6050 mpu1;
Adafruit_MPU6050 mpu2;

// Estructura global compartida
struct DatosMPU {
  float accelX_1, accelY_1, accelZ_1;
  float accelX_2, accelY_2, accelZ_2;
};

DatosMPU datosGlobales;
SemaphoreHandle_t xMutex; // Mutex para proteger el acceso a la variable global

// ----------------------------------------------------
// Tarea 1: Lectura MPU6050 #1 en Bus Wire (GPIO 8/9)
// ----------------------------------------------------
void TaskReadMPU1(void *pvParameters) {
  for (;;) {
    sensors_event_t a, g, temp;
    if (mpu1.getEvent(&a, &g, &temp)) {
      if (xSemaphoreTake(xMutex, portMAX_DELAY)) {
        datosGlobales.accelX_1 = a.acceleration.x;
        datosGlobales.accelY_1 = a.acceleration.y;
        datosGlobales.accelZ_1 = a.acceleration.z;
        xSemaphoreGive(xMutex);
      }
    }
    vTaskDelay(pdMS_TO_TICKS(100)); // Muestreo cada 100 ms
  }
}

// ----------------------------------------------------
// Tarea 2: Lectura MPU6050 #2 en Bus Wire1 (GPIO 11/12)
// ----------------------------------------------------
void TaskReadMPU2(void *pvParameters) {
  for (;;) {
    sensors_event_t a, g, temp;
    if (mpu2.getEvent(&a, &g, &temp)) {
      if (xSemaphoreTake(xMutex, portMAX_DELAY)) {
        datosGlobales.accelX_2 = a.acceleration.x;
        datosGlobales.accelY_2 = a.acceleration.y;
        datosGlobales.accelZ_2 = a.acceleration.z;
        xSemaphoreGive(xMutex);
      }
    }
    vTaskDelay(pdMS_TO_TICKS(100)); // Muestreo cada 100 ms
  }
}

// ----------------------------------------------------
// Tarea 3: Impresión de lecturas en Pantalla LCD 16x2
// ----------------------------------------------------
void TaskUpdateLCD(void *pvParameters) {
  for (;;) {
    float ax1 = 0.0, ax2 = 0.0;

    // Se realiza la lectura rápida dentro de la sección crítica
    if (xSemaphoreTake(xMutex, portMAX_DELAY)) {
      ax1 = datosGlobales.accelX_1;
      ax2 = datosGlobales.accelX_2;
      xSemaphoreGive(xMutex);
    }

    // Refresco de valores en la pantalla
    lcd.setCursor(0, 0);
    lcd.print("M1 X:");
    lcd.print(ax1, 1);
    lcd.print(" m/s2  ");

    lcd.setCursor(0, 1);
    lcd.print("M2 X:");
    lcd.print(ax2, 1);
    lcd.print(" m/s2  ");

    vTaskDelay(pdMS_TO_TICKS(300)); // Refresco de LCD cada 300 ms
  }
}

void setup() {
  Serial.begin(115200);

  // Inicialización de los dos buses I2C por hardware
  Wire.begin(I2C0_SDA, I2C0_SCL);   // Bus 0
  Wire1.begin(I2C1_SDA, I2C1_SCL);  // Bus 1

  // Inicialización de la pantalla LCD I2C en el Bus 0
  lcd.init(); // Si usas la librería LiquidCrystal_I2C estándar en ESP32
  lcd.backlight();

  // Creación del semáforo Mutex
  xMutex = xSemaphoreCreateMutex();

  // Inicializar MPU1 en el Bus 0 (&Wire)
  if (!mpu1.begin(MPU_ADDRESS, &Wire)) {
    Serial.println("Error: No se encontro MPU1 en Bus 0 (GPIO 8/9)");
  }

  // Inicializar MPU2 en el Bus 1 (&Wire1)
  if (!mpu2.begin(MPU_ADDRESS, &Wire1)) {
    Serial.println("Error: No se encontro MPU2 en Bus 1 (GPIO 11/12)");
  }

  // Asignación explícita de tareas al Core 1 del ESP32-S3
  xTaskCreatePinnedToCore(TaskReadMPU1, "ReadMPU1", 3072, NULL, 2, NULL, 1);
  xTaskCreatePinnedToCore(TaskReadMPU2, "ReadMPU2", 3072, NULL, 2, NULL, 1);
  xTaskCreatePinnedToCore(TaskUpdateLCD, "UpdateLCD", 3072, NULL, 1, NULL, 1);
}

void loop() {
  // El scheduler de FreeRTOS administra las tareas
  vTaskDelete(NULL);
}

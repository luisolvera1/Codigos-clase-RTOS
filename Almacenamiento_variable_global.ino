#include <Arduino.h>

#define TAMANO_BUFFER 100

// Variable global compartida (arreglo para 100 elementos)
String var_glob[TAMANO_BUFFER];

// Índice global sin protección (vulnerable a condición de carrera)
int indice_global = 0;

TaskHandle_t Handle_Tarea1 = NULL;
TaskHandle_t Handle_Tarea2 = NULL;

// -------------------------------------------------------------
// TAREA 1: Genera 1a, 2a, 3a...
// -------------------------------------------------------------
void Tarea1(void *pvParameters) {
  int contador_a = 1;

  for (;;) {
    if (indice_global < TAMANO_BUFFER) {
      // Escritura e incremento DIRECTO sin protección
      var_glob[indice_global] = String(contador_a) + "a";
      
      Serial.print("[Tarea 1] Escribió '");
      Serial.print(var_glob[indice_global]);
      Serial.print("' en pos ");
      Serial.println(indice_global);

      indice_global++; // i++ (Condición de carrera)
      contador_a++;
    }

    //vTaskDelay(pdMS_TO_TICKS(20)); // D 20
  }
}

// -------------------------------------------------------------
// TAREA 2: Genera 1b, 2b, 3b...
// -------------------------------------------------------------
void Tarea2(void *pvParameters) {
  int contador_b = 1;

  for (;;) {
    if (indice_global < TAMANO_BUFFER) {
      // Escritura e incremento DIRECTO sin protección
      var_glob[indice_global] = String(contador_b) + "b";

      Serial.print("[Tarea 2] Escribió '");
      Serial.print(var_glob[indice_global]);
      Serial.print("' en pos ");
      Serial.println(indice_global);

      indice_global++; // i++ (Condición de carrera)
      contador_b++;
    }

    //vTaskDelay(pdMS_TO_TICKS(20)); // D 20
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n=== EJECUCIÓN SIN MUTEX (COMPETENCIA DE TAREAS) ===");

  // Se crean ambas tareas con la misma prioridad en el mismo núcleo
  xTaskCreatePinnedToCore(
    Tarea1, "Tarea1", 2048, NULL, 1, &Handle_Tarea1, 1
  );

  xTaskCreatePinnedToCore(
    Tarea2, "Tarea2", 2048, NULL, 1, &Handle_Tarea2, 1
  );
}

void loop() {
  if (indice_global >= TAMANO_BUFFER) {
    // Al llegar a 100 elementos, detener las tareas
    if (Handle_Tarea1 != NULL) { vTaskDelete(Handle_Tarea1); Handle_Tarea1 = NULL; }
    if (Handle_Tarea2 != NULL) { vTaskDelete(Handle_Tarea2); Handle_Tarea2 = NULL; }

    Serial.println("\n==================================================");
    Serial.println("  RESULTADO FINAL DE var_glob (SIN MUTEX):");
    Serial.println("==================================================");
    
    Serial.print("[ ");
    for (int k = 0; k < TAMANO_BUFFER; k++) {
      Serial.print(var_glob[k]);
      if (k < TAMANO_BUFFER - 1) Serial.print(", ");
    }
    Serial.println(" ]");

    Serial.println("\nProceso finalizado.");
    
    // Detener bucle principal
    while(1) { vTaskDelay(pdMS_TO_TICKS(1000)); }
  }

  vTaskDelay(pdMS_TO_TICKS(200));
}

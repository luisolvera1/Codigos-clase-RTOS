#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// --- Definiciones de Pantalla ---
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET    -1
#define SCREEN_ADDRESS 0x3C
#define SNAKE_SIZE     4  // Tamaño en píxeles de cada bloque del cuerpo

// --- Pines para ESP32-S3 ---
#define PIN_JOY_X  2
#define PIN_JOY_Y  1
#define PIN_JOY_SW 3
#define PIN_BUZZER 4  // Pin asignado para el Buzzer
#define PIN_SDA    8
#define PIN_SCL    9

// --- Configuración del Joystick y Cruz ---
#define UMBRAL_MOVIMIENTO 1000
#define GAME_SPEED_MS     250  // Velocidad del juego (250 ms por paso)

#define INVERTIR_X -1  // Invierte Izquierda / Derecha
#define INVERTIR_Y  1  // Polaridad de Arriba / Abajo
#define INTERCAMBIAR_EJES false

// --- Tipos de Datos ---
enum Direction { DIR_UP, DIR_DOWN, DIR_LEFT, DIR_RIGHT, DIR_NONE };

enum SoundEvent { SOUND_NONE, SOUND_EAT, SOUND_GAMEOVER, SOUND_START };

struct Point {
    int16_t x;
    int16_t y;
};

struct GameState {
    Point* body;           // Puntero para asignación DINÁMICA de memoria (Heap FreeRTOS)
    uint16_t length;       // Longitud actual
    uint16_t maxLength;    // Capacidad máxima de memoria reservada
    Direction currentDir;  // Dirección actual de movimiento
    Point food;            // Posición de la comida
    bool gameOver;
    uint16_t score;
};

// --- Variables Globales RTOS ---
QueueHandle_t xQueueDirection;
QueueHandle_t xQueueSound;
SemaphoreHandle_t xMutexGameState;
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
GameState game;

// Variables de calibración del Joystick
int xCentro = 2048;
int yCentro = 2048;

// --- Prototipos de Tareas ---
void vTaskJoystick(void *pvParameters);
void vTaskGameLogic(void *pvParameters);
void vTaskDisplay(void *pvParameters);
void vTaskBuzzer(void *pvParameters);

// --- Funciones Auxiliares de Memoria ---
void initGame() {
    if (game.body != NULL) {
        vPortFree(game.body); // Liberar memoria previa si reiniciamos
    }
    
    game.maxLength = 50; // Capacidad inicial reservada en Heap
    game.body = (Point*) pvPortMalloc(sizeof(Point) * game.maxLength);
    
    if (game.body == NULL) {
        Serial.println("Error: Sin memoria Heap suficiente!");
        while(1);
    }

    game.length = 3;
    game.body[0] = {64, 32};
    game.body[1] = {60, 32};
    game.body[2] = {56, 32};
    game.currentDir = DIR_RIGHT;
    game.gameOver = false;
    game.score = 0;

    // Posición inicial de la comida
    game.food.x = (random(0, (SCREEN_WIDTH / SNAKE_SIZE))) * SNAKE_SIZE;
    game.food.y = (random(0, (SCREEN_HEIGHT / SNAKE_SIZE))) * SNAKE_SIZE;

    // Notificar sonido de inicio
    SoundEvent sound = SOUND_START;
    if (xQueueSound != NULL) {
        xQueueSend(xQueueSound, &sound, 0);
    }
}

void setup() {
    Serial.begin(115200);
    
    pinMode(PIN_JOY_SW, INPUT_PULLUP);
    pinMode(PIN_BUZZER, OUTPUT);
    analogReadResolution(12); // Resolución de 12 bits (0 a 4095)
    Wire.begin(PIN_SDA, PIN_SCL);

    if (!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
        Serial.println(F("Error al iniciar SSD1306"));
        for (;;);
    }

    display.clearDisplay();
    display.display();

    // Auto-calibración del centro del Joystick en el inicio
    delay(500);
    xCentro = analogRead(PIN_JOY_X);
    yCentro = analogRead(PIN_JOY_Y);
    Serial.printf("Joystick Calibrado -> Centro X: %d | Centro Y: %d\n", xCentro, yCentro);

    // 1. Creación del Mutex
    xMutexGameState = xSemaphoreCreateMutex();

    // 2. Creación de Colas (Direcciones y Sonidos)
    xQueueDirection = xQueueCreate(2, sizeof(Direction));
    xQueueSound     = xQueueCreate(5, sizeof(SoundEvent));

    if (xMutexGameState != NULL && xQueueDirection != NULL && xQueueSound != NULL) {
        
        initGame();

        // 3. Creación de Tareas FreeRTOS
        xTaskCreatePinnedToCore(
            vTaskJoystick,
            "JoystickTask",
            2048,
            NULL,
            3,                 // Prioridad ALTA (3)
            NULL,
            1                  // Núcleo 1
        );

        xTaskCreatePinnedToCore(
            vTaskGameLogic,
            "GameLogicTask",
            4096,
            NULL,
            2,                 // Prioridad MEDIA (2)
            NULL,
            1                  // Núcleo 1
        );

        xTaskCreatePinnedToCore(
            vTaskDisplay,
            "DisplayTask",
            3072,
            NULL,
            1,                 // Prioridad BAJA (1)
            NULL,
            0                  // Núcleo 0
        );

        xTaskCreatePinnedToCore(
            vTaskBuzzer,
            "BuzzerTask",
            2048,
            NULL,
            1,                 // Prioridad BAJA (1)
            NULL,
            0                  // Núcleo 0
        );
    }
}

void loop() {
    vTaskDelete(NULL);
}

// ==========================================
// TAREA 1: Lectura de Joystick (Prioridad 3)
// ==========================================
void vTaskJoystick(void *pvParameters) {
    const TickType_t xDelay = pdMS_TO_TICKS(30); // Lectura cada 30ms
    
    for (;;) {
        int xVal = analogRead(PIN_JOY_X);
        int yVal = analogRead(PIN_JOY_Y);

        int deltaX = (xVal - xCentro) * INVERTIR_X;
        int deltaY = (yVal - yCentro) * INVERTIR_Y;

        if (INTERCAMBIAR_EJES) {
            int temp = deltaX;
            deltaX = deltaY;
            deltaY = temp;
        }

        Direction newDir = DIR_NONE;

        // Evaluación de Cruz
        if (abs(deltaX) > UMBRAL_MOVIMIENTO || abs(deltaY) > UMBRAL_MOVIMIENTO) {
            if (abs(deltaX) > abs(deltaY)) {
                if (deltaX < -UMBRAL_MOVIMIENTO) {
                    newDir = DIR_LEFT;
                } else if (deltaX > UMBRAL_MOVIMIENTO) {
                    newDir = DIR_RIGHT;
                }
            } else {
                if (deltaY < -UMBRAL_MOVIMIENTO) {
                    newDir = DIR_UP;
                } else if (deltaY > UMBRAL_MOVIMIENTO) {
                    newDir = DIR_DOWN;
                }
            }
        }

        if (newDir != DIR_NONE) {
            xQueueSend(xQueueDirection, &newDir, 0);
        }

        vTaskDelay(xDelay);
    }
}

// ==========================================
// TAREA 2: Lógica del Juego (Prioridad 2)
// ==========================================
void vTaskGameLogic(void *pvParameters) {
    TickType_t xLastWakeTime = xTaskGetTickCount();
    Direction inputDir;

    for (;;) {
        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(GAME_SPEED_MS));

        while (xQueueReceive(xQueueDirection, &inputDir, 0) == pdTRUE) {
            if ((inputDir == DIR_UP && game.currentDir != DIR_DOWN) ||
                (inputDir == DIR_DOWN && game.currentDir != DIR_UP) ||
                (inputDir == DIR_LEFT && game.currentDir != DIR_RIGHT) ||
                (inputDir == DIR_RIGHT && game.currentDir != DIR_LEFT)) {
                game.currentDir = inputDir;
            }
        }

        if (xSemaphoreTake(xMutexGameState, portMAX_DELAY) == pdTRUE) {
            
            if (game.gameOver) {
                if (digitalRead(PIN_JOY_SW) == LOW) {
                    initGame();
                }
                xSemaphoreGive(xMutexGameState);
                continue;
            }

            Point newHead = game.body[0];
            switch (game.currentDir) {
                case DIR_UP:    newHead.y -= SNAKE_SIZE; break;
                case DIR_DOWN:  newHead.y += SNAKE_SIZE; break;
                case DIR_LEFT:  newHead.x -= SNAKE_SIZE; break;
                case DIR_RIGHT: newHead.x += SNAKE_SIZE; break;
                default: break;
            }

            // Bordes Infinitos (Efecto Pac-Man)
            if (newHead.x < 0) {
                newHead.x = SCREEN_WIDTH - SNAKE_SIZE;
            } else if (newHead.x >= SCREEN_WIDTH) {
                newHead.x = 0;
            }

            if (newHead.y < 0) {
                newHead.y = SCREEN_HEIGHT - SNAKE_SIZE;
            } else if (newHead.y >= SCREEN_HEIGHT) {
                newHead.y = 0;
            }

            // Detección de colisión con el propio cuerpo
            for (uint16_t i = 0; i < game.length; i++) {
                if (game.body[i].x == newHead.x && game.body[i].y == newHead.y) {
                    game.gameOver = true;
                    SoundEvent sound = SOUND_GAMEOVER;
                    xQueueSend(xQueueSound, &sound, 0);
                    break;
                }
            }

            if (game.gameOver) {
                xSemaphoreGive(xMutexGameState);
                continue;
            }

            bool ateFood = (newHead.x == game.food.x && newHead.y == game.food.y);

            if (ateFood) {
                game.score += 10;
                game.length++;

                // Enviar evento de sonido
                SoundEvent sound = SOUND_EAT;
                xQueueSend(xQueueSound, &sound, 0);

                if (game.length >= game.maxLength) {
                    game.maxLength += 20;
                    Point* newBody = (Point*) pvPortMalloc(sizeof(Point) * game.maxLength);
                    if (newBody != NULL) {
                        for (uint16_t i = 0; i < game.length - 1; i++) {
                            newBody[i] = game.body[i];
                        }
                        vPortFree(game.body);
                        game.body = newBody;
                    }
                }

                game.food.x = (random(0, (SCREEN_WIDTH / SNAKE_SIZE))) * SNAKE_SIZE;
                game.food.y = (random(0, (SCREEN_HEIGHT / SNAKE_SIZE))) * SNAKE_SIZE;
            }

            // Desplazar el cuerpo de la serpiente
            for (int i = game.length - 1; i > 0; i--) {
                game.body[i] = game.body[i - 1];
            }
            game.body[0] = newHead;

            xSemaphoreGive(xMutexGameState);
        }
    }
}

// ==========================================
// TAREA 3: Renderizado en OLED (Prioridad 1)
// ==========================================
void vTaskDisplay(void *pvParameters) {
    const TickType_t xDelay = pdMS_TO_TICKS(33);

    for (;;) {
        if (xSemaphoreTake(xMutexGameState, pdMS_TO_TICKS(20)) == pdTRUE) {
            
            display.clearDisplay();

            if (game.gameOver) {
                display.setTextSize(1);
                display.setTextColor(SSD1306_WHITE);
                display.setCursor(35, 15);
                display.println(F("GAME OVER"));
                display.setCursor(35, 32);
                display.printf("Score: %d", game.score);
                display.setCursor(8, 48);
                display.println(F("Presiona SW (Reset)"));
            } else {
                // Dibujar comida
                display.fillRect(game.food.x, game.food.y, SNAKE_SIZE, SNAKE_SIZE, SSD1306_WHITE);

                // Dibujar serpiente
                for (uint16_t i = 0; i < game.length; i++) {
                    if (i == 0) {
                        display.fillRect(game.body[i].x, game.body[i].y, SNAKE_SIZE, SNAKE_SIZE, SSD1306_WHITE);
                    } else {
                        display.drawRect(game.body[i].x, game.body[i].y, SNAKE_SIZE, SNAKE_SIZE, SSD1306_WHITE);
                    }
                }
            }

            display.display();
            xSemaphoreGive(xMutexGameState);
        }

        vTaskDelay(xDelay);
    }
}

// ==========================================
// TAREA 4: Reproducción de Sonido (Prioridad 1)
// ==========================================
void vTaskBuzzer(void *pvParameters) {
    SoundEvent event;

    for (;;) {
        if (xQueueReceive(xQueueSound, &event, portMAX_DELAY) == pdTRUE) {
            switch (event) {
                case SOUND_EAT:
                    tone(PIN_BUZZER, 1047, 40); // C6
                    vTaskDelay(pdMS_TO_TICKS(45));
                    tone(PIN_BUZZER, 1318, 50); // E6
                    vTaskDelay(pdMS_TO_TICKS(55));
                    noTone(PIN_BUZZER);
                    break;

                case SOUND_GAMEOVER:
                    tone(PIN_BUZZER, 494, 150); // B4
                    vTaskDelay(pdMS_TO_TICKS(160));
                    tone(PIN_BUZZER, 466, 150); // A#4
                    vTaskDelay(pdMS_TO_TICKS(160));
                    tone(PIN_BUZZER, 440, 150); // A4
                    vTaskDelay(pdMS_TO_TICKS(160));
                    tone(PIN_BUZZER, 349, 350); // F4
                    vTaskDelay(pdMS_TO_TICKS(360));
                    noTone(PIN_BUZZER);
                    break;

                case SOUND_START:
                    tone(PIN_BUZZER, 523, 80);  // C5
                    vTaskDelay(pdMS_TO_TICKS(90));
                    tone(PIN_BUZZER, 659, 100); // E5
                    vTaskDelay(pdMS_TO_TICKS(110));
                    noTone(PIN_BUZZER);
                    break;

                default:
                    break;
            }
        }
    }
}
// AllStateMachines_Integration.ino
// Полная интеграция всех трех State Machine в проект SDAR-800

#include "SystemStateMachine.h"
#include "CompressorStateMachine.h"
#include "DefrostStateMachine.h"

// ============================================================================
// ГЛОБАЛЬНЫЕ ОБЪЕКТЫ STATE MACHINES
// ============================================================================

SystemStateMachine systemSM;
CompressorStateMachine compressorSM(20, 90);  // min 20 Hz, max 90 Hz
DefrostStateMachine defrostSM;

// ============================================================================
// SETUP
// ============================================================================

void setup() {
    Serial.begin(115200);
    Serial2.begin(115200);  // Связь с Mega
    
    Serial.println("╔════════════════════════════════════════════╗");
    Serial.println("║   SDAR-800 с тремя State Machines          ║");
    Serial.println("╠════════════════════════════════════════════╣");
    Serial.println("║ 1. SystemStateMachine    - Главный режим   ║");
    Serial.println("║ 2. CompressorStateMachine - Компрессор     ║");
    Serial.println("║ 3. DefrostStateMachine   - Оттайка         ║");
    Serial.println("╚════════════════════════════════════════════╝");
    
    // Настройка системы
    systemSM.setTargetTemperature(22.0f);
    compressorSM.setAccelerationRate(5);  // 5 Гц/сек
    
    Serial.println("✅ Все State Machines готовы к работе");
}

// ============================================================================
// LOOP - Основной цикл с координацией всех State Machines
// ============================================================================

void loop() {
    // ========================================================================
    // 1. ЧТЕНИЕ ДАННЫХ ОТ MEGA
    // ========================================================================
    handleMegaData();
    
    // ========================================================================
    // 2. ОБНОВЛЕНИЕ ВСЕХ STATE MACHINES (каждые 5 секунд)
    // ========================================================================
    static unsigned long last_sm_update = 0;
    if (millis() - last_sm_update >= 5000) {
        last_sm_update = millis();
        
        // 2.1 Обновление DefrostStateMachine
        defrostSM.update(st4, st2, st0, (currentHz1 > 0));
        
        // 2.2 Обновление CompressorStateMachine
        compressorSM.update(
            currentHz1,           // Текущие обороты
            TAmb,                 // Температура драйвера
            st0,                  // Температура окружения
            IDriver,              // Ток драйвера
            FlagZashita_OK        // Состояние защит
        );
        
        // 2.3 Обновление SystemStateMachine
        systemSM.update(
            st6,                  // Текущая температура (приточный воздух)
            T_goal,               // Целевая температура
            FlagZashita_OK,       // Состояние защит
            defrostSM.isDefrosting(),  // Активна ли оттайка
            (currentHz1 > 0)      // Работает ли компрессор
        );
        
        // 2.4 Координация State Machines
        coordinateStateMachines();
    }
    
    // ========================================================================
    // 3. ПРИМЕНЕНИЕ РЕШЕНИЙ STATE MACHINES
    // ========================================================================
    applyStateMachineDecisions();
    
    // ========================================================================
    // 4. ОТПРАВКА КОМАНД НА MEGA
    // ========================================================================
    sendCommandsToMega();
    
    // ========================================================================
    // 5. MQTT ПУБЛИКАЦИЯ (каждые 5 секунд)
    // ========================================================================
    static unsigned long last_mqtt_publish = 0;
    if (millis() - last_mqtt_publish >= 5000) {
        last_mqtt_publish = millis();
        publishAllToMQTT();
    }
    
    // ========================================================================
    // 6. СТАТИСТИКА (каждую минуту)
    // ========================================================================
    static unsigned long last_stats = 0;
    if (millis() - last_stats >= 60000) {
        last_stats = millis();
        printAllStatistics();
    }
}

// ============================================================================
// КООРДИНАЦИЯ STATE MACHINES
// ============================================================================

void coordinateStateMachines() {
    // Координация между тремя State Machines
    // Приоритет: Defrost > System > Compressor
    
    // 1. ОТТАЙКА имеет наивысший приоритет
    if (defrostSM.isDefrosting()) {
        // При оттайке - применяем решения DefrostStateMachine
        
        if (defrostSM.shouldStopCompressor()) {
            // Остановка компрессора
            compressorSM.stop(StopReason::EXTERNAL_COMMAND);
        } else {
            // Компрессор работает при оттайке
            int defrost_hz = defrostSM.getRecommendedCompressorHz();
            if (defrost_hz > 0) {
                if (compressorSM.isStopped()) {
                    compressorSM.start(defrost_hz);
                } else {
                    compressorSM.setTarget(defrost_hz);
                }
            }
        }
        
        return; // Оттайка переопределяет все остальное
    }
    
    // 2. SYSTEM STATE MACHINE определяет нужен ли компрессор
    if (systemSM.needsCompressor()) {
        // Система требует работы компрессора
        
        if (systemSM.isHeating()) {
            // Режим нагрева
            modeHP = 1;
            
            // Расчет целевых оборотов на основе температурной ошибки
            float temp_error = T_goal - st6;
            int target_hz = calculateTargetHz(temp_error);
            
            if (compressorSM.isStopped() && compressorSM.canStart()) {
                compressorSM.start(target_hz);
            } else if (compressorSM.isRunning()) {
                compressorSM.setTarget(target_hz);
            }
        }
        else if (systemSM.isCooling()) {
            // Режим охлаждения
            modeHP = 2;
            
            float temp_error = st6 - T_goal;
            int target_hz = calculateTargetHz(temp_error);
            
            if (compressorSM.isStopped() && compressorSM.canStart()) {
                compressorSM.start(target_hz);
            } else if (compressorSM.isRunning()) {
                compressorSM.setTarget(target_hz);
            }
        }
    }
    else {
        // Система не требует компрессора - останавливаем
        if (compressorSM.isRunning()) {
            compressorSM.stop(StopReason::TARGET_REACHED);
        }
    }
    
    // 3. ПРОВЕРКА ЗАЩИТ КОМПРЕССОРА
    if (compressorSM.isFaulted()) {
        // Если компрессор в аварии - сообщаем системе
        if (!systemSM.isFaulted()) {
            systemSM.emergencyShutdown("Compressor fault: " + 
                                      compressorSM.getFaultDescription());
        }
    }
}

// ============================================================================
// ПРИМЕНЕНИЕ РЕШЕНИЙ STATE MACHINES
// ============================================================================

void applyStateMachineDecisions() {
    // 1. РЕШЕНИЯ DEFROST STATE MACHINE
    if (defrostSM.isDefrosting()) {
        sR4 = defrostSM.shouldReverseValve() ? 1 : 0;      // 4-ходовой клапан
        sR8 = defrostSM.shouldEnableHeater() ? 1 : 0;      // ТЭН поддона
        
        int defrost_fan = defrostSM.getRecommendedFanSpeed();
        if (defrost_fan >= 0) {
            fan_pr = defrost_fan;
            fan_v = defrost_fan;
        }
    }
    
    // 2. РЕШЕНИЯ SYSTEM STATE MACHINE
    SET_ON = systemSM.isOperating();
    
    // 3. РЕШЕНИЯ COMPRESSOR STATE MACHINE
    if (compressorSM.isRunning()) {
        HZ1 = compressorSM.getRecommendedHz();
    } else {
        HZ1 = 0;
    }
}

// ============================================================================
// РАСЧЕТ ЦЕЛЕВЫХ ОБОРОТОВ НА ОСНОВЕ ТЕМПЕРАТУРНОЙ ОШИБКИ
// ============================================================================

int calculateTargetHz(float temp_error) {
    // Простой П-регулятор (можно заменить на PID)
    const float Kp = 10.0f;  // Коэффициент пропорциональности
    
    int hz = 20 + (int)(abs(temp_error) * Kp);
    hz = constrain(hz, 20, 90);
    
    return hz;
}

// ============================================================================
// ОТПРАВКА КОМАНД НА MEGA
// ============================================================================

void sendCommandsToMega() {
    // 1. Отправка команды компрессору
    String cmd_comp = "COMP1;" + String(HZ1) + ";" + String(5) + ";";
    Serial2.println(cmd_comp);
    
    // 2. Отправка команды реле
    String cmd_relay = "RelaySet;";
    cmd_relay += String(sR1) + ";";
    cmd_relay += String(sR2) + ";";
    cmd_relay += String(sR3) + ";";
    cmd_relay += String(sR4) + ";";
    cmd_relay += String(sR5) + ";";
    cmd_relay += String(sR6) + ";";
    cmd_relay += String(sR7) + ";";
    cmd_relay += String(sR8) + ";";
    cmd_relay += String(sR9) + ";";
    cmd_relay += String(sR10) + ";";
    cmd_relay += String(sR11) + ";";
    cmd_relay += String(sR12) + ";";
    cmd_relay += String(sR13) + ";";
    cmd_relay += String(sR14) + ";";
    Serial2.println(cmd_relay);
    
    // 3. Отправка команды вентиляторам
    uint8_t pwm_exhaust = map(fan_v, 0, 100, 0, 255);
    uint8_t pwm_supply = map(fan_pr, 0, 100, 0, 255);
    String cmd_fan = "analogOUT;" + String(pwm_exhaust) + ";" + 
                     String(pwm_supply) + ";0;0;";
    Serial2.println(cmd_fan);
}

// ============================================================================
// MQTT ПУБЛИКАЦИЯ ВСЕХ STATE MACHINES
// ============================================================================

void publishAllToMQTT() {
    if (!mqttClient.connected()) return;
    
    auto publish = [](const char* topic, const char* payload) {
        mqttClient.publish(topic, payload);
    };
    
    // Публикация всех State Machines
    systemSM.publishToMQTT(mqttConfig.base_topic, publish);
    compressorSM.publishToMQTT(mqttConfig.base_topic, publish);
    defrostSM.publishToMQTT(mqttConfig.base_topic, publish);
}

// ============================================================================
// СТАТИСТИКА ВСЕХ STATE MACHINES
// ============================================================================

void printAllStatistics() {
    Serial.println("");
    Serial.println("═══════════════════════════════════════════════════════");
    Serial.println("          СТАТИСТИКА ВСЕХ STATE MACHINES");
    Serial.println("═══════════════════════════════════════════════════════");
    
    systemSM.printStatistics();
    Serial.println("");
    
    compressorSM.printStatistics();
    Serial.println("");
    
    defrostSM.printStatistics();
    
    Serial.println("═══════════════════════════════════════════════════════");
}

// ============================================================================
// ОБРАБОТКА MQTT КОМАНД ДЛЯ STATE MACHINES
// ============================================================================

void handleStateMachineMQTT(String topicStr, String message) {
    // Команды для SystemStateMachine
    if (topicStr.endsWith("system/power")) {
        if (message == "ON") {
            systemSM.turnOn();
        } else if (message == "OFF") {
            systemSM.turnOff();
        }
    }
    else if (topicStr.endsWith("system/mode")) {
        if (message == "heat") {
            systemSM.setHeatingMode();
        } else if (message == "cool") {
            systemSM.setCoolingMode();
        }
    }
    else if (topicStr.endsWith("system/target_temperature")) {
        float temp = message.toFloat();
        systemSM.setTargetTemperature(temp);
    }
    else if (topicStr.endsWith("system/reset_fault")) {
        systemSM.resetFault();
    }
    
    // Команды для CompressorStateMachine
    else if (topicStr.endsWith("compressor/start")) {
        int hz = message.toInt();
        compressorSM.start(hz);
    }
    else if (topicStr.endsWith("compressor/stop")) {
        compressorSM.stop();
    }
    else if (topicStr.endsWith("compressor/emergency_stop")) {
        compressorSM.emergencyStop(message);
    }
    
    // Команды для DefrostStateMachine
    else if (topicStr.endsWith("defrost/force")) {
        defrostSM.forceDefrost(false);
    }
    else if (topicStr.endsWith("defrost/emergency")) {
        defrostSM.forceDefrost(true);
    }
    else if (topicStr.endsWith("defrost/cancel")) {
        defrostSM.cancelDefrost();
    }
}

// ============================================================================
// ВИЗУАЛИЗАЦИЯ СОСТОЯНИЯ ВСЕХ STATE MACHINES
// ============================================================================

void printCurrentStatus() {
    Serial.println("┏━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┓");
    Serial.println("┃          ТЕКУЩЕЕ СОСТОЯНИЕ СИСТЕМЫ           ┃");
    Serial.println("┣━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┫");
    
    // System
    Serial.println("┃ 🏠 Система: " + systemSM.getCurrentModeName());
    Serial.println("┃    Температура: " + String(st6, 1) + "°C → " + 
                  String(T_goal, 1) + "°C");
    
    // Compressor
    Serial.println("┃ 🔧 Компрессор: " + compressorSM.getCurrentStateName());
    Serial.println("┃    Обороты: " + String(compressorSM.getCurrentHz()) + "/" + 
                  String(compressorSM.getTargetHz()) + " Гц");
    
    // Defrost
    Serial.println("┃ ❄️ Оттайка: " + defrostSM.getCurrentStateName());
    Serial.println("┃    Обмерзание: " + String(defrostSM.getFrostPercent(), 0) + "%");
    
    Serial.println("┗━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┛");
}

// ============================================================================
// ОБРАБОТКА ДАННЫХ ОТ MEGA
// ============================================================================

void handleMegaData() {
    static String inputString = "";
    
    while (Serial2.available()) {
        char c = (char)Serial2.read();
        inputString += c;
        
        if (c == '\n') {
            processMegaPacket(inputString);
            inputString = "";
        }
        
        // Защита от переполнения
        if (inputString.length() > 300) {
            inputString = "";
        }
    }
}

void processMegaPacket(String packet) {
    packet.trim();
    if (packet.length() == 0) return;
    
    // Парсинг пакетов от Mega
    // TempData, AnalogData, CompressorsData, DigitalData
    
    // Здесь должна быть логика обработки (используйте MegaDataReceiver)
}

// ============================================================================
// ДИАГРАММА ПЕРЕХОДОВ СОСТОЯНИЙ (для документации)
// ============================================================================

/*
╔═══════════════════════════════════════════════════════════════════════╗
║                    ДИАГРАММА СОСТОЯНИЙ СИСТЕМЫ                        ║
╠═══════════════════════════════════════════════════════════════════════╣
║                                                                       ║
║  SystemStateMachine:                                                  ║
║  OFF → IDLE → STARTING → HEATING/COOLING → STANDBY → VENTILATION     ║
║          ↑                    ↓                                       ║
║          └─── STOPPING ←──────┘                                       ║
║                ↑                                                      ║
║         FAULT → FAULT_RECOVERY → IDLE                                ║
║                ↓                                                      ║
║         EMERGENCY_SHUTDOWN (требует reset)                           ║
║                                                                       ║
║  CompressorStateMachine:                                              ║
║  OFF → PRESTART_CHECK → OIL_HEATING → STARTING → ACCELERATING →     ║
║  RUNNING → ADJUSTING → DECELERATING → STOPPING → COOLDOWN → OFF     ║
║     ↑                      ↓                                          ║
║     └── FAULT_RECOVERY ← FAULT                                       ║
║                                                                       ║
║  DefrostStateMachine:                                                 ║
║  IDLE → MONITORING → PREPARING → REVERSING → HEATING → DRAINING →   ║
║  COOLDOWN → RETURNING → IDLE                                         ║
║                                                                       ║
╚═══════════════════════════════════════════════════════════════════════╝
*/

// ============================================================================
// ПРИМЕР СЦЕНАРИЕВ РАБОТЫ
// ============================================================================

/*
СЦЕНАРИЙ 1: Нормальный запуск в режим нагрева
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
1. SystemSM: OFF → IDLE (пользователь включил)
2. SystemSM: IDLE → STARTING (температура низкая)
3. CompressorSM: OFF → PRESTART_CHECK → STARTING
4. CompressorSM: STARTING → ACCELERATING → RUNNING
5. SystemSM: STARTING → HEATING
6. Система работает, регулирует обороты
7. SystemSM: HEATING → STANDBY (достигнута температура)
8. CompressorSM: RUNNING → DECELERATING → STOPPING

СЦЕНАРИЙ 2: Оттайка во время работы
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
1. SystemSM: HEATING (работа)
2. DefrostSM: IDLE → MONITORING (T4 < -0.5°C)
3. DefrostSM: MONITORING → PREPARING (подтверждено обмерзание)
4. SystemSM: HEATING → DEFROSTING
5. DefrostSM: PREPARING → REVERSING → HEATING
6. CompressorSM: продолжает работу на средних оборотах
7. DefrostSM: HEATING → DRAINING → COOLDOWN → RETURNING → IDLE
8. SystemSM: DEFROSTING → HEATING (возврат к работе)

СЦЕНАРИЙ 3: Обработка аварии
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
1. SystemSM: HEATING (работа)
2. CompressorSM: RUNNING (работа)
3. CompressorSM: детектирует перегрев → FAULT
4. CompressorSM: FAULT → FAULT_RECOVERY (после остывания)
5. SystemSM: получает сигнал аварии → FAULT
6. Если авария повторяется 3 раза:
   SystemSM: FAULT → EMERGENCY_SHUTDOWN
   Требуется ручной reset
*/

// ============================================================================
// ИНТЕГРАЦИЯ С СУЩЕСТВУЮЩИМ КОДОМ
// ============================================================================

/*
ШАГ 1: Добавить включения
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
#include "SystemStateMachine.h"
#include "CompressorStateMachine.h"
#include "DefrostStateMachine.h"

ШАГ 2: Создать объекты
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
SystemStateMachine systemSM;
CompressorStateMachine compressorSM(20, 90);
DefrostStateMachine defrostSM;

ШАГ 3: Заменить старую логику
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
БЫЛО:
  if (SET_ON && currentHz1 == 0) {
      // запуск компрессора
  }
  if (Flag_OttaikaON) {
      // логика оттайки
  }

СТАЛО:
  // State Machines делают всё автоматически!
  systemSM.update(...);
  compressorSM.update(...);
  defrostSM.update(...);
  coordinateStateMachines();
  applyStateMachineDecisions();

ШАГ 4: Удалить старые переменные
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
Можно удалить:
  - Flag_OttaikaON
  - Timer_Ottaika
  - coldAccumulatorHigh/Low
  - множество других флагов состояния

Всё инкапсулировано в State Machines!
*/

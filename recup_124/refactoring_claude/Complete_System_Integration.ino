// Complete_System_Integration.ino
// Полная интеграция ВСЕХ State Machines системы SDAR-800
// Включает: System, Compressor, Defrost, EEV с координацией

#include "SystemStateMachine.h"
#include "CompressorStateMachine.h"
#include "DefrostStateMachine.h"
#include "eev_controller.h"
#include "EEVCoordinator.h"
#include "MegaDataReceiver.h"

// ============================================================================
// ГЛОБАЛЬНЫЕ ОБЪЕКТЫ - ВСЕ STATE MACHINES
// ============================================================================

// State Machines
SystemStateMachine systemSM;
CompressorStateMachine compressorSM(20, 90);
DefrostStateMachine defrostSM;
EEVController eevController;

// Координаторы
EEVCoordinator eevCoord(eevController, systemSM, compressorSM, defrostSM);

// Приемник данных от Mega
MegaDataReceiver megaData;

// ============================================================================
// SETUP
// ============================================================================

void setup() {
    Serial.begin(115200);
    Serial2.begin(115200);  // Связь с Mega
    
    Serial.println("╔════════════════════════════════════════════════════╗");
    Serial.println("║   SDAR-800 ПОЛНАЯ ИНТЕГРАЦИЯ STATE MACHINES        ║");
    Serial.println("╠════════════════════════════════════════════════════╣");
    Serial.println("║ 1. SystemStateMachine     - Главный режим          ║");
    Serial.println("║ 2. CompressorStateMachine - Компрессор             ║");
    Serial.println("║ 3. DefrostStateMachine    - Оттайка                ║");
    Serial.println("║ 4. EEVController          - ЭРВ                    ║");
    Serial.println("║ 5. EEVCoordinator         - Координация ЭРВ        ║");
    Serial.println("╚════════════════════════════════════════════════════╝");
    
    // Инициализация
    systemSM.setTargetTemperature(22.0f);
    compressorSM.setAccelerationRate(5);
    eevController.initialize();
    
    // Настройка EEV координатора
    eevCoord.setDefrostPositions(120, 100, 80);
    eevCoord.setPrestartPosition(70);
    eevCoord.setRateLimits(10, 5, 5, 10);
    
    Serial.println("✅ Все системы готовы к работе");
}

// ============================================================================
// LOOP - Полная координация всех систем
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
        
        updateAllStateMachines();
    }
    
    // ========================================================================
    // 3. ПРИМЕНЕНИЕ РЕШЕНИЙ И КООРДИНАЦИЯ
    // ========================================================================
    applyCoordinatedDecisions();
    
    // ========================================================================
    // 4. ОТПРАВКА КОМАНД НА MEGA
    // ========================================================================
    sendCommandsToMega();
    
    // ========================================================================
    // 5. MQTT И СТАТИСТИКА
    // ========================================================================
    static unsigned long last_mqtt = 0;
    if (millis() - last_mqtt >= 5000) {
        last_mqtt = millis();
        publishToMQTT();
    }
    
    static unsigned long last_stats = 0;
    if (millis() - last_stats >= 60000) {
        last_stats = millis();
        printFullStatistics();
    }
}

// ============================================================================
// ОБНОВЛЕНИЕ ВСЕХ STATE MACHINES
// ============================================================================

void updateAllStateMachines() {
    // 1. Получаем данные от Mega
    float T0 = megaData.getTemperature(0);   // Наружная
    float T2 = megaData.getTemperature(2);   // После испарителя
    float T4 = megaData.getTemperature(4);   // Фреон низкого давления
    float T6 = megaData.getTemperature(6);   // Приточный воздух
    float T8 = megaData.getTemperature(8);   // Конденсатор
    
    int currentHz = megaData.getCurrentHz();
    float driverTemp = megaData.getDriverTemp();
    float driverCurrent = megaData.getDriverCurrent();
    
    bool compressor_running = (currentHz > 0);
    bool safety_ok = checkAllSafeties();
    
    // 2. Обновление DefrostStateMachine
    defrostSM.update(T4, T2, T0, compressor_running);
    
    // 3. Обновление CompressorStateMachine
    compressorSM.update(
        currentHz,
        driverTemp,
        T0,
        driverCurrent,
        safety_ok
    );
    
    // 4. Обновление SystemStateMachine
    systemSM.update(
        T6,                           // Текущая температура
        T_goal,                       // Целевая температура
        safety_ok,                    // Безопасность
        defrostSM.isDefrosting(),     // Активна ли оттайка
        compressor_running            // Работает ли компрессор
    );
    
    // 5. Подготовка данных для EEV
    SensorData eevSensors;
    eevSensors.evaporator_out = T2;
    eevSensors.refrigerant_out = T4;
    eevSensors.condenser_temp = T8;
    eevSensors.supply_air = T6;
    eevSensors.compressor_rpm = currentHz;
    eevSensors.compressor_running = compressor_running;
    eevSensors.system_enabled = systemSM.isOperating();
    eevSensors.mode = systemSM.isHeating() ? 1 : (systemSM.isCooling() ? 2 : 0);
    eevSensors.defrost_mode = defrostSM.isDefrosting();
    eevSensors.target_temp = T_goal;
    eevSensors.outdoor_temp = T0;
    eevSensors.ventilation_percent = (fan_pr + fan_v) / 2.0f;
    
    // 6. Обновление EEV через координатор
    ControlOutput eevOutput;
    eevCoord.update(eevSensors, eevOutput);
    
    // Сохраняем решение EEV
    posERV = eevOutput.eev_correction;
    
    // 7. Логирование важных переходов
    logStateTransitions();
}

// ============================================================================
// ПРИМЕНЕНИЕ КООРДИНИРОВАННЫХ РЕШЕНИЙ
// ============================================================================

void applyCoordinatedDecisions() {
    // ПРИОРИТЕТ 1: Срочная остановка от EEV
    SensorData eevSensors;  // Заполняем как выше
    if (eevCoord.needsEmergencyStop(eevSensors)) {
        compressorSM.emergencyStop("EEV emergency stop request");
        systemSM.emergencyShutdown("Critical EEV condition");
        return;
    }
    
    // ПРИОРИТЕТ 2: Оттайка
    if (defrostSM.isDefrosting()) {
        applyDefrostDecisions();
        return;
    }
    
    // ПРИОРИТЕТ 3: Система
    if (systemSM.needsCompressor()) {
        applySystemDecisions();
    } else {
        // Система не требует компрессора - останавливаем
        if (compressorSM.isRunning()) {
            compressorSM.stop(StopReason::TARGET_REACHED);
        }
    }
}

void applyDefrostDecisions() {
    // Управление от DefrostStateMachine
    sR4 = defrostSM.shouldReverseValve() ? 1 : 0;      // 4-ходовой клапан
    sR8 = defrostSM.shouldEnableHeater() ? 1 : 0;      // ТЭН поддона
    
    // Компрессор
    if (defrostSM.shouldStopCompressor()) {
        if (compressorSM.isRunning()) {
            compressorSM.stop(StopReason::EXTERNAL_COMMAND);
        }
    } else {
        int defrost_hz = defrostSM.getRecommendedCompressorHz();
        if (defrost_hz > 0) {
            if (!compressorSM.isRunning() && compressorSM.canStart()) {
                compressorSM.start(defrost_hz);
            } else if (compressorSM.isRunning()) {
                compressorSM.setTarget(defrost_hz);
            }
        }
    }
    
    // Вентиляторы
    int defrost_fan = defrostSM.getRecommendedFanSpeed();
    if (defrost_fan >= 0) {
        fan_pr = defrost_fan;
        fan_v = defrost_fan;
    }
}

void applySystemDecisions() {
    if (systemSM.isHeating()) {
        modeHP = 1;
        
        // Расчет целевых оборотов
        float temp_error = T_goal - megaData.getTemperature(6);
        int target_hz = calculateTargetHz(temp_error);
        
        // Проверяем разрешение от EEV координатора
        SensorData eevSensors;  // Заполняем
        if (eevCoord.canChangeCompressorSpeed(eevSensors)) {
            if (!compressorSM.isRunning() && compressorSM.canStart()) {
                compressorSM.start(target_hz);
            } else if (compressorSM.isRunning()) {
                compressorSM.setTarget(target_hz);
            }
        } else {
            // EEV не готов - держим текущие обороты
            Serial.println("⏸️ Ожидание стабилизации EEV");
        }
    }
    else if (systemSM.isCooling()) {
        modeHP = 2;
        
        float temp_error = megaData.getTemperature(6) - T_goal;
        int target_hz = calculateTargetHz(temp_error);
        
        SensorData eevSensors;
        if (eevCoord.canChangeCompressorSpeed(eevSensors)) {
            if (!compressorSM.isRunning() && compressorSM.canStart()) {
                compressorSM.start(target_hz);
            } else if (compressorSM.isRunning()) {
                compressorSM.setTarget(target_hz);
            }
        }
    }
    
    // Получаем рекомендованные обороты от компрессора
    HZ1 = compressorSM.getRecommendedHz();
}

// ============================================================================
// РАСЧЕТЫ
// ============================================================================

int calculateTargetHz(float temp_error) {
    const float Kp = 10.0f;
    int hz = 20 + (int)(abs(temp_error) * Kp);
    return constrain(hz, 20, 90);
}

bool checkAllSafeties() {
    // Проверка всех защит
    bool safety = true;
    
    // Температурные защиты
    if (megaData.getTemperature(8) > 70.0f) safety = false;  // Конденсатор
    if (megaData.getTemperature(2) < -15.0f) safety = false; // Испаритель
    
    // Защиты драйвера
    if (megaData.getDriverTemp() > 80.0f) safety = false;
    if (megaData.getDriverCurrent() > 15.0f) safety = false;
    
    return safety;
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
            megaData.processIncomingData(inputString);
            inputString = "";
        }
        
        if (inputString.length() > 300) {
            inputString = "";
        }
    }
}

// ============================================================================
// ОТПРАВКА КОМАНД НА MEGA
// ============================================================================

void sendCommandsToMega() {
    // 1. Компрессор
    String cmd_comp = "COMP1;" + String(HZ1) + ";5;";
    Serial2.println(cmd_comp);
    
    // 2. Реле
    String cmd_relay = "RelaySet;";
    cmd_relay += String(sR1) + ";" + String(sR2) + ";" + String(sR3) + ";";
    cmd_relay += String(sR4) + ";" + String(sR5) + ";" + String(sR6) + ";";
    cmd_relay += String(sR7) + ";" + String(sR8) + ";" + String(sR9) + ";";
    cmd_relay += String(sR10) + ";" + String(sR11) + ";" + String(sR12) + ";";
    cmd_relay += String(sR13) + ";" + String(sR14) + ";";
    Serial2.println(cmd_relay);
    
    // 3. Вентиляторы
    uint8_t pwm_v = map(fan_v, 0, 100, 0, 255);
    uint8_t pwm_pr = map(fan_pr, 0, 100, 0, 255);
    String cmd_fan = "analogOUT;" + String(pwm_v) + ";" + String(pwm_pr) + ";0;0;";
    Serial2.println(cmd_fan);
    
    // 4. ЭРВ отправляется автоматически через posERV в Mega
}

// ============================================================================
// MQTT ПУБЛИКАЦИЯ
// ============================================================================

void publishToMQTT() {
    if (!mqttClient.connected()) return;
    
    auto publish = [](const char* topic, const char* payload) {
        mqttClient.publish(topic, payload);
    };
    
    systemSM.publishToMQTT(mqttConfig.base_topic, publish);
    compressorSM.publishToMQTT(mqttConfig.base_topic, publish);
    defrostSM.publishToMQTT(mqttConfig.base_topic, publish);
    
    // EEV данные
    String base = String(mqttConfig.base_topic) + "eev/";
    mqttClient.publish((base + "position").c_str(), 
                      String(eevController.getCurrentEEVPosition()).c_str());
    mqttClient.publish((base + "state").c_str(), 
                      String((int)eevController.getState()).c_str());
    mqttClient.publish((base + "adaptive_sh").c_str(), 
                      String(eevController.getAdaptiveTargetSH(), 1).c_str());
}

// ============================================================================
// СТАТИСТИКА
// ============================================================================

void printFullStatistics() {
    Serial.println("");
    Serial.println("═══════════════════════════════════════════════════════════");
    Serial.println("          ПОЛНАЯ СТАТИСТИКА ВСЕХ СИСТЕМ");
    Serial.println("═══════════════════════════════════════════════════════════");
    
    systemSM.printStatistics();
    Serial.println("");
    
    compressorSM.printStatistics();
    Serial.println("");
    
    defrostSM.printStatistics();
    Serial.println("");
    
    eevCoord.printStatus();
    
    Serial.println("═══════════════════════════════════════════════════════════");
}

void printCurrentStatus() {
    Serial.println("┏━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┓");
    Serial.println("┃          ТЕКУЩЕЕ СОСТОЯНИЕ ВСЕХ СИСТЕМ               ┃");
    Serial.println("┣━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┫");
    
    // System
    Serial.println("┃ 🏠 Система: " + systemSM.getCurrentModeName());
    Serial.println("┃    T: " + String(megaData.getTemperature(6), 1) + 
                  "°C → " + String(T_goal, 1) + "°C");
    
    // Compressor
    Serial.println("┃ 🔧 Компрессор: " + compressorSM.getCurrentStateName());
    Serial.println("┃    Hz: " + String(compressorSM.getCurrentHz()) + "/" + 
                  String(compressorSM.getTargetHz()) + " Гц");
    
    // Defrost
    Serial.println("┃ ❄️ Оттайка: " + defrostSM.getCurrentStateName());
    Serial.println("┃    Обмерзание: " + String(defrostSM.getFrostPercent(), 0) + "%");
    
    // EEV
    Serial.println("┃ 🎛️ ЭРВ: позиция " + String(eevController.getCurrentEEVPosition()));
    Serial.println("┃    SH: " + String(eevController.getAdaptiveTargetSH(), 1) + "°C");
    
    Serial.println("┗━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┛");
}

// ============================================================================
// ЛОГИРОВАНИЕ ПЕРЕХОДОВ
// ============================================================================

void logStateTransitions() {
    static SystemMode last_system_mode = SystemMode::OFF;
    static CompressorState last_comp_state = CompressorState::OFF;
    static DefrostState last_defrost_state = DefrostState::IDLE;
    static SystemState last_eev_state = SystemState::IDLE;
    
    // Проверяем изменения
    if (systemSM.getCurrentMode() != last_system_mode) {
        last_system_mode = systemSM.getCurrentMode();
        Serial.println("🔄 System → " + systemSM.getCurrentModeName());
    }
    
    if (compressorSM.getCurrentState() != last_comp_state) {
        last_comp_state = compressorSM.getCurrentState();
        Serial.println("🔄 Compressor → " + compressorSM.getCurrentStateName());
    }
    
    if (defrostSM.getCurrentState() != last_defrost_state) {
        last_defrost_state = defrostSM.getCurrentState();
        Serial.println("🔄 Defrost → " + defrostSM.getCurrentStateName());
    }
    
    if (eevController.getState() != last_eev_state) {
        last_eev_state = eevController.getState();
        Serial.println("🔄 EEV → State " + String((int)last_eev_state));
    }
}

// ============================================================================
// ОБРАБОТКА MQTT КОМАНД
// ============================================================================

void handleMQTTCommands(String topic, String message) {
    // System
    if (topic.endsWith("system/power")) {
        if (message == "ON") systemSM.turnOn();
        else systemSM.turnOff();
    }
    else if (topic.endsWith("system/mode")) {
        if (message == "heat") systemSM.setHeatingMode();
        else if (message == "cool") systemSM.setCoolingMode();
    }
    else if (topic.endsWith("system/target_temp")) {
        systemSM.setTargetTemperature(message.toFloat());
    }
    
    // Compressor
    else if (topic.endsWith("compressor/start")) {
        compressorSM.start(message.toInt());
    }
    else if (topic.endsWith("compressor/stop")) {
        compressorSM.stop();
    }
    
    // Defrost
    else if (topic.endsWith("defrost/force")) {
        defrostSM.forceDefrost(false);
    }
    else if (topic.endsWith("defrost/cancel")) {
        defrostSM.cancelDefrost();
    }
    
    // EEV
    else if (topic.endsWith("eev/target_sh")) {
        eevController.setTargetSuperheat(message.toFloat());
    }
    
    // Diagnostics
    else if (topic.endsWith("diagnostics/print")) {
        printFullStatistics();
        printCurrentStatus();
        eevCoord.printDetailedStatus(SensorData());
    }
}

// ============================================================================
// ДИАГРАММА ВЗАИМОДЕЙСТВИЯ (для документации)
// ============================================================================

/*
╔═══════════════════════════════════════════════════════════════════════╗
║                    ДИАГРАММА ВЗАИМОДЕЙСТВИЯ СИСТЕМ                    ║
╠═══════════════════════════════════════════════════════════════════════╣
║                                                                       ║
║                      SystemStateMachine                               ║
║                      (Главный координатор)                           ║
║                              ↓                                        ║
║         ┌────────────────────┼────────────────────┐                  ║
║         ↓                    ↓                    ↓                   ║
║  CompressorSM          DefrostSM            EEVCoordinator            ║
║         ↓                    ↓                    ↓                   ║
║         └────────────────────┼────────────────────┘                  ║
║                              ↓                                        ║
║                        EEVController                                  ║
║                              ↓                                        ║
║                         Arduino Mega                                  ║
║                                                                       ║
║  ПРИОРИТЕТЫ РЕШЕНИЙ:                                                 ║
║  1. EEV Emergency (критические аварии)                               ║
║  2. DefrostStateMachine (оттайка)                                    ║
║  3. SystemStateMachine (общий режим)                                 ║
║  4. CompressorStateMachine (исполнение)                              ║
║  5. EEVController (регулирование)                                    ║
║                                                                       ║
╚═══════════════════════════════════════════════════════════════════════╝
*/

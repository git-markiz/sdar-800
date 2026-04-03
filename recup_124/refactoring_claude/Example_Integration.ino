// Example_Integration.ino
// Пример интеграции новых классов в основной код
// Этот файл показывает, как заменить старый код на новые классы

#include "TemperatureSensors.h"
#include "CompressorController.h"
#include "FanController.h"
#include "SafetySystem.h"

// ============================================================================
// ГЛОБАЛЬНЫЕ ОБЪЕКТЫ (вместо множества переменных)
// ============================================================================

TemperatureSensors tempSensors;
CompressorController compressor(20, 90, 9600); // min=20Hz, max=90Hz
FanController fans;
SafetySystem safety;

// ============================================================================
// ЗАМЕНА СТАРОГО КОДА НА НОВЫЙ
// ============================================================================

// ❌ СТАРЫЙ КОД (было):
/*
float st0, st1, st2, st3, st4, st5, st6, st7, st8, st9, st10, st11;
bool isT0, isT1, isT2, isT3, isT4, isT5, isT6, isT7, isT8, isT9, isT10, isT11;
int currentHz1, HZ1;
int fan_pr, fan_v;
bool flagBreak;
String errorCode;
*/

// ✅ НОВЫЙ КОД (стало):
// Все данные инкапсулированы в классах!

// ============================================================================
// SETUP - ИНИЦИАЛИЗАЦИЯ
// ============================================================================

void setup() {
    Serial.begin(115200);
    Serial2.begin(115200); // UART для связи с Mega
    
    Serial.println("=== Инициализация системы ===");
    
    // -------------------------------------------------------------------------
    // 1. Настройка датчиков температуры
    // -------------------------------------------------------------------------
    
    // ❌ СТАРЫЙ КОД:
    /*
    isT0 = 1;
    isT2 = 1;
    isT3 = 1;
    isT4 = 1;
    isT6 = 1;
    isT8 = 1;
    */
    
    // ✅ НОВЫЙ КОД:
    tempSensors.enableSensor(TemperatureSensors::T0_OUTDOOR, true);
    tempSensors.enableSensor(TemperatureSensors::T2_EVAP_OUT, true);
    tempSensors.enableSensor(TemperatureSensors::T3_EVAP_IN, true);
    tempSensors.enableSensor(TemperatureSensors::T4_FREON_LOW, true);
    tempSensors.enableSensor(TemperatureSensors::T5_AFTER_RECOVERY, true);
    tempSensors.enableSensor(TemperatureSensors::T6_SUPPLY, true);
    tempSensors.enableSensor(TemperatureSensors::T7_EXHAUST, true);
    tempSensors.enableSensor(TemperatureSensors::T8_CONDENSER, true);
    
    // Установка диапазонов для критичных датчиков
    tempSensors.setRange(TemperatureSensors::T0_OUTDOOR, -40.0f, 50.0f);
    tempSensors.setRange(TemperatureSensors::T8_CONDENSER, -20.0f, 70.0f);
    
    // -------------------------------------------------------------------------
    // 2. Настройка компрессора
    // -------------------------------------------------------------------------
    
    // ❌ СТАРЫЙ КОД:
    /*
    is_comp1 = true;
    F1_min = 20;
    F1_max = 90;
    */
    
    // ✅ НОВЫЙ КОД:
    compressor.enable(true);
    compressor.setLimits(20, 90);
    compressor.setSmoothMode(true, 5); // Плавное изменение по 5 Гц
    
    // -------------------------------------------------------------------------
    // 3. Настройка вентиляторов
    // -------------------------------------------------------------------------
    
    // ❌ СТАРЫЙ КОД:
    /*
    fan_pr = 50;
    fan_v = 50;
    */
    
    // ✅ НОВЫЙ КОД:
    fans.setTargetSpeed(50);  // 50% по умолчанию
    fans.setAutoBalance(true); // Автобалансировка
    
    // -------------------------------------------------------------------------
    // 4. Настройка системы защит
    // -------------------------------------------------------------------------
    
    setupSafetySystem();
    
    Serial.println("✅ Инициализация завершена");
}

// ============================================================================
// НАСТРОЙКА СИСТЕМЫ ЗАЩИТ
// ============================================================================

void setupSafetySystem() {
    Serial.println("=== Настройка защит ===");
    
    // Установка колбэков
    safety.setEmergencyCallback([]() {
        emergencyShutdown();
    });
    
    safety.setCriticalCallback([]() {
        STOP_OnFault();
    });
    
    safety.setMQTTCallback([](String topic, String message) {
        if (mqttClient.connected()) {
            String full_topic = String(mqttConfig.base_topic) + topic;
            mqttClient.publish(full_topic.c_str(), message.c_str());
        }
    });
    
    // -------------------------------------------------------------------------
    // Регистрация проверок
    // -------------------------------------------------------------------------
    
    // 1. T2 минимум (испаритель замерз)
    safety.registerCheck(
        "T2_Min",
        SAFETY_CRITICAL,
        [](String& reason) {
            float T2 = tempSensors.getTemperature(TemperatureSensors::T2_EVAP_OUT);
            if (T2 < T2_min && T2 > -50.0f) {
                reason = "T2=" + String(T2, 1) + "°C < " + String(T2_min) + "°C (замерзание)";
                return true;
            }
            return false;
        },
        nullptr, // Действие - остановка компрессора (в критичном колбэке)
        true,    // Автосброс
        30000    // 30 секунд задержка
    );
    
    // 2. T8 максимум (перегрев конденсатора)
    safety.registerCheck(
        "T8_Max",
        SAFETY_CRITICAL,
        [](String& reason) {
            float T8 = tempSensors.getTemperature(TemperatureSensors::T8_CONDENSER);
            if (T8 > T8_max && T8 < 100.0f) {
                reason = "T8=" + String(T8, 1) + "°C > " + String(T8_max) + "°C (перегрев)";
                return true;
            }
            return false;
        },
        []() {
            // Действие: снизить обороты компрессора
            int current = compressor.getCurrentSpeed();
            if (current > compressor.getMinSpeed() + 10) {
                compressor.setTarget(current - 10);
                Serial.println("⚠️ Снижение оборотов из-за перегрева конденсатора");
            }
        },
        true,
        20000
    );
    
    // 3. Суперперегрев критический
    safety.registerCheck(
        "SH_Critical",
        SAFETY_EMERGENCY,
        [](String& reason) {
            float T2 = tempSensors.getTemperature(TemperatureSensors::T2_EVAP_OUT);
            float T4 = tempSensors.getTemperature(TemperatureSensors::T4_FREON_LOW);
            
            if (T2 > -50.0f && T4 > -50.0f) {
                float SH = T2 - T4;
                if (SH < 2.0f) {
                    reason = "SH=" + String(SH, 1) + "°C < 2.0°C (опасность гидроудара!)";
                    return true;
                }
            }
            return false;
        },
        []() {
            // Действие: аварийное закрытие EEV
            sendERV(+20);
            currentERV += 20;
            Serial.println("🚨 Аварийное закрытие EEV из-за низкого SH!");
        },
        false,  // НЕ автосброс - требует ручного вмешательства
        0
    );
    
    // 4. Обрыв датчиков
    safety.registerCheck(
        "Sensors_Break",
        SAFETY_CRITICAL,
        [](String& reason) {
            if (tempSensors.hasErrors()) {
                reason = tempSensors.getErrorReport();
                return true;
            }
            return false;
        },
        nullptr,
        true,
        10000
    );
    
    // 5. Разница T3-T2 вне диапазона
    safety.registerCheck(
        "T3_T2_Range",
        SAFETY_WARNING,
        [](String& reason) {
            float T2 = tempSensors.getTemperature(TemperatureSensors::T2_EVAP_OUT);
            float T3 = tempSensors.getTemperature(TemperatureSensors::T3_EVAP_IN);
            
            if (T2 > -50.0f && T3 > -50.0f) {
                float diff = T3 - T2;
                if (diff < T3_T2_min || diff > T3_T2_max) {
                    reason = "T3-T2=" + String(diff, 1) + 
                            "°C вне диапазона [" + String(T3_T2_min) + 
                            "..." + String(T3_T2_max) + "]";
                    return true;
                }
            }
            return false;
        },
        nullptr,
        true,
        15000
    );
    
    // 6. Потеря связи с Mega
    safety.registerCheck(
        "Mega_Connection",
        SAFETY_CRITICAL,
        [](String& reason) {
            if (count_Mega >= 50) {
                reason = "Потеря связи с Arduino Mega (" + String(count_Mega) + " циклов)";
                return true;
            }
            return false;
        },
        []() {
            // Попытка сброса Mega
            digitalWrite(MEGA_RESET_PIN, LOW);
            delay(100);
            digitalWrite(MEGA_RESET_PIN, HIGH);
            count_Mega = 0;
            Serial.println("🔄 Попытка сброса Arduino Mega");
        },
        false,
        0
    );
    
    Serial.println("✅ Зарегистрировано защит: " + String(6));
}

// ============================================================================
// LOOP - ОСНОВНОЙ ЦИКЛ
// ============================================================================

void loop() {
    // -------------------------------------------------------------------------
    // 1. Обработка UART от Mega
    // -------------------------------------------------------------------------
    handleUart2();
    
    // ❌ СТАРЫЙ КОД:
    /*
    if (data.equals(0, "TempData")) {
        st0 = data.getFloat(1);
        st2 = data.getFloat(3);
        st3 = data.getFloat(4);
        st4 = data.getFloat(5);
        // ... и т.д.
        
        flagBreak = 0;
        errorCode = "";
        if (st0 == 202 && isT0) {flagBreak = 1; errorCode += "Обрыв датчика T0 ";}
        // ... проверки для всех датчиков
    }
    */
    
    // ✅ НОВЫЙ КОД (внутри handleUart2):
    /*
    if (data.equals(0, "TempData")) {
        // Обновляем все датчики
        for (int i = 0; i < 12; i++) {
            float temp = data.getFloat(i + 1);
            tempSensors.updateTemperature(i, temp);
        }
        
        // Ошибки автоматически детектируются в классе!
        if (tempSensors.hasErrors()) {
            Serial.println(tempSensors.getErrorReport());
        }
    }
    */
    
    // -------------------------------------------------------------------------
    // 2. Проверка защит (каждый цикл!)
    // -------------------------------------------------------------------------
    safety.runAllChecks();
    
    // -------------------------------------------------------------------------
    // 3. Обновление компрессора (плавное изменение оборотов)
    // -------------------------------------------------------------------------
    compressor.update();
    
    // ❌ СТАРЫЙ КОД:
    /*
    if (HZ1 != currentHz1) {
        // Немедленная отправка команды
        sendComp1(HZ1);
    }
    */
    
    // ✅ НОВЫЙ КОД:
    /*
    compressor.setTarget(HZ1); // Установка цели
    compressor.update();        // Плавное достижение цели
    */
    
    // -------------------------------------------------------------------------
    // 4. Обновление вентиляторов с защитами
    // -------------------------------------------------------------------------
    
    // ❌ СТАРЫЙ КОД:
    /*
    if (st2 < 5.0) {
        fan_pr = max(fan_pr, 40);
        fan_v = max(fan_v, 40);
    }
    */
    
    // ✅ НОВЫЙ КОД:
    float T2 = tempSensors.getTemperature(TemperatureSensors::T2_EVAP_OUT);
    float T0 = tempSensors.getTemperature(TemperatureSensors::T0_OUTDOOR);
    
    fans.applyProtectionLimits(T2, T0, Flag_OttaikaON);
    fans.updateSpeeds();
    
    // Отправка команд на Mega
    fans.sendCommands(sR5, sR6);
    
    // -------------------------------------------------------------------------
    // 5. Работа EEV контроллера (без изменений)
    // -------------------------------------------------------------------------
    if (is_comp1 && SET_ON) {
        // Заполняем структуру SensorData
        sensors.evaporator_out = tempSensors.getTemperature(TemperatureSensors::T2_EVAP_OUT);
        sensors.refrigerant_out = tempSensors.getTemperature(TemperatureSensors::T4_FREON_LOW);
        sensors.condenser_temp = tempSensors.getTemperature(TemperatureSensors::T8_CONDENSER);
        sensors.supply_air = tempSensors.getTemperature(TemperatureSensors::T6_SUPPLY);
        sensors.outdoor_temp = tempSensors.getTemperature(TemperatureSensors::T0_OUTDOOR);
        sensors.compressor_rpm = compressor.getCurrentSpeed();
        sensors.compressor_running = compressor.isRunning();
        sensors.system_enabled = SET_ON;
        sensors.mode = modeHP;
        sensors.defrost_mode = Flag_OttaikaON;
        sensors.target_temp = T_goal;
        sensors.ventilation_percent = fans.getAverageSpeed();
        
        // Обновляем EEV контроллер
        eev_controller.update(sensors, eev_control);
        
        // Применяем коррекцию
        if (eev_control.eev_correction != 0) {
            sendERV(eev_control.eev_correction);
            currentERV += eev_control.eev_correction;
        }
    }
    
    // -------------------------------------------------------------------------
    // 6. MQTT публикация
    // -------------------------------------------------------------------------
    static unsigned long last_mqtt = 0;
    if (millis() - last_mqtt > 5000) { // Каждые 5 секунд
        last_mqtt = millis();
        
        if (mqttClient.connected()) {
            String base = String(mqttConfig.base_topic);
            
            // Публикация температур
            publishTemperatures();
            
            // Публикация компрессора
            publishCompressor();
            
            // Публикация вентиляторов
            fans.publishToMQTT(mqttConfig.base_topic, 
                [](const char* topic, const char* payload) {
                    mqttClient.publish(topic, payload);
                }
            );
            
            // Публикация защит
            safety.publishToMQTT(mqttConfig.base_topic);
        }
    }
    
    // -------------------------------------------------------------------------
    // 7. Периодическая статистика (раз в минуту)
    // -------------------------------------------------------------------------
    static unsigned long last_stats = 0;
    if (millis() - last_stats > 60000) {
        last_stats = millis();
        
        Serial.println("\n╔═══════════════════════════════════════╗");
        Serial.println("║        СТАТИСТИКА СИСТЕМЫ             ║");
        Serial.println("╚═══════════════════════════════════════╝\n");
        
        tempSensors.printAllSensors();
        compressor.printStatistics();
        fans.printStatistics();
        safety.printStatistics();
    }
}

// ============================================================================
// ВСПОМОГАТЕЛЬНЫЕ ФУНКЦИИ
// ============================================================================

void publishTemperatures() {
    String base = String(mqttConfig.base_topic) + "temperatures/";
    
    // ❌ СТАРЫЙ КОД:
    /*
    mqttClient.publish((base + "outdoor").c_str(), String(st0).c_str());
    mqttClient.publish((base + "supply").c_str(), String(st6).c_str());
    // ... для всех температур
    */
    
    // ✅ НОВЫЙ КОД:
    struct TempMapping {
        int sensor_index;
        const char* name;
    };
    
    TempMapping mappings[] = {
        {TemperatureSensors::T0_OUTDOOR, "outdoor"},
        {TemperatureSensors::T2_EVAP_OUT, "evaporator_out"},
        {TemperatureSensors::T3_EVAP_IN, "evaporator_in"},
        {TemperatureSensors::T4_FREON_LOW, "freon_low"},
        {TemperatureSensors::T5_AFTER_RECOVERY, "after_recovery"},
        {TemperatureSensors::T6_SUPPLY, "supply"},
        {TemperatureSensors::T7_EXHAUST, "exhaust"},
        {TemperatureSensors::T8_CONDENSER, "condenser"}
    };
    
    for (auto& m : mappings) {
        if (tempSensors.isValid(m.sensor_index)) {
            float temp = tempSensors.getTemperature(m.sensor_index);
            String topic = base + m.name;
            mqttClient.publish(topic.c_str(), String(temp, 1).c_str());
        }
    }
}

void publishCompressor() {
    String base = String(mqttConfig.base_topic) + "compressor/";
    
    mqttClient.publish((base + "speed").c_str(), 
                      String(compressor.getCurrentSpeed()).c_str());
    mqttClient.publish((base + "target_speed").c_str(), 
                      String(compressor.getTargetSpeed()).c_str());
    mqttClient.publish((base + "state").c_str(), 
                      compressor.isRunning() ? "ON" : "OFF");
    mqttClient.publish((base + "load_percent").c_str(), 
                      String(compressor.getLoadPercent()).c_str());
    mqttClient.publish((base + "runtime_hours").c_str(), 
                      String(compressor.getRuntimeSeconds() / 3600.0f, 1).c_str());
}

void emergencyShutdown() {
    Serial.println("🚨🚨🚨 АВАРИЙНОЕ ОТКЛЮЧЕНИЕ ВСЕХ СИСТЕМ 🚨🚨🚨");
    
    compressor.emergencyStop();
    fans.enable(false, false);
    
    // Остановка всех реле
    sR1 = sR2 = sR3 = sR4 = sR5 = sR6 = sR7 = sR8 = 0;
    sR9 = sR10 = sR11 = sR12 = sR13 = sR14 = 0;
    sendRelaySet();
    
    SET_ON = false;
}

// ============================================================================
// ПРЕИМУЩЕСТВА НОВОГО КОДА
// ============================================================================

/*
✅ ПРЕИМУЩЕСТВА:

1. ЧИТАЕМОСТЬ:
   - Вместо st0, st1, st2... → tempSensors.getTemperature(T0_OUTDOOR)
   - Вместо HZ1, currentHz1... → compressor.setTarget(), compressor.getCurrentSpeed()
   
2. БЕЗОПАСНОСТЬ:
   - Автоматическая проверка диапазонов
   - Детекция обрывов датчиков
   - Защита от устаревших данных
   
3. НАДЕЖНОСТЬ:
   - Плавное изменение оборотов компрессора
   - Защита от слишком частых изменений
   - Автоматическая балансировка вентиляторов
   
4. МОНИТОРИНГ:
   - Встроенная статистика
   - Счетчики срабатываний
   - История наработки
   
5. РАСШИРЯЕМОСТЬ:
   - Легко добавить новые датчики
   - Легко добавить новые защиты
   - Легко изменить логику
   
6. ПОДДЕРЖКА:
   - Меньше глобальных переменных
   - Инкапсуляция данных
   - Четкие интерфейсы
*/

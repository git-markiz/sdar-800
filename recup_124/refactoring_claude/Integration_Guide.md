# 🔄 Правки классов ESP32 с учетом кода Mega + Климат-контроллер

## 📋 Содержание
1. [Что нужно изменить в классах ESP32](#что-нужно-изменить)
2. [Климат-контроллер верхнего уровня](#климат-контроллер)
3. [Интеграция всех компонентов](#интеграция)
4. [Примеры использования](#примеры)

---

## 🔧 Что нужно изменить в классах ESP32

### 1. ❌ УДАЛИТЬ: Arduino_Mega_Controller.ino
**Причина:** Ваш код Mega ЛУЧШЕ моего!

**Ваши преимущества:**
- ✅ 12 отдельных OneWire (надежнее чем общая шина)
- ✅ GyverStepper для ЭРВ (отличная библиотека)
- ✅ Полная реализация Modbus RTU для компрессора
- ✅ Чтение расхода воды (Serial2)
- ✅ Чтение мощности (Serial2)
- ✅ Плавное изменение через deltaTime

**Что оставить:** Ваши файлы mega_231.ino + var.ino (с минимальными патчами)

---

### 2. ✅ ИСПРАВИТЬ: FanController.h

**Проблема:**
Мой класс отправляет команды на Mega в формате `analogOUT;s1;s2;s3;s4`
Но ваша Mega ожидает ШИМ значения 0-255, а не проценты 0-100!

**Исправление:**
```cpp
// FanController.h - метод sendCommands()

// ❌ БЫЛО (неправильно):
void sendCommands(bool relay_supply_on, bool relay_exhaust_on) {
    uint8_t s1 = relay_supply_on ? (255 * supply_speed / 100) : 0;
    uint8_t s2 = relay_exhaust_on ? (255 * exhaust_speed / 100) : 0;
    
    String cmd = "analogOUT;";
    cmd += String(s1) + ";";
    cmd += String(s2) + ";";
    cmd += "0;0;";
    Serial2.println(cmd);
}

// ✅ СТАЛО (правильно с учетом кода Mega):
void sendCommands() {
    // Mega ожидает analogOUT;PWM1;PWM2;PWM3;PWM4
    // PWM1 (pin 2) - вытяжка (AnalogOutputPIN1)
    // PWM2 (pin 4) - приток (AnalogOutputPIN2)
    // PWM3 (pin 6) - резерв
    // PWM4 (pin 8) - ЦО догрев
    
    uint8_t pwm_exhaust = map(exhaust_speed, 0, 100, 0, 255);
    uint8_t pwm_supply = map(supply_speed, 0, 100, 0, 255);
    
    String cmd = "analogOUT;";
    cmd += String(pwm_exhaust) + ";";  // PWM1 - вытяжка
    cmd += String(pwm_supply) + ";";   // PWM2 - приток
    cmd += "0;";                        // PWM3 - резерв
    cmd += "0;";                        // PWM4 - ЦО догрев
    
    Serial2.println(cmd);
}
```

---

### 3. ✅ ИСПРАВИТЬ: CompressorController.h

**Проблема:**
Мой класс не учитывает переменную скорость разгона/торможения `com1_speed`

**Исправление:**
```cpp
// CompressorController.h

class CompressorController {
private:
    int acceleration_speed;  // ✅ ДОБАВИТЬ скорость изменения Гц/сек
    
public:
    CompressorController(int min, int max, int accel_speed = 5) 
        : min_hz(min), max_hz(max), acceleration_speed(accel_speed) {
        // ...
    }
    
    // ✅ ДОБАВИТЬ метод установки скорости
    void setAccelerationSpeed(int speed) {
        acceleration_speed = constrain(speed, 1, 20);
    }
    
    // ✅ ИСПРАВИТЬ отправку команды
    void sendCommand() {
        // Mega ожидает: COMP1;Hz;Speed
        String cmd = "COMP1;";
        cmd += String(current_hz) + ";";
        cmd += String(acceleration_speed) + ";";  // ✅ Отправляем скорость
        
        Serial2.println(cmd);
    }
};
```

---

### 4. ✅ ДОБАВИТЬ: Чтение данных от Mega

**Проблема:**
Классы ESP32 не обрабатывают данные от Mega (расход воды, мощность)

**Решение - новый класс:**
```cpp
// MegaDataReceiver.h
class MegaDataReceiver {
private:
    // Данные от Mega
    float temperatures[12];
    int analog_inputs[4];
    bool digital_inputs[6];
    
    // Компрессор
    int current_hz;
    float temp_driver;
    float current_driver;
    float temp_module;
    int set_hz;
    
    // Дополнительные датчики
    float flow_rate;        // ✅ Расход воды (л/мин)
    int power_consumption;  // ✅ Мощность (Вт)
    
    int mega_start_flag;
    int mega_heap;
    
public:
    void processIncomingData(String data_str) {
        data_str.trim();
        data_str.replace("\n", "");
        
        int str_len = data_str.length() + 1;
        char char_array[str_len];
        data_str.toCharArray(char_array, str_len);
        
        GParser data(char_array, ';');
        int amount = data.split();
        
        if (data.equals(0, "TempData")) {
            // Обновляем температуры
            for (int i = 0; i < 12; i++) {
                temperatures[i] = data.getFloat(i + 1);
            }
        }
        else if (data.equals(0, "AnalogData")) {
            analog_inputs[0] = data.getInt(1); // PL
            analog_inputs[1] = data.getInt(2); // PH
            analog_inputs[2] = data.getInt(3);
            analog_inputs[3] = data.getInt(4);
            mega_start_flag = data.getInt(5);
            mega_heap = data.getInt(6);
        }
        else if (data.equals(0, "DigitalData")) {
            for (int i = 0; i < 6; i++) {
                digital_inputs[i] = data.getInt(i + 1);
            }
        }
        else if (data.equals(0, "CompressorsData")) {
            current_hz = data.getInt(1);
            // Компрессор 2 не используется
            temp_driver = data.getFloat(3);
            current_driver = data.getFloat(4);
            temp_module = data.getFloat(5);
            set_hz = data.getInt(6);
            flow_rate = data.getFloat(7);           // ✅ Расход
            power_consumption = data.getInt(8);     // ✅ Мощность
        }
    }
    
    // Геттеры
    float getTemperature(int index) { 
        return (index >= 0 && index < 12) ? temperatures[index] : -999.0f; 
    }
    
    int getCurrentHz() { return current_hz; }
    float getFlowRate() { return flow_rate; }
    int getPowerConsumption() { return power_consumption; }
    int getMegaHeap() { return mega_heap; }
    bool isMegaRestarted() { return mega_start_flag == 1; }
};
```

---

## 🌡️ Климат-контроллер верхнего уровня

### Философия дизайна

**Проблема текущего подхода:**
```cpp
// ❌ Разрозненная логика
if (humidity_inside > 60) {
    fan_pr = 80;  // Увеличиваем вентиляцию
}

if (st6 < T_goal) {
    HZ1 = 60;  // Включаем нагрев
}

if (co2_ppm > 800) {
    fan_pr = 90;  // А что с влажностью? Конфликт!
}
```

**Решение - ClimateController:**
```cpp
// ✅ Централизованное принятие решений
ClimateController climate;

// Собираем все данные
ClimateData data;
data.temp_inside = tempSensors.getTemperature(T6_SUPPLY);
data.humidity_inside = 55.0;
data.co2_ppm = 750.0;
// ...

climate.updateSensorData(data);

// Получаем комплексное решение
ClimateDecision decision = climate.makeDecision();

// Применяем решение
compressor.setTarget(decision.target_compressor_hz);
fans.setTargetSpeed(decision.target_airflow_percent);
```

### Режимы работы

#### 1. COMFORT (Комфорт) - по умолчанию
```
Температура:  22°C ± 0.5°C
Влажность:    40-60%
CO2:          < 800 ppm
Воздухообмен: 30-80%
Шум:          до 70%
```

#### 2. ECO (Эко)
```
Температура:  20°C (зима), 25°C (лето) ± 1°C
Влажность:    35-65%
CO2:          < 1000 ppm
Воздухообмен: 25-60%
Компрессор:   макс 60 Гц
Приоритет:    ЭНЕРГИЯ
```

#### 3. SLEEP (Сон)
```
Температура:  20°C ± 1°C
Влажность:    40-60%
CO2:          < 900 ppm
Воздухообмен: 25-40% (ТИХО!)
Шум:          макс 30%
Приоритет:    ТИШИНА
```

#### 4. BOOST (Буст)
```
Температура:  22°C ± 0.5°C
Влажность:    40-60%
CO2:          < 600 ppm
Воздухообмен: 60-100%
Без ограничений
```

### Приоритизация конфликтов

**Пример конфликта:**
- CO2 высокий (нужна вентиляция ↑)
- Влажность низкая (наружный воздух сухой, вентиляция ↓)
- Температура низкая (нужен нагрев)

**Решение ClimateController:**
```cpp
// Весовые коэффициенты (режим COMFORT):
weights = {
    temperature: 1.0,  // Температура важнее всего
    humidity: 0.8,
    co2: 0.7,
    voc: 0.5,
    energy: 0.3
};

// Взвешенная оценка:
total_score = 
    temp_error * 1.0 +
    humidity_error * 0.8 +
    co2_error * 0.7;

// Результат:
if (temp_error > threshold) {
    // Сначала нагреваем до комфортной температуры
    decision.enable_heating = true;
    decision.target_compressor_hz = 60;
    
    // Потом балансируем влажность и CO2
    if (co2_error > critical) {
        decision.target_airflow_percent = 50; // Компромисс
    } else {
        decision.target_airflow_percent = 30; // Минимум
    }
}
```

---

## 🔗 Интеграция всех компонентов

### Архитектура системы

```
┌─────────────────────────────────────────────────────────┐
│                  ClimateController                      │
│              (Верхний уровень - стратегия)              │
│                                                         │
│  Входы: temp, humidity, CO2, VOC, энергия              │
│  Выходы: target_airflow, target_hz, enable_heating     │
└──────────────────┬──────────────────────────────────────┘
                   │
        ┌──────────┴──────────┬──────────────────┐
        ↓                     ↓                  ↓
┌───────────────┐   ┌──────────────────┐   ┌──────────────┐
│TemperatureSensors│   │CompressorController│   │FanController │
│                 │   │                  │   │              │
│ (Датчики)       │   │ (Компрессор)     │   │ (Вентиляторы)│
└────────┬────────┘   └────────┬─────────┘   └──────┬───────┘
         │                     │                     │
         │            ┌────────┴─────────────────────┘
         │            │
         ↓            ↓
┌────────────────────────────────────────────────────────┐
│              RelayController + MegaReceiver            │
│                  (Исполнительный уровень)              │
└─────────────────────┬──────────────────────────────────┘
                      ↓
              ┌───────────────┐
              │  Arduino Mega │
              │               │
              │ • Датчики     │
              │ • Реле        │
              │ • ШИМ         │
              │ • Modbus      │
              └───────────────┘
```

### Главный файл интеграции

```cpp
// recup_124.ino (фрагмент с интеграцией)

#include "TemperatureSensors.h"
#include "CompressorController.h"
#include "FanController.h"
#include "SafetySystem.h"
#include "RelayController.h"
#include "MQTTManager.h"
#include "DataLogger.h"
#include "MegaDataReceiver.h"
#include "ClimateController.h"  // ✅ НОВЫЙ

// Глобальные объекты
TemperatureSensors tempSensors;
CompressorController compressor(20, 90, 5);
FanController fans;
SafetySystem safety;
RelayController relays;
MQTTManager mqtt(mqttClient);
DataLogger logger;
MegaDataReceiver megaData;      // ✅ НОВЫЙ
ClimateController climate;      // ✅ НОВЫЙ

// Датчики из Home Assistant (через MQTT)
float co2_ppm = 400.0;
float voc_index = 100.0;
float pm25 = 10.0;

void setup() {
    Serial.begin(115200);
    Serial2.begin(115200);  // Связь с Mega
    
    // Инициализация всех систем
    tempSensors.enableSensor(TemperatureSensors::T0_OUTDOOR, true);
    // ... все датчики
    
    compressor.enable(true);
    compressor.setAccelerationSpeed(5);  // ✅ Устанавливаем скорость
    
    fans.setTargetSpeed(45);
    fans.setAutoBalance(true);
    
    relays.setSendCommandCallback([](String cmd) {
        Serial2.println(cmd);
    });
    
    mqtt.begin();
    logger.begin();
    
    // ✅ Установка режима климат-контроллера
    climate.setMode(CLIMATE_COMFORT);
    
    setupSafetySystem();
    
    Serial.println("✅ Система инициализирована");
}

void loop() {
    // 1. Обработка данных от Mega
    handleMegaData();
    
    // 2. Обновление данных в датчиках
    updateSensorData();
    
    // 3. Проверка защит
    safety.runAllChecks();
    
    // 4. КЛИМАТ-КОНТРОЛЛЕР - главное решение! ✅
    climateControl();
    
    // 5. Обновление исполнительных устройств
    compressor.update();
    fans.sendCommands();
    relays.update();
    
    // 6. MQTT и логирование
    mqtt.update();
    logger.update();
    
    // 7. Периодическая статистика
    static unsigned long last_stats = 0;
    if (millis() - last_stats > 60000) {
        last_stats = millis();
        climate.printStatistics();
    }
}

void handleMegaData() {
    while (Serial2.available()) {
        char inChar = (char)Serial2.read();
        
        static String inputString = "";
        inputString += inChar;
        
        if (inChar == '\n') {
            megaData.processIncomingData(inputString);
            inputString = "";
        }
        
        // Защита от переполнения
        if (inputString.length() > 300) {
            inputString = "";
        }
    }
}

void updateSensorData() {
    // Обновляем температуры из Mega
    for (int i = 0; i < 12; i++) {
        float temp = megaData.getTemperature(i);
        tempSensors.updateTemperature(i, temp);
    }
    
    // Обновляем данные компрессора
    int current_hz = megaData.getCurrentHz();
    compressor.updateCurrentSpeed(current_hz);  // Синхронизация
}

void climateControl() {
    // ✅ Собираем все данные для климат-контроллера
    ClimateData data;
    
    // Температуры
    data.temp_inside = tempSensors.getTemperature(TemperatureSensors::T6_SUPPLY);
    data.temp_outside = tempSensors.getTemperature(TemperatureSensors::T0_OUTDOOR);
    data.temp_target = T_goal;
    data.temp_valid = tempSensors.isValid(TemperatureSensors::T6_SUPPLY);
    
    // Влажность (из MQTT)
    data.humidity_inside = humidity_inside;
    data.humidity_outside = humidity_outside;
    data.humidity_target_min = humidity_target_min;
    data.humidity_target_max = humidity_target_max;
    data.humidity_valid = humidity_data_valid;
    
    // Качество воздуха (из MQTT)
    data.co2_ppm = co2_ppm;
    data.co2_target_max = 800.0;
    data.co2_valid = (co2_ppm > 0 && co2_ppm < 5000);
    
    data.voc_index = voc_index;
    data.voc_valid = (voc_index > 0);
    
    // Состояние системы
    data.airflow_current = fans.calculateRealAirflow();
    data.compressor_hz = compressor.getCurrentSpeed();
    data.heating_active = (modeHP == 1);
    data.cooling_active = (modeHP == 2);
    data.defrost_active = Flag_OttaikaON;
    
    // Обновляем климат-контроллер
    climate.updateSensorData(data);
    
    // ✅ Получаем решение
    ClimateDecision decision = climate.makeDecision();
    
    // ✅ Применяем решение
    
    // Компрессор
    if (decision.enable_heating || decision.enable_cooling) {
        compressor.setTarget(decision.target_compressor_hz);
        SET_ON = true;
        modeHP = decision.enable_heating ? 1 : 2;
    } else {
        compressor.setTarget(0);
    }
    
    // Вентиляторы
    fans.setTargetSpeed(decision.target_airflow_percent);
    
    // Защитные ограничения (переопределяют климат-контроллер)
    fans.applyProtectionLimits(
        tempSensors.getTemperature(TemperatureSensors::T2_EVAP_OUT),
        data.temp_outside,
        Flag_OttaikaON
    );
    
    // Логирование решения
    if (decision.urgency > 0.5f) {
        logger.warning("Климат-контроллер: " + decision.reason);
    } else {
        logger.debug("Климат-контроллер: " + decision.reason);
    }
}
```

---

## 📊 Примеры работы

### Пример 1: Холодно + Высокий CO2

**Входные данные:**
```
Температура внутри: 19°C (цель 22°C)
CO2: 950 ppm (цель < 800 ppm)
Влажность: 50% (норма)
```

**Решение ClimateController (режим COMFORT):**
```
Приоритет: Температура (вес 1.0) > CO2 (вес 0.7)

Действие: heating
Компрессор: 65 Гц
Воздухообмен: 40% (компромисс)
Причина: "Температура 19.0°C < 22.0°C, CO2 выше нормы"
```

**Альтернатива в режиме BOOST:**
```
Действие: heating + ventilation
Компрессор: 70 Гц
Воздухообмен: 80% (приоритет - качество воздуха)
Причина: "Режим BOOST - максимальная вентиляция"
```

### Пример 2: Жарко + Низкая влажность

**Входные данные:**
```
Температура внутри: 25°C (цель 22°C)
Температура снаружи: 18°C
Влажность внутри: 30% (цель 40-60%)
Влажность снаружи: 55%
```

**Решение ClimateController:**
```
Действие: free_cooling + humidification
Компрессор: 0 Гц (не нужен!)
Воздухообмен: 70% (используем прохладный влажный воздух)
Причина: "Free cooling (наружка 18.0°C), увлажнение"

Экономия энергии: 100% (компрессор выключен)
```

### Пример 3: Режим сна

**Входные данные:**
```
Время: 23:00
Режим: SLEEP
Температура: 22°C (норма)
CO2: 750 ppm (норма)
Вентиляторы: работают на 60%
```

**Решение ClimateController:**
```
Действие: maintain (quiet mode)
Компрессор: 0 Гц (выключен)
Воздухообмен: 30% (ограничено шумом!)
Причина: "Поддержание комфорта (ограничено шумом)"

Приоритет: ТИШИНА
```

---

## 🎯 Преимущества нового подхода

### Было (разрозненная логика):
```cpp
// ❌ Множество if-ов в разных местах
if (humidity_inside > 60) fan_pr = 80;
if (co2_ppm > 800) fan_pr = 90;  // Конфликт!
if (st6 < T_goal) HZ1 = 60;
```

### Стало (централизованное управление):
```cpp
// ✅ Одна точка принятия решений
ClimateDecision decision = climate.makeDecision();

// Решение учитывает ВСЕ факторы:
// - температуру, влажность, CO2, VOC
// - режим работы (comfort/eco/sleep)
// - приоритеты
// - энергоэффективность
// - ограничения по шуму
```

### Преимущества:

1. **Нет конфликтов** - одно решение учитывает все факторы
2. **Приоритеты** - система знает что важнее
3. **Режимы** - легко переключаться (comfort/eco/sleep/boost)
4. **Прогнозирование** - использует историю данных
5. **Адаптация** - веса можно настраивать
6. **Отладка** - видно причину каждого решения
7. **Расширяемость** - легко добавить новые датчики

---

## 📋 Чек-лист интеграции

### Для ESP32:
- [ ] Исправить FanController.sendCommands() (формат analogOUT)
- [ ] Добавить CompressorController.setAccelerationSpeed()
- [ ] Создать MegaDataReceiver для обработки данных от Mega
- [ ] Интегрировать ClimateController
- [ ] Подключить датчики CO2/VOC через MQTT
- [ ] Настроить режимы климат-контроллера
- [ ] Протестировать в режиме COMFORT

### Для Arduino Mega:
- [ ] Добавить watchdog (3 строки)
- [ ] Добавить защиту UART (4 строки)
- [ ] Перезалить прошивку
- [ ] Проверить связь с ESP32

---

## 🚀 Быстрый старт

### 1. Минимальные правки (сейчас)
```cpp
// Только исправить совместимость с Mega
1. FanController.h - sendCommands()
2. CompressorController.h - добавить acceleration_speed
3. Создать MegaDataReceiver.h
```

### 2. Добавить климат-контроллер (опционально)
```cpp
// После того как основное работает
1. Добавить ClimateController.h
2. Интегрировать в loop()
3. Подключить датчики CO2
```

### 3. Настроить режимы (по желанию)
```cpp
// Тонкая настройка под ваши предпочтения
1. Изменить уставки режимов
2. Настроить веса приоритетов
3. Добавить пользовательские режимы
```

---

## 💡 Итоги

1. **Код Mega менять НЕ нужно** - он отличный!
2. **ESP32 классы** - нужны небольшие правки совместимости
3. **ClimateController** - это то, что вам нужно для комплексного управления!
4. **Интеграция** - постепенная, без рисков

Хотите, чтобы я создал готовые патчи для классов ESP32?

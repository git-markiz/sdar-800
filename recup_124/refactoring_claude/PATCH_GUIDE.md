# 🔧 Готовые патчи для интеграции с Arduino Mega

## 📦 Созданные файлы

### ✅ 1. FanController_PATCHED.h
**Что исправлено:**
- Метод `sendCommands()` теперь отправляет правильный формат для Mega
- Формат: `analogOUT;PWM1;PWM2;PWM3;PWM4`
- PWM1 (0-255) = Вытяжка
- PWM2 (0-255) = Приток
- Конвертация процентов (0-100%) в PWM (0-255)

### ✅ 2. CompressorController_PATCHED.h
**Что добавлено:**
- Переменная `acceleration_speed` (скорость изменения Гц/сек)
- Метод `setAccelerationSpeed(int speed)`
- Метод `updateCurrentSpeed(int actual_hz)` - синхронизация с реальными оборотами
- Исправлен `sendCommand()` - отправляет скорость на Mega

### ✅ 3. MegaDataReceiver.h (НОВЫЙ КЛАСС)
**Функционал:**
- Прием и парсинг всех данных от Mega
- Обработка 4 типов пакетов: TempData, AnalogData, DigitalData, CompressorsData
- Валидация температур
- Расчет давлений из аналоговых входов
- Чтение расхода воды и мощности
- Детектирование перезапуска Mega
- Статистика связи
- MQTT публикация

---

## 🚀 Как применить патчи

### Вариант 1: Замена файлов (рекомендуется)

```bash
# В папке проекта:
1. Переименуйте старые файлы
   FanController.h → FanController_OLD.h
   CompressorController.h → CompressorController_OLD.h

2. Скопируйте новые файлы
   FanController_PATCHED.h → FanController.h
   CompressorController_PATCHED.h → CompressorController.h
   MegaDataReceiver.h → MegaDataReceiver.h (новый)

3. Добавьте в main файл
   #include "MegaDataReceiver.h"
```

### Вариант 2: Ручное редактирование

Если хотите сами внести правки, вот что нужно изменить:

#### A) FanController.h - метод sendCommands()

**Найдите:**
```cpp
void sendCommands(bool relay_supply_on, bool relay_exhaust_on) {
    // старый код
}
```

**Замените на:**
```cpp
void sendCommands() {
    // Конвертируем проценты (0-100) в PWM (0-255)
    uint8_t pwm_exhaust = map(exhaust_speed, 0, 100, 0, 255);
    uint8_t pwm_supply = map(supply_speed, 0, 100, 0, 255);
    
    // Формируем команду для Mega
    String cmd = "analogOUT;";
    cmd += String(pwm_exhaust) + ";";  // PWM1 - Вытяжка
    cmd += String(pwm_supply) + ";";   // PWM2 - Приток
    cmd += "0;";                        // PWM3 - Резерв
    cmd += "0;";                        // PWM4 - ЦО догрев
    
    Serial2.println(cmd);
}
```

#### B) CompressorController.h

**В private секции добавьте:**
```cpp
int acceleration_speed;   // Скорость изменения (Гц/сек)
```

**В конструкторе добавьте параметр:**
```cpp
CompressorController(int min, int max, int accel_speed = 5, int comm_speed = 9600) 
    : min_hz(min), max_hz(max), acceleration_speed(accel_speed), communication_speed(comm_speed) {
    // ... остальной код
}
```

**Добавьте методы:**
```cpp
void setAccelerationSpeed(int speed) {
    acceleration_speed = constrain(speed, 1, 20);
}

void updateCurrentSpeed(int actual_hz) {
    if (actual_hz >= 0 && actual_hz <= max_hz) {
        current_hz = actual_hz;
    }
}
```

**Исправьте sendCommand():**
```cpp
void sendCommand() {
    String cmd = "COMP1;";
    cmd += String(current_hz) + ";";
    cmd += String(acceleration_speed) + ";";  // ← Добавить эту строку
    Serial2.println(cmd);
}
```

---

## 🔌 Интеграция в основной код

### Шаг 1: Добавление включений

```cpp
// recup_124.ino (в начало файла)

#include "TemperatureSensors.h"
#include "CompressorController.h"
#include "FanController.h"
#include "SafetySystem.h"
#include "RelayController.h"
#include "MQTTManager.h"
#include "DataLogger.h"
#include "MegaDataReceiver.h"    // ← НОВЫЙ
#include "ClimateController.h"   // ← НОВЫЙ (опционально)
```

### Шаг 2: Создание объектов

```cpp
// Глобальные объекты
TemperatureSensors tempSensors;
CompressorController compressor(20, 90, 5);  // ← 5 = скорость изменения
FanController fans;
SafetySystem safety;
RelayController relays;
MQTTManager mqtt(mqttClient);
DataLogger logger;
MegaDataReceiver megaData;      // ← НОВЫЙ
ClimateController climate;      // ← НОВЫЙ (опционально)
```

### Шаг 3: Инициализация в setup()

```cpp
void setup() {
    Serial.begin(115200);
    Serial2.begin(115200);  // ← Связь с Mega
    
    // ... другая инициализация ...
    
    // ✅ Установка скорости разгона компрессора
    compressor.setAccelerationSpeed(5);  // 5 Гц/сек (по умолчанию из Mega)
    
    // ✅ Включение вентиляторов
    fans.enable(true, true);
    fans.setTargetSpeed(45);
    
    // ... остальное ...
}
```

### Шаг 4: Обработка данных от Mega в loop()

```cpp
void loop() {
    // ===== 1. ПРИЕМ ДАННЫХ ОТ MEGA =====
    handleMegaData();
    
    // ===== 2. СИНХРОНИЗАЦИЯ ДАТЧИКОВ =====
    syncSensorData();
    
    // ===== 3. ПРОВЕРКА ЗАЩИТ =====
    safety.runAllChecks();
    
    // ===== 4. КЛИМАТ-КОНТРОЛЛЕР (опционально) =====
    // climateControl();
    
    // ===== 5. ОБНОВЛЕНИЕ ИСПОЛНИТЕЛЬНЫХ УСТРОЙСТВ =====
    compressor.update();
    fans.sendCommands();  // ← Теперь без параметров!
    relays.update();
    
    // ===== 6. MQTT И ЛОГИРОВАНИЕ =====
    mqtt.update();
    logger.update();
    
    // ===== 7. СТАТИСТИКА =====
    static unsigned long last_stats = 0;
    if (millis() - last_stats > 60000) {
        last_stats = millis();
        megaData.printStatistics();
    }
}
```

### Шаг 5: Функция обработки данных от Mega

```cpp
// ✅ НОВАЯ ФУНКЦИЯ - обработка UART от Mega
void handleMegaData() {
    static String inputString = "";
    
    while (Serial2.available()) {
        char inChar = (char)Serial2.read();
        
        // Защита от переполнения
        if (inputString.length() >= 300) {
            inputString = "";
            Serial.println("⚠️ UART2 buffer overflow!");
        }
        
        inputString += inChar;
        
        if (inChar == '\n') {
            // Обрабатываем полученный пакет
            megaData.processIncomingData(inputString);
            inputString = "";
        }
    }
}
```

### Шаг 6: Синхронизация данных

```cpp
// ✅ НОВАЯ ФУНКЦИЯ - синхронизация датчиков с данными от Mega
void syncSensorData() {
    // Обновляем температуры из Mega в TemperatureSensors
    for (int i = 0; i < 12; i++) {
        float temp = megaData.getTemperature(i);
        tempSensors.updateTemperature(i, temp);
    }
    
    // Синхронизируем текущие обороты компрессора
    int actual_hz = megaData.getCurrentHz();
    compressor.updateCurrentSpeed(actual_hz);
    
    // Обновляем глобальные переменные для совместимости со старым кодом
    st0 = megaData.getTemperature(0);
    st2 = megaData.getTemperature(2);
    st3 = megaData.getTemperature(3);
    st4 = megaData.getTemperature(4);
    st6 = megaData.getTemperature(6);
    st8 = megaData.getTemperature(8);
    // ... и т.д.
    
    currentHz1 = actual_hz;
}
```

---

## 📊 Примеры использования

### Пример 1: Управление вентиляторами

```cpp
// ❌ СТАРЫЙ КОД:
fan_pr = 60;
fan_v = 55;
sendAnalogOUT();

// ✅ НОВЫЙ КОД:
fans.setTargetSpeed(60);
fans.setBalance(5);  // приток на 5% больше
fans.sendCommands();
```

### Пример 2: Управление компрессором

```cpp
// ❌ СТАРЫЙ КОД:
HZ1 = 70;
String cmd = "COMP1;" + String(HZ1) + ";9600;";
Serial2.println(cmd);

// ✅ НОВЫЙ КОД:
compressor.setTarget(70);
compressor.update();  // Плавно дойдет до 70 Гц
// Команда отправится автоматически с правильной скоростью
```

### Пример 3: Чтение данных от Mega

```cpp
// ❌ СТАРЫЙ КОД:
// Обработка в serialEvent3(), сложный парсинг

// ✅ НОВЫЙ КОД:
handleMegaData();  // В loop()

// Получение данных:
float outdoor_temp = megaData.getTemperature(0);
int current_hz = megaData.getCurrentHz();
float flow = megaData.getFlowRate();
int power = megaData.getPowerConsumption();
int heap = megaData.getMegaHeap();

// Проверка связи:
if (!megaData.isConnected()) {
    Serial.println("⚠️ Потеряна связь с Mega!");
}
```

### Пример 4: Статистика

```cpp
// Каждую минуту выводим статистику
if (millis() - last_stats > 60000) {
    megaData.printStatistics();
    compressor.printStatistics();
    fans.printStatistics();
}
```

---

## 🔍 Диагностика проблем

### Проблема 1: Вентиляторы не работают

**Проверьте:**
```cpp
// 1. Включены ли вентиляторы?
fans.enable(true, true);

// 2. Установлена ли скорость?
fans.setTargetSpeed(50);

// 3. Отправляется ли команда?
fans.sendCommands();  // Должно быть в loop()

// 4. Проверка в Serial Monitor
// Должно быть: "analogOUT;127;127;0;0;" (50% = 127 PWM)
```

### Проблема 2: Компрессор не набирает обороты

**Проверьте:**
```cpp
// 1. Установлена ли скорость разгона?
compressor.setAccelerationSpeed(5);  // По умолчанию из Mega

// 2. Вызывается ли update()?
compressor.update();  // Должно быть в loop()

// 3. Синхронизация с Mega
int target = compressor.getTargetSpeed();
int actual = megaData.getCurrentHz();
Serial.println("Target: " + String(target) + ", Actual: " + String(actual));
```

### Проблема 3: Нет данных от Mega

**Проверьте:**
```cpp
// 1. Вызывается ли handleMegaData()?
handleMegaData();  // Должно быть в loop()

// 2. Проверка подключения
if (megaData.isConnected()) {
    Serial.println("Mega: OK");
} else {
    Serial.println("Mega: LOST (" + 
                  String(megaData.getTimeSinceLastPacket() / 1000.0f) + " сек)");
}

// 3. Статистика пакетов
megaData.printStatistics();
// Смотрите на: parse_errors, total_packets_received
```

---

## ✅ Чек-лист применения патчей

### Подготовка:
- [ ] Создана резервная копия проекта
- [ ] Скачаны все файлы патчей
- [ ] Arduino IDE / PlatformIO готова

### Применение патчей:
- [ ] FanController_PATCHED.h скопирован и переименован
- [ ] CompressorController_PATCHED.h скопирован и переименован
- [ ] MegaDataReceiver.h добавлен в проект
- [ ] Проект компилируется без ошибок

### Интеграция в код:
- [ ] Добавлен #include "MegaDataReceiver.h"
- [ ] Создан объект MegaDataReceiver megaData;
- [ ] Добавлена функция handleMegaData()
- [ ] Добавлена функция syncSensorData()
- [ ] handleMegaData() вызывается в loop()
- [ ] syncSensorData() вызывается в loop()

### Обновление команд:
- [ ] fans.sendCommands() вызывается БЕЗ параметров
- [ ] compressor.setAccelerationSpeed(5) вызван в setup()
- [ ] compressor.update() вызывается в loop()

### Тестирование:
- [ ] Прошивка залита на ESP32
- [ ] Mega отправляет данные (проверить Serial Monitor)
- [ ] Вентиляторы управляются
- [ ] Компрессор управляется
- [ ] Температуры читаются
- [ ] Нет ошибок в Serial Monitor

---

## 📈 Ожидаемый результат

### Было (проблемы):
❌ Неправильный формат команд для Mega
❌ Нет синхронизации оборотов компрессора
❌ Нет централизованной обработки данных от Mega
❌ Нет проверки связи с Mega
❌ Нет статистики пакетов

### Стало (решение):
✅ Правильные команды для Mega (analogOUT с PWM 0-255)
✅ Компрессор с переменной скоростью разгона
✅ MegaDataReceiver - централизованная обработка
✅ Детектирование потери связи
✅ Полная статистика (пакеты, ошибки, heap)
✅ Чтение расхода воды и мощности
✅ Детектирование перезапуска Mega

---

## 🎯 Следующие шаги

После применения патчей:

1. **Базовое тестирование** (обязательно)
   - Проверить связь ESP32 ↔ Mega
   - Проверить управление вентиляторами
   - Проверить управление компрессором

2. **Добавить ClimateController** (рекомендуется)
   - Интегрировать климат-контроллер
   - Подключить датчики CO2 через MQTT
   - Настроить режимы работы

3. **Оптимизация** (опционально)
   - Настроить приоритеты климат-контроллера
   - Добавить пользовательские режимы
   - Настроить MQTT дашборд в Home Assistant

---

## 💡 Полезные команды для отладки

```cpp
// В setup() или loop():

// Проверка MegaDataReceiver
megaData.printStatistics();
megaData.printTemperatures();

// Проверка компрессора
compressor.printStatistics();
Serial.println("Target: " + String(compressor.getTargetSpeed()));
Serial.println("Actual: " + String(megaData.getCurrentHz()));

// Проверка вентиляторов
fans.printStatistics();

// Проверка связи
if (!megaData.isConnected()) {
    Serial.println("❌ Mega не отвечает!");
}
```

---

Готово! Все патчи созданы и готовы к использованию. Есть вопросы по применению?

# 📋 План миграции на классовую архитектуру

## 🎯 Цель
Постепенный рефакторинг существующего кода с минимальным риском поломки работающей системы.

---

## 📦 Созданные классы

### 1. **TemperatureSensors.h**
- Управление всеми 12 датчиками температуры
- Автоматическая проверка диапазонов
- Детекция обрывов и выбросов
- Проверка актуальности данных

### 2. **CompressorController.h**
- Управление инверторным компрессором
- Плавное изменение оборотов
- Защита от частых переключений
- Статистика работы

### 3. **FanController.h**
- Управление приточным и вытяжным вентиляторами
- Автоматическая балансировка
- Защитные ограничения скорости
- Расчет реального воздухообмена

### 4. **SafetySystem.h**
- Универсальная система защит с приоритетами
- Автоматический сброс защит
- Статистика срабатываний
- MQTT интеграция

---

## 🔄 Этапы миграции

### Этап 1: Подготовка (1-2 часа)

#### 1.1. Создание резервной копии
```bash
# Сохраните текущий рабочий код!
cp -r current_project/ backup_before_refactoring/
```

#### 1.2. Добавление файлов классов
1. Скопируйте все `.h` файлы в папку проекта
2. Убедитесь, что они в той же папке, что и `recup_124.ino`

#### 1.3. Проверка компиляции
```cpp
// В начале recup_124.ino добавьте:
#include "TemperatureSensors.h"
#include "CompressorController.h"
#include "FanController.h"
#include "SafetySystem.h"

// Проверьте, что проект компилируется
```

---

### Этап 2: Миграция датчиков температуры (2-3 часа)

#### 2.1. Создание объекта
```cpp
// В глобальной области (после всех include)
TemperatureSensors tempSensors;
```

#### 2.2. Инициализация в setup()
```cpp
void setup() {
    // ... существующий код ...
    
    // Настройка датчиков (вместо isT0 = 1, isT2 = 1...)
    tempSensors.enableSensor(TemperatureSensors::T0_OUTDOOR, isT0);
    tempSensors.enableSensor(TemperatureSensors::T2_EVAP_OUT, isT2);
    tempSensors.enableSensor(TemperatureSensors::T3_EVAP_IN, isT3);
    tempSensors.enableSensor(TemperatureSensors::T4_FREON_LOW, isT4);
    tempSensors.enableSensor(TemperatureSensors::T5_AFTER_RECOVERY, isT5);
    tempSensors.enableSensor(TemperatureSensors::T6_SUPPLY, isT6);
    tempSensors.enableSensor(TemperatureSensors::T7_EXHAUST, isT7);
    tempSensors.enableSensor(TemperatureSensors::T8_CONDENSER, isT8);
    tempSensors.enableSensor(TemperatureSensors::T9_RESERVED, isT9);
    tempSensors.enableSensor(TemperatureSensors::T10_RESERVED, isT10);
    tempSensors.enableSensor(TemperatureSensors::T11_RESERVED, isT11);
}
```

#### 2.3. Замена обработки UART
```cpp
// В функции handleUart2(), в блоке "TempData":

// СТАРОЕ (закомментировать, не удалять!):
/*
st0 = data.getFloat(1);
st1 = data.getFloat(2);
st2 = data.getFloat(3);
// ... и т.д.
*/

// НОВОЕ:
for (int i = 0; i < 12; i++) {
    float temp = data.getFloat(i + 1);
    tempSensors.updateTemperature(i, temp);
}

// Проверка ошибок
if (tempSensors.hasErrors()) {
    errorCode = tempSensors.getErrorReport();
    Serial.println(errorCode);
}
```

#### 2.4. Создание функций-оберток (для совместимости)
```cpp
// Добавьте эти функции для плавной миграции
float getT0() { return tempSensors.getTemperature(TemperatureSensors::T0_OUTDOOR); }
float getT2() { return tempSensors.getTemperature(TemperatureSensors::T2_EVAP_OUT); }
float getT3() { return tempSensors.getTemperature(TemperatureSensors::T3_EVAP_IN); }
float getT4() { return tempSensors.getTemperature(TemperatureSensors::T4_FREON_LOW); }
float getT5() { return tempSensors.getTemperature(TemperatureSensors::T5_AFTER_RECOVERY); }
float getT6() { return tempSensors.getTemperature(TemperatureSensors::T6_SUPPLY); }
float getT7() { return tempSensors.getTemperature(TemperatureSensors::T7_EXHAUST); }
float getT8() { return tempSensors.getTemperature(TemperatureSensors::T8_CONDENSER); }

// Теперь можно постепенно заменять st0 → getT0() в коде
```

#### 2.5. Тестирование
- [ ] Проверьте чтение всех датчиков
- [ ] Проверьте детекцию обрывов
- [ ] Проверьте работу системы в нормальном режиме
- [ ] Проверьте MQTT публикацию температур

---

### Этап 3: Миграция компрессора (2-3 часа)

#### 3.1. Создание объекта
```cpp
// В глобальной области
CompressorController compressor(F1_min, F1_max, com_speed);
```

#### 3.2. Инициализация в setup()
```cpp
void setup() {
    // ... существующий код ...
    
    compressor.enable(is_comp1);
    compressor.setLimits(F1_min, F1_max);
    compressor.setSmoothMode(true, 5); // Плавное изменение
}
```

#### 3.3. Замена управления компрессором
```cpp
// В основном коде, где устанавливаете HZ1:

// СТАРОЕ (закомментировать):
/*
HZ1 = 50;
sendComp1(HZ1);
*/

// НОВОЕ:
compressor.setTarget(50);

// И в loop() добавьте:
compressor.update(); // Плавное достижение цели
```

#### 3.4. Замена аварийной остановки
```cpp
// СТАРОЕ:
/*
HZ1 = 0;
sendComp1(0);
*/

// НОВОЕ:
compressor.emergencyStop();
```

#### 3.5. Создание функций-оберток
```cpp
// Для совместимости со старым кодом:
int getCurrentHz1() { return compressor.getCurrentSpeed(); }
void setHz1(int hz) { compressor.setTarget(hz); }
```

#### 3.6. Тестирование
- [ ] Проверьте запуск компрессора
- [ ] Проверьте плавное изменение оборотов
- [ ] Проверьте остановку
- [ ] Проверьте аварийную остановку
- [ ] Проверьте ограничения min/max

---

### Этап 4: Миграция вентиляторов (1-2 часа)

#### 4.1. Создание объекта
```cpp
FanController fans;
```

#### 4.2. Инициализация
```cpp
void setup() {
    fans.setTargetSpeed(50); // Начальная скорость
    fans.setAutoBalance(true);
}
```

#### 4.3. Замена управления
```cpp
// В loop(), там где обновляете fan_pr и fan_v:

// СТАРОЕ:
/*
fan_pr = 50;
fan_v = 50;
sendAnalogOUT();
*/

// НОВОЕ:
fans.setTargetSpeed(50);
fans.applyProtectionLimits(getT2(), getT0(), Flag_OttaikaON);
fans.updateSpeeds();
fans.sendCommands(sR5, sR6);
```

#### 4.4. Функции-обертки
```cpp
int getFanPr() { return fans.getSupplySpeed(); }
int getFanV() { return fans.getExhaustSpeed(); }
void setFanPr(int speed) { fans.setTargetSpeed(speed); }
```

#### 4.5. Тестирование
- [ ] Проверьте работу вентиляторов
- [ ] Проверьте балансировку
- [ ] Проверьте защиты (замерзание, низкая температура)
- [ ] Проверьте MQTT управление

---

### Этап 5: Миграция системы защит (3-4 часа)

#### 5.1. Создание объекта
```cpp
SafetySystem safety;
```

#### 5.2. Регистрация защит в setup()
```cpp
void setup() {
    // ... существующий код ...
    
    setupSafetySystem(); // Новая функция
}

void setupSafetySystem() {
    // Установка колбэков
    safety.setEmergencyCallback([]() {
        emergencyShutdown();
    });
    
    safety.setCriticalCallback([]() {
        STOP_OnFault();
    });
    
    // Регистрация всех защит (см. Example_Integration.ino)
    // ...
}
```

#### 5.3. Замена проверок защит
```cpp
// В loop(), ВМЕСТО большого блока if-ов:

// СТАРОЕ (закомментировать):
/*
if (millis() - previousMillis1 >= 100) {
    previousMillis1 = millis();
    
    if (st2 < T2_min && isT2) {
        flagZashita1 = 1;
        // ...
    }
    // ... десятки проверок
}
*/

// НОВОЕ:
safety.runAllChecks(); // Все проверки в одной строке!
```

#### 5.4. Тестирование
- [ ] Проверьте срабатывание каждой защиты
- [ ] Проверьте автосброс
- [ ] Проверьте аварийную остановку
- [ ] Проверьте MQTT уведомления
- [ ] Проверьте статистику

---

### Этап 6: Очистка кода (2-3 часа)

#### 6.1. Удаление дублирующихся переменных
```cpp
// После полной миграции можно удалить:
// float st0, st1, st2... (заменены на tempSensors)
// int currentHz1, HZ1... (заменены на compressor)
// int fan_pr, fan_v... (заменены на fans)
// bool flagZashita1, flagZashita2... (заменены на safety)
```

#### 6.2. Удаление функций-оберток
```cpp
// Удалите getT0(), getT2() и т.д.
// Замените все вызовы на tempSensors.getTemperature()
```

#### 6.3. Обновление MQTT публикации
```cpp
void sendMQTTData() {
    // Используйте встроенные методы классов
    
    // Температуры
    publishTemperatures(); // См. Example_Integration.ino
    
    // Компрессор
    publishCompressor();
    
    // Вентиляторы
    fans.publishToMQTT(mqttConfig.base_topic, 
        [](const char* topic, const char* payload) {
            mqttClient.publish(topic, payload);
        }
    );
    
    // Защиты
    safety.publishToMQTT(mqttConfig.base_topic);
}
```

---

## ✅ Контрольный список миграции

### Перед началом
- [ ] Создана резервная копия проекта
- [ ] Все файлы классов скопированы
- [ ] Проект компилируется с новыми include

### Датчики температуры
- [ ] TemperatureSensors инициализирован
- [ ] Обработка UART обновлена
- [ ] Проверка ошибок работает
- [ ] MQTT публикация обновлена
- [ ] Тестирование пройдено

### Компрессор
- [ ] CompressorController инициализирован
- [ ] Управление оборотами работает
- [ ] Плавное изменение работает
- [ ] Аварийная остановка работает
- [ ] Статистика доступна

### Вентиляторы
- [ ] FanController инициализирован
- [ ] Управление скоростью работает
- [ ] Балансировка работает
- [ ] Защиты применяются
- [ ] MQTT публикация работает

### Система защит
- [ ] SafetySystem инициализирована
- [ ] Все защиты зарегистрированы
- [ ] Колбэки установлены
- [ ] Проверки работают
- [ ] Автосброс работает
- [ ] MQTT уведомления работают

### Финальная проверка
- [ ] Система запускается
- [ ] Компрессор управляется корректно
- [ ] Вентиляторы работают
- [ ] Защиты срабатывают
- [ ] Оттайка работает
- [ ] MQTT работает
- [ ] Нет утечек памяти
- [ ] Производительность в норме

---

## 🔧 Отладка проблем

### Проблема: Проект не компилируется
**Решение:**
1. Проверьте, что все `.h` файлы в папке проекта
2. Убедитесь в правильности `#include`
3. Проверьте версию Arduino IDE / PlatformIO

### Проблема: Датчики показывают -999
**Решение:**
1. Проверьте `enableSensor()` в setup
2. Проверьте обновление в handleUart2
3. Добавьте отладку: `tempSensors.printAllSensors()`

### Проблема: Компрессор не запускается
**Решение:**
1. Проверьте `compressor.enable(true)`
2. Проверьте лимиты min/max
3. Проверьте вызов `compressor.update()` в loop
4. Добавьте отладку: `compressor.printStatistics()`

### Проблема: Защиты не срабатывают
**Решение:**
1. Проверьте вызов `safety.runAllChecks()` в loop
2. Проверьте регистрацию защит в setup
3. Проверьте логику функций проверки
4. Добавьте отладку: `safety.printStatistics()`

---

## 📊 Ожидаемые результаты

### Производительность
- **Время цикла loop:** не изменится (< 100 мс)
- **Память:** +5-10 KB (из-за классов)
- **Стабильность:** повысится

### Код
- **Строк кода:** уменьшится на ~30%
- **Глобальных переменных:** уменьшится на ~70%
- **Читаемость:** значительно повысится

### Функциональность
- **Новые возможности:**
  - Автоматическая валидация данных
  - Детальная статистика
  - Улучшенные защиты
  - Легкое расширение

---

## 🎓 Советы

1. **Не торопитесь** - мигрируйте по одному классу за раз
2. **Тестируйте часто** - после каждого этапа проверяйте работу системы
3. **Сохраняйте старый код** - закомментируйте, не удаляйте сразу
4. **Используйте Serial** - добавьте отладочные сообщения
5. **Делайте коммиты** - сохраняйте прогресс в git

---

## 📞 Поддержка

Если возникнут проблемы:
1. Проверьте этот документ
2. Посмотрите Example_Integration.ino
3. Добавьте отладочные print'ы
4. Используйте статистические функции классов

Удачи с миграцией! 🚀

// CompressorController.h
// Класс для управления инверторным компрессором
#ifndef COMPRESSOR_CONTROLLER_H
#define COMPRESSOR_CONTROLLER_H

#include <Arduino.h>

class CompressorController {
private:
    int current_hz;           // Текущие обороты
    int target_hz;            // Целевые обороты
    int min_hz;               // Минимальные обороты
    int max_hz;               // Максимальные обороты
    int communication_speed;  // Скорость связи с драйвером
    
    bool is_running;
    bool is_enabled;
    
    unsigned long last_change_time;
    unsigned long start_time;
    unsigned long total_runtime;
    
    static const unsigned long MIN_CHANGE_INTERVAL_MS = 5000;  // 5 секунд между изменениями
    static const unsigned long STARTUP_DELAY_MS = 10000;        // 10 секунд на разгон при старте
    static const int MAX_STEP_PER_CHANGE = 10;                  // Максимальное изменение за раз
    
    int start_count;
    int emergency_stop_count;
    
    // Для плавного разгона/торможения
    bool smooth_mode;
    int smooth_step;
    
public:
    // Конструктор
    CompressorController(int min, int max, int comm_speed = 9600) 
        : min_hz(min), max_hz(max), communication_speed(comm_speed) {
        current_hz = 0;
        target_hz = 0;
        is_running = false;
        is_enabled = false;
        last_change_time = 0;
        start_time = 0;
        total_runtime = 0;
        start_count = 0;
        emergency_stop_count = 0;
        smooth_mode = true;
        smooth_step = 5; // По умолчанию 5 Гц за шаг
    }
    
    // Включение компрессора
    void enable(bool enabled) {
        is_enabled = enabled;
        
        if (!enabled && is_running) {
            stop();
        }
    }
    
    // Установка целевых оборотов
    void setTarget(int hz) {
        if (!is_enabled) {
            Serial.println("⚠️ Компрессор отключен, невозможно установить обороты");
            return;
        }
        
        target_hz = constrain(hz, min_hz, max_hz);
        
        // Если это первый запуск
        if (!is_running && target_hz > 0) {
            start();
        }
    }
    
    // Прямая установка оборотов (без плавного изменения)
    void setDirect(int hz) {
        if (!is_enabled) return;
        
        current_hz = constrain(hz, 0, max_hz);
        target_hz = current_hz;
        sendCommand();
    }
    
    // Плавное изменение оборотов (вызывается в loop)
    void update() {
        if (!is_enabled || !is_running) {
            return;
        }
        
        // Проверка минимального интервала между изменениями
        if ((millis() - last_change_time) < MIN_CHANGE_INTERVAL_MS) {
            return;
        }
        
        // Если текущие обороты равны целевым - ничего не делаем
        if (current_hz == target_hz) {
            return;
        }
        
        // Вычисляем изменение
        int diff = target_hz - current_hz;
        int step;
        
        if (smooth_mode) {
            // Плавное изменение
            step = constrain(diff, -smooth_step, smooth_step);
        } else {
            // Быстрое изменение
            step = constrain(diff, -MAX_STEP_PER_CHANGE, MAX_STEP_PER_CHANGE);
        }
        
        current_hz += step;
        last_change_time = millis();
        
        sendCommand();
        
        Serial.println("🔧 Компрессор: " + String(current_hz) + " Гц (цель: " + 
                      String(target_hz) + " Гц)");
    }
    
    // Запуск компрессора
    void start() {
        if (!is_enabled) {
            Serial.println("❌ Компрессор отключен в конфигурации");
            return;
        }
        
        if (is_running) {
            Serial.println("⚠️ Компрессор уже работает");
            return;
        }
        
        is_running = true;
        start_time = millis();
        start_count++;
        
        // Начинаем с минимальных оборотов
        current_hz = min_hz;
        if (target_hz < min_hz) {
            target_hz = min_hz;
        }
        
        sendCommand();
        
        Serial.println("✅ Компрессор ЗАПУЩЕН (старт #" + String(start_count) + ")");
    }
    
    // Остановка компрессора
    void stop() {
        if (!is_running) {
            return;
        }
        
        // Плавная остановка через целевые обороты
        target_hz = 0;
        
        // Ждем пока дойдет до нуля
        while (current_hz > 0 && (millis() - last_change_time) >= 1000) {
            current_hz = max(0, current_hz - smooth_step);
            last_change_time = millis();
            sendCommand();
            delay(1000);
        }
        
        current_hz = 0;
        is_running = false;
        
        // Обновляем общее время работы
        if (start_time > 0) {
            total_runtime += (millis() - start_time);
        }
        
        sendCommand();
        
        Serial.println("⏹️ Компрессор ОСТАНОВЛЕН");
    }
    
    // Аварийная остановка (немедленная)
    void emergencyStop() {
        current_hz = 0;
        target_hz = 0;
        is_running = false;
        emergency_stop_count++;
        
        sendCommand();
        
        Serial.println("🚨 АВАРИЙНАЯ ОСТАНОВКА КОМПРЕССОРА (#" + 
                      String(emergency_stop_count) + ")");
    }
    
    // Отправка команды на Arduino
    void sendCommand() {
        String cmd = "COMP1;";
        cmd += String(current_hz) + ";";
        cmd += String(communication_speed) + ";";
        Serial2.println(cmd);
    }
    
    // Проверка, можно ли изменить обороты
    bool canChange() {
        return (millis() - last_change_time) >= MIN_CHANGE_INTERVAL_MS;
    }
    
    // Проверка, прошло ли время разгона после старта
    bool isWarmedUp() {
        if (!is_running) return false;
        return (millis() - start_time) >= STARTUP_DELAY_MS;
    }
    
    // Геттеры
    int getCurrentSpeed() const { return current_hz; }
    int getTargetSpeed() const { return target_hz; }
    int getMinSpeed() const { return min_hz; }
    int getMaxSpeed() const { return max_hz; }
    bool isRunning() const { return is_running; }
    bool isEnabled() const { return is_enabled; }
    unsigned long getRuntimeSeconds() const { 
        unsigned long runtime = total_runtime;
        if (is_running && start_time > 0) {
            runtime += (millis() - start_time);
        }
        return runtime / 1000;
    }
    int getStartCount() const { return start_count; }
    int getEmergencyStopCount() const { return emergency_stop_count; }
    
    // Установка лимитов
    void setLimits(int min, int max) {
        min_hz = min;
        max_hz = max;
        
        // Корректируем текущие значения если они вышли за новые пределы
        if (current_hz > max_hz) current_hz = max_hz;
        if (current_hz < min_hz && current_hz > 0) current_hz = min_hz;
        if (target_hz > max_hz) target_hz = max_hz;
        if (target_hz < min_hz && target_hz > 0) target_hz = min_hz;
    }
    
    // Установка режима плавного изменения
    void setSmoothMode(bool enabled, int step = 5) {
        smooth_mode = enabled;
        if (step > 0) {
            smooth_step = step;
        }
    }
    
    // Получение процента загрузки
    int getLoadPercent() const {
        if (max_hz <= min_hz) return 0;
        return (current_hz - min_hz) * 100 / (max_hz - min_hz);
    }
    
    // Статистика
    void printStatistics() {
        Serial.println("=== Статистика компрессора ===");
        Serial.println("  Текущие обороты: " + String(current_hz) + " Гц");
        Serial.println("  Целевые обороты: " + String(target_hz) + " Гц");
        Serial.println("  Диапазон: " + String(min_hz) + "..." + String(max_hz) + " Гц");
        Serial.println("  Загрузка: " + String(getLoadPercent()) + "%");
        Serial.println("  Работает: " + String(is_running ? "Да" : "Нет"));
        Serial.println("  Запусков: " + String(start_count));
        Serial.println("  Аварийных остановок: " + String(emergency_stop_count));
        Serial.println("  Общее время работы: " + String(getRuntimeSeconds() / 3600) + " ч");
    }
};

#endif // COMPRESSOR_CONTROLLER_H

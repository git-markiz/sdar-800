// FanController.h
// Класс для управления приточным и вытяжным вентиляторами
#ifndef FAN_CONTROLLER_H
#define FAN_CONTROLLER_H

#include <Arduino.h>

class FanController {
private:
    int supply_speed;       // Скорость приточного вентилятора (0-100%)
    int exhaust_speed;      // Скорость вытяжного вентилятора (0-100%)
    int target_speed;       // Целевая скорость (для обоих)
    int balance_diff;       // Разница для балансировки (приток - вытяжка)
    
    bool supply_enabled;    // Приточный включен
    bool exhaust_enabled;   // Вытяжной включен
    bool auto_balance;      // Автоматическая балансировка
    
    // Ограничения
    static const int MIN_SAFE_SPEED = 20;   // Минимальная безопасная скорость
    static const int MAX_SPEED = 100;       // Максимальная скорость
    static const int MIN_FREEZE_PROTECT = 40; // Минимум при угрозе замерзания
    
    // Статистика
    unsigned long total_runtime_supply;
    unsigned long total_runtime_exhaust;
    unsigned long last_update;
    
public:
    // Конструктор
    FanController() {
        supply_speed = 0;
        exhaust_speed = 0;
        target_speed = 50;
        balance_diff = 0;
        supply_enabled = false;
        exhaust_enabled = false;
        auto_balance = true;
        total_runtime_supply = 0;
        total_runtime_exhaust = 0;
        last_update = 0;
    }
    
    // Установка целевой скорости (0-100%)
    void setTargetSpeed(int speed) {
        target_speed = constrain(speed, 0, MAX_SPEED);
        updateSpeeds();
    }
    
    // Установка ручной балансировки (разница между притоком и вытяжкой)
    void setBalance(int diff) {
        balance_diff = constrain(diff, -30, 30);
        auto_balance = false;
        updateSpeeds();
    }
    
    // Включение автобалансировки
    void setAutoBalance(bool enabled) {
        auto_balance = enabled;
        if (enabled) {
            balance_diff = calculateAutoBalance();
        }
        updateSpeeds();
    }
    
    // Включение/выключение вентиляторов
    void enable(bool supply, bool exhaust) {
        supply_enabled = supply;
        exhaust_enabled = exhaust;
        
        if (!supply) supply_speed = 0;
        if (!exhaust) exhaust_speed = 0;
        
        updateSpeeds();
    }
    
    // Расчет автоматической балансировки
    int calculateAutoBalance() {
        // Пока простая логика - можно улучшить с учетом датчиков давления
        // Возвращаем 0 (сбалансировано)
        return 0;
    }
    
    // Применение лимитов на основе условий системы
    void applyProtectionLimits(float evaporator_temp, float outdoor_temp, bool defrost_active) {
        int min_speed = MIN_SAFE_SPEED;
        
        // Защита от замерзания испарителя
        if (evaporator_temp < 5.0f && evaporator_temp > -50.0f) {
            min_speed = max(min_speed, MIN_FREEZE_PROTECT);
            Serial.println("🛡️ Защита от замерзания: мин. скорость " + String(min_speed) + "%");
        }
        
        // При очень низких наружных температурах
        if (outdoor_temp < -10.0f && outdoor_temp > -50.0f) {
            min_speed = max(min_speed, 30);
            Serial.println("🛡️ Низкая наружная температура: мин. скорость " + String(min_speed) + "%");
        }
        
        // При оттайке - минимальные обороты
        if (defrost_active) {
            min_speed = max(min_speed, 30);
            target_speed = min(target_speed, 40); // Ограничиваем максимум при оттайке
            Serial.println("🔥 Режим оттайки: скорость " + String(min_speed) + "-40%");
        }
        
        // Применяем минимальную скорость
        if (supply_enabled && supply_speed > 0 && supply_speed < min_speed) {
            supply_speed = min_speed;
        }
        if (exhaust_enabled && exhaust_speed > 0 && exhaust_speed < min_speed) {
            exhaust_speed = min_speed;
        }
        
        updateSpeeds();
    }
    
    // Обновление скоростей с учетом балансировки
    void updateSpeeds() {
        if (auto_balance) {
            balance_diff = calculateAutoBalance();
        }
        
        // Вычисляем скорости с учетом балансировки
        int calculated_supply = target_speed + balance_diff;
        int calculated_exhaust = target_speed - balance_diff;
        
        // Применяем ограничения
        if (supply_enabled) {
            supply_speed = constrain(calculated_supply, MIN_SAFE_SPEED, MAX_SPEED);
        } else {
            supply_speed = 0;
        }
        
        if (exhaust_enabled) {
            exhaust_speed = constrain(calculated_exhaust, MIN_SAFE_SPEED, MAX_SPEED);
        } else {
            exhaust_speed = 0;
        }
        
        // Обновляем статистику
        if (last_update > 0) {
            unsigned long dt = millis() - last_update;
            if (supply_speed > 0) total_runtime_supply += dt;
            if (exhaust_speed > 0) total_runtime_exhaust += dt;
        }
        last_update = millis();
    }
    
    // Отправка команд на Arduino (вызывается из основного кода)
    void sendCommands(bool relay_supply_on, bool relay_exhaust_on) {
        // Формируем команду analogOUT
        uint8_t s1 = relay_supply_on ? (255 * supply_speed / 100) : 0;
        uint8_t s2 = relay_exhaust_on ? (255 * exhaust_speed / 100) : 0;
        
        String cmd = "analogOUT;";
        cmd += String(s1) + ";";  // Вытяжка (sR5)
        cmd += String(s2) + ";";  // Приток (sR6)
        cmd += "0;0;";  // Остальные каналы
        
        Serial2.println(cmd);
    }
    
    // Расчет реального воздухообмена (м³/ч)
    float calculateRealAirflow(float base_capacity = 800.0f) {
        // Средняя скорость вентиляторов
        float avg_speed = (supply_speed + exhaust_speed) / 2.0f;
        
        // Базовый расход при средней скорости
        float base_flow = base_capacity * (avg_speed / 100.0f);
        
        // Коррекция на дисбаланс (чем больше разница, тем меньше эффективность)
        float pressure_factor = 1.0f - (abs(supply_speed - exhaust_speed) / 200.0f);
        pressure_factor = constrain(pressure_factor, 0.5f, 1.0f);
        
        return base_flow * pressure_factor;
    }
    
    // Плавное изменение скорости (для мягких переходов)
    void smoothTransition(int new_target, int step = 5, unsigned long delay_ms = 100) {
        int old_target = target_speed;
        
        if (new_target > old_target) {
            // Увеличение
            for (int speed = old_target; speed <= new_target; speed += step) {
                setTargetSpeed(speed);
                delay(delay_ms);
            }
        } else {
            // Уменьшение
            for (int speed = old_target; speed >= new_target; speed -= step) {
                setTargetSpeed(speed);
                delay(delay_ms);
            }
        }
        
        setTargetSpeed(new_target); // Финальная установка точного значения
    }
    
    // Геттеры
    int getSupplySpeed() const { return supply_speed; }
    int getExhaustSpeed() const { return exhaust_speed; }
    int getTargetSpeed() const { return target_speed; }
    int getBalanceDiff() const { return balance_diff; }
    bool isSupplyEnabled() const { return supply_enabled; }
    bool isExhaustEnabled() const { return exhaust_enabled; }
    bool isAutoBalance() const { return auto_balance; }
    
    // Получение средней скорости
    int getAverageSpeed() const {
        if (!supply_enabled && !exhaust_enabled) return 0;
        if (!supply_enabled) return exhaust_speed;
        if (!exhaust_enabled) return supply_speed;
        return (supply_speed + exhaust_speed) / 2;
    }
    
    // Получение времени работы (часы)
    float getSupplyRuntimeHours() const {
        return total_runtime_supply / 3600000.0f;
    }
    
    float getExhaustRuntimeHours() const {
        return total_runtime_exhaust / 3600000.0f;
    }
    
    // Проверка сбалансированности
    bool isBalanced(int tolerance = 5) const {
        return abs(supply_speed - exhaust_speed) <= tolerance;
    }
    
    // Статистика
    void printStatistics() {
        Serial.println("=== Статистика вентиляторов ===");
        Serial.println("  Приточный: " + String(supply_speed) + "% (" + 
                      String(supply_enabled ? "вкл" : "выкл") + ")");
        Serial.println("  Вытяжной: " + String(exhaust_speed) + "% (" + 
                      String(exhaust_enabled ? "вкл" : "выкл") + ")");
        Serial.println("  Целевая скорость: " + String(target_speed) + "%");
        Serial.println("  Балансировка: " + String(balance_diff) + "% (" + 
                      String(auto_balance ? "авто" : "ручная") + ")");
        Serial.println("  Сбалансировано: " + String(isBalanced() ? "Да" : "Нет"));
        Serial.println("  Воздухообмен: " + String(calculateRealAirflow(), 0) + " м³/ч");
        Serial.println("  Наработка приток: " + String(getSupplyRuntimeHours(), 1) + " ч");
        Serial.println("  Наработка вытяжка: " + String(getExhaustRuntimeHours(), 1) + " ч");
    }
    
    // MQTT публикация данных
    void publishToMQTT(const char* base_topic, void (*publish_func)(const char*, const char*)) {
        String base = String(base_topic) + "fans/";
        
        publish_func((base + "supply/speed").c_str(), String(supply_speed).c_str());
        publish_func((base + "exhaust/speed").c_str(), String(exhaust_speed).c_str());
        publish_func((base + "supply/state").c_str(), supply_enabled ? "ON" : "OFF");
        publish_func((base + "exhaust/state").c_str(), exhaust_enabled ? "ON" : "OFF");
        publish_func((base + "target_speed").c_str(), String(target_speed).c_str());
        publish_func((base + "balance_diff").c_str(), String(balance_diff).c_str());
        publish_func((base + "auto_balance").c_str(), auto_balance ? "ON" : "OFF");
        publish_func((base + "airflow").c_str(), String(calculateRealAirflow(), 1).c_str());
        publish_func((base + "balanced").c_str(), isBalanced() ? "YES" : "NO");
    }
};

#endif // FAN_CONTROLLER_H

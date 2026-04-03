// FanController_PATCHED.h
// Исправленная версия с правильным форматом команд для Arduino Mega
// ИЗМЕНЕНИЯ: метод sendCommands() - теперь совместим с форматом Mega
#ifndef FAN_CONTROLLER_PATCHED_H
#define FAN_CONTROLLER_PATCHED_H

#include <Arduino.h>

class FanController {
private:
    int supply_speed;
    int exhaust_speed;
    int target_speed;
    int balance_diff;
    bool supply_enabled;
    bool exhaust_enabled;
    bool auto_balance;
    
    static const int MIN_SAFE_SPEED = 20;
    static const int MAX_SPEED = 100;
    static const int MIN_FREEZE_PROTECT = 40;
    
    unsigned long total_runtime_supply;
    unsigned long total_runtime_exhaust;
    unsigned long last_update;
    
public:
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
    
    void setTargetSpeed(int speed) {
        target_speed = constrain(speed, 0, MAX_SPEED);
        updateSpeeds();
    }
    
    void setBalance(int diff) {
        balance_diff = constrain(diff, -30, 30);
        auto_balance = false;
        updateSpeeds();
    }
    
    void setAutoBalance(bool enabled) {
        auto_balance = enabled;
        if (enabled) {
            balance_diff = calculateAutoBalance();
        }
        updateSpeeds();
    }
    
    void enable(bool supply, bool exhaust) {
        supply_enabled = supply;
        exhaust_enabled = exhaust;
        
        if (!supply) supply_speed = 0;
        if (!exhaust) exhaust_speed = 0;
        
        updateSpeeds();
    }
    
    int calculateAutoBalance() {
        return 0;
    }
    
    void applyProtectionLimits(float evaporator_temp, float outdoor_temp, bool defrost_active) {
        int min_speed = MIN_SAFE_SPEED;
        
        if (evaporator_temp < 5.0f && evaporator_temp > -50.0f) {
            min_speed = max(min_speed, MIN_FREEZE_PROTECT);
        }
        
        if (outdoor_temp < -10.0f && outdoor_temp > -50.0f) {
            min_speed = max(min_speed, 30);
        }
        
        if (defrost_active) {
            min_speed = max(min_speed, 30);
            target_speed = min(target_speed, 40);
        }
        
        if (supply_enabled && supply_speed > 0 && supply_speed < min_speed) {
            supply_speed = min_speed;
        }
        if (exhaust_enabled && exhaust_speed > 0 && exhaust_speed < min_speed) {
            exhaust_speed = min_speed;
        }
        
        updateSpeeds();
    }
    
    void updateSpeeds() {
        if (auto_balance) {
            balance_diff = calculateAutoBalance();
        }
        
        int calculated_supply = target_speed + balance_diff;
        int calculated_exhaust = target_speed - balance_diff;
        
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
        
        if (last_update > 0) {
            unsigned long dt = millis() - last_update;
            if (supply_speed > 0) total_runtime_supply += dt;
            if (exhaust_speed > 0) total_runtime_exhaust += dt;
        }
        last_update = millis();
    }
    
    // ✅ ИСПРАВЛЕНО - правильный формат для Mega
    // Mega ожидает: analogOUT;PWM1;PWM2;PWM3;PWM4
    // PWM1 (pin 2) = Вытяжка, PWM2 (pin 4) = Приток
    void sendCommands() {
        uint8_t pwm_exhaust = map(exhaust_speed, 0, 100, 0, 255);
        uint8_t pwm_supply = map(supply_speed, 0, 100, 0, 255);
        
        String cmd = "analogOUT;";
        cmd += String(pwm_exhaust) + ";";
        cmd += String(pwm_supply) + ";";
        cmd += "0;0;";
        
        Serial2.println(cmd);
    }
    
    float calculateRealAirflow(float base_capacity = 800.0f) {
        float avg_speed = (supply_speed + exhaust_speed) / 2.0f;
        float base_flow = base_capacity * (avg_speed / 100.0f);
        float pressure_factor = 1.0f - (abs(supply_speed - exhaust_speed) / 200.0f);
        pressure_factor = constrain(pressure_factor, 0.5f, 1.0f);
        return base_flow * pressure_factor;
    }
    
    int getSupplySpeed() const { return supply_speed; }
    int getExhaustSpeed() const { return exhaust_speed; }
    int getTargetSpeed() const { return target_speed; }
    int getBalanceDiff() const { return balance_diff; }
    bool isSupplyEnabled() const { return supply_enabled; }
    bool isExhaustEnabled() const { return exhaust_enabled; }
    bool isAutoBalance() const { return auto_balance; }
    
    int getAverageSpeed() const {
        if (!supply_enabled && !exhaust_enabled) return 0;
        if (!supply_enabled) return exhaust_speed;
        if (!exhaust_enabled) return supply_speed;
        return (supply_speed + exhaust_speed) / 2;
    }
    
    float getSupplyRuntimeHours() const {
        return total_runtime_supply / 3600000.0f;
    }
    
    float getExhaustRuntimeHours() const {
        return total_runtime_exhaust / 3600000.0f;
    }
    
    bool isBalanced(int tolerance = 5) const {
        return abs(supply_speed - exhaust_speed) <= tolerance;
    }
    
    void printStatistics() {
        Serial.println("=== Статистика вентиляторов ===");
        Serial.println("  Приточный: " + String(supply_speed) + "%");
        Serial.println("  Вытяжной: " + String(exhaust_speed) + "%");
        Serial.println("  Воздухообмен: " + String(calculateRealAirflow(), 0) + " м³/ч");
    }
    
    void publishToMQTT(const char* base_topic, void (*publish_func)(const char*, const char*)) {
        String base = String(base_topic) + "fans/";
        publish_func((base + "supply/speed").c_str(), String(supply_speed).c_str());
        publish_func((base + "exhaust/speed").c_str(), String(exhaust_speed).c_str());
        publish_func((base + "airflow").c_str(), String(calculateRealAirflow(), 1).c_str());
    }
};

#endif

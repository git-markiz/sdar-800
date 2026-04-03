// SafetySystem.h
// Система защит с приоритетами и статистикой
#ifndef SAFETY_SYSTEM_H
#define SAFETY_SYSTEM_H

#include <Arduino.h>
#include <functional>

// Уровни критичности защит
enum SafetyLevel {
    SAFETY_INFO,       // Информация (только логирование)
    SAFETY_WARNING,    // Предупреждение (коррекция параметров)
    SAFETY_CRITICAL,   // Критично (остановка компрессора)
    SAFETY_EMERGENCY   // Аварийное (полная остановка системы)
};

// Структура одной проверки защиты
struct SafetyCheck {
    String name;                                // Название защиты
    SafetyLevel level;                          // Уровень критичности
    std::function<bool(String&)> check_func;    // Функция проверки
    std::function<void()> action_func;          // Функция действия
    bool triggered;                             // Сработала ли защита
    unsigned long first_trigger_time;           // Время первого срабатывания
    unsigned long last_trigger_time;            // Время последнего срабатывания
    int trigger_count;                          // Количество срабатываний
    bool auto_reset;                            // Автоматический сброс при восстановлении
    unsigned long reset_delay_ms;               // Задержка перед автосбросом
};

class SafetySystem {
private:
    static const int MAX_CHECKS = 30;           // Максимум проверок
    SafetyCheck checks[MAX_CHECKS];
    int check_count;
    
    // Колбэки для действий
    std::function<void()> emergency_shutdown_callback;
    std::function<void()> critical_stop_callback;
    std::function<void(String, String)> mqtt_publish_callback;
    
    // Глобальное состояние
    bool system_in_emergency;
    bool system_in_critical;
    unsigned long last_check_time;
    
    // Статистика
    int total_triggers;
    int total_emergency_triggers;
    int total_critical_triggers;
    
public:
    // Конструктор
    SafetySystem() {
        check_count = 0;
        system_in_emergency = false;
        system_in_critical = false;
        last_check_time = 0;
        total_triggers = 0;
        total_emergency_triggers = 0;
        total_critical_triggers = 0;
    }
    
    // Регистрация проверки защиты
    bool registerCheck(
        String name,
        SafetyLevel level,
        std::function<bool(String&)> check_func,
        std::function<void()> action_func = nullptr,
        bool auto_reset = true,
        unsigned long reset_delay_ms = 10000
    ) {
        if (check_count >= MAX_CHECKS) {
            Serial.println("❌ Невозможно зарегистрировать защиту: превышен лимит");
            return false;
        }
        
        checks[check_count] = {
            name,
            level,
            check_func,
            action_func,
            false,          // triggered
            0,              // first_trigger_time
            0,              // last_trigger_time
            0,              // trigger_count
            auto_reset,
            reset_delay_ms
        };
        
        check_count++;
        
        Serial.println("✅ Зарегистрирована защита: " + name + 
                      " [" + getLevelName(level) + "]");
        
        return true;
    }
    
    // Установка колбэков
    void setEmergencyCallback(std::function<void()> callback) {
        emergency_shutdown_callback = callback;
    }
    
    void setCriticalCallback(std::function<void()> callback) {
        critical_stop_callback = callback;
    }
    
    void setMQTTCallback(std::function<void(String, String)> callback) {
        mqtt_publish_callback = callback;
    }
    
    // Выполнение всех проверок
    void runAllChecks() {
        last_check_time = millis();
        bool has_emergency = false;
        bool has_critical = false;
        
        for (int i = 0; i < check_count; i++) {
            String reason;
            bool check_failed = checks[i].check_func(reason);
            
            if (check_failed) {
                handleFailedCheck(checks[i], reason);
                
                // Определяем глобальное состояние
                if (checks[i].level == SAFETY_EMERGENCY) {
                    has_emergency = true;
                }
                if (checks[i].level == SAFETY_CRITICAL) {
                    has_critical = true;
                }
            } else {
                handlePassedCheck(checks[i]);
            }
        }
        
        // Обработка глобальных состояний
        if (has_emergency && !system_in_emergency) {
            system_in_emergency = true;
            total_emergency_triggers++;
            
            Serial.println("🚨🚨🚨 АВАРИЙНОЕ ОТКЛЮЧЕНИЕ СИСТЕМЫ 🚨🚨🚨");
            
            if (emergency_shutdown_callback) {
                emergency_shutdown_callback();
            }
            
            if (mqtt_publish_callback) {
                mqtt_publish_callback("safety/emergency", "TRIGGERED");
            }
        } else if (!has_emergency && system_in_emergency) {
            system_in_emergency = false;
            Serial.println("✅ Аварийное состояние снято");
            
            if (mqtt_publish_callback) {
                mqtt_publish_callback("safety/emergency", "OK");
            }
        }
        
        if (has_critical && !system_in_critical) {
            system_in_critical = true;
            total_critical_triggers++;
            
            Serial.println("⚠️⚠️⚠️ КРИТИЧЕСКАЯ ЗАЩИТА 🚨");
            
            if (critical_stop_callback) {
                critical_stop_callback();
            }
            
            if (mqtt_publish_callback) {
                mqtt_publish_callback("safety/critical", "TRIGGERED");
            }
        } else if (!has_critical && system_in_critical) {
            system_in_critical = false;
            Serial.println("✅ Критическое состояние снято");
            
            if (mqtt_publish_callback) {
                mqtt_publish_callback("safety/critical", "OK");
            }
        }
    }
    
    // Обработка сработавшей проверки
    void handleFailedCheck(SafetyCheck& check, String reason) {
        if (!check.triggered) {
            // Первое срабатывание
            check.triggered = true;
            check.first_trigger_time = millis();
            check.last_trigger_time = millis();
            check.trigger_count = 1;
            total_triggers++;
            
            String level_icon = getLevelIcon(check.level);
            Serial.println(level_icon + " ЗАЩИТА: " + check.name);
            Serial.println("  Причина: " + reason);
            Serial.println("  Уровень: " + getLevelName(check.level));
            
            // MQTT уведомление
            if (mqtt_publish_callback) {
                mqtt_publish_callback(
                    "safety/" + check.name + "/state",
                    "TRIGGERED"
                );
                mqtt_publish_callback(
                    "safety/" + check.name + "/reason",
                    reason
                );
            }
            
            // Выполнение действия
            if (check.action_func) {
                Serial.println("  Выполнение действия...");
                check.action_func();
            }
        } else {
            // Повторное срабатывание
            check.trigger_count++;
            check.last_trigger_time = millis();
        }
    }
    
    // Обработка пройденной проверки
    void handlePassedCheck(SafetyCheck& check) {
        if (check.triggered) {
            // Проверка возможности автосброса
            if (check.auto_reset) {
                unsigned long time_since_trigger = millis() - check.last_trigger_time;
                
                if (time_since_trigger >= check.reset_delay_ms) {
                    // Сброс защиты
                    check.triggered = false;
                    
                    Serial.println("✅ ВОССТАНОВЛЕНО: " + check.name);
                    Serial.println("  Было срабатываний: " + String(check.trigger_count));
                    
                    // MQTT уведомление
                    if (mqtt_publish_callback) {
                        mqtt_publish_callback(
                            "safety/" + check.name + "/state",
                            "OK"
                        );
                    }
                }
            }
        }
    }
    
    // Ручной сброс всех защит
    void resetAll() {
        for (int i = 0; i < check_count; i++) {
            if (checks[i].triggered) {
                checks[i].triggered = false;
                Serial.println("🔄 Сброс: " + checks[i].name);
            }
        }
        
        system_in_emergency = false;
        system_in_critical = false;
        
        Serial.println("✅ Все защиты сброшены");
    }
    
    // Ручной сброс конкретной защиты
    void reset(String name) {
        for (int i = 0; i < check_count; i++) {
            if (checks[i].name == name) {
                checks[i].triggered = false;
                Serial.println("🔄 Сброс: " + name);
                return;
            }
        }
    }
    
    // Получение состояния
    bool isEmergency() const { return system_in_emergency; }
    bool isCritical() const { return system_in_critical; }
    bool hasActiveProtection() const {
        for (int i = 0; i < check_count; i++) {
            if (checks[i].triggered) return true;
        }
        return false;
    }
    
    // Получение списка активных защит
    String getActiveProtections() {
        String active = "";
        
        for (int i = 0; i < check_count; i++) {
            if (checks[i].triggered) {
                if (active.length() > 0) active += ", ";
                active += checks[i].name;
            }
        }
        
        return active.length() > 0 ? active : "Нет";
    }
    
    // Статистика
    void printStatistics() {
        Serial.println("╔════════════════════════════════════════╗");
        Serial.println("║     СТАТИСТИКА СИСТЕМЫ ЗАЩИТ           ║");
        Serial.println("╠════════════════════════════════════════╣");
        Serial.println("  Всего защит: " + String(check_count));
        Serial.println("  Активных: " + String(getActiveCount()));
        Serial.println("  Всего срабатываний: " + String(total_triggers));
        Serial.println("  Критических: " + String(total_critical_triggers));
        Serial.println("  Аварийных: " + String(total_emergency_triggers));
        Serial.println("  Состояние: " + getSystemState());
        Serial.println("╠════════════════════════════════════════╣");
        
        // Детальная информация по каждой защите
        for (int i = 0; i < check_count; i++) {
            if (checks[i].trigger_count > 0) {
                Serial.println("  " + checks[i].name + ":");
                Serial.println("    Срабатываний: " + String(checks[i].trigger_count));
                Serial.println("    Статус: " + String(checks[i].triggered ? "АКТИВНА" : "ОК"));
                
                if (checks[i].triggered) {
                    unsigned long active_time = (millis() - checks[i].first_trigger_time) / 1000;
                    Serial.println("    Активна: " + String(active_time) + " сек");
                }
            }
        }
        
        Serial.println("╚════════════════════════════════════════╝");
    }
    
    // Получение количества активных защит
    int getActiveCount() const {
        int count = 0;
        for (int i = 0; i < check_count; i++) {
            if (checks[i].triggered) count++;
        }
        return count;
    }
    
    // Получение текстового состояния системы
    String getSystemState() const {
        if (system_in_emergency) return "🚨 АВАРИЯ";
        if (system_in_critical) return "⚠️ КРИТИЧНО";
        if (hasActiveProtection()) return "⚠️ ЗАЩИТА АКТИВНА";
        return "✅ НОРМА";
    }
    
    // Вспомогательные функции
    String getLevelName(SafetyLevel level) {
        switch (level) {
            case SAFETY_INFO: return "Информация";
            case SAFETY_WARNING: return "Предупреждение";
            case SAFETY_CRITICAL: return "Критично";
            case SAFETY_EMERGENCY: return "Авария";
            default: return "Неизвестно";
        }
    }
    
    String getLevelIcon(SafetyLevel level) {
        switch (level) {
            case SAFETY_INFO: return "ℹ️";
            case SAFETY_WARNING: return "⚠️";
            case SAFETY_CRITICAL: return "🚨";
            case SAFETY_EMERGENCY: return "🆘";
            default: return "❓";
        }
    }
    
    // Публикация в MQTT
    void publishToMQTT(const char* base_topic) {
        if (!mqtt_publish_callback) return;
        
        String base = String(base_topic) + "safety/";
        
        mqtt_publish_callback(
            (base + "state").c_str(),
            getSystemState().c_str()
        );
        
        mqtt_publish_callback(
            (base + "active_count").c_str(),
            String(getActiveCount()).c_str()
        );
        
        mqtt_publish_callback(
            (base + "active_list").c_str(),
            getActiveProtections().c_str()
        );
        
        mqtt_publish_callback(
            (base + "total_triggers").c_str(),
            String(total_triggers).c_str()
        );
    }
};

#endif // SAFETY_SYSTEM_H

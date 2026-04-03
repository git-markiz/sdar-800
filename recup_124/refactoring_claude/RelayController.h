// RelayController.h
// Класс для управления 14 реле с защитой от дребезга и блокировками
#ifndef RELAY_CONTROLLER_H
#define RELAY_CONTROLLER_H

#include <Arduino.h>

class RelayController {
private:
    static const int RELAY_COUNT = 14;
    
    struct Relay {
        bool state;              // Текущее состояние (вкл/выкл)
        bool previous_state;     // Предыдущее состояние
        bool locked;             // Блокировка (запрет изменения)
        unsigned long last_change_time; // Время последнего изменения
        unsigned long total_on_time;    // Общее время работы
        int switch_count;        // Количество переключений
        String name;             // Имя реле
    };
    
    Relay relays[RELAY_COUNT];
    
    static const unsigned long MIN_CHANGE_INTERVAL_MS = 1000; // 1 секунда защита от дребезга
    static const unsigned long COMMAND_SEND_INTERVAL_MS = 100; // Отправка команд не чаще 100мс
    
    unsigned long last_command_time;
    bool command_pending;
    
    // Функции обратного вызова для отправки команд
    std::function<void(String)> send_command_callback;
    
public:
    // Конструктор
    RelayController() {
        // Инициализация имен реле
        const char* relay_names[RELAY_COUNT] = {
            "R1_TEN_Dog_1",      // ТЭН догрев 1
            "R2_TEN_Dog_2",      // ТЭН догрев 2
            "R3_Dampers",        // Воздушные заслонки
            "R4_4Way_Valve",     // 4-ходовой клапан
            "R5_Fan_Exhaust",    // Вентилятор вытяжка
            "R6_Fan_Supply",     // Вентилятор приток
            "R7_Comp2",          // Компрессор 2 (асинхронный)
            "R8_TEN_Tray",       // ТЭН поддона
            "R9_Reserved",       // Резерв
            "R10_Reserved",      // Резерв
            "R11_Reserved",      // Резерв
            "R12_Reserved",      // Резерв
            "R13_Reserved",      // Резерв
            "R14_Reserved"       // Резерв
        };
        
        for (int i = 0; i < RELAY_COUNT; i++) {
            relays[i].state = false;
            relays[i].previous_state = false;
            relays[i].locked = false;
            relays[i].last_change_time = 0;
            relays[i].total_on_time = 0;
            relays[i].switch_count = 0;
            relays[i].name = relay_names[i];
        }
        
        last_command_time = 0;
        command_pending = false;
    }
    
    // Установка колбэка для отправки команд
    void setSendCommandCallback(std::function<void(String)> callback) {
        send_command_callback = callback;
    }
    
    // Установка состояния реле (с защитой от частых переключений)
    bool setState(int relay_num, bool state, bool force = false) {
        if (relay_num < 0 || relay_num >= RELAY_COUNT) {
            Serial.println("❌ Неверный номер реле: " + String(relay_num));
            return false;
        }
        
        Relay& relay = relays[relay_num];
        
        // Проверка блокировки
        if (relay.locked && !force) {
            Serial.println("🔒 Реле R" + String(relay_num + 1) + " заблокировано");
            return false;
        }
        
        // Проверка - нужно ли менять состояние
        if (relay.state == state) {
            return true; // Уже в нужном состоянии
        }
        
        // Защита от частых переключений
        if (!force && (millis() - relay.last_change_time) < MIN_CHANGE_INTERVAL_MS) {
            Serial.println("⚠️ Слишком частое переключение R" + String(relay_num + 1) + 
                          " (мин. интервал " + String(MIN_CHANGE_INTERVAL_MS) + " мс)");
            return false;
        }
        
        // Обновляем статистику
        if (relay.state) {
            // Если было включено - добавляем время работы
            relay.total_on_time += (millis() - relay.last_change_time);
        }
        
        // Меняем состояние
        relay.previous_state = relay.state;
        relay.state = state;
        relay.last_change_time = millis();
        relay.switch_count++;
        
        // Помечаем что нужно отправить команду
        command_pending = true;
        
        Serial.println((state ? "✅ Вкл " : "⏹️ Выкл ") + relay.name);
        
        return true;
    }
    
    // Получение состояния реле
    bool getState(int relay_num) const {
        if (relay_num < 0 || relay_num >= RELAY_COUNT) {
            return false;
        }
        return relays[relay_num].state;
    }
    
    // Блокировка/разблокировка реле
    void lock(int relay_num, bool locked) {
        if (relay_num >= 0 && relay_num < RELAY_COUNT) {
            relays[relay_num].locked = locked;
            Serial.println((locked ? "🔒 Блокировка " : "🔓 Разблокировка ") + 
                          relays[relay_num].name);
        }
    }
    
    // Проверка блокировки
    bool isLocked(int relay_num) const {
        if (relay_num >= 0 && relay_num < RELAY_COUNT) {
            return relays[relay_num].locked;
        }
        return false;
    }
    
    // Выключение всех реле (аварийная остановка)
    void emergencyOff() {
        Serial.println("🚨 АВАРИЙНОЕ ОТКЛЮЧЕНИЕ ВСЕХ РЕЛЕ");
        
        for (int i = 0; i < RELAY_COUNT; i++) {
            if (!relays[i].locked) {
                relays[i].state = false;
            }
        }
        
        // Немедленная отправка команды
        sendCommand();
    }
    
    // Выключение группы реле
    void turnOffGroup(int* relay_nums, int count) {
        for (int i = 0; i < count; i++) {
            setState(relay_nums[i], false);
        }
    }
    
    // Получение времени работы реле (часы)
    float getOperatingHours(int relay_num) const {
        if (relay_num < 0 || relay_num >= RELAY_COUNT) {
            return 0;
        }
        
        const Relay& relay = relays[relay_num];
        unsigned long total = relay.total_on_time;
        
        // Если сейчас включено - добавляем текущее время
        if (relay.state) {
            total += (millis() - relay.last_change_time);
        }
        
        return total / 3600000.0f; // Переводим в часы
    }
    
    // Получение количества переключений
    int getSwitchCount(int relay_num) const {
        if (relay_num < 0 || relay_num >= RELAY_COUNT) {
            return 0;
        }
        return relays[relay_num].switch_count;
    }
    
    // Формирование и отправка команды на Arduino
    void sendCommand() {
        if (!send_command_callback) {
            Serial.println("⚠️ Колбэк отправки команд не установлен");
            return;
        }
        
        String cmd = "RelaySet;";
        for (int i = 0; i < RELAY_COUNT; i++) {
            cmd += String(relays[i].state ? "1" : "0");
            cmd += ";";
        }
        
        send_command_callback(cmd);
        
        command_pending = false;
        last_command_time = millis();
    }
    
    // Обновление (вызывать в loop)
    void update() {
        // Отправка команды если она ожидает и прошел интервал
        if (command_pending && (millis() - last_command_time) >= COMMAND_SEND_INTERVAL_MS) {
            sendCommand();
        }
        
        // Обновление времени работы для включенных реле
        // (происходит в getOperatingHours)
    }
    
    // Принудительная отправка команды
    void flush() {
        if (command_pending) {
            sendCommand();
        }
    }
    
    // Получение имени реле
    String getName(int relay_num) const {
        if (relay_num >= 0 && relay_num < RELAY_COUNT) {
            return relays[relay_num].name;
        }
        return "Unknown";
    }
    
    // Статистика по реле
    void printRelayInfo(int relay_num) {
        if (relay_num < 0 || relay_num >= RELAY_COUNT) return;
        
        const Relay& relay = relays[relay_num];
        
        Serial.println("=== R" + String(relay_num + 1) + " (" + relay.name + ") ===");
        Serial.println("  Состояние: " + String(relay.state ? "ВКЛ" : "ВЫКЛ"));
        Serial.println("  Блокировка: " + String(relay.locked ? "Да" : "Нет"));
        Serial.println("  Переключений: " + String(relay.switch_count));
        Serial.println("  Наработка: " + String(getOperatingHours(relay_num), 1) + " ч");
    }
    
    // Полная статистика
    void printStatistics() {
        Serial.println("╔══════════════════════════════════════════╗");
        Serial.println("║       СТАТИСТИКА РЕЛЕ                    ║");
        Serial.println("╠══════════════════════════════════════════╣");
        
        for (int i = 0; i < RELAY_COUNT; i++) {
            if (relays[i].switch_count > 0 || relays[i].state) {
                Serial.print("  R" + String(i + 1) + " " + relays[i].name + ": ");
                Serial.print(relays[i].state ? "ВКЛ " : "ВЫКЛ");
                
                if (relays[i].locked) {
                    Serial.print(" 🔒");
                }
                
                Serial.println();
                Serial.println("      Переключений: " + String(relays[i].switch_count) + 
                              ", Наработка: " + String(getOperatingHours(i), 1) + " ч");
            }
        }
        
        Serial.println("╚══════════════════════════════════════════╝");
    }
    
    // Публикация в MQTT
    void publishToMQTT(const char* base_topic, std::function<void(const char*, const char*)> publish_func) {
        String base = String(base_topic) + "relays/";
        
        for (int i = 0; i < RELAY_COUNT; i++) {
            String relay_base = base + "R" + String(i + 1) + "/";
            
            publish_func((relay_base + "state").c_str(), 
                        relays[i].state ? "ON" : "OFF");
            publish_func((relay_base + "locked").c_str(), 
                        relays[i].locked ? "true" : "false");
            publish_func((relay_base + "switches").c_str(), 
                        String(relays[i].switch_count).c_str());
            publish_func((relay_base + "hours").c_str(), 
                        String(getOperatingHours(i), 1).c_str());
        }
    }
    
    // Индексы реле (для удобства)
    enum RelayIndex {
        R1_TEN_DOG_1 = 0,
        R2_TEN_DOG_2 = 1,
        R3_DAMPERS = 2,
        R4_4WAY_VALVE = 3,
        R5_FAN_EXHAUST = 4,
        R6_FAN_SUPPLY = 5,
        R7_COMP2 = 6,
        R8_TEN_TRAY = 7,
        R9_RESERVED = 8,
        R10_RESERVED = 9,
        R11_RESERVED = 10,
        R12_RESERVED = 11,
        R13_RESERVED = 12,
        R14_RESERVED = 13
    };
};

#endif // RELAY_CONTROLLER_H

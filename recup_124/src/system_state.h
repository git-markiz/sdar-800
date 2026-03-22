#ifndef SYSTEM_STATE_H
#define SYSTEM_STATE_H

#include <Arduino.h>

// Системные состояния
enum class SystemMode {
    STARTUP = 0,
    NORMAL_OPERATION = 1,
    SAFETY_HOLD = 2,
    SHUTDOWN = 3
};

// Состояние компрессоров
enum class CompressorState {
    OFF = 0,
    STARTING = 1,
    RUNNING = 2,
    STOPPING = 3,
    FAULT = 4
};

// Состояние защит
struct SafetyFlags {
    bool flagZashita1 = false;  // Жесткая авария
    bool flagZashita2 = false;  // Мягкая авария  
    bool flagZashita3 = false;  // Защита асинхронного
    bool flagBreak = false;     // Обрыв датчиков
    bool FlagZashita_OK = false;
    bool FlagZashita_3_OK = false;
};

// Глобальное состояние системы
struct SystemState {
    SystemMode mode = SystemMode::STARTUP;
    CompressorState comp1_state = CompressorState::OFF;
    CompressorState comp2_state = CompressorState::OFF;
    SafetyFlags safety;
    
    // Флаги управления
    bool startREG = false;
    bool SET_ON = false;
    bool Permit_toStart = true;
    bool Flag_OttaikaON = false;
    bool FlagOtkat = false;
    bool Flag_Stop_OnFault = false;
    bool Flag_TurningOFF = false;
    bool Flag_InitSTOP = false;
    
    // Счетчики
    int counter_Comp1 = 0;
    int count_STOP_OnFault = 0;
    int count_Otkat = 0;
    int Zashita_3_timeout_counter = 0;
    
    // Текущие значения
    int currentHz1 = 0;
    int currentHz2 = 0;
    int HZ1 = -1;
    int HZ2 = -1;
    
    // Таймеры (миллисекунды)
    unsigned long T3_T2_delay_Millis = 0;
    unsigned long TenPoddona_Millis = 0;
    unsigned long previousMillis3 = 0;  // Таймаут асинхронного
    unsigned long previousMillis4 = 0;  // Выключение компрессора
    
    // Методы
    void reset() {
        mode = SystemMode::STARTUP;
        comp1_state = CompressorState::OFF;
        comp2_state = CompressorState::OFF;
        safety = SafetyFlags{};
        startREG = false;
        Permit_toStart = true;
        Flag_OttaikaON = false;
        FlagOtkat = false;
        Flag_Stop_OnFault = false;
        Flag_TurningOFF = false;
        Flag_InitSTOP = false;
        counter_Comp1 = 0;
        count_STOP_OnFault = 0;
        count_Otkat = 0;
        Zashita_3_timeout_counter = 0;
        currentHz1 = 0;
        currentHz2 = 0;
        HZ1 = -1;
        HZ2 = -1;
    }
    
    bool isOperational() const {
        return mode == SystemMode::NORMAL_OPERATION && 
               safety.FlagZashita_OK && 
               !Flag_Stop_OnFault;
    }
    
    bool canStartCompressor() const {
        return isOperational() && 
               SET_ON && 
               !Flag_OttaikaON &&
               currentHz1 <= 0;
    }
};

// Глобальный экземпляр состояния системы
extern SystemState g_system_state;

#endif // SYSTEM_STATE_H
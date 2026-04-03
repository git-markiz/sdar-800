// CompressorController_PATCHED.h
// ИЗМЕНЕНИЯ: acceleration_speed, sendCommand(), updateCurrentSpeed()
#ifndef COMPRESSOR_CONTROLLER_PATCHED_H
#define COMPRESSOR_CONTROLLER_PATCHED_H

#include <Arduino.h>

class CompressorController {
private:
    int current_hz, target_hz, min_hz, max_hz;
    int acceleration_speed;  // ✅ ДОБАВЛЕНО
    bool is_running, is_enabled;
    unsigned long last_change_time, start_time, total_runtime;
    int start_count, emergency_stop_count;
    
public:
    CompressorController(int min, int max, int accel = 5) 
        : min_hz(min), max_hz(max), acceleration_speed(accel) {
        current_hz = target_hz = 0;
        is_running = is_enabled = false;
        last_change_time = start_time = total_runtime = 0;
        start_count = emergency_stop_count = 0;
    }
    
    void enable(bool en) { is_enabled = en; if(!en && is_running) stop(); }
    
    void setTarget(int hz) {
        if (!is_enabled) return;
        target_hz = constrain(hz, min_hz, max_hz);
        if (!is_running && target_hz > 0) start();
    }
    
    void setAccelerationSpeed(int speed) {  // ✅ ДОБАВЛЕНО
        acceleration_speed = constrain(speed, 1, 20);
    }
    
    void update() {
        if (!is_enabled || !is_running || current_hz == target_hz) return;
        
        unsigned long now = millis();
        if ((now - last_change_time) < 1000) return;
        
        unsigned long deltaTime = now - last_change_time;
        int delta = acceleration_speed * deltaTime / 1000;
        
        if (current_hz < target_hz) {
            current_hz = min(current_hz + delta, target_hz);
        } else {
            current_hz = max(current_hz - delta, target_hz);
        }
        
        last_change_time = now;
        sendCommand();
    }
    
    void start() {
        if (!is_enabled || is_running) return;
        is_running = true;
        start_time = millis();
        start_count++;
        current_hz = min_hz;
        sendCommand();
    }
    
    void stop() {
        target_hz = current_hz = 0;
        is_running = false;
        if (start_time > 0) total_runtime += (millis() - start_time);
        sendCommand();
    }
    
    void emergencyStop() {
        current_hz = target_hz = 0;
        is_running = false;
        emergency_stop_count++;
        sendCommand();
    }
    
    void sendCommand() {  // ✅ ИСПРАВЛЕНО
        Serial2.println("COMP1;" + String(current_hz) + ";" + String(acceleration_speed) + ";");
    }
    
    void updateCurrentSpeed(int actual_hz) {  // ✅ ДОБАВЛЕНО
        if (abs(current_hz - actual_hz) > 5) current_hz = actual_hz;
    }
    
    int getCurrentSpeed() const { return current_hz; }
    int getTargetSpeed() const { return target_hz; }
    int getAccelerationSpeed() const { return acceleration_speed; }
    bool isRunning() const { return is_running; }
    int getLoadPercent() const { return (current_hz - min_hz) * 100 / (max_hz - min_hz); }
    
    void printStatistics() {
        Serial.println("=== Компрессор ===");
        Serial.println("  Обороты: " + String(current_hz) + "/" + String(target_hz) + " Гц");
        Serial.println("  Скорость: " + String(acceleration_speed) + " Гц/сек");
    }
};

#endif

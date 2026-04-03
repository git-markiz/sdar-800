// MegaDataReceiver.h - обработка данных от Arduino Mega
#ifndef MEGA_DATA_RECEIVER_H
#define MEGA_DATA_RECEIVER_H

#include <Arduino.h>
#include <GParser.h>

class MegaDataReceiver {
private:
    float temperatures[12];
    bool temp_valid[12];
    int analog_inputs[4];
    bool digital_inputs[6];
    
    struct {
        int current_hz;
        float temp_driver, current, temp_module;
        int set_hz;
        float flow_rate;
        int power;
        bool valid;
    } comp;
    
    int mega_heap, mega_start_flag;
    unsigned long packets_received, last_packet_time;
    
public:
    MegaDataReceiver() {
        for(int i=0; i<12; i++) { temperatures[i]=-999; temp_valid[i]=false; }
        comp.valid = false;
        packets_received = 0;
        last_packet_time = 0;
    }
    
    void processIncomingData(String data_str) {
        data_str.trim();
        if(data_str.length()==0) return;
        
        char buf[data_str.length()+1];
        data_str.toCharArray(buf, sizeof(buf));
        GParser data(buf, ';');
        int n = data.split();
        
        if(data.equals(0,"TempData") && n>=13) {
            for(int i=0; i<12; i++) {
                float t = data.getFloat(i+1);
                temperatures[i] = (t==202.0f) ? -999.0f : t;
                temp_valid[i] = (t!=202.0f && t>-50 && t<100);
            }
        }
        else if(data.equals(0,"AnalogData") && n>=7) {
            for(int i=0; i<4; i++) analog_inputs[i] = data.getInt(i+1);
            mega_start_flag = data.getInt(5);
            mega_heap = data.getInt(6);
            if(mega_start_flag==1) Serial.println("🔄 Mega перезапущена");
        }
        else if(data.equals(0,"CompressorsData") && n>=9) {
            comp.current_hz = data.getInt(1);
            comp.temp_driver = data.getFloat(3);
            comp.current = data.getFloat(4);
            comp.temp_module = data.getFloat(5);
            comp.set_hz = data.getInt(6);
            comp.flow_rate = data.getFloat(7);
            comp.power = data.getInt(8);
            comp.valid = true;
        }
        
        packets_received++;
        last_packet_time = millis();
    }
    
    float getTemperature(int i) const { return (i>=0 && i<12) ? temperatures[i] : -999.0f; }
    bool isTemperatureValid(int i) const { return (i>=0 && i<12) ? temp_valid[i] : false; }
    
    int getCurrentHz() const { return comp.current_hz; }
    float getFlowRate() const { return comp.flow_rate; }
    int getPowerConsumption() const { return comp.power; }
    float getDriverTemp() const { return comp.temp_driver; }
    int getMegaHeap() const { return mega_heap; }
    bool isMegaRestarted() const { return mega_start_flag == 1; }
    
    void printAllData() {
        Serial.println("=== Mega Data ===");
        Serial.println("  Компрессор: " + String(comp.current_hz) + " Гц");
        Serial.println("  Мощность: " + String(comp.power) + " Вт");
        Serial.println("  Heap: " + String(mega_heap) + " байт");
    }
};

#endif

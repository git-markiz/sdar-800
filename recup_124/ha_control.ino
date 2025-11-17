#include "ha_config.h"

float calculateRequiredAirExchange() {
  if (eco_mode || !presence_detected) {
    return eco_air_flow;
  }
  return 815.0; // Нормальный режим из балансировки
}

int getSafeFanSpeed(int desired_speed, bool is_eco_mode) {
  int min_speed = is_eco_mode ? 30 : 40;
  
  // Защита испарителя
  if (st2 < 5.0 && modeHP == 1) {
    min_speed = max(min_speed, 60);
  }
  
  // При очень низких температурах
  if (st0 < -10.0) {
    min_speed = max(min_speed, 50);
  }
  
  // Защита от слишком низких оборотов
  min_speed = max(min_speed, 25);
  
  return constrain(desired_speed, min_speed, 100);
}

void updateFanSpeeds() {
  float required_flow = calculateRequiredAirExchange();
  int target_speed = (required_flow / 800.0) * 100;
  
  fan_pr = getSafeFanSpeed(target_speed, eco_mode);
  fan_v = getSafeFanSpeed(target_speed, eco_mode);
  
  Serial.println("Fan speeds updated - Target: " + String(target_speed) + 
                 "%, Actual: " + String(fan_pr) + "%, Flow: " + 
                 String(required_flow) + " m³/h");
}
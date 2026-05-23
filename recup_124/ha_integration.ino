#include "ha_config.h"
#include "DefrostController.h"

// Глобальные переменные для HA
WiFiClient espClient;
PubSubClient mqttClient(espClient);
bool eco_mode = false;
bool presence_detected = true;
float eco_air_flow = 300.0;
bool manual_damper_control = false;
bool manual_damper_state = false;
bool manual_eev_control = false;
int manual_eev_target = 0;

void initMQTT() {
  // Используем настройки из mqttConfig
  mqttClient.setServer(mqttConfig.server, mqttConfig.port);
  mqttClient.setCallback(mqttCallback);
  mqttClient.setBufferSize(2048); // Увеличиваем буфер
  mqttClient.setSocketTimeout(30); // Таймаут 30 секунд
  mqttClient.setKeepAlive(60);     // Keepalive 60 секунд
  
  reconnectMQTT();
}

void reconnectMQTT() {
  if (mqttClient.connected()) {
    return;
  }
  
  Serial.print("Attempting MQTT connection to ");
  Serial.print(mqttConfig.server);
  Serial.print(":");
  Serial.println(mqttConfig.port);
  
  // Увеличиваем таймаут и добавляем keepalive
  mqttClient.setSocketTimeout(30); // 30 секунд вместо 15
  mqttClient.setKeepAlive(60);     // 60 секунд keepalive

  if (mqttClient.connect("Sundue_HP", mqttConfig.user, mqttConfig.password)) {
    Serial.println("connected");
    
    // Подписка на топики
    static bool first_connect = true;
    if (first_connect) {
      String base = String(mqttConfig.base_topic);
      mqttClient.subscribe((base + "set/power").c_str());
      mqttClient.subscribe((base + "set/compressor").c_str());
      mqttClient.subscribe((base + "set/mode").c_str());
      mqttClient.subscribe((base + "set/temperature").c_str());
      mqttClient.subscribe((base + "set/custom_supply_speed").c_str());
      mqttClient.subscribe((base + "set/custom_exhaust_speed").c_str());
      mqttClient.subscribe((base + "set/eco_mode").c_str());
      mqttClient.subscribe((base + "set/damper_control").c_str());
      mqttClient.subscribe((base + "set/eev_control").c_str());
      mqttClient.subscribe((base + "set/eev_position").c_str());
      // Manual defrost control: switch ON/OFF => START/STOP FSM (heat-only policy)
      mqttClient.subscribe((base + "set/defrost_control").c_str());
      mqttClient.subscribe((base + "set/airflow_percent").c_str());
      mqttClient.subscribe((base + "set/airflow_diff").c_str());
      mqttClient.subscribe((base + "set/airflow_auto_balance").c_str());
      mqttClient.subscribe((base + "set/humidity_target_max").c_str());
      mqttClient.subscribe((base + "set/humidity_target_min").c_str());
      mqttClient.subscribe((base + "set/humidity_mode").c_str());
      mqttClient.subscribe((base + "set/humidity_hysteresis").c_str());
      mqttClient.subscribe((base + "sensors/humidity/inside").c_str());
      mqttClient.subscribe((base + "sensors/temperature/inside").c_str());
      mqttClient.subscribe((base + "sensors/humidity/outside").c_str());
      mqttClient.subscribe((base + "sensors/temperature/outside").c_str());
      mqttClient.subscribe((base + "set/firmware_update").c_str());

      publishOtaState("idle");
      Serial.println("✅ MQTT subscriptions set");
      first_connect = false;
    }
    
  } else {
    Serial.print("failed, rc=");
    Serial.print(mqttClient.state());
    Serial.println(" try again");
  }
}
 
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String message;
  for (int i = 0; i < length; i++) {
    message += (char)payload[i];
  }
  
  String topicStr = String(topic);
  Serial.println("MQTT Received: " + topicStr + " = " + message);
  
  if (topicStr.endsWith("set/power")) {
    SET_ON = (message == "ON");
    if (SET_ON) Permit_toStart = true;
    persistCustToSD();

  } else if (topicStr.endsWith("set/compressor")) {
    // ON/OFF как set/power: разрешение контура компрессора; вентиляция по SET_ON отдельно.
    if (message == "ON") {
      compressorMqttPermit = true;
    } else if (message == "OFF") {
      compressorMqttPermit = false;
      if (defrost_controller.getCurrentState() != DefrostState::HEATING) {
        Ottaika_STOP();
      }
    }

  } else if (topicStr.endsWith("set/mode")) {
    if (message == "heat") {
      modeHP = 1;
      regulator.setDirection(NORMAL);
    } else if (message == "cool") {
      modeHP = 2;
      regulator.setDirection(REVERSE);
    }
    persistCustToSD();

  } else if (topicStr.endsWith("set/temperature")) {
    T_goal = message.toInt();
    regulator.setpoint = T_goal;
    persistCustToSD();

  } else if (topicStr.endsWith("set/defrost_control")) {
    // Manual defrost control via HA:
    // - heat-only: ignore in non-heating mode
    // - START ignored while defrost already active
    // - STOP works only in "heat" (per user requirement)
    // Embedded policy: start only when defrost FSM gating is satisfied to ensure it begins immediately.
    if (modeHP == 1) { // only in "heat"
      if (message == "ON") {
        // Ignore if defrost FSM is not in idle HEATING state yet.
        if (defrost_controller.getCurrentState() == DefrostState::HEATING) {
          // Ensure "starts immediately": require the same gating conditions used by the periodic update block.
          if (compressorMqttPermit && SET_ON && Permit_Ottaika && TypeHP == 3 && FlagZashita_OK) {
            Ottaika_START();
          }
        }
      } else if (message == "OFF") {
        // Cancel even if Flag_OttaikaON hasn't been updated yet.
        Ottaika_STOP();
      }
    }
    
  // } else if (topicStr.endsWith("set/fan_supply_speed")) {
  //   fan_pr = getSafeFanSpeed(message.toInt());
    
  // } else if (topicStr.endsWith("set/fan_exhaust_speed")) {
  //   fan_v = getSafeFanSpeed(message.toInt());
    
  } else if (topicStr.endsWith("set/damper_control")) {

    // manual_damper_control = true - ручной режим (команда из HA)
    // manual_damper_control = false - автоматический режим (управление системой)
    // При команде "OPEN" всегда переходим в ручной режим и открываем
    // При команде "CLOSED" сбрасываем ручной, оставляем системе управлять как ей надо

    if (message == "OPEN") {
      manual_damper_control = true;
      manual_damper_state = true;
    } 
    else if (message == "CLOSED") {
      manual_damper_state = false;
      manual_damper_control = false;
    }
    sendDamperStatus();
  } else if (topicStr.endsWith("set/eev_control")) {
    if (message == "MANUAL") {
      manual_eev_control = true;
    } else if (message == "AUTO") {
      manual_eev_control = false;
    }
    sendEEVModeTelemetry();
  } else if (topicStr.endsWith("set/eev_position")) {
    manual_eev_target = constrain(message.toInt(), EEV_MANUAL_POS_MIN, EEV_MANUAL_POS_MAX);
    sendEEVModeTelemetry();
  } else if (topicStr.endsWith("set/firmware_update")) {
    handleFirmwareUpdateCommand(message);
  } else if (topicStr.endsWith("set/airflow_mode") || 
          topicStr.endsWith("set/airflow_percent") ||
          topicStr.endsWith("set/airflow_diff") ||
          topicStr.endsWith("set/custom_supply_speed") ||
          topicStr.endsWith("set/custom_exhaust_speed")) {
      handleAirflowCommands(topicStr, message);
  // } else if (topicStr.endsWith("set/humidity_target_min") ||
  //         topicStr.endsWith("set/humidity_target_max") ||
  //         topicStr.endsWith("set/humidity_mode") ||
  //         topicStr.endsWith("set/humidity_hysteresis")) {

  } else if (topicStr.endsWith("sensors/humidity/inside")) {
      processHumidityData("humidity_inside", message.toFloat());
  } else if (topicStr.endsWith("sensors/temperature/inside")) {
      processHumidityData("temperature_inside", message.toFloat());
  } else if (topicStr.endsWith("sensors/humidity/outside")) {
      processHumidityData("humidity_outside", message.toFloat());
  } else if (topicStr.endsWith("sensors/temperature/outside")) {
      processHumidityData("temperature_outside", message.toFloat());
  } else if (topicStr.indexOf("set/humidity") >= 0 || topicStr.indexOf("set/airflow_min") >= 0) {
      handleHumidityCommands(topicStr, message);
  }

}

void sendDamperStatus() {
  bool damper_state = manual_damper_control ? manual_damper_state : sR3;
  
  String base = String(mqttConfig.base_topic);
  mqttClient.publish((base + "dampers/state").c_str(), damper_state ? "OPEN" : "CLOSED");
  String damper_mode = manual_damper_control ? "MANUAL" : "SDAR";
  mqttClient.publish((base + "dampers/mode").c_str(), damper_mode.c_str());
}

void sendMQTTData() {
  if (!mqttClient.connected()) return;
  
  String base = String(mqttConfig.base_topic);
  // Основные параметры
  mqttClient.publish((base + "status").c_str(), status.c_str());
  mqttClient.publish((base + "temperature/current").c_str(), String(st6).c_str());
  mqttClient.publish((base + "temperature/target").c_str(), String(T_goal).c_str());
  mqttClient.publish((base + "compressor/speed").c_str(), String(currentHz1).c_str());
  mqttClient.publish((base + "compressor/enabled").c_str(), compressorMqttPermit ? "ON" : "OFF");
  mqttClient.publish((base + "power").c_str(), SET_ON ? "ON" : "OFF");
  mqttClient.publish((base + "mode").c_str(), modeHP == 1 ? "heat" : "cool");
  
  // Расширенные данные
  sendTemperatureData();
  sendFanData();
  sendDefrostData();
  sendEEVData();
  sendDamperStatus();
  sendAirflowData(calculateRealAirflow());
  sendHumidityData();
  publishFirmwareVersion();
}

void sendTemperatureData() {
  String base = String(mqttConfig.base_topic);
  mqttClient.publish((base + "temperatures/outdoor").c_str(), String(st0).c_str());
  mqttClient.publish((base + "temperatures/supply").c_str(), String(st6).c_str());
  mqttClient.publish((base + "temperatures/exhaust").c_str(), String(st7).c_str());
  mqttClient.publish((base + "temperatures/evaporator_out").c_str(), String(st2).c_str());
  mqttClient.publish((base + "temperatures/after_recovery").c_str(), String(st5).c_str());
  mqttClient.publish((base + "temperatures/before_evaporator").c_str(), String(st3).c_str());
  mqttClient.publish((base + "temperatures/freon_low").c_str(), String(st4).c_str());
  mqttClient.publish((base + "temperatures/freon_high").c_str(), String(st8).c_str());
}

void sendFanData() {
  String base_topic = String(mqttConfig.base_topic);
  mqttClient.publish((base_topic + "fans/supply/speed").c_str(), String(fan_pr).c_str());
  mqttClient.publish((base_topic + "fans/exhaust/speed").c_str(), String(fan_v).c_str());
  mqttClient.publish((base_topic + "fans/supply/state").c_str(), sR5 ? "ON" : "OFF");
  mqttClient.publish((base_topic + "fans/exhaust/state").c_str(), sR6 ? "ON" : "OFF");
  
  float air_exchange = 800.0 * (fan_pr + fan_v) / 2.0 / 100.0;
  mqttClient.publish((base_topic + "air_exchange/current").c_str(), String(air_exchange).c_str());
  mqttClient.publish((base_topic + "air_exchange/eco_setting").c_str(), String(eco_air_flow).c_str());
}

void sendDefrostData() {
  String base_topic = String(mqttConfig.base_topic);
  mqttClient.publish((base_topic + "defrost/active").c_str(), Flag_OttaikaON ? "ON" : "OFF");
  mqttClient.publish((base_topic + "defrost/state").c_str(), getDefrostStateName(defrost_controller.getCurrentState()).c_str());
  mqttClient.publish((base_topic + "defrost/supply_fan").c_str(), sR5 ? "ON" : "OFF");
  mqttClient.publish((base_topic + "defrost/exhaust_fan").c_str(), sR6 ? "ON" : "OFF");
  mqttClient.publish((base_topic + "defrost/four_way_valve").c_str(), sR4 ? "ON" : "OFF");
  mqttClient.publish((base_topic + "defrost/drain_heater").c_str(), sR8 ? "ON" : "OFF");
  mqttClient.publish((base_topic + "defrost/timer").c_str(), String(cout8).c_str());
  mqttClient.publish((base_topic + "defrost/exhaust_temp").c_str(), String(st2).c_str());
  mqttClient.publish((base_topic + "defrost/outdoor_coil_temp").c_str(), String(st4).c_str());
  mqttClient.publish((base_topic + "defrost/indoor_coil_temp").c_str(), String(st6).c_str());
  mqttClient.publish((base_topic + "defrost/eev_target").c_str(), String(eev_controller.getDefrostTargetPosition()).c_str());
}

void sendEEVModeTelemetry() {
  if (!mqttClient.connected()) return;
  String base = String(mqttConfig.base_topic);
  mqttClient.publish((base + "eev/mode").c_str(), manual_eev_control ? "MANUAL" : "AUTO");
  int target_pub = manual_eev_control ? manual_eev_target : currentERV;
  mqttClient.publish((base + "eev/target").c_str(), String(target_pub).c_str());
}

void sendEEVData() {
    String base_topic = String(mqttConfig.base_topic);
    mqttClient.publish((base_topic + "eev/position").c_str(), String(currentERV).c_str());
    sendEEVModeTelemetry();

    // === НОВЫЕ ПАРАМЕТРЫ ДЛЯ МОНИТОРИНГА ===
    float KP = st2 - st4;
    mqttClient.publish((base_topic + "eev/superheat").c_str(), String(KP).c_str());
    mqttClient.publish((base_topic + "eev/target_superheat").c_str(), String(eev_controller.getAdaptiveTargetSH()).c_str());
    mqttClient.publish((base_topic + "eev/condenser_temp").c_str(), String(st8).c_str());
    mqttClient.publish((base_topic + "eev/state").c_str(), getStateName( eev_controller.getState() ).c_str());
}

 String Station_ID = "5";

  String ssid = "ssid";
  String password = "pass";


String Server = "http://heat-pump.kz/SYSTEM";

String version = "rEcup_124.4(ota-ha)";
String Start_greeting = "Starting Sundue " + version;


//===============================  Params  Customer
bool SET_ON = 0;
// Разрешение работы компрессора ТН по MQTT (set/compressor); вентиляция/SET_ON не зависят.
bool compressorMqttPermit = true;
int T_goal = 30;
int modeHP;
//===============================  Params EngSoft
int Timer_to_server = 10;
int T0_min;
int T2_min;
int T4_min;
int T6_max;
int T8_max;
int T3_T2_min;
int T3_T2_max;
int T6_T5_max;
int Timer_OttaikaSTART;
int Timer_OttaikaSTOP;
bool Permit_Ottaika_StartOnTimer;
bool Permit_Ottaika_StartOnDeT;
int T2_onOttaika_max;
int ERV_mode;
int F1_min;
int F1_max;
int com_speed;
int fan_pr = 50;   // вентилятор приточный
int fan_v = 50;    // венилятор вытяжка
int comp2_timeout = 10; //  задержка запуста асинхронного
int flow_timeout = 10; // задержка датчика протока
bool TENs;   //  peermit for TEN
bool dogrevT6;  // Permit T6 from CO

// === НОВЫЕ ПАРАМЕТРЫ PID EEV === 
float eev_Kp;           // Пропорциональный коэффициент
float eev_Ki;           // Интегральный коэффициент  
float eev_Kd;           // Дифференциальный коэффициент
float target_superheat; // Целевое перегревание (°K)
int eev_max_change;      // Макс изменение за цикл (шагов)

// === ПЕРЕМЕННЫЕ PID EEV === 
float eev_integral = 0;
float eev_prev_error = 0;
unsigned long eev_prev_time = 0;
bool eev_initialized = false;
int eev_min_position = 200;   // Минимальное положение EEV
int eev_max_position = 400;   // Максимальное положение EEV
// float target_evaporator_temp = 8.0; // Целевая температура испарителя
float target_temp_diff = 6.0; // ✅ Целевая разница T3 - T2 = 6°C

// === НОВЫЕ ПАРАМЕТРЫ EEV ===
float KP_target = 6.0;           // Целевой качественный перегрев
float HP_target_high = 42.0;     // 48 Макс температура конденсатора
float HP_target_low = 39.0;      // 42 Мин температура конденсатора
float T_freeze = 4.0;            // Температура замерзания
float KP_danger_low = 1.5;       // 3 Опасный низкий перегрев
float HP_danger_high = 45.0;     // 55 Опасная высокая температура


//===============================  Params EngHARD

bool isT0;  //  наличие датчиков   Если 0 - заблокирован
bool isT1;
bool isT2;
bool isT3;
bool isT4;
bool isT5;
bool isT6;
bool isT7;
bool isT8;
bool isT9;
bool isT10;
bool isT11;
bool is_comp1; //  Компрессор инверторный.
bool is_comp2; //  Компрессор синхронный
bool is_PLo;

//====================================================

int cdrT,  cdrTm; //  Общая температура драйва компрессора , Темп. модуля
float cdrI ;  // Current
int heat_N, cool_N;

float T0_min_to_Dogrev;
int T2_OnFaultTimer;
bool sR7_before = 0;
bool Permit_comp2 = 0;

//========================
int TypeHP;
int rekupMode;
bool blockPLow;
 
int ustavOverheat;
int maxStep;


int gistStep;
int intervalEEV;
int stepEEV;
int minRPM1;
int maxRPM1;
bool ogrMinMax1;
int voltageMinRPM1;
int voltageMaxRPM1;
int minRPM2;
int maxRPM2;
int voltageMinRPM2;
int voltageMaxRPM2;

int T0_range_max;


//   +++++++++++++++++



int heat_table[50];
int cool_table[50];
int X_ax_heat[] = {-20, -15, -10, -5, 0, 5, 10};
int Y_ax_heat[] = {30, 40, 45, 50, 55};
int X_ax_cool[] = {-10, -5, 0, 5, 10, 15, 20};
int Y_ax_cool[] = {30, 40, 45, 50, 55};


  // int st40 = -25;   //@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@2
  // int st60 = 25;   //@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@2  

//#define FIRMWARE_VERSION 150
String inputUART2 = "";
bool stringComplete = false;
String errorCode;
String upd_file;

float mas1[50] = { -49, -48, -47, -46, -45, -44, -43, -41, -38, -35, -32, -29, -25, -21, -16, -11, -10, -5, 0, 5, 10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, 65, 70 };
float mas2[50] = { 0.06, 0.12, 0.19, 0.26, 0.33, 0.4, 0.48, 0.65, 0.92, 1.21, 1.54, 1.89, 2.4, 2.97, 3.75, 4.63, 4.82, 5.83, 6.96, 8.23, 9.66, 11.26, 13.06, 15.08, 17.36, 19.91, 22.77, 25.98, 29.57, 33.58, 38.05, 43.03, 48.55 };
float st0, st1, st2, st3, st4, st5, st6, st7, st8, st9, st10, st11, st12;
bool sR1, sR2, sR3, sR4, sR5, sR6, sR7, sR8, sR9, sR10, sR11, sR12, sR13, sR14;

int AI1, AI2, AI3, AI4;
int dig6, dig7, dig8, dig9, dig10, dig11, dig12, dig13, dig14;
int currentHz1, currentHz2, HZ1, HZ2;
int stepERV, currentERV, setERV;
int speedERV = 15;
int AnalogUstav3 = 0, AnalogUstav4 = 0;   //  AnalogUstav4  -  Подогрев Т6 от ЦО,  

float  fPL, fPH ;


String compWork1, compWork2, tenDog1, tenDog2, tenPod, pumpOUT, pumpIN, pumpHelio, fan, mode3x, fan1, fan2, airValve1, airValve2, airValve3, airValve4, direction;
int  OverheatData;

unsigned long previousMillis = 0;    // ОTправка данных на ардуино--
unsigned long previousMillis1 = 0;   // Проверка срабаTываений защиTы
unsigned long previousMillis2 = 0;   // TEN рабоTа
unsigned long previousMillis3 = 0;   // Таймаут асинхронного--
unsigned long previousMillis4 = 0;   // Выключение КОМПРЕССОРА--
unsigned long previousMillis5 = 0;   // РасчеT изменение скоросTи T6
//unsigned long previousMillis6 = 0;   // Запуск компрессора--
unsigned long previousMillis7 = 0;   // - Check Revers
unsigned long previousMillis8 = 0;   // ОTTайка TН ПВУ
unsigned long previousMillis9 = 0;   // Основной алгориTм
//unsigned long previousMillis10 = 0;  // TЭН воздушного блока
unsigned long previousMillis11 = 0;  // TЭН догрева ГВС
unsigned long previousMillis_toServer = 0;  // ОTправка данных на сервер
unsigned long previousMillis_initWifi = 0;  // ОTправка данных на сервер
unsigned long TenPoddona_Millis = 0;  // Начало дополнительного времени поддона (3мин.)
unsigned long T3_T2_delay_Millis = 0;  // Начало дополнительного времени поддона (3мин.)
unsigned long previousMillisPrint = 0; // Print_test

bool startREG, Flag_TurningOFF, FlagOtkat, Flag_Stop_OnFault , Flag_TenPoddona;
bool flagZashita1, flagZashita2 , flagZashita3, flagBreak, flagBreak_a, flagBreak_a2;
bool modeHeat = 1;
bool fstart, Flag_InitSTOP, Permit_toStart;
bool checkHz1, TenWork, Flag_OttaikaSTOP, flagOFF, Flag_OttaikaON;  // Flag_OttaikaON задаётся DefrostController (FSM)
float lastT6, speedT6,  speedGVS;
int co, cout7, cout8, wifi_count, BLE_count;
int counter_Comp1 = 0; //  Счетчик компрессор 1 в работе
int  count_STOP_OnFault = 0, count_Otkat, co10,  count_Mega = 0;
int co_erv ;
//float TempAmb, Current, TempModule;
bool flagArduino1, flagArduino2, flagArduino3, flagArduino4, flagArd;

bool flagSETUP = false;   //Не даеT запусTиTь пока прочTены  все парамеTры
bool FlagZashita_OK = false;  //Не даеT запусTиTь пока не проверены все защиTы
bool FlagZashita_3_OK = 0;
//bool Zashita_3_timeout_start = 0;
int Zashita_3_timeout_counter = 0;
bool Permit_Ottaika = true;
bool wifi = 0, wifi_permit = 0;
bool BLE_permit = 0;
String    SigLevel, to_server_string,  erv_s, comp1_s, RelaySet_s,  str, temp,  setHz;    //Для вывода в TесTах

int STOP_OnFault_Timer = 60;
char file_to_char[220];
int Set_Index = 0;
bool Conf_Cust , Conf_Eng_Soft,    Conf_Eng_Hard , Conf_Heat_Table, Conf_Cool_Table;
String raport = "ESP-32 Start";
String status = "starting";
int Mega_heap  = 0;
int modeHP_ONstart;
bool BLE_connect = 0;

// настройки для HA -
#include "ha_config.h"


#include <WiFi.h>
#include <HTTPClient.h>
#include <Update.h>
#include "FS.h"
#include "SD.h"
#include "SPI.h"
#include <string.h>
#include <GParser.h>
#include "GyverPID.h"

#include "eev_controller.h"
EEVController eev_controller;

// Контроллер оттайки на конечном автомате
#include "DefrostController.h"
DefrostController defrost_controller;

// Объявление из var.ino (порядок склейки .ino в скетче).
void Ottaika_STOP();

ControlOutput eev_control;
// Данные с датчиков
SensorData sensors;

#define MEGA_RESET_PIN 21
//#define FORMAT_SPIFFS_IF_FAILED true
HTTPClient http;
GyverPID regulator(0.1, 0.1, 0.1, 1000);
GyverPID regulator_T6(0.1, 0.1, 0.1, 1000);


//==BLE =========================================================
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEServer.h>
#include <BLE2902.h>

#define SERVICE_UUID           "6E400001-B5A3-F393-E0A9-E50E24DCCA9E" // UART service UUID
#define CHARACTERISTIC_UUID_RX "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
#define CHARACTERISTIC_UUID_TX "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"

BLEServer *pServer = NULL;
BLECharacteristic * pTxCharacteristic;
bool deviceConnected = false;
uint8_t txValue = 0;
char BleString[60];
String IN_data = "";
String  BLE_Data = "";

class MyServerCallbacks: public BLEServerCallbacks {
    void onConnect(BLEServer* pServer) {
      deviceConnected = true;
      BLE_connect = 1;
      Serial.println("BLE connected");
    };

    void onDisconnect(BLEServer* pServer) {
      deviceConnected = false;
    }
};

class MyCallbacks: public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *pCharacteristic) {
      String rxValue = pCharacteristic->getValue();

      if (rxValue.length() > 0)   {

          IN_data = "";

          for (int i = 0; i < rxValue.length(); i++)
          IN_data += (rxValue[i]);

            if (IN_data.indexOf("SetW=") >= 0) {
              ssid = IN_data.substring( 5, IN_data.indexOf(" ; ") );
              password = IN_data.substring( IN_data.indexOf(" ; ") + 3);
              Serial.println(ssid);
              Serial.println(password);
              String Set_str = "Wifi;" + ssid + ";" + password ;
              int str_len = Set_str.length() + 1;
              char Set_char_array[str_len];
              Set_str.toCharArray(Set_char_array, str_len); 
              deleteFile(SD, "/wifi.txt");
              writeFile(SD, "/wifi.txt", Set_char_array);                           
            }          


      }


    }


void writeFile(fs::FS &fs, const char * path, const char * message){
   Serial.printf("Writing file: %s\r\n", path);

   File file = fs.open(path, FILE_WRITE);
   if(!file){
      Serial.println("− failed to open file for writing");
      return;
   }
   if(file.print(message)){
      Serial.println("− file written");
   }else {
      Serial.println("− frite failed");
   }
}

void deleteFile(fs::FS &fs, const char * path){
   Serial.printf("Deleting file: %s\r\n", path);
   if(fs.remove(path)){
      Serial.println("− file deleted");
   } else {
      Serial.println("− delete failed");
   }
}

};

//==End of BLE==================================================



void setup() {
  Serial.begin(115200);
  // Serial2.begin(9600);
  Serial2.begin(9600, SERIAL_8N1, 16, 17);
  inputUART2.reserve(400);
  Serial.println(Start_greeting);
  //WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0); //disable brownout detector
  WiFi.mode(WIFI_STA);

  pinMode(12, OUTPUT);
  digitalWrite(12, LOW);  
  pinMode(MEGA_RESET_PIN, OUTPUT);    // Mega reset
  digitalWrite(MEGA_RESET_PIN, HIGH);

  co_erv = 0;

  // if(!SPIFFS.begin(FORMAT_SPIFFS_IF_FAILED)){
  //   Serial.println("SPIFFS Mount Failed");
  //   return;
  // }
 while(!SD.begin()){
    Serial.println(F("ERROR: SD card mount failed!"));
    delay(1000);
  }
  Serial.println("sd worked");

  listDir(SD, "/", 0);
  //deleteFile(SD, "/update.bin");

  StartingBLE();
  BLE_permit = 1;

  local_config ();

  if (readFile(SD, "/stID.txt")) {
  ParseSet(file_to_char);
  }
  if (readFile(SD, "/wifi.txt")) {
  ParseSet(file_to_char);
  }
  if (readFile(SD, "/custom.txt")) {
  ParseSet(file_to_char);
  }
   if (readFile(SD, "/eng_soft.txt")) {
  ParseSet(file_to_char);
  }
   if (readFile(SD, "/eng_hard.txt")) {
  ParseSet(file_to_char);
  }
  if (readFile(SD, "/heat_table.txt")) {
  ParseSet(file_to_char);
  }
  if (readFile(SD, "/cool_table.txt")) {
  ParseSet(file_to_char);
  }
  // Загружаем настройки из SD карты (после SD.begin())
  // loadMQTTConfig();

  // === ДОБАВЛЯЕМ ИНИЦИАЛИЗАЦИЮ HA === 
  if (HA_MQTT_ENABLED) {
    initWiFi();
    initMQTT();
  }


  modeHP_ONstart = modeHP;
  resetValues();

  if (SET_ON) {

   // calibERV();
    Permit_toStart = 1;

  }
  
  HZ1 = -1;
  Flag_OttaikaSTOP = 1;
  readArduinoParams();   //@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@2

  // Более мягкие коэффициенты для плавного регулирования
  regulator.Kp = 0.08;    // было 0.1 - уменьшаем для плавности
  regulator.Ki = 0.015;   // было 0.1 - значительно уменьшаем интегральную составляющую  
  regulator.Kd = 0.02;    // было 0.1 - уменьшаем производную
  regulator.setMode(ON_ERROR);
  regulator_T6.setMode(ON_RATE);
  regulator_T6.setDirection(NORMAL);
  regulator_T6.setLimits(0, 100);
  regulator_T6.setpoint = T_goal;

  
  if (modeHP == 1) {
    regulator.setDirection(NORMAL);
  } else if (modeHP == 2 ){
    regulator.setDirection(REVERSE);
  }
  // F1_max = 85; // для теста и проверки перекрываем local-config и SD-files eng_soft.txt
  // F1_min = 45;
  regulator.setpoint = T_goal;                     // сообщаем регуляTору TемпераTуру, коTорую он должен поддерживаTь
  regulator.setLimits(F1_min, F1_max); 

// Инициализация EEV контроллера
    eev_controller.initialize();
    
    // Настройка параметров из ваших переменных
    // eev_controller.setTargetSuperheat(KP_target); // из вашего кода: 6.0
    // eev_controller.setLimits(50, 250, 30); // eev_min_position, eev_max_position, eev_max_change
    // eev_controller.setPIDParams(eev_Kp, eev_Ki, eev_Kd); // из ваших переменных
    
    // Установка защитных параметров
    // (можно добавить методы в контроллер или использовать ваши переменные)
    // eev_controller.setSafetyParams(T_freeze, HP_danger_high, KP_danger_low);
    
    // Инициализация адаптивной уставки по наружной температуре
    eev_controller.resetAdaptiveSettings(st0);

humidity_target_min = 40.0;
humidity_target_max = 60.0;
humidity_hysteresis = 2.0;
airflow_min_health = 30;    // Минимальный санитарный воздухообмен 30%
airflow_max_limit = 80;     // Максимальный при контроле влажности 80%


  pinMode(0, INPUT_PULLUP);
}   //  End of SETUP



void loop() {

  if (millis() - previousMillis >= 166) {  // Основная рабоTа вTоричных сисTем

    previousMillis = millis();
    if (co == 1) {  // Реле
      sendRelaySet();

    } else if (co == 2) {  // Цифровые выходы
      sendDigitalOut();

    } else if (co == 3) {  //Аналоговые выходы
      sendAnalogOUT();

    } else if (co == 4) {  // Компрессор

      if (!compressorMqttPermit) {
        HZ1 = 0;
      }
      if (HZ1 == 0 && currentHz1 <=  F1_min) {   // при откате ниже F1_min выключаем
        HZ1 = -1;
      }
      sendComp1(HZ1);

    } else if (co == 5) {  // Основной регуляTор


      if (is_comp1 && !Flag_OttaikaON) {  // Синхронный компрессор инверTорный
        
        // ПРОВЕРКа СОСТОЯНИЯ EEV КОНТРОЛЛЕРА:
        if (startREG && eev_controller.isCompressorAllowedToChange(sensors) ) {

          counter_Comp1 += 1;

          regulator.input = st6;
         
          HZ1 = regulator.getResult();
          if (HZ1 > 100) {
            HZ1 = 100;
          }
         
          if (modeHP == 2 && st6 < T_goal && currentHz1 == 0) { 
            HZ1 = 0;
          }  // 

          if (modeHP == 1 && st6 > T_goal && currentHz1 == 0) { 
            HZ1 = 0;
          }  //       

          if (modeHP == 1 && st5 - T_goal > 3 && currentHz1 <= F1_min +1) {  //  Останов, если Т5 больше, а частота минимальная

                HZ1 = 0;

          }

          if (modeHP == 2 && T_goal - st5 > 3 && currentHz1 <= F1_min +1) {

                HZ1 = 0;

          }              

          if (counter_Comp1 > 120 && is_comp2 && !flagZashita3) {  // + Комп 2 асинхронный

              if (Permit_comp2 && FlagZashita_3_OK && (((st6 - T_goal) > 2 && modeHP == 2) ||  ((T_goal - st6) > 2 && modeHP == 1) )) {
                sR7 = 1;
              }

          }
          if ( ((st6 - T_goal) > 2 && modeHP == 1) ||  ((T_goal - st6) > 2 && modeHP == 2) )  {  //  Комп 2 асинхронный
              sR7 = 0;
          }

        }  
      }

      if (is_comp2 && !is_comp1 &&  !Flag_OttaikaON && !flagZashita3) {  // только Асинхронный компрессор 

          if ( ((st6 - T_goal) >= 0 && modeHP == 1) ||  ((T_goal - st6) >= 0 && modeHP == 2) )  {  //  Комп 2 асинхронный
              sR7 = 0;
          } else if (Permit_comp2 && FlagZashita_3_OK &&  (((st6 - T_goal) < 0 && modeHP == 1) ||  ((T_goal - st6) < 0 && modeHP == 2)) ) {
            sR7 = 1;
            }


      }

      if (!compressorMqttPermit) {
        HZ1 = 0;
        sR7 = 0;
      }

    } else if (co == 6 ) {  // ЭРВ  раз в 1 сек.

            workERV(); 
                     
    } else if (co == 7 ) {  // BLE check  раз в 1 сек.

        BLE_count += 1;

      if (BLE_count == 40  &&  !deviceConnected){

        StopBLE();
        wifi_permit = 1;
        BLE_permit = 0;

    
      }

      if (BLE_count == 180  && BLE_connect){

        StopBLE();
        wifi_permit = 1;
        BLE_permit = 0;     
     
      }      

    }

    co++;
    if (co >= 8) {
      co = 1;
      }

      if (BLE_permit) {

        BLE_Data = String(ssid) + " " + String(password);
        BLE_Data.toCharArray(BleString, sizeof(BleString));
        String stringBLE(BleString);
        pTxCharacteristic->setValue(stringBLE);
        pTxCharacteristic->notify();
      }

  }

  // === ДОБАВЛЯЕМ ИНТЕГРАЦИЮ HA === 
  // ==================== MQTT ОБРАБОТКА ====================
  if (HA_MQTT_ENABLED && wifi) {
    // 1. ПРОВЕРКА ПОДКЛЮЧЕНИЯ - по таймеру
    static unsigned long lastMQTTCheck = 0;
    if (millis() - lastMQTTCheck > 5000) { // Каждые 5 секунд
      if (!mqttClient.connected()) {
        reconnectMQTT();
      }
      lastMQTTCheck = millis();

      mqttClient.loop(); //  ОБРАБОТКА СООБЩЕНИЙ
    }   
    
    // 2. ОТПРАВКА ДАННЫХ - по таймеру  
    static unsigned long lastHASend = 0;
    if (millis() - lastHASend > 10000) { // Каждые 10 секунд
      sendMQTTData();
      lastHASend = millis();
    }

    static unsigned long lastAirflowUpdate = 0;
    if (millis() - lastAirflowUpdate >= 10000) {  // Каждые 10 секунд

        // Обновляем расчеты влажности
        updateHumidityCalculations();
        
        // Обновляем воздухообмен
        updateAirflow();  
        
        lastAirflowUpdate = millis();
    }

  }
  // -HA- 


  // if (millis() - previousMillisPrint >= 10000 ) {  
  //   previousMillisPrint = millis();
  //       Print_test();                              //  For tests ONLY @@@@@@@@@@@@@@@@@@@@@@@@@@
  // }

//========================================================================================================

  if ((millis() - previousMillis1 >= 1000) && (millis() > 10000)) {  // Проверка срабаTываений защиTы
    previousMillis1 = millis();
    
  handleUart2();

    flagZashita1 = 0;  // Cрочная защиTа
    flagZashita2 = 0;  // Мягкая защиTа
    flagZashita3 = 0;  //  Защита асинхронный

    errorCode = "";    
  
        if (flagBreak) {   //  обрывы температурных датчиков аварийный Мягкая защиTа
          flagZashita2 = 1;
          flagZashita3 = 1;
        }

       

          if (is_comp1) {  //    Comp 1 

              if (dig10) {

                flagZashita1 = 1;
                //errorCode += "Авария по пресосTаTу PL1" ;
                Serial.println("Авария по пресосTаTу PL1");
                RaportFill  ("Авария по пресосTаTу PL1");
              } 
              
              if (dig11) { 
                
                flagZashita1 = 1;
                //errorCode += "Авария по пресосTаTу PH1 ";
                Serial.println("Авария по пресосTаTу PH1");
                RaportFill  ("Авария по пресосTаTу PН1");

              } 

              if (isT8 &&  st8 > T8_max ) {   //  ЗащиTа T фреона Н
                flagZashita2 = 1;
                //errorCode += "Авария по T8 ";
                Serial.println("Авария по T8");
                RaportFill  ("Авария по Т8");
              } 

              if (isT4 && st4 < T4_min) {//  ЗащиTа T фреона L
                flagZashita2 = 1;
                //errorCode += "Авария по T4 ";
                Serial.println("Авария по T4");
                RaportFill  ("Авария по T4");
              }

          }


          if (is_comp2) {  //    Comp 2 

              if (dig12) {

                flagZashita3 = 1;
                //errorCode += "Авария по пресосTаTу PL1" ;
                Serial.println("Авария по пресосTаTу PL2");
                RaportFill  ("Авария по пресосTаTу PL2");
              } 
              
              if (dig13) { 
                
                flagZashita3 = 1;
                //errorCode += "Авария по пресосTаTу PH1 ";
                Serial.println("Авария по пресосTаTу PH2");
                RaportFill  ("Авария по пресосTаTу PH2");

              } 

              if (isT11 && st11 > T8_max) {   //  ЗащиTа T фреона Н
                flagZashita3 = 1;
                //errorCode += "Авария по T8 ";
                Serial.println("Авария по T11");
                RaportFill  ("Авария по Т11");
              } 

              if (isT10 && st10 < T4_min) {//  ЗащиTа T фреона L
                flagZashita3 = 1;
                //errorCode += "Авария по T4 ";
                Serial.println("Авария по T10");
                RaportFill  ("Авария по T10");
              }

          }


      // if (isT2 && st2 < T2_min ) {   // ЗащиTа по T2

      //   flagZashita1 = 1;
      //   flagZashita3 = 1;
      //   STOP_OnFault_Timer = T2_OnFaultTimer;
      //   Serial.println("Авария по T2 ");
      //   RaportFill  ("Авария по Т2");

      // } 

      if (dig9) {   //  ЗащиTа по даTчику проTока
        
        flagZashita1 = 1;
        flagZashita3 = 1;
        Serial.println("Авария по ДаTчику проTока");
        RaportFill  ("Авария по Датчику протока");

      } 

      if ( dig14) {   //  ЗащиTа по монитору сети
        
        flagZashita1 = 1;
        flagZashita3 = 1;
        STOP_OnFault_Timer = 180;
         Serial.println("Авария по монитору сети");
        RaportFill  ("Авария по монитору сети");

      } 
//   Далее  только "мягкие"  аварии  =================================================================


      if (isT0 && st0 < T0_min ) {  // диапазон T0         // ЗащиTа по наружному TемпераTуре
        //errorCode += "Авария по наржной TемпераTуре ";
        Serial.println("Авария по наружной температуре");
        RaportFill  ("Авария по наружной температуре");
        flagZashita2 = 1;
        flagZashita3 = 1;

      } 

      // if (isT6 && st6 > T6_max) {
      //   flagZashita2 = 1;
      //   flagZashita3 = 1;
      //   //errorCode += "Авария по T6 ";
      //   Serial.println("Авария по T6");
      //   RaportFill  ("Авария по T6");
      // }

      // if (isT6 && isT5 && (st6 - st5) > T6_T5_max) {
      //   flagZashita2 = 1;
      //   flagZashita3 = 1;
      //   Serial.println("Авария по T6-T5");
      //   RaportFill  ("Авария по T6-T5");
      // }        

      // if (isT2 && isT3 && (st3 - st2) > T3_T2_max) {
      //   flagZashita2 = 1;
      //   flagZashita3 = 1;
      //   RaportFill  ("Авария по T3-T2");
      //   Serial.println("Авария по T3-T2");
      // }  

      // if (0) {   //  ЗащиTа по даTчику проTока
      //   flagZashita2 = 1;
      //   flagZashita3 = 1;
      //   RaportFill  ("Авария по монитору сети");
      //   Serial.println("Авария по мониTору сеTи");
      // } 
    

    if (flagZashita1 ) {   //  ОбрабоTка защиT  Жесткая Авария

      if (!Flag_Stop_OnFault) {
          STOP_OnFault();
      }
      
    } else if (flagZashita2) {   //  Мягкая Авария
            FlagZashita_OK = false;
          if (currentHz1 > 0 && !FlagOtkat &&  !Flag_Stop_OnFault) {
            Serial.println("Запуск отката");
            count_Otkat = 0;
            FlagOtkat= 1;
            startREG = 0;
            counter_Comp1 = 0;        
            HZ1 = F1_min;
          }
        }
        
      else if (count_STOP_OnFault == 0 ){//   if OK
          Flag_Stop_OnFault = 0;
          FlagOtkat= 0;
          FlagZashita_OK = true;
    //     pump_start ();
    //     startREG = 1;
          if (!Permit_toStart) {
            startREG = 1;
          }

          // eev_controller.forceState(SystemState::STARTUP);
        }

// if (flagZashita1 || flagZashita2) {
//     // При срабатывании защит - сброс EEV контроллера
//     eev_controller.forceState(SystemState::SAFETY_HOLD);
    
//     // Закрываем EEV (как в старом коде)
//     sendERV(150); // или другое значение
//     currentERV += 150;
// }
//////////////////////////


    if (flagZashita3) {//  ОбрабоTка защиT  Асинхронный
      FlagZashita_3_OK = false;
      sR8 = 0;
      Zashita_3_timeout_counter = 0;
    }// else {FlagZashita_3_OK = 1;}

      Zashita_3_timeout_counter += 1;

      if (Zashita_3_timeout_counter == 60 && !FlagZashita_3_OK)  {
        FlagZashita_3_OK = 1;

      }



//////////      //  ОТКАТЫ

 
    if (FlagOtkat && !Flag_Stop_OnFault) {
      count_Otkat ++;
                                          Serial.println("Count_Otkat=" + String(count_Otkat));  //@@@@@@@@@@@@@@
    } else {
      count_Otkat = 0;   //  ?????????????????? 
    }

    if (FlagOtkat && count_Otkat == 60) {
//      FlagOtkat =0;          
      STOP_OnFault ();      
    }

//   if (Flag_Stop_OnFault && currentHz1 <= 0) {
    if (Flag_Stop_OnFault ) {
      
              Serial.println("count_STOP_OnFault=" + String(count_STOP_OnFault));  //@@@@@@@@@@@@@@
        count_STOP_OnFault ++ ;
    }

    if (count_STOP_OnFault == STOP_OnFault_Timer && SET_ON) {
      Serial.println("Пробное включение после аварий");
      count_STOP_OnFault = 0;

      STOP_OnFault_Timer = 60;
//      Flag_Stop_OnFault = 0;      
    }

      if (currentHz1 == 0) {T3_T2_delay_Millis = millis();}     //   ОБнуление таймера отсрочки дельты Т


      if (!sR7_before && sR7 ) {    // Проверка на таймаут асинхронного
        sR7_before = 1;
        previousMillis3 = millis();
        Permit_comp2 = 0;

      } else if ((millis() - previousMillis3) > comp2_timeout * 60000) {
          sR7_before = 0;
          Permit_comp2 = 1;       
      }

  }

//-----------    End of Fault_Check---------------------


  if (millis() - previousMillis2 >= 5000) {  //  TЭНы  догрева T6  +  Догрев Т6 от ЦО
    previousMillis2 = millis();

       if (TENs && TypeHP == 3 && modeHP == 1 &&  st0 < T0_min_to_Dogrev && sR6 ){

          sR2 = 1;
          sR1 = 1;

      }  else {

          sR2 = 0;
          sR1 = 0;

      }

        if (dogrevT6 && modeHP == 1) {   //Догрев Т6 от ЦО
          regulator_T6.input = st6;
          AnalogUstav4 = regulator_T6.getResult();
        }
        else {AnalogUstav4 = 0;}


  }     //       Конец  TЭНы  догрева     ---------------



if (millis() - previousMillis7 >= 5000){     // - Check Revers

  if (modeHP != modeHP_ONstart){

      startREG = 0;  // оTключаем регуляTор
      HZ1 = 0;
        if (currentHz1 < 3) {
          ESP.restart();
        }
  }
}


  if (millis() - previousMillis8 >= 1000 && SET_ON && Permit_Ottaika && TypeHP == 3 && FlagZashita_OK ) {  // ОTTайка Испарителя Рекуператора (FSM DefrostController)
    previousMillis8 = millis();

    static DefrostState prevDefrostState = DefrostState::HEATING;

    // Запрет компрессора по MQTT: прервать активную оттайку.
    if (!compressorMqttPermit && defrost_controller.getCurrentState() != DefrostState::HEATING) {
      Serial.println("MQTT: компрессор запрещён — останов оттайки");
      RaportFill("Оттайка остановлена: компрессор OFF по MQTT");
      Ottaika_STOP();
    }

    // 1. Условия запуска оттайки (по разнице T3–T2 и по суммарному обмерзанию)
    if (compressorMqttPermit && millis() - T3_T2_delay_Millis > 360000) {   // Запрет пока не войдёт в режим (6 мин)
      if (isT2 && isT3 && (st3 - st2) <= T3_T2_min && defrost_controller.getCurrentState() == DefrostState::HEATING && Permit_Ottaika_StartOnDeT) {
        Serial.println("Запрос оттайки по разнице температур (FSM)");
        RaportFill("Запрос оттайки по разнице температур (FSM)");
        defrost_controller.start();
      }
    }
    if (compressorMqttPermit && isT4 && checkDefrostNeeded(st4) && defrost_controller.getCurrentState() == DefrostState::HEATING && Permit_Ottaika_StartOnTimer) {
      Serial.println("Запрос оттайки по суммарному обмерзанию (FSM)");
      RaportFill("Запрос оттайки по суммарному обмерзанию (FSM)");
      defrost_controller.start();
    }
    if (currentHz1 > 0 || !is_comp1) {
      cout7++;
    }

    // 2. Входы для DefrostController: st6 = приток (внутр. теплообменник), st4 = фреон/испаритель (наруж.)
    DefrostInput din;
    din.indoorCoilTemp = st6;
    din.outdoorCoilTemp = st4;
    din.isCompressorRunning = (currentHz1 > 0);

    DefrostOutput dout = defrost_controller.update(millis(), din);

    DefrostState curDefrostState = defrost_controller.getCurrentState();
    if (curDefrostState != prevDefrostState) {
      Serial.println("Defrost FSM: " + getDefrostStateName(prevDefrostState) + " -> " + getDefrostStateName(curDefrostState));
      RaportFill("Defrost " + getDefrostStateName(curDefrostState));
      prevDefrostState = curDefrostState;
    }

    // Целевая позиция EEV для оттайки (EEVController в DEFROST ведёт EEV к этой позиции)
    eev_controller.setDefrostTargetPosition(dout.eevPosition);

    // 3. Применение выхода FSM к реле и компрессору
    // В обычном HEATING не трогаем HZ1: им управляет основной регулятор.
    // Иначе DefrostController может "замораживать" компрессор около 50%.
    if (dout.isDefrosting) {
      if (dout.compressorSpeed <= 0) {
        HZ1 = 0;
      } else if (dout.compressorSpeed <= 30) {
        HZ1 = F1_min;
      } else if (dout.compressorSpeed >= 80) {
        HZ1 = F1_max;
      } else {
        HZ1 = F1_min + (dout.compressorSpeed - 30) * (F1_max - F1_min) / 50;
      }
    }
    if (!compressorMqttPermit) {
      HZ1 = 0;
    }
    sR4 = dout.fourWayValve ? 1 : 0;
    sR5 = dout.indoorFan ? 1 : 0;
    sR6 = dout.outdoorFan ? 1 : 0;

    // Флаг оттайки для MQTT, airflow, eev_controller (defrost_mode).
    // Держим true до полного завершения FSM (до возврата в HEATING),
    // чтобы EEV не выходил из DEFROST раньше финальной фазы POST_DEFROST_WAIT.
    Flag_OttaikaON = (curDefrostState != DefrostState::HEATING);

    // Диагностика синхронизации Defrost FSM и EEV-контроллера (раз в 2 секунды).
    static unsigned long lastDefrostSyncLog = 0;
    if (millis() - lastDefrostSyncLog >= 2000) {
      lastDefrostSyncLog = millis();
      Serial.println(
        "SYNC Defrost=" + getDefrostStateName(curDefrostState) +
        ", Flag_OttaikaON=" + String((int)Flag_OttaikaON) +
        ", EEV=" + getStateName(eev_controller.getState())
      );
    }

    // ТЭН поддона (sR8): 3 мин после оттайки; cout8 — счётчик секунд для MQTT defrost/timer
    if (Flag_OttaikaON) {
      if (!Flag_TenPoddona) {
        cout8 = 0;
        sR8 = 1;
        TenPoddona_Millis = millis();
        Flag_TenPoddona = 1;
      } else {
        cout8++;
      }
    } else {
      if (Flag_TenPoddona && (millis() - TenPoddona_Millis) >= 180000) {
        sR8 = 0;
        Serial.println("ВЫКлючаем ТЭН поддона (FSM)");
        Flag_TenPoddona = 0;
      }
    }
    // EEV в оттайке: eev_controller в состоянии DEFROST ведёт позицию к dout.eevPosition (задано выше setDefrostTargetPosition).
  }       //   End of ОTTайка TН ПВУ


//   Start  &  Stop

  if (millis() - previousMillis9 >= 100) {  // Algorithm TH
    previousMillis9 = millis();
    if (SET_ON && currentHz1 <= 0 && FlagZashita_OK ) {  // Запуск

        if (Permit_toStart) {  // Первое включение ВКЛ

          resetValues();        //   Обнуление счетчиков и реле
          sR3 = 1;
          Serial.println("Открытие жалюзи");

          Permit_toStart = false;
          Permit_comp2 = 1;

        if (is_comp1) {

              Serial.println("Отработка ЭРВ");
              currentERV = 0;
              sendERV(-250);     // закрываем полностью
              Serial.println(erv_s);  //@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
              delay(10000);

              currentERV = 200;
              sendERV(200);   
              Serial.println(erv_s); 
              delay(5000);
           }      

          startHP();   //  Pumps and funs

          if (modeHP == 1) {                // режим "оTопление"
            Permit_Ottaika = true;   //Разрешение на рабоTу оTTайки
            sR4 = 0;                
          }

          if (modeHP == 2) {                // режим "охлаждение"
            sR4 = 1;                        // 4x ходовой
            Permit_Ottaika = false;               //ЗапреT на рабоTу оTTайки
          }

          modeHP_ONstart =  modeHP;
          Serial.println("Старт");

        }

      Flag_InitSTOP = true;




    } else if (SET_ON == false) {  // ВЫКЛ  извне

      Permit_toStart = true;
      Permit_comp2 = 0;
      HZ1 = 0;
      sR7 = 0;
      // if (currentHz1 <=  F1_min) {
      //   HZ1 = -1;
      // }
      if (Flag_InitSTOP) {  // первое выключение
        Flag_InitSTOP = false;
        Serial.println("Выключение TН");
        startREG = 0;
        counter_Comp1 = 0;
        Flag_TurningOFF = false;

        if (Flag_OttaikaON) {  // Если запущена оттайка — завершаем досрочно
          Serial.println("Завершение оттайки досрочно");
          flagOFF = 1;
          defrost_controller.stop();
          cout8 = 0;
          Flag_OttaikaON = 0;
          sR4 = 0;
        }
      }
      if (currentHz1 <= 0) {                        // Если компрессор окончаTельно оTключен
        if (millis() - previousMillis4 >= 15000) {  // Запускаем Tаймер 15 сек
          previousMillis4 = millis();
          if (Flag_TurningOFF) {
            switch (TypeHP) {
              case 0:  // Гео
                delay(15000);
                Serial.println("Выключение ");
                sR6 = 0;
                pumpIN = "0";
                delay(15000);
                sR5 = 0;
                pumpOUT = "0";
                // AnalogUstav1 = 0;
                // AnalogUstav2 = 0;
                break;
              case 1:  // воздушный
                fan = "0";
                sR13 = 0;
                break;
              case 3:  // Рекуп сTандарTный
 //               Serial.println("Выключение ВенTиляTоров");
                // AnalogUstav1 = 0;
                // AnalogUstav2 = 0;
                sR5 = 0;
                sR6 = 0;
                sR4 = 0;
                sR3 = 0;
 //                Serial.println("Закрытие жалюзи");
                break;

            }
          } else {
            Flag_TurningOFF = true;
          }
        }
      }
      startREG = 0;
      counter_Comp1 = 0;
      HZ1 = 0;
    }   
      //    End of SET_ON=false

 //   workBoiler();
  }

// ========================== Init Wifi  and BT
  if ((millis() - previousMillis_initWifi) >= 6000) {   //Timer_to_init wifi

      previousMillis_initWifi = millis();

      if (wifi) {

        wifi_count = 0;       
        
      } 

      else if (wifi_count == 10)  {
        ESP.restart();
      } 
      else if (wifi_permit){
        wifi_count += 1;
        initWiFi();

      }


  }
//-------------------------------------------------------------------  Data_send_to_server

  if ((millis() - previousMillis_toServer) >= ( Timer_to_server * 1100)) {   //Timer_to_server

      previousMillis_toServer = millis();

      if (wifi) {
    
        Send_data_to_server();

      }  
  
      if (millis() > 4000000000) {     // unsigned long limits
        ESP.restart();
      }
  
  }


}

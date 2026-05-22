void initSD() {
  bool sd = 1;
  while (sd) {
    if (SD.begin(5)) {
      Serial.println("SD карта - ОК");
      sd = 0;
    } else {
      delay(1000);
      if (co10 == 10) {
        co10 = 0;
        Serial.print("Restart ESP");
        ESP.restart();
      } else {
        Serial.print("SD карта не найдена  ");
        Serial.println(co10);
        co10++;
        //WiFi.begin(ssid, password);
      }
    }
  }
}
//------------------------------------------------------------------------


void sendRelaySet() {
  // if (!is_comp2) {
  //   sR9 = 0;
  // }

  // #mqtt подменяем sR3 если ручной режим
  bool damper_state = manual_damper_control ? manual_damper_state : sR3;

  String S;

  S = "RelaySet;";
  S = S + String(sR1) + ";";
  S = S + String(sR2) + ";";
  S = S + String(damper_state) + ";";
  S = S + String(sR4) + ";";
  S = S + String(sR5) + ";";
  S = S + String(sR6) + ";";
  S = S + String(sR7) + ";";
  S = S + String(sR8) + ";";
  S = S + String(sR9) + ";";
  S = S + String(sR10) + ";";
  S = S + String(sR11) + ";";
  S = S + String(sR12) + ";";
  S = S + String(sR13) + ";";
  S = S + String(sR14) + ";";
  Serial2.println(S);
  //Serial.println(S);
  RelaySet_s = S;
}


void sendDigitalOut() {
  String S;
  S = "digitalOut;";

  S = S + String(dig6) + ";";
  S = S + String(dig7) + ";";
  S = S + String(dig8) + ";";
//  S = S + String(dig9) + ";";

  Serial2.println(S);
  //Serial.println(S);
}
void sendERV(int step) {
  String S;
  S = "erv;";
  S = S + String(step) + ";";
  Serial2.println(S);
  Serial.println("SendERV");
  erv_s = String(step) + ":" + String(currentERV) ;    //  @@@@@@@@@@@@@@@@@@@@@@@@@@@
}
void sendAnalogOUT() {
  String S;
  uint8_t s1, s2, s3, s4;
  // if (SET_ON) {
  //   workAO1();
  //   workAO2();
  // } 
  
  if (sR5 == 0 ) {s1 = 0;}
  else {s1 = 255 * fan_v / 100;}

  if (sR6 == 0 ) {s2 = 0;} 
  else {s2 = 255 * fan_pr / 100;} 

  s3 = 0;//255 * AnalogUstav3 / 100;  
  s4 = 255 * AnalogUstav4 / 100; //  ЦО

  S = "analogOUT;";
  S = S + String(s1) + ";";
  S = S + String(s2) + ";";
  S = S + String(s3) + ";";
  S = S + String(s4) + ";";
  Serial2.println(S);
  //Serial.println(S);
}
void sendComp1(int HZ1) {
  if (!is_comp1) {
    HZ1 = 0;
  }
  String S;
  S = "COMP1;";
  S = S + String(HZ1) + ";";
  S = S + String(com_speed) + ";";
  Serial2.println(S);
  comp1_s = S;
}
void sendComp2(int HZ2) {
  String S;
  S = "COMP2;";
  S = S + String(HZ2) + ";";
  Serial2.println(S);
}


float calcTemp(float P) {  //Расчет температуры перегрева
  float T;
  int y, q1, q2, q3, q4, w;
  for (int i = 0; i <= 30; i++) {
    if (P < mas2[i]) {
      q1 = mas1[i] * 100;
      q2 = mas1[i - 1] * 100;
      q3 = mas2[i] * 100;
      q4 = mas2[i - 1] * 100;
      w = P * 100;
      y = map(w, q3, q4, q1, q2);
      T = float(y) / 100;
      break;  //прерываем for
    }
  }
  return T;
}

//-------------------------------------------------------------------------------------

void handleUart2() {

  while (Serial2.available()) {
    char inChar = (char)Serial2.read();
    
    // ЗАЩИТА ОТ ПЕРЕПОЛНЕНИЯ
    if (inputUART2.length() < 500) {  // Максимальный размер буфера
      inputUART2 += inChar;
    }
    
    if (inChar == '\n') {
      stringComplete = true;
    }
  }

  if (stringComplete) {

    // ОТЛАДОЧНАЯ ИНФОРМАЦИЯ
    // Serial.printf("[UART2] Received %d bytes\n", inputUART2.length());

    stringComplete = false;
    inputUART2.replace("\n", "");
    
    // ЗАЩИТА ОТ ПУСТЫХ СТРОК
    if (inputUART2.length() == 0) {
      inputUART2 = "";
      return;
    }
    
    int str_len = inputUART2.length() + 1;
    char char_array[str_len];
    inputUART2.toCharArray(char_array, str_len);
    GParser data(char_array, ';');
    int am = data.split();

    if (data.equals(0, "AnalogData")) {
      flagArduino1 = 1;

      AI1 = data.getInt(1);
      AI2 = data.getInt(2);
      AI3 = data.getInt(3);
      AI4 = data.getInt(4);

        if (data.getInt(5) == 1) {      //  Raport  Mega Start
          RaportFill ("Mega Start "); 
        }
      Mega_heap = data.getInt(6);         // Mega heap


//Serial.print("Mega Start ");Serial.println(data.getInt(5));  //@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
      if (is_PLo) {

          fPL = float(map(AI1, 190, 545, 0, 1400)) * 0.01;
          float T = calcTemp(fPL);
          OverheatData = st4 - T;

      } else if (isT2 && isT3) {
        // Расчет по разности температур воздуха через испаритель
        OverheatData = st3 - st2;  // st3 - st2 = нагрев воздуха
        fPL = 0;
      } else {
        // Резервное значение
        OverheatData = 5.0;
        fPL = 0;
      }

    } else if (data.equals(0, "TempData")) {
      flagArduino2 = 1;
      //Serial.println("Temp data recieved");
      st0 = data.getFloat(1);
      st1 = data.getFloat(2);
      st2 = data.getFloat(3);
      st3 = data.getFloat(4);
      st4 = data.getFloat(5);
      st5 = data.getFloat(6);
      st6 = data.getFloat(7);
      st7 = data.getFloat(8);
      st8 = data.getFloat(9);
      st9 = data.getFloat(10);
      st10 = data.getFloat(11);
      st11 = data.getFloat(12);

      flagBreak_a = 0;  // не задействовано со 110 версии
//      flagBreak_t2 = 0; //  Обрыв Т2
      flagBreak = 0;   // обрыв любого датчика кроме Т2
      errorCode = "";

      if (st0 == 202 && isT0) {flagBreak = 1; errorCode += "Обрыв датчика T0 "; }
      if (st1 == 202 && isT1) {flagBreak = 1; errorCode += "Обрыв датчика T1 "; }
      if (st2 == 202 && isT2) {flagBreak = 1; errorCode += "Обрыв датчика T2 "; }
      if (st3 == 202 && isT3) {flagBreak = 1; errorCode += "Обрыв датчика T3 "; }
      if (st4 == 202 && isT4) {flagBreak = 1; errorCode += "Обрыв датчика T4 "; }
      if (st5 == 202 && isT5) {flagBreak = 1;  errorCode += "Обрыв датчика T5 "; }
      if (st6 == 202 && isT6) {flagBreak = 1;  errorCode += "Обрыв датчика T6 "; }
      if (st7 == 202 && isT7) {flagBreak = 1;  errorCode += "Обрыв датчика T7 "; }
      if (st8 == 202 && isT8) {flagBreak = 1; errorCode += "Обрыв датчика T8 "; }
      if (st9 == 202 && isT9) {flagBreak = 1; errorCode += "Обрыв датчика T9 "; }
      if (st10 == 202 && isT10) {flagBreak = 1;   errorCode += "Обрыв датчика T10 "; }
      if (st11 == 202 && isT11) {flagBreak = 1;  errorCode += "Обрыв датчика T11 "; }

        Serial.println(errorCode);
        RaportFill  (errorCode);      



    } else if (data.equals(0, "DigitalData")) {
      flagArduino3 = 1;

      dig10 = data.getInt(1);
      dig11 = data.getInt(2);
      dig12 = data.getInt(3);
      dig13 = data.getInt(4);
      dig9 = data.getInt(5);
      dig14 = data.getInt(6);

    } else if (data.equals(0, "CompressorsData")) {
      flagArduino4 = 1;
      currentHz1 = data.getInt(1);
      // currentHz2 = data.getInt(2);
      cdrT = data.getInt(3);
      cdrI = data.getFloat(4);
      cdrTm = data.getInt(5);
      setHz = data.getInt(6);      
      //Serial.println("currentHz1 " + String(currentHz1));
    } else {

    }



    if (flagArduino1 && flagArduino2 && flagArduino3 && flagArduino4) {
      flagArd = 1;
      count_Mega = 0;
      flagArduino1 = 0;
      flagArduino2 = 0;
      flagArduino3 = 0;
      flagArduino4 = 0;

    } else {
      flagArd = 0;
    }

      data.restore();
      inputUART2 = "";


  }

    count_Mega ++;
  //  Serial.println(count_Mega);               //  @@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@

    if (count_Mega > 150) {

      count_Mega = 0;
      digitalWrite(MEGA_RESET_PIN, LOW);   //  Mega restart
      delay (1000);
      digitalWrite(MEGA_RESET_PIN, HIGH);
      RaportFill ("Mega ReStart");
      Serial.println("Mega ReStart");

    }

}

// End of handleUart2() ----------------------------------------------------

void Print_test() {

  String s_minutes;
  String s_seconds;

 
  unsigned long allSeconds=millis()/1000;
  int runHours= allSeconds/3600;
  int secsRemaining=allSeconds%3600;
  int runMinutes=secsRemaining/60;

  if (runMinutes > 9) {
    s_minutes = String(runMinutes);
    } else {
      s_minutes = "0" + String(runMinutes);
    }

  int runSeconds=secsRemaining%60;
  if (runSeconds > 9) {
    s_seconds = String(runSeconds);
    } else {
      s_seconds = "0" + String(runSeconds);
    }  
  String run_time = String(runHours) + ":" + s_minutes + ":" + s_seconds + "  ->  ";
  Serial.print(run_time);


    str = "PLf = ";
    str += String(fPL);
    str += "   T2 = " + String(st2) + "  T3 = "  + String(st3) + "  T4 = "  + String(st4) + "  T6 = " + String(st6)  + "  T8 = " + String(st8);
    str += "   ЭРВ = " + erv_s;
    str += "   Комп = " + String(HZ1) + " : " + String(setHz) + " : " + String(currentHz1);
    str += "   T_goal = " + String(T_goal);


    Serial.println(str);
  
}
//---------------------------------------------------------------------------------------


// Вспомогательная функция для отображения состояния
String getStateName(SystemState state) {
    switch(state) {
        case SystemState::IDLE: return "Ожидание";
        case SystemState::STARTUP: return "Запуск";
        case SystemState::STABILIZING: return "Стабилизация";
        case SystemState::RUNNING: return "Рабочий";
        case SystemState::FAULT: return "Авария";
        case SystemState::SAFETY_HOLD: return "Защита";
        case SystemState::ADAPTING: return "Адаптация";
        case SystemState::DEFROST: return "Оттайка";
        default: return "Неизвестно";
    }
}

/** Табличное EEV для охлаждения (cool_table, оси X_ax_cool / Y_ax_cool). Без delay в loop. */
void workERV_tableCool() {
  int X_column;
  int Y_row;
  int setERV;

  cool_N = 0;

  if (st6 >= X_ax_cool[6]) {
    X_column = 7;
  } else {
    for (int i = 0; i < 7; i++) {
      if (st6 < X_ax_cool[i]) {
        X_column = i;
        break;
      }
    }
  }

  if (st4 >= Y_ax_cool[4]) {
    Y_row = 5;
  } else {
    for (int i = 0; i < 5; i++) {
      if (st4 < Y_ax_cool[i]) {
        Y_row = i;
        break;
      }
    }
  }

  int cool_row_N = X_column + Y_row * 8 + 1;
  setERV = cool_table[cool_row_N];
  cool_N = cool_row_N;

  if (SET_ON == 0) {
    setERV = 400;
  }

  int dERV = setERV - currentERV;
  if (dERV != 0) {
    sendERV(dERV);
    currentERV += dERV;
    Serial.print("EEV cool_table N=");
    Serial.print(cool_N);
    Serial.print(" pos=");
    Serial.print(currentERV);
    Serial.print(" st6=");
    Serial.print(st6);
    Serial.print(" st4=");
    Serial.println(st4);
  }
}

/** Ручной EEV из HA: одна команда sendERV(dERV) до цели 0–250, как workERV_tableCool. */
void workERV_manual() {
  int setERV = constrain(manual_eev_target, EEV_MANUAL_POS_MIN, EEV_MANUAL_POS_MAX);
  int dERV = setERV - currentERV;
  if (dERV != 0) {
    sendERV(dERV);
    currentERV += dERV;
    Serial.print("EEV manual target=");
    Serial.print(setERV);
    Serial.print(" pos=");
    Serial.println(currentERV);
  }
}

void workERV() {

      static unsigned long lastEEVwork = 0;
      if (millis() - lastEEVwork < 1000) { // Каждую сек
        return;
      }
      lastEEVwork = millis();

      if (manual_eev_control && !Flag_OttaikaON) {
        workERV_manual();
        return;
      }

      if (modeHP == 2 && !Flag_OttaikaON) {
        workERV_tableCool();
        return;
      }

      // === ИСПОЛЬЗУЕМ НОВЫЙ АДАПТИВНЫЙ КОНТРОЛЛЕР EEV ===
                  
      // 1. Подготавливаем данные датчиков
      sensors.evaporator_out = st2;      // T2 - воздух после испарителя
      sensors.refrigerant_out = st4;     // T4 - фреон на выходе испарителя
      sensors.condenser_temp = st8;      // T8 - температура конденсатора
      sensors.supply_air = st6;          // T6 - температура приточного воздуха
      sensors.compressor_rpm = currentHz1;
      sensors.compressor_running = (currentHz1 > 0);
      sensors.system_enabled = SET_ON;
      sensors.mode = modeHP;             // 1=нагрев, 2=охлаждение
      sensors.defrost_mode = (bool)Flag_OttaikaON;
      sensors.target_temp = T_goal;
      sensors.outdoor_temp = st0;        // T0 - наружная температура
      sensors.ventilation_percent = fan_v; // скорость вытяжного вентилятора
      
      // 2. Обновляем нагрузку для адаптивной уставки
      // eev_controller.setLoadValues(fan_pr, currentHz1, st6 - T_goal);
      
      // 3. Вызываем основной метод контроллера
      eev_controller.update(sensors, eev_control);
      
      // 4. Получаем адаптивную уставку для отображения
      float adaptive_target_sh = eev_controller.getAdaptiveTargetSH();
      float current_sh = st2 - st4;
      // 5. Применяем коррекцию EEV
      if (eev_control.eev_correction != 0) {
          // eev_correction = constrain(eev_correction, -30, 30);
          
          sendERV(eev_control.eev_correction);
          currentERV += eev_control.eev_correction;
          // currentERV = eev_controller.getCurrentEEVPosition();
          
          // Логирование

          SystemState eev_state = eev_controller.getState();
          
          Serial.println("🎛️ EEV Контроллер: ");
          Serial.println("   Состояние: " + getStateName(eev_state));
          Serial.println("   Текущий SH: " + String(current_sh, 1) + "°C");
          Serial.println("   Целевой SH: " + String(adaptive_target_sh, 1) + "°C");
          Serial.println("   Коррекция: " + String(eev_control.eev_correction));
          Serial.println("   Позиция: " + String(currentERV));
          
          if (eev_control.safety_triggered) {
              Serial.println("   ⚠️ Сработала защита: " + eev_control.status_message);
          }
          // Serial.println("🎛️ EEV: KP=" + String(adaptive_target_sh, 1) + 
          //             "°C, T_cond=" + String(st8, 1) + 
          //             "°C, correction=" + String(eev_control.eev_correction) +
          //             ", position=" + String(currentERV));
      } else {  // Стабильная работа
          // Serial.println("🎛️ EEV: Стабильно. Состояние: " + getStateName( eev_controller.getState() ) );
          // Serial.println("SH=" + String(st2-st4, 1) + 
                  // "°C, цель=" + String(adaptive_target_sh, 1) + "°C");
      }

}

void workERV_old() {

    if (co_erv == 5) {    //секундный счетчик
 

      Serial.println("workERV");

      int dERV;

      if (ERV_mode == 1) {   //  ПО таблице

        int X_column;
        int Y_row;  

        if (modeHP == 1 && !Flag_OttaikaON) {                // режим "оTопление" рабочий
        
          heat_N = 0;
          if (st4 >= X_ax_heat[6]) {

            X_column = 7;

          }     else {

                for (int i = 0; i <  7; i++) {


                  if (st4 < X_ax_heat[i]) {
                    
                    X_column = i;
                    break;  //прерываем for

                  }

                }
                
              }



          if (st6 >= Y_ax_heat[4]) {

            Y_row = 5;

          }     else {

                for (int i = 0; i <  5; i++) {


                  if (st6 < Y_ax_heat[i]) {
                    
                    Y_row = i;
                    break;  //прерываем for

                  }

                }
                
              }          

          int heat_row_N = X_column + Y_row * 8 + 1;
          setERV = heat_table[heat_row_N];
          heat_N = heat_row_N;
        }


        else if (modeHP == 2 || Flag_OttaikaON) {                // режим "Охлаждение"  или  Отопление-оттайка

          cool_N = 0;
          if (st6 >= X_ax_heat[6]) {

            X_column = 7;

          }     else {

                 for (int i = 0; i <  7; i++) {


                  if (st6 < X_ax_heat[i]) {
                    
                    X_column = i;
                    break;  //прерываем for

                  }

                }
                
              }



          if (st4 >= Y_ax_heat[4]) {

            Y_row = 5;

          }     else {

                for (int i = 0; i <  5; i++) {


                  if (st4 < Y_ax_heat[i]) {
                    
                    Y_row = i;
                    break;  //прерываем for

                  }

                }
                
              }          

          int cool_row_N = X_column + Y_row * 8 + 1;
          setERV = cool_table[cool_row_N];
          cool_N = cool_row_N;
        }

          if (SET_ON == 0) {
            setERV = 400;
          }

          dERV =  setERV - currentERV;

          if (dERV != 0  ) {

          sendERV(dERV);
          delay(2000);


           currentERV = currentERV + dERV;          
          }

        


            //-----------------------------------   ERV Sposob 2

      } else if (ERV_mode == 2) {   // ПО перегреву - ЗАМЕНЯЕМ на PID
              if (SET_ON == 0) {
                  setERV = 400;
                  dERV = setERV - currentERV;
                  if (dERV != 0) {
                      sendERV(dERV);
                      delay(2000);
                      currentERV = currentERV + dERV;
                  }
              } else {
                  if (currentHz1 > 0 ) { 
                      // === ИСПОЛЬЗУЕМ НОВЫЙ АДАПТИВНЫЙ КОНТРОЛЛЕР EEV ===
                  
                      // 1. Подготавливаем данные датчиков
                      sensors.evaporator_out = st2;      // T2 - воздух после испарителя
                      sensors.refrigerant_out = st4;     // T4 - фреон на выходе испарителя
                      sensors.condenser_temp = st8;      // T8 - температура конденсатора
                      sensors.supply_air = st6;          // T6 - температура приточного воздуха
                      sensors.compressor_rpm = currentHz1;
                      sensors.compressor_running = (currentHz1 > 0);
                      sensors.system_enabled = SET_ON;
                      sensors.mode = modeHP;             // 1=нагрев, 2=охлаждение
                      sensors.target_temp = T_goal;
                      sensors.outdoor_temp = st0;        // T0 - наружная температура
                      
                      // 2. Обновляем нагрузку для адаптивной уставки
                      // eev_controller.setLoadValues(fan_pr, currentHz1, st6 - T_goal);
                      
                      // 3. Вызываем основной метод контроллера
                      eev_controller.update(sensors, eev_control);
                      
                      // 4. Получаем адаптивную уставку для отображения
                      float adaptive_target_sh = eev_controller.getAdaptiveTargetSH();
                      float current_sh = st2 - st4;
                      // 5. Применяем коррекцию EEV
                      if (eev_control.eev_correction != 0) {
                          // eev_correction = constrain(eev_correction, -30, 30);
                          
                          sendERV(eev_control.eev_correction);
                          currentERV += eev_control.eev_correction;
                          // currentERV = eev_controller.getCurrentEEVPosition();
                          
                          // Логирование

                          SystemState eev_state = eev_controller.getState();
                          
                          Serial.println("🎛️ EEV Контроллер: ");
                          Serial.println("   Состояние: " + getStateName(eev_state));
                          Serial.println("   Текущий SH: " + String(current_sh, 1) + "°C");
                          Serial.println("   Целевой SH: " + String(adaptive_target_sh, 1) + "°C");
                          Serial.println("   Коррекция: " + String(eev_control.eev_correction));
                          Serial.println("   Позиция: " + String(currentERV));
                          
                          if (eev_control.safety_triggered) {
                              Serial.println("   ⚠️ Сработала защита: " + eev_control.status_message);
                          }
                          // Serial.println("🎛️ EEV: KP=" + String(adaptive_target_sh, 1) + 
                          //             "°C, T_cond=" + String(st8, 1) + 
                          //             "°C, correction=" + String(eev_control.eev_correction) +
                          //             ", position=" + String(currentERV));
                      } else {  // Стабильная работа
                          Serial.println("🎛️ EEV: Стабильно, SH=" + String(st2-st4, 1) + 
                                  "°C, цель=" + String(adaptive_target_sh, 1) + "°C");
                      }

                  }

              }
      }
      co_erv = 0;

    } else {
        co_erv += 1;
        erv_s = "0:" + String(currentERV) ;

    }    

}


//---------------------------------------------------------
// Оттайка: обёртки для совместимости; основная логика — DefrostController (FSM) в recup_124.ino

void Ottaika_START() {
  defrost_controller.start();
}

void Ottaika_STOP() {
  defrost_controller.stop();
  Flag_OttaikaON = 0;
  sR4 = 0;
  sR5 = 1;
  sR6 = 1;
  cout8 = 0;
  TenPoddona_Millis = millis();
  Flag_TenPoddona = 1;
}

//---------------------------------------------------------


void resetValues() {    //   Обнуление счетчиков и реле

  co = 0;
  cout7 = 0;
  cout8 = 0;
  count_STOP_OnFault = 0;
  count_Otkat = 0;
  sR1 = 0;
  sR2 = 0;
  sR3 = 0;
  sR4 = 0;
  sR5 = 0;
  sR6 = 0;
  sR7 = 0;
  sR8 = 0;
  sR9 = 0;
  sR10 = 0;
  sR11 = 0;
  sR12 = 0;
  sR13 = 0;
  sR14 = 0;
  //maxFtemp = F1_max;
 
}

//--END of resetValues()  ---------------------------------------



void readArduinoParams() {
  Serial.println("Starting read Arduino ");

  while (!flagArd) {
    delay (100);
    handleUart2();
  }
  Serial.println("Параметры с Ардуино прочтены");
}
//-----------------------------------------------------------------

void startHP() {

      startREG = true;

  switch (TypeHP) {


    case 3:  // Рекуп стандартный
      Serial.println("Рекуператор");
      Serial.println("Включение Вентиляторов");

      sR3 = 1;  //Воздушные клапана

      sR5 = 1;
      sR6 = 1;

      break;

  }
    // EEV контроллер в режим запуска
    eev_controller.forceState(SystemState::STARTUP);

}

//---------------------

  void  STOP_OnFault() {
      FlagZashita_OK = 0; 
        Serial.println("Аварийное выключение");
      startREG = 0;
      HZ1 = -1;
      Flag_Stop_OnFault = 1;
      count_Otkat = 0;
      count_STOP_OnFault = 1;

      // При авариях нельзя оставлять DEFROST-состояние “залипшим”.
      // DefrostController.update() может больше не вызываться, поэтому EEV будет ориентироваться
      // на Flag_OttaikaON (через sensors.defrost_mode). Явно гасим defrost/тэн/таймер и останавливаем FSM.
      Flag_OttaikaON = 0;
      cout8 = 0;
      Flag_TenPoddona = 0;
      sR8 = 0;
      defrost_controller.stop();

      if (currentHz1 == 0 && modeHP == 1) {
        sR4 = 0;
      }      
    // Возвращаем EEV контроллер в нормальный режим
    eev_controller.forceState(SystemState::IDLE);


  }
//----------------------------

void RaportFill (String raport_plus){

  String devider = " | ";

  if (raport == ""){
    devider = "";
  }

  if (raport.indexOf(raport_plus) == -1){
    raport += devider;
    raport += raport_plus;
  }

 // Serial.println(raport);
}

// Функция для проверки необходимости разморозки
// На входе: текущая температура фреона низкого давления
// Возвращает: true если температура ниже -1°C более 40 минут
// bool checkDefrostNeeded(float refrigerant_temp) {
//     static unsigned long start_time = 0;
//     static bool timer_active = false;
    
//     if (refrigerant_temp < -1.0f) {
//         if (!timer_active) {
//             timer_active = true;
//             start_time = millis();
//         }
//         Serial.println( millis() - start_time );
//         // return (millis() - start_time > Timer_OttaikaSTART * 60); // 30 минут
//         return (millis() - start_time > 2400000UL); // 40 минут
//     } else {
//         timer_active = false;
//         start_time = 0;
//         return false;
//     }
// }


// Функция для проверки необходимости разморозки с двойным счетчиком
bool checkDefrostNeeded(float refrigerant_temp) {
    static unsigned long low_temp_start = 0;     // Начало интервала T < -1°C
    static unsigned long high_temp_start = 0;    // Начало интервала T >= -1°C
    static bool low_temp_active = false;
    static bool high_temp_active = false;
    
    if (refrigerant_temp < -0.5f) {
        // Низкая температура
        if (!low_temp_active) {
            low_temp_active = true;
            low_temp_start = millis();
            high_temp_active = false;  // Сбрасываем счетчик высокой температуры
            high_temp_start = 0;
        }
        
        // Проверяем, накопилось ли 40 минут низкой температуры
        if (millis() - low_temp_start > 2400000UL) { // 40 минут
            low_temp_active = false;
            low_temp_start = 0;
            return true; // Требуется разморозка
        }
    } else {
        // Высокая температура (выше -1°C)
        if (!high_temp_active) {
            high_temp_active = true;
            high_temp_start = millis();
        }
        
        // Если высокая температура держится более 5 минут
        if (millis() - high_temp_start > 300000UL) { // 5 минут
            // Сбрасываем счетчик низкой температуры
            low_temp_active = false;
            low_temp_start = 0;
            high_temp_active = false;
            high_temp_start = 0;
        }
    }
    
    return false;
}


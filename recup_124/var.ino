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




void workERV() {

    if (co_erv == 15) {    //секундный счетчик
 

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
                    // === НОВЫЙ АЛГОРИТМ УПРАВЛЕНИЯ EEV ===
        
                    // 🔒 ЗАЩИТНЫЕ ПРОВЕРКИ (высший приоритет)
                    if ( st2 <= T_freeze) {
                        Serial.println("❄️ EEV: Защита от замерзания! Закрыть 50");
                        sendERV(50);
                        currentERV += 50;
                        co_erv = 0;
                        return;
                    }
                    
                    if ( st8 >= HP_danger_high) {
                        Serial.println("🔥 EEV: Опасная температура! Закрыть 30");
                        sendERV(30);
                        currentERV += 30;
                        co_erv = 0;
                        return;
                    }
                    
                    // Расчет качественного перегрева
                    float KP = 0;

                    KP = st2 - st4;  // T_возд_после - T_фреон_вых
                    
                    if (KP <= KP_danger_low) {
                        Serial.println("⚠️ EEV: Опасный низкий перегрев! Закрыть 20");
                        sendERV(20);
                        currentERV += 20;
                        co_erv = 0;
                        return;
                    }

                    // 📊 ОСНОВНОЙ АЛГОРИТМ РЕГУЛИРОВАНИЯ
                    int eev_correction = 0;
                                        
                    // Регулирование по перегреву
                    if (KP > 8.2) {
                        eev_correction += 5;  // Слишком большой перегрев - закрыть
                        Serial.println("📈 EEV: Большой перегрев +5");
                    } else if (KP < 3.5) {  // стабильно <= 4 гр вых - фреон. вых-вх около 9 макс
                        eev_correction -= 5;  // Слишком маленький перегрев - открыть
                        Serial.println("📉 EEV: Малый перегрев -5");
                    }
                    
                    // Регулирование по температуре конденсатора
                    // 🔽 НОВАЯ ЛОГИКА: Компрессор на минимуме и перегрев притока
                    if (currentHz1 <= F1_min + 1 && st6 > T_goal + 1) {
                        // Компрессор на минимальных оборотах, температура превышена
                        // !!! игнор коррекции KP
                        eev_correction = 1;  // Закрываем EEV для снижения производительности
                        Serial.println("🎯 EEV: Компрессор на минимуме, превышение температуры! Закрыть 1");
                    } else {
                        if (st8 > HP_target_high) {
                            eev_correction += 8;  // Высокая температура - закрыть
                            Serial.println("🔥 EEV: Высокая T конденсатора +8");
                        } else if (st8 < HP_target_low) {
                            eev_correction -= 3;  // Низкая температура - открыть
                            Serial.println("❄️ EEV: Низкая T конденсатора -3");
                        }
                    }
                    
                    
                    // Применение коррекции
                    if (eev_correction != 0) {
                        eev_correction = constrain(eev_correction, -30, 30);
                        // if ( 170 <= (currentERV + eev_correction) <= 430) {
                          sendERV(eev_correction);
                          currentERV += eev_correction;
                        // }
                        // currentERV = constrain(currentERV, 200, 400);
                        
                        Serial.println("🎛️ EEV: KP=" + String(KP, 1) + 
                                    "°C, T_cond=" + String(st8, 1) + 
                                    "°C, correction=" + String(eev_correction) +
                                    ", position=" + String(currentERV));
                    } else {
                        Serial.println("🎛️ EEV: Стабильно KP=" + String(KP, 1) + 
                                    "°C, T_cond=" + String(st8, 1) + "°C");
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

   
      if (Flag_OttaikaON) {     //  Выключение оттайки если была
      Flag_OttaikaON = 0;  
      Flag_OttaikaSTART = 0; 
      Flag_OttaikaSTOP = 1;
      // AnalogUstav2 = voltageMaxRPM2;
      sR6 = 1;
      fan2 = "1";
      cout8 = 0;     
      cout7 = 0;
      TenPoddona_Millis = millis();
      Flag_TenPoddona = 1;       
      T3_T2_delay_Millis = millis();      
      }

      if (currentHz1 == 0 && modeHP == 1) {
        sR4 = 0;
      }      


  }
//----------------------------

void Ottaika_START () {

      Flag_OttaikaON = 1;  
      Flag_OttaikaSTART = 1;  //команда запуска оTTайки
      Flag_OttaikaSTOP = 0;
      // AnalogUstav2 = voltageMinRPM2;
      sR6 = 0;
      fan2 = "0";
//      startREG = 0;  // оTключаем регуляTор
      HZ1 = 0;
      tenDog2 = "0";
      sR2 = 0;
      tenDog1 = "0";
      sR1 = 0;
      sR7 = 0;             // COMP 2 OFF
      compWork2 = "0";
      cout8 = 0;      

}
//======================================
void Ottaika_STOP (){

      Flag_OttaikaON = 0;  
      Flag_OttaikaSTART = 0; 
      Flag_OttaikaSTOP = 1;
      if (!is_comp1) {delay(4000);}
      sR4 = 0;      
      sR6 = 1;

 //     if (Permit_comp2)  {sR7 = 1; }            // COMP 2 ON
      cout8 = 0;     
      cout7 = 0;
      TenPoddona_Millis = millis();
      Flag_TenPoddona = 1;       
      T3_T2_delay_Millis = millis();

}
//======================================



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


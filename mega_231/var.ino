void SendTempData() {  //чтение и отправка на ЕСП
  ReadTempData();
  String S;
  S = "TempData;";
  S = S + st0 + ";";
  S = S + st1 + ";";
  S = S + st2 + ";";
  S = S + st3 + ";";
  S = S + st4 + ";";
  S = S + st5 + ";";
  S = S + st6 + ";";
  S = S + st7 + ";";
  S = S + st8 + ";";
  S = S + st9 + ";";
  S = S + st10 + ";";
  S = S + st11 + ";";
  Serial3.println(S);
  //Serial.println(S);
}
void SendAnalogInputData() {
  String S;
  AI1 = analogRead(AnalogPIN4);  //PL
  AI2 = analogRead(AnalogPIN3);  //PH
  AI3 = analogRead(AnalogPIN2);
  AI4 = analogRead(AnalogPIN1);
  S = "AnalogData;";
  S = S + String(AI1) + ";";
  S = S + String(AI2) + ";";
  S = S + String(AI3) + ";";
  S = S + String(AI4) + ";";
  S = S + String(Mega_Start) + ";";    // Mega restart report
  S = S + String(freeRam()) + ";";      // Mega heap report
  Serial3.println(S);
  //Serial.println(S);
}
void SendDigitalInputData() {
  String S;
  bool D9 = digitalRead(pinD9);
  bool D10 = digitalRead(pinD10);
  bool D11 = digitalRead(pinD11);
  bool D12 = digitalRead(pinD12);
  bool D13 = digitalRead(pinD13);
  bool D14 = digitalRead(pinD14);
  S = "DigitalData;";
  S = S + String(D10) + ";";
  S = S + String(D11) + ";";
  S = S + String(D12) + ";";
  S = S + String(D13) + ";";
  S = S + String(D9) + ";";
  S = S + String(D14) + ";";
  Serial3.println(S);
}
void SendCompressorsData() {
  String S;
  S = "CompressorsData;";
  S = S + String(currentHz1) + ";";
  S = S + String(currentHz2) + ";";
  S = S + String(TAmb) + ";";
  S = S + String(IDriver) + ";";
  S = S + String(TempModule) + ";";
  S = S + String(setHz) + ";";
  S = S + String(Flow,4) + ";";
  S = S + String(Power) + ";";
  Serial3.println(S);
  //currentHz1=0;
  //currentHz2=0;
}

void initAnalogInputs() {  // Инициализация портов
  pinMode(AnalogPIN1, INPUT);
  pinMode(AnalogPIN2, INPUT);
  pinMode(AnalogPIN3, INPUT);
  pinMode(AnalogPIN4, INPUT);
}
// void serialEvent2() {  //ESP UART
//                        // parsingWorkData();
// }
void initDigitalOutputs() {
  pinMode(R1, OUTPUT);
  pinMode(R2, OUTPUT);
  pinMode(R3, OUTPUT);
  pinMode(R4, OUTPUT);
  pinMode(R5, OUTPUT);
  pinMode(R6, OUTPUT);
  pinMode(R7, OUTPUT);
  pinMode(R8, OUTPUT);
  pinMode(R9, OUTPUT);
  pinMode(R10, OUTPUT);
  pinMode(R11, OUTPUT);
  pinMode(R12, OUTPUT);
  pinMode(R13, OUTPUT);
  pinMode(R14, OUTPUT);
}
void initDigitalInputs() {
  pinMode(pinD9, INPUT_PULLUP);
  pinMode(pinD10, INPUT_PULLUP);
  pinMode(pinD11, INPUT_PULLUP);
  pinMode(pinD12, INPUT_PULLUP);
  pinMode(pinD13, INPUT_PULLUP);
  pinMode(pinD14, INPUT_PULLUP);
}
void ReadTempData() {  //чтение и отправка на ЕСП
  ft0 = readDS(ds1);
  ft1 = readDS(ds2);
  ft2 = readDS(ds3);
  ft3 = readDS(ds4);
  ft4 = readDS(ds5);
  ft5 = readDS(ds6);
  ft6 = readDS(ds7);
  ft7 = readDS(ds8);
  ft8 = readDS(ds9);
  ft9 = readDS(ds10);
  ft10 = readDS(ds11);
  ft11 = readDS(ds12);

  st0 = String(ft0);
  st1 = String(ft1);
  st2 = String(ft2);
  st3 = String(ft3);
  st4 = String(ft4);
  st5 = String(ft5);
  st6 = String(ft6);
  st7 = String(ft7);
  st8 = String(ft8);
  st9 = String(ft9);
  st10 = String(ft10);
  st11 = String(ft11);
}
float readDS(OneWire ds) {  //чтение температурных датчиков
  byte data[2];
  float temperature;             // Место для значения температуры
  
  if (ds.reset()) {              // Начинаем взаимодействие со сброса всех предыдущих команд и параметров
    ds.write(0xCC);           // Даем датчику DS18b20 команду пропустить поиск по адресу. В нашем случае только одно устрйоство
    ds.write(0x44);           // Даем датчику DS18b20 команду измерить температуру. Само значение температуры мы еще не получаем - датчик его положит во внутреннюю память
    delay(2);
    ds.reset();  // Теперь готовимся получить значение измеренной температуры
    ds.write(0xCC);
    ds.write(0xBE);  // Просим передать нам значение регистров со значением температуры
    // Получаем и считываем ответ
    data[0] = ds.read();  // Читаем младший байт значения температуры
    data[1] = ds.read();  // А теперь старший
    temperature = ((data[1] << 8) | data[0]) * 0.0625;
    return temperature;
  }   
  else {
    temperature = 202;
    return temperature;    

  }
}
void CompOff1() {
  byte array[] = { 0x01, 0x06, 0x03, 0xE9, 0x00, 0x00, 0x58, 0x7A };  // Команда выключения
  Serial1.write((byte *)array, sizeof(array));                        //Отправка команды                                                //задержка 100мс
  //Serial.println("Остоновка компрессора");
}
void CompOn1(int hz) {
  //Serial.println(hz);
  if (hz == 0 && currentHz1 <= 1) {
    CompOff1();
  }
  int Q = 60 * hz;
  uint16_t B = Q / 256;
  uint16_t C = Q % 256;
  char array1[] = { 0x01, 0x06, 0x03, 0xEA, B, C };
  uint16_t CRC = ModRTU_CRC(array1, 6);
  uint16_t D = CRC >> 8;
  uint16_t F = CRC % 256;
  byte array2[] = { 0x01, 0x06, 0x03, 0xEA, B, C, F, D };
  Serial1.write((byte *)array2, sizeof(array2));
}


void onComp() {
  byte array0[] = { 0x01, 0x06, 0x03, 0xE9, 0x00, 0x01, 0x99, 0xBA };  // включаем КОМПРЕССОР
  Serial1.write((byte *)array0, sizeof(array0));
}


void CompWork1(int hz) {

  // if (currentHz1 == 0) {
  //   millis_0hz = millis();
  // }
  uint16_t deltaTime = (millis( ) - previousMillis2)  ;
  previousMillis2 = millis();

  if (currentHz1 < hz) {  // Разгон

  setHz = setHz + com1_speed * deltaTime / 1000;
 //   millis_accel = millis() - millis_0hz;

    // if (millis_accel < 15000 && setHz > 20 ) {return;}
    // else if (millis_accel > 15000  &&  millis_accel < 74000 && setHz >30 )  {return;}    //   разгон по графику
    // else if (millis_accel > 78000  &&  millis_accel < 138000 && setHz >40 )  {return;}
    // else if (millis_accel > 142000  &&  millis_accel < 320000 && setHz >50 )  {return;}
    // else if (millis_accel > 324000  &&  millis_accel < 386000 && setHz >60  )  {return;}
    // else if (millis_accel > 390000  &&  millis_accel < 450000 && setHz >70  )  {return;}
    // else if (millis_accel > 454000  &&  millis_accel < 510000 && setHz >80 )  {return;}    
    // else if (millis_accel < 600000) {
    //   setHz = setHz + 2;
    // }
    // else {
    //   setHz = setHz + 5;
    // }

    if (setHz >= hz) {
      setHz = hz;
    }

  }
  
  if (currentHz1 > hz) {  // Откат

  setHz = setHz - com1_speed * deltaTime / 1000;

    if (setHz <= hz) {
      setHz = hz;
    }
  }

  if (hz == -1) { setHz = 0;} // немедленный останов
  if (hz >= CompHzLimit) { setHz = CompHzLimit;} // потолок

  CompOn1(setHz);

}

// void CompWork1(int hz) {       //--   Old version
//   if (currentHz1 < hz) {  // Разгон
//     if (currentHz1 < 30) {
//       setHz = setHz + 5;
//     } else if (currentHz1 >= 30) {
//       setHz = setHz + 1;
//     }

//     if (setHz >= hz) {
//       setHz = hz;
//     }

//   } else {  // Откат
//     if (currentHz1 < 30) {
//       setHz = 0;
//     } else if (currentHz1 > hz + 1) {  // +1 для сглаживаний
//       setHz = setHz - 2;
//     }
//     if (setHz <= hz) {
//       setHz = hz;
//     }
//   }
//   CompOn1(setHz);
// }






uint16_t ModRTU_CRC(byte buf[], int len) {  //Калькуляция контрольной суммы
  uint16_t crc = 0xFFFF;
  for (int pos = 0; pos < len; pos++) {
    crc ^= (uint16_t)buf[pos];  // XOR byte into least sig. byte of crc

    for (int i = 8; i != 0; i--) {  // Loop over each bit
      if ((crc & 0x0001) != 0) {    // If the LSB is set
        crc >>= 1;                  // Shift right and XOR 0xA001
        crc ^= 0xA001;
      } else        // Else LSB is not set
        crc >>= 1;  // Just shift right
    }
  }
  // Note, this number has low and high bytes swapped, so use it accordingly (or swap bytes)
  return crc;
}

void parsingWorkData() {
  while (Serial3.available()) {
    char inChar = (char)Serial3.read();
    //Serial.println(inChar);
    inputUART2 += inChar;
    if (inChar == '\n') {
      stringComplete = true;
    }
  }
  if (stringComplete) {
    //Serial.println(inputUART2);
    stringComplete = false;
    inputUART2.replace("\n", "");
    int str_len = inputUART2.length() + 1;
    char char_array[str_len];
    inputUART2.toCharArray(char_array, str_len);

    GParser data(char_array, ';');
    int am = data.split();

    if (data.equals(0, "RelaySet")) {
      bool sR1 = data.getInt(1);
      bool sR2 = data.getInt(2);
      bool sR3 = data.getInt(3);
      bool sR4 = data.getInt(4);
      bool sR5 = data.getInt(5);
      bool sR6 = data.getInt(6);
      bool sR7 = data.getInt(7);
      bool sR8 = data.getInt(8);
      bool sR9 = data.getInt(9);
      bool sR10 = data.getInt(10);
      bool sR11 = data.getInt(11);
      bool sR12 = data.getInt(12);
      bool sR13 = data.getInt(13);
      bool sR14 = data.getInt(14);
      digitalWrite(R1, sR1);
      digitalWrite(R2, sR2);
      digitalWrite(R3, sR3);
      digitalWrite(R4, sR4);
      digitalWrite(R5, sR5);
      digitalWrite(R6, sR6);
      digitalWrite(R7, sR7);
      digitalWrite(R8, sR8);
      digitalWrite(R9, sR9);
      digitalWrite(R10, sR10);
      digitalWrite(R11, sR11);
      digitalWrite(R12, sR12);
      digitalWrite(R13, sR13);
      digitalWrite(R14, sR14);

        reley = "Реле = " + String(sR4) + " : " + String(sR5) + " : " + String(sR6) + " : " + String(sR8) + " :  ";

    } else if (data.equals(0, "digitalOut")) {
      bool D6 = data.getInt(1);
      bool D7 = data.getInt(2);
      bool D8 = data.getInt(3);


//      digitalWrite(pinD6, D6);
//     digitalWrite(pinD7, D7);
//      digitalWrite(pinD8, D8);


      

    } else if (data.equals(0, "erv")) {
      posERV = data.getInt(1);  //  ERV  position
 //     ERVrun = 1;
              stepper.enable();      

      // str = "Got ERV " + String(posERV);
      // Serial.println(str);




    } else if (data.equals(0, "analogOUT")) {
      AnalogUstav1 = data.getInt(1);
      AnalogUstav2 = data.getInt(2);
      AnalogUstav3 = data.getInt(3);
      AnalogUstav4 = data.getInt(4);
      analogWrite(AnalogOutputPIN1, AnalogUstav1);
      analogWrite(AnalogOutputPIN2, AnalogUstav2);
      analogWrite(AnalogOutputPIN3, AnalogUstav3);
      analogWrite(AnalogOutputPIN4, AnalogUstav4);

    } else if (data.equals(0, "COMP1")) {
      HZ1 = data.getInt(1);
      com1_speed = data.getInt(2);

    } else if (data.equals(0, "COMP2")) {
      HZ2 = data.getInt(1);
    }
    data.restore();
    inputUART2 = "";
  }
}
void readHz() {
  byte array4[] = { 0x01, 0x03, 0x07, 0xD0, 0x00, 0x01, 0x84, 0x87 };  // Чтение HZ
  Serial1.write((byte *)array4, sizeof(array4));
}
void readCurrent() {
  byte array4[] = { 0x01, 0x03, 0x07, 0xD6, 0x00, 0x01, 0x64, 0x86 };  // Чтение
  Serial1.write((byte *)array4, sizeof(array4));
}
void readTempAmb() {
  byte array4[] = { 0x01, 0x03, 0x07, 0xD7, 0x00, 0x01, 0x35, 0x46 };  // Чтение
  Serial1.write((byte *)array4, sizeof(array4));
}
void readTempModule() {
  byte array4[] = { 0x01, 0x03, 0x07, 0xD8, 0x00, 0x01, 0x05, 0x45 };  // Чтение
  Serial1.write((byte *)array4, sizeof(array4));
}
//----------------------

void readFlow () {

byte array0[] = { 0x02, 0x03, 0x00, 0x00, 0x00, 0x02, 0xC4, 0x38};  

  Serial2.write((byte *)array0, sizeof(array0)); 
 
}



void readPower () {

byte array0[] = { 0x01, 0x03, 0x01, 0x09, 0x00, 0x02, 0x15, 0xF5};  // total P

  Serial2.write((byte *)array0, sizeof(array0)); 
 
}



//  ----------------------------------------------------

void Print_test() {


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


 //   str += reley;
    str += "   Flow = " + String(Flow,4) + "   Power = " + String(Power) + "  T3 = "  + String(st3) + "  T4 = "  + String(st4) + "  T6 = " + String(st6)  + "  T8 = " + String(st8);
    str += "   Комп = " + String(HZ1) + " : " + String(setHz) + " : " + String(currentHz1);
//    str += "   Heap = " + String(freeRam()) ;


    Serial.println(str);
    str = "";
  
}
//---------------------------------------------------------------------------------------

//  Get Free RAM
int freeRam() {      
  extern int __heap_start,*__brkval;
  int v;
  return (int)&v - (__brkval == 0  
    ? (int)&__heap_start : (int) __brkval);  
}
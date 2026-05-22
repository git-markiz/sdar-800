void  StartingBLE() {
    
      Serial.println("Starting BLE work!");
      digitalWrite(12, HIGH);   //  Indicator
   
      BLEDevice::init("SUNDUE");
      pServer = BLEDevice::createServer();
      pServer->setCallbacks(new MyServerCallbacks());
      BLEService *pService = pServer->createService(SERVICE_UUID);  
    

      pTxCharacteristic = pService->createCharacteristic(
                        CHARACTERISTIC_UUID_TX,
                        BLECharacteristic::PROPERTY_NOTIFY
                      );
      pTxCharacteristic->addDescriptor(new BLE2902());
      pTxCharacteristic->setValue("Hello World ");
    

      BLECharacteristic * pRxCharacteristic = pService->createCharacteristic(
                            CHARACTERISTIC_UUID_RX,
                          BLECharacteristic::PROPERTY_WRITE
                        );
      pRxCharacteristic->setCallbacks(new MyCallbacks());
    

      pService->start();
      BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
      pAdvertising->addServiceUUID(SERVICE_UUID);
      pAdvertising->setScanResponse(true);
      pAdvertising->setMinPreferred(0x12);
      BLEDevice::startAdvertising();
   
}

void StopBLE() {

  Serial.print(" STOP BLE ");

    esp_bt_controller_disable();
    esp_bt_controller_deinit();
    esp_bt_controller_mem_release(ESP_BT_MODE_BTDM);

}



//====================================================  Cust persist (MQTT → SD, как HTTP Set=Cust)

static char lastCustOnSd[64] = "";

/** Сохраняет SET_ON, T_goal, modeHP в /custom.txt (формат Cust;…). Пишет только при изменении. */
void persistCustToSD() {
  char line[48];
  snprintf(line, sizeof(line), "Cust;%d;%d;%d;%d",
           SET_ON ? 1 : 0, T_goal, modeHP, rekupMode);

  if (strcmp(line, lastCustOnSd) == 0) {
    return;
  }

  deleteFile(SD, "/custom.txt");
  writeFile(SD, "/custom.txt", line);
  strncpy(lastCustOnSd, line, sizeof(lastCustOnSd) - 1);
  lastCustOnSd[sizeof(lastCustOnSd) - 1] = '\0';
  Serial.print("persistCustToSD: ");
  Serial.println(line);
}

//====================================================  ParseSet

void ParseSet(char *Set_array) {

  // Serial.print("Func:");
  // Serial.println(Set_array);

    GParser data(Set_array, ';');
    int amount = data.amount();

    String tstr = "Данных в пакете : " + String(amount);
    Serial.println(tstr);

    int am = data.split();

    if (data.equals(0, "stID")) {     //  Настройки wifi

        Station_ID = data[1];

        Serial.print("Station_ID = "); Serial.println(Station_ID); 

    }     

    if (data.equals(0, "Wifi")) {     //  Настройки wifi

        ssid = data[1];
        password = data[2]; 

        Serial.print("ssid = "); Serial.println(ssid); 
        Serial.print("password = "); Serial.println(password); 
    }

    if (data.equals(0, "Cust")) {     //  Настройки пользователя

      if (amount >= 5) {

        SET_ON = data.getInt(1);
        T_goal = data.getInt(2); 
          regulator.setpoint = T_goal;
        modeHP = data.getInt(3);
        if (amount >= 5) {
          rekupMode = data.getInt(4);
        }

        Conf_Cust = 1;
        snprintf(lastCustOnSd, sizeof(lastCustOnSd), "Cust;%d;%d;%d;%d",
                 SET_ON ? 1 : 0, T_goal, modeHP, rekupMode);

        Serial.print("SET_ON = "); Serial.println(SET_ON); 
        Serial.print("T_goal = "); Serial.println(T_goal); 
        Serial.print("modeHP = "); Serial.println(modeHP);    

      } else {deleteFile(SD, "/custom.txt");}

  
       

    } else if (data.equals(0, "Eng_Soft")) { 

      if (amount >= 27) {

          Timer_to_server = data.getInt(1);
          T0_min = data.getInt(2);
          T2_min = data.getInt(3);
          T4_min = data.getInt(4);
          T6_max = data.getInt(5);
          T8_max = data.getInt(6);
          T3_T2_min = data.getInt(7);
          T3_T2_max = data.getInt(8);
          T6_T5_max = data.getInt(9);
          Timer_OttaikaSTART = data.getInt(10);
          Timer_OttaikaSTOP = data.getInt(11);
          Permit_Ottaika_StartOnDeT = data.getInt(12);
          Permit_Ottaika_StartOnTimer = data.getInt(13);
          T2_onOttaika_max = data.getInt(14);
          ERV_mode = data.getInt(15);
          F1_max = data.getInt(16);
          F1_min = data.getInt(17);
            regulator.setLimits(F1_min, F1_max);
          com_speed = data.getInt(18);
          fan_pr = data.getInt(19);
          fan_v = data.getInt(20);
          T0_min_to_Dogrev = data.getInt(21);
          comp2_timeout  = data.getInt(22);
          flow_timeout =  data.getInt(23);
          TENs =  data.getInt(24);
          dogrevT6 =  data.getInt(25);
          Conf_Eng_Soft = 1;

          Serial.print("Timer_to_server = "); Serial.println(Timer_to_server);
          Serial.print("T0_min = "); Serial.println(T0_min);
          Serial.print("T2_min = "); Serial.println(T2_min);
          Serial.print("T4_min = "); Serial.println(T4_min);
          Serial.print("T6_max = "); Serial.println(T6_max);
          Serial.print("T8_max = "); Serial.println(T8_max);
          Serial.print("T3_T2_min = "); Serial.println(T3_T2_min);
          Serial.print("T3_T2_max = "); Serial.println(T3_T2_max);
          Serial.print("T6_T5_max = "); Serial.println(T6_T5_max);
          Serial.print("Timer_OttaikaSTART = "); Serial.println(Timer_OttaikaSTART);
          Serial.print("Timer_OttaikaSTOP = "); Serial.println(Timer_OttaikaSTOP);
          Serial.print("Permit_Ottaika_StartOnDeT = "); Serial.println(Permit_Ottaika_StartOnDeT);
          Serial.print("Permit_Ottaika_StartOnTimer = "); Serial.println(Permit_Ottaika_StartOnTimer);
          Serial.print("T2_onOttaika_max = "); Serial.println(T2_onOttaika_max);
          Serial.print("ERV_mode = "); Serial.println(ERV_mode);
          Serial.print("F1_max = "); Serial.println(F1_max);
          Serial.print("F1_min = "); Serial.println(F1_min);
          Serial.print("Compressor speed = "); Serial.println(com_speed);
          Serial.print("Fan IN = "); Serial.println(fan_pr);
          Serial.print("Fan OUT = "); Serial.println(fan_v);
          Serial.print("T0 догрев = "); Serial.println(T0_min_to_Dogrev);
          Serial.print("Tаймер-защита асинхронного компрессора = "); Serial.println(comp2_timeout);
          Serial.print("Задержка датчика протока = "); Serial.println(flow_timeout);
          Serial.print("Активация ТЭНов = "); Serial.println(TENs);
          Serial.print("Догрев Т6 от ЦО = "); Serial.println(dogrevT6);          

          
      } else {deleteFile(SD, "/eng_soft.txt");}

    } else if (data.equals(0, "Heat_Table")) { 

      if (amount >= 50) {        
      
          for (int i = 1; i <= 48; i++) {

            heat_table[i] = data.getInt(i);
            String out_str = "Heat_table_" + String(i) + " = " + String(heat_table[i]);
            Serial.println(out_str);

          }

          Conf_Heat_Table = 1;

      } else {deleteFile(SD, "/heat_table.txt");}

    } else if (data.equals(0, "Cool_Table")) { 

      if (amount >= 50) {       
      
          for (int i = 1; i <= 48; i++) {

            cool_table[i] = data.getInt(i);
            String out_str = "Cool_table_" + String(i) + " = " + String(cool_table[i]);
            Serial.println(out_str);

          }

          Conf_Cool_Table = 1;

      } else {deleteFile(SD, "/cool_table.txt");}          

    } else if (data.equals(0, "Eng_Hard")) { 

      if (amount >= 17) {      

        isT0 = data.getInt(1);
        isT1 = data.getInt(2);
        isT2 = data.getInt(3);
        isT3 = data.getInt(4);
        isT4 = data.getInt(5);
        isT5 = data.getInt(6);
        isT6 = data.getInt(7);
        isT7 = data.getInt(8);
        isT8 = data.getInt(9);
        isT9 = data.getInt(10);
        isT10 = data.getInt(11);
        isT11 = data.getInt(12);
        is_comp1 = data.getInt(13);
        is_comp2 = data.getInt(14);
        is_PLo = data.getInt(15);
        Conf_Eng_Hard = 1;

        for (int i = 0; i < 12; i++) {
          
          if (data.getInt(i+1) == 0 ) {
            String out_str = "Датчик Т" + String(i) + " заблокирован";
            Serial.println(out_str);
          }

        }
        Serial.print("Компрессор 1 = "); Serial.println(is_comp1);
        Serial.print("Компрессор 2 = "); Serial.println(is_comp2);
        Serial.print("is_PLo = "); Serial.println(is_PLo);


      } else {deleteFile(SD, "/eng_hard.txt");}

    }


}//============================================== ListDir

void listDir(fs::FS &fs, const char * dirname, uint8_t levels){
   Serial.printf("Listing directory: %s\r\n", dirname);

   File root = fs.open(dirname);
   if(!root){
      Serial.println("− failed to open directory");
      return;
   }
   if(!root.isDirectory()){
      Serial.println(" − not a directory");
      return;
   }

   File file = root.openNextFile();
   while(file){
      if(file.isDirectory()){
         Serial.print("  DIR : ");
         Serial.println(file.name());
         if(levels){
            listDir(fs, file.name(), levels -1);
         }
      } else {
         Serial.print("  FILE: ");
         Serial.print(file.name());
         Serial.print("\tSIZE: ");
         Serial.println(file.size());
      }
      file = root.openNextFile();
   }
}

//========================================  Read file

bool readFile(fs::FS &fs, const char * path){
   Serial.printf("Reading file: %s\r\n", path);

   File file = fs.open(path);
   if(!file || file.isDirectory()){
       Serial.println("− failed to open file for reading");
       return false;
   } 

  int i = 0;

    while (file.available()) {

      file_to_char[i] = file.read();
      i ++ ;
    }
   
   return true;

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
   file.close();
}

void deleteFile(fs::FS &fs, const char * path){
   Serial.printf("Deleting file: %s\r\n", path);
   if(fs.remove(path)){
      Serial.println("− file deleted");
   } else {
      Serial.println("− delete failed");
   }
}


//=============================================== initWiFi
void initWiFi() {

  // WiFi.begin(ssid, password);
  // //WiFi.config(ip, gateway, subnet);
  // Serial.print("Connecting to WiFi..");
  

    if (WiFi.status() == WL_CONNECTED) {
      Serial.print("WiFi connected  ");
      wifi = true;
      Send_data_to_server();


    }
    else {
      WiFi.disconnect();
      wifi = 0;
      WiFi.begin(ssid, password);
      Serial.print("Connecting to WiFi..");      
    } 

  Serial.println(WiFi.localIP());
//  Send_data_to_server();
}

//=============================================  Send_data_to_server
void Send_data_to_server(){

  SigLevel = WiFi.RSSI();
  int SL = 100 + SigLevel.toInt();
  int fHeap = ESP.getFreeHeap();

// if (OverheatData < 0) {OverheatData = 0;} 

    Conf_Cust = 0;
    Conf_Eng_Soft = 0;
    Conf_Eng_Hard = 0;
    Conf_Heat_Table = 0;
    Conf_Cool_Table = 0;    
  
    raport.replace(" ", "%20") ;

      if (!Flag_Stop_OnFault && SET_ON) {   //   Если все ОК
      status = "working";
      } 
      else {
          status = "standby";
      }

      if (modeHP == 2 && SET_ON) {   //   
      status = "cooling";
      }
      // else {
      //     status = "standby";
      // }
      
            
      if (Flag_OttaikaON)  {
      status = "defrost"; 
      }
      if (flagZashita1 || flagZashita2  || flagZashita3 || flagBreak ) {   
      status += "fault";
      }



    String to_server_string = Server + "/xs_port_recup.php?ID=" + Station_ID +

        "&version=" + version +   
        "&RPM=" + String(currentHz1) + 
        "&OverH=" + String(OverheatData) + 
        "&PLo=" + String(fPL) +  
        "&ERV=" + String(currentERV) + 
        "&T0=" + String(st0) + 
        "&T1=" + String(st1) + 
        "&T2=" + String(st2) + 
        "&T3=" + String(st3) + 
        "&T4=" + String(st4) + 
        "&T5=" + String(st5) + 
        "&T6=" + String(st6) +  
        "&T7=" + String(st7) + 
        "&T8=" +String(st8)  + 
        "&T9=" +String(st9)  + 
        "&T10=" +String(st10)  + 
        "&T11=" +String(st11) + 
        "&cdrT=" +String(cdrT) +
        "&cdrTm=" +String(cdrTm) +
        "&cdrI=" +String(cdrI) +
        "&SIG=" + String(SL) + 
        "&fan5=" + String(sR5)  + 
        "&fan6=" + String(sR6) + 
        "&heat_N=" + String(heat_N) +
        "&cool_N=" + String(cool_N) +
        "&dogrev=" + String(sR1) +
        "&fHeap=" + String(fHeap) + 
        "&M_heap=" + String(Mega_heap) + 
        "&comp2=" + String(sR7) +
        "&AO4=" + AnalogUstav4  + //  dogrevT6    
        "&raport=" + raport + 
        "&status=" + status   ;
        

    // Serial.println(to_server_string);

    http.begin(to_server_string);
      int httpCode = http.GET();
      if(httpCode == HTTP_CODE_OK) {
        String payload = http.getString(); 

          raport = "";

        // if (payload.indexOf("one row inserted") > 0) {
        //   Serial.println("Data sent OK  "  );

        // }

        // === БЛОКИРУЕМ АВТО-ОБНОВЛЕНИЯ === #dea918
        if (payload.indexOf("Update=") > 0) {              //  Check for update
            //  Serial.print("Updating to file : "  );
            //  upd_file = payload.substring( payload.indexOf("Update=") + 7, payload.indexOf("## ") );
            //  Serial.println(upd_file);
          //   UpdateSoft();

          // Отправляем уведомление в HA
          if (mqttClient.connected()) {
            String base = String(mqttConfig.base_topic);
            mqttClient.publish((base + "system/update_blocked").c_str(), "1");
          }
        }
        // ===================================

        if (payload.indexOf("Set=") > 0){
          String Set_str = payload.substring(payload.indexOf("Set=") + 4);

 //         Serial.println(payload);

          if (payload.indexOf("Cust") > 0) {
            Serial.println("Set_Index = 1");
            Set_Index = 1;
          } else if (payload.indexOf("Eng_Soft") > 0) {
            Serial.println("Set_Index = 2");
            Set_Index = 2;
          } else if (payload.indexOf("Eng_Hard") > 0) {
            Serial.println("Set_Index = 3");
            Set_Index = 3;
          } else if (payload.indexOf("Heat_Table") > 0) {
            Serial.println("Set_Index = 4");
            Set_Index = 4;
          } else if (payload.indexOf("Cool_Table") > 0) {
            Serial.println("Set_Index = 5");
            Set_Index = 5;
          }

          int str_len = Set_str.length() + 1;
          char Set_char_array[str_len];
          Set_str.toCharArray(Set_char_array, str_len);

          if (Set_Index == 1) {
            deleteFile(SD, "/custom.txt");
            writeFile(SD, "/custom.txt", Set_char_array);                               
            
          } else if (Set_Index == 2) {
            deleteFile(SD, "/eng_soft.txt");
            writeFile(SD, "/eng_soft.txt", Set_char_array);

          } else if (Set_Index == 3) {
            deleteFile(SD, "/eng_hard.txt");
            writeFile(SD, "/eng_hard.txt", Set_char_array); 

          } else if (Set_Index == 4) {
            deleteFile(SD, "/heat_table.txt");
            writeFile(SD, "/heat_table.txt", Set_char_array);

          } else if (Set_Index == 5) {
            deleteFile(SD, "/cool_table.txt");
            writeFile(SD, "/cool_table.txt", Set_char_array);                               
          }         

          ParseSet(Set_char_array);

        }
      }
                        
    http.end();

            if (Conf_Cust) { 
              Confirm_to_server("Cust");

            } else if (Conf_Eng_Soft) {
              Confirm_to_server("Eng_Soft");

            } else if (Conf_Eng_Hard) {
              Confirm_to_server("Eng_Hard");

            } else if (Conf_Heat_Table) {
              Confirm_to_server("Heat_Table");

            } else if (Conf_Cool_Table) {
              Confirm_to_server("Cool_Table");
            }


            //   String to_server_string = "http://pchelomer.com/SUNDUE/confirm.php?ID=1&St=" + StNum + "&Conf_Cust=1";// + footer;
            //   http.begin(to_server_string);

            //                 int httpCode = http.GET();
            //                   if(httpCode == HTTP_CODE_OK) {
            //                     Serial.println("Confirm OK  "  );
            //                   }  else Serial.println(httpCode);

            //   http.end();

            // }
        
}
//-------------------------------------------------------------------------
void Confirm_to_server(String Conf) {

  String to_server_string = Server + "/confirm.php?ID=" + Station_ID + "&Conf=" + Conf ;
//Serial.println(to_server_string  );
    http.begin(to_server_string);

                  int httpCode = http.GET();
                    if(httpCode == HTTP_CODE_OK) {
                      Serial.println("Confirm OK  "  );
                    }  else Serial.println(httpCode);

    http.end();

}

//-------------------------------------------------------------------------
void UpdateSoft() {

  int download_counter = 0;
  int total = 0;
        deleteFile(SD, "/update.bin");
        File file = SD.open("/update.bin",FILE_WRITE);

        HTTPClient http;

        Serial.print("[HTTP] begin...\n");

        // configure server and url
        http.begin(Server + "/UPDATE/" + upd_file + ".ino.bin");
        

        Serial.print("[HTTP] GET...\n");
        // start connection and send HTTP header
        int httpCode = http.GET();
        if(httpCode > 0) {
            // HTTP header has been send and Server response header has been handled
            Serial.printf("[HTTP] GET... code: %d\n", httpCode);

            // file found at server
            if(httpCode == HTTP_CODE_OK) {

                // get length of document (is -1 when Server sends no Content-Length header)
                int len = http.getSize();

                // create buffer for read
                uint8_t buff[128] = { 0 };

                // get tcp stream
                WiFiClient * stream = http.getStreamPtr();

                // read all data from server
                while(http.connected() && (len > 0 || len == -1)) {
                    // get available data size
                    size_t size = stream->available();

                    if(size) {
                        // read up to 128 byte
                        int c = stream->readBytes(buff, ((size > sizeof(buff)) ? sizeof(buff) : size));

                        // write it to Serial
                        file.write(buff,c);

                          total += c;
                          if (download_counter == 100) {
                            Serial.println(total);
                            download_counter = 0;
                          } else {
                            Serial.print(".");
                            download_counter ++;
                          
                          }
//                        Serial.write(buff,c);
                        if(len > 0) {
                            len -= c;
                        }
                    }
                    delay(1);
                }

                Serial.println();
                Serial.print("[HTTP] connection closed or file end.\n");
                file.close();

                OTA();

                SD.end();

            }
        } else {
            Serial.printf("[HTTP] GET... failed, error: %s\n", http.errorToString(httpCode).c_str());
        }

        http.end();
  
}

//-------------------------------------------------------------------------------------
void OTA() {
  File firmware = SD.open("/update.bin");
  if (firmware) {
    Serial.println(F("found!"));
    Serial.println(F("Try to update!"));
    Update.onProgress(progressCallBack);
    Update.begin(firmware.size(), U_FLASH);
    Update.writeStream(firmware);
    if (Update.end()) {
      Serial.println(F("Update finished!"));
      deleteFile(SD, "/update.bin");
      ESP.restart();
    } else {
      Serial.println(F("Update error!"));
      Serial.println(Update.getError());
    }
 //   firmware.close();
//    delay(2000);
  } else {
    Serial.println(F("Прошивка не найдена"));
  }
  //Serial.print(F("Версия прошивки "));
  deleteFile(SD, "/update.bin");
}

void progressCallBack(size_t currSize, size_t totalSize) {
  Serial.printf("CALLBACK:  Update process at %d of %d bytes...\n", currSize, totalSize);
}
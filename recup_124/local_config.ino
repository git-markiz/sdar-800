void local_config () {

  Serial.println("LOCAL_config  !!!!!!!!!!!!!!!!!!!");

//  User Parameters section ----------------------
  SET_ON = 1;
  T_goal = 33;  
  modeHP = 1;   // 1-heat  2-cool
  rekupMode = 1;  // 5-е поле Cust на SD (legacy HTTP)

//  ENG_soft Parameters section ----------------------
  Timer_to_server = 10;   //  периодичность связи с сервером
  T0_min = -40;
  T2_min = 2;
  T4_min = -14;
  T6_max = 50;  
  T8_max = 90;
  T3_T2_min = 2;            // Дельта Т3-Т2  запуска оттайки
  T3_T2_max = 10;
  T6_T5_max = 20;
  Timer_OttaikaSTART = 180;
  Timer_OttaikaSTOP = 10;
  Permit_Ottaika_StartOnTimer = 1;
  Permit_Ottaika_StartOnDeT = 1; 
  T2_onOttaika_max = 32;
  ERV_mode = 2;     // 1 по таблице, 2 по перегреву   
  F1_min = 30;
  F1_max = 85;       //  максимальные обороты  
  com_speed = 5;     //  compressor up?down speed 
  fan_pr = 50;   // вентилятор приточный
  fan_v = 50;    // венилятор вытяжка

//  ENG_hard Parameters section ----------------------  
  isT0 = 0;
  isT1 = 0;
  isT2 = 0;
  isT3 = 0;
  isT4 = 0;
  isT5 = 0;
  isT6 = 0;
  isT7 = 0;
  isT8 = 0;
  isT9 = 0;
  isT10 = 0;
  isT11 = 0;
  is_comp1 = 1;
  is_comp2 = 0;
  is_PLo = 0;

//  ERV_Table Parameters section ----------------------  

      for (int i = 1; i <= 48; i++) {

        heat_table[i] = 250;
        cool_table[i] = 260;
      }
//   ---------------------- 

  T0_min_to_Dogrev = -15;
  T2_OnFaultTimer = 1200;  //   пауза если авария по Т2


//  =========================================================


  TypeHP = 3;           //Тип теплонасоса.
   ustavOverheat = 5;        // установленный перегрев фреона
  maxStep = 500;            //  максимальное положение ЕРВ  (открыто)




  gistStep = 2;             //  гистерезис регулировки ЕРВ по перегреву
  intervalEEV = 10;         //  ????????????????
  stepEEV = 400;            //  ???????????????????
  //saveMinRPM1 = 1;          //  флаг работы вентиляторов при режиме "выкл"
  //autoRPM1 = 0;             //  ?????????????????
  minRPM1 = 0;              //  ???????????
  maxRPM1 = 255;            //  ????????????
  ogrMinMax1 = 1;           //  ????????
  voltageMinRPM1 = 0;       //  минимальный вольтаж управляющего вент.1
  voltageMaxRPM1 = 8.0;     //  макс вольтаж управляющего вент.1
  //KRPM1 = 0;                //  ??????????????????????
  // P351 = 0;                 //  ??????????????????????
  // P361 = 1.0;               //  ??????????????????????
  //saveMinRPM2 = 1;          //  флаг работы вентиляторов при режиме "выкл"
  //autoRPM2 = 0;               //  ??????????????????????
  minRPM2 = 0;               //  ??????????????????????
  maxRPM2 = 255;               //  ??????????????????????
  //ogrMinMax2 = 1;              //  ??????????????????????
  voltageMinRPM2 = 0;       //  минимальный вольтаж управляющего вент.2
  voltageMaxRPM2 = 8.0;     //  макс вольтаж управляющего вент.2

 // === НОВЫЕ НАСТРОЙКИ PID EEV ===
    target_superheat = 6.0;
    eev_max_change = 20;
    eev_min_position = 200; 
    eev_max_position = 400;

    // === НОВЫЕ НАСТРОЙКИ EEV ===
    KP_target = 6.0;
    HP_target_high = 48.0;
    HP_target_low = 42.0;
    T_freeze = 4.0;
    KP_danger_low = 3.0;
    HP_danger_high = 55.0;
    
      
    flagSETUP = true;
 //    BoilerTRG = 55;
  //   boiler = 0;

     
     flagSETUP = true;


}
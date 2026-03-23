#include "heat_pump_regulator.h"

#include <Arduino.h>

#include "../../eev_controller.h"  // SensorData, EEVController

#include "eev_legacy_shim.h"

// ---- Legacy globals (owned by recup_124.ino) ----
extern bool is_comp1;
extern bool is_comp2;
extern bool Flag_OttaikaON;
extern bool startREG;

extern int modeHP;
extern int T_goal;

extern float st5;
extern float st6;

extern int currentHz1;
extern int HZ1;
extern int F1_min;

extern int counter_Comp1;
extern bool sR7;

extern bool flagZashita3;
extern bool FlagZashita_3_OK;

extern bool Permit_comp2;

extern SensorData sensors;
extern EEVController eev_controller;

extern GyverPID regulator;

void HeatPumpRegulator::tick() {
  if (is_comp1 && !Flag_OttaikaON) {
    if (startREG && EEV_IS_COMPRESSOR_ALLOWED(sensors)) {
      counter_Comp1 += 1;
      regulator.input = st6;
      HZ1 = regulator.getResult();
      if (HZ1 > 100) {
        HZ1 = 100;
      }
      if (modeHP == 2 && st6 < T_goal && currentHz1 == 0) {
        HZ1 = 0;
      }
      if (modeHP == 1 && st6 > T_goal && currentHz1 == 0) {
        HZ1 = 0;
      }
      if (modeHP == 1 && st5 - T_goal > 3 && currentHz1 <= F1_min + 1) {
        HZ1 = 0;
      }
      if (modeHP == 2 && T_goal - st5 > 3 && currentHz1 <= F1_min + 1) {
        HZ1 = 0;
      }
      if (counter_Comp1 > 120 && is_comp2 && !flagZashita3) {
        if (Permit_comp2 && FlagZashita_3_OK &&
            (((st6 - T_goal) > 2 && modeHP == 2) ||
             ((T_goal - st6) > 2 && modeHP == 1))) {
          sR7 = 1;
        }
      }
      if (((st6 - T_goal) > 2 && modeHP == 1) ||
          ((T_goal - st6) > 2 && modeHP == 2)) {
        sR7 = 0;
      }
    }
  }

  if (is_comp2 && !is_comp1 && !Flag_OttaikaON && !flagZashita3) {
    if (((st6 - T_goal) >= 0 && modeHP == 1) ||
        ((T_goal - st6) >= 0 && modeHP == 2)) {
      sR7 = 0;
    } else if (Permit_comp2 && FlagZashita_3_OK &&
               (((st6 - T_goal) < 0 && modeHP == 1) ||
                ((T_goal - st6) < 0 && modeHP == 2))) {
      sR7 = 1;
    }
  }
}


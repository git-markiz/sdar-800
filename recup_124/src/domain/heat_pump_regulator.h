#ifndef HEAT_PUMP_REGULATOR_H
#define HEAT_PUMP_REGULATOR_H

// Wave2 Phase D: основной 166ms регулятор (co==5).
// Логика взята 1-в-1 из legacy `legacy_co5_main_regulator_tick()`.
class HeatPumpRegulator {
 public:
  static void tick();
};

#endif  // HEAT_PUMP_REGULATOR_H


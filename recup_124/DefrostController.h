// DefrostController.h
#ifndef DEFROST_CONTROLLER_H
#define DEFROST_CONTROLLER_H

#include <Arduino.h>

// Перечисление состояний автомата (доступно внешнему миру для чтения)
enum class DefrostState {
  HEATING,          // Режим нагрева (обычная работа)
  PRE_DEFROST,      // Подготовка: откачка хладагента (EEV закрыт, компрессор работает)
  SWITCH_OVER,      // Переключение клапана (компрессор стоп, пауза)
  ACTIVE_DEFROST,   // Активная оттайка (EEV открыт, компрессор высоко, вент. улицы стоп)
  DRAIN_BACK,       // Дренаж и возврат (EEV закрыт, компрессор стоп)
  POST_DEFROST_WAIT // Ожидание нагрева испарителя перед включением вентилятора
};

// Структура для ввода данных от основной системы (сенсоры и флаги)
struct DefrostInput {
  float indoorCoilTemp;     // Температура внутреннего теплообменника (°C)
  float outdoorCoilTemp;    // Температура наружного теплообменника (°C)
  bool isCompressorRunning; // Реальное состояние компа (для информации)
};

// Структура для вывода команд (управление железом)
struct DefrostOutput {
  int compressorSpeed;   // 0 = СТОП, 45 = LOW, 80 = HIGH (условные проценты)
  int eevPosition;       // 250 = ЗАКРЫТ, 0 = ОТКРЫТ (шаги EEV)
  bool fourWayValve;     // false = HEAT (нагрев), true = COOL (оттайка/охл)
  bool indoorFan;        // true = ВКЛ, false = ВЫКЛ
  bool outdoorFan;       // true = ВКЛ, false = ВЫКЛ
  bool isDefrosting;     // Общий флаг: идет ли процесс оттайки
};

class DefrostController {
private:
  // Параметры таймингов (в миллисекундах)
  static constexpr unsigned long PRE_DEFROST_TIME = 8000;          // 8 сек на откачку
  static constexpr unsigned long SWITCH_OVER_TIME = 1500;          // 1.5 сек пауза для переключения клапана
  static constexpr unsigned long ACTIVE_DEFROST_MAX_TIME = 300000; // 5 мин макс оттайка
  static constexpr unsigned long DRAIN_BACK_TIME = 4000;           // 4 сек на дренаж
  static constexpr unsigned long POST_DEFROST_DELAY = 20000;       // 20 сек задержка вентилятора после пуска компа

  static constexpr float DEFROST_TERMINATION_TEMP = 12.0; // Температура окончания оттайки (+12°C на улице)
  static constexpr float FAN_START_TEMP = 30.0;           // Включить вент дома при +38°C на внутреннем блоке

  DefrostState currentState = DefrostState::HEATING;
  unsigned long stateStartTime = 0;
  bool defrostRequested = false;

  DefrostOutput lastOutput;

  void transitionTo(DefrostState newState, unsigned long currentTime) {
    currentState = newState;
    stateStartTime = currentTime;
  }

public:
  DefrostController() {
    lastOutput.compressorSpeed = 50;
    lastOutput.eevPosition = 120;
    lastOutput.fourWayValve = false;
    lastOutput.indoorFan = true;
    lastOutput.outdoorFan = true;
    lastOutput.isDefrosting = false;
  }

  void start() {
    if (currentState == DefrostState::HEATING) {
      defrostRequested = true;
    }
  }

  /** Принудительный выход из оттайки (выключение, досрочное завершение). */
  void stop() {
    currentState = DefrostState::HEATING;
    defrostRequested = false;
    lastOutput.isDefrosting = false;
    lastOutput.compressorSpeed = 50;
    lastOutput.eevPosition = 120;
    lastOutput.fourWayValve = false;
    lastOutput.indoorFan = true;
    lastOutput.outdoorFan = true;
  }

  DefrostOutput update(unsigned long currentTime, const DefrostInput &input) {
    switch (currentState) {
      case DefrostState::HEATING:
        lastOutput.isDefrosting = false;
        if (defrostRequested) {
          defrostRequested = false;
          transitionTo(DefrostState::PRE_DEFROST, currentTime);
          lastOutput.compressorSpeed = 45;
          lastOutput.eevPosition = 250;
          lastOutput.fourWayValve = false;
          lastOutput.indoorFan = true;
          lastOutput.outdoorFan = false;
        }
        break;

      case DefrostState::PRE_DEFROST:
        lastOutput.isDefrosting = true;
        if (currentTime - stateStartTime >= PRE_DEFROST_TIME) {
          transitionTo(DefrostState::SWITCH_OVER, currentTime);
          lastOutput.compressorSpeed = 0;
          lastOutput.eevPosition = 250;
          lastOutput.indoorFan = false;
        }
        break;

      case DefrostState::SWITCH_OVER:
        if (currentTime - stateStartTime >= SWITCH_OVER_TIME) {
          transitionTo(DefrostState::ACTIVE_DEFROST, currentTime);
          lastOutput.fourWayValve = true;
          lastOutput.compressorSpeed = 60;
          lastOutput.eevPosition = 100;
        }
        break;

      case DefrostState::ACTIVE_DEFROST:
        lastOutput.isDefrosting = true;
        if (input.outdoorCoilTemp >= DEFROST_TERMINATION_TEMP ||
            currentTime - stateStartTime >= ACTIVE_DEFROST_MAX_TIME) {
          transitionTo(DefrostState::DRAIN_BACK, currentTime);
          lastOutput.compressorSpeed = 0;
          lastOutput.eevPosition = 250;
        }
        break;

      case DefrostState::DRAIN_BACK:
        lastOutput.isDefrosting = true;
        if (currentTime - stateStartTime >= DRAIN_BACK_TIME) {
          transitionTo(DefrostState::POST_DEFROST_WAIT, currentTime);
          lastOutput.fourWayValve = false;
          lastOutput.compressorSpeed = 50;
          lastOutput.eevPosition = 120;
          lastOutput.outdoorFan = true;
        }
        break;

      case DefrostState::POST_DEFROST_WAIT:
        // До полного возврата в HEATING считаем цикл оттайки незавершенным.
        // Это исключает рассинхрон с внешними контроллерами (EEV/airflow/MQTT).
        lastOutput.isDefrosting = true;
        if (input.indoorCoilTemp >= FAN_START_TEMP ||
            currentTime - stateStartTime >= POST_DEFROST_DELAY) {
          transitionTo(DefrostState::HEATING, currentTime);
          lastOutput.isDefrosting = false;
          lastOutput.indoorFan = true;
        }
        break;
    }
    return lastOutput;
  }

  DefrostState getCurrentState() const {
    return currentState;
  }
};

// Утилита для логов и MQTT: человекочитаемое имя состояния FSM оттайки
inline String getDefrostStateName(DefrostState s) {
  switch (s) {
    case DefrostState::HEATING:          return "HEATING";
    case DefrostState::PRE_DEFROST:      return "PRE_DEFROST";
    case DefrostState::SWITCH_OVER:      return "SWITCH_OVER";
    case DefrostState::ACTIVE_DEFROST:   return "ACTIVE_DEFROST";
    case DefrostState::DRAIN_BACK:       return "DRAIN_BACK";
    case DefrostState::POST_DEFROST_WAIT: return "POST_DEFROST_WAIT";
    default: return "UNKNOWN";
  }
}

#endif


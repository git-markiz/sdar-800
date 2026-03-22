# План миграции EEV и Compressor Services (S4)

## EEV Service под FF_S4_EEV_SERVICE

### Текущая архитектура
```cpp
// Прямые вызовы в recup_124.ino, var.ino
eev_controller.initialize();
eev_controller.update(sensors, eev_control);
eev_controller.setDefrostTargetPosition(position);
```

### Целевая архитектура
```cpp
// Через shim-макросы
EEV_INITIALIZE();
EEV_UPDATE(sensors, control);
EEV_SET_DEFROST_POSITION(position);
```

### Шаг 1: Создать eev_legacy_shim.h

```cpp
#ifndef EEV_LEGACY_SHIM_H
#define EEV_LEGACY_SHIM_H

#include "domain_feature_flags.h"
#include "../../eev_controller.h"

#if FF_S4_EEV_SERVICE
#include "eev_service.h"
#endif

// Инициализация
#if FF_S4_EEV_SERVICE
#define EEV_INITIALIZE() (g_eev_service.initialize())
#else
#define EEV_INITIALIZE() (eev_controller.initialize())
#endif

// Основной цикл
#if FF_S4_EEV_SERVICE
#define EEV_UPDATE(sensors, control) (g_eev_service.update((sensors), (control)))
#else
#define EEV_UPDATE(sensors, control) (eev_controller.update((sensors), (control)))
#endif

// Состояние
#if FF_S4_EEV_SERVICE
#define EEV_GET_STATE() (g_eev_service.state())
#else
#define EEV_GET_STATE() (eev_controller.getState())
#endif

// Defrost координация
#if FF_S4_EEV_SERVICE
#define EEV_SET_DEFROST_POSITION(pos) (g_eev_service.setDefrostTargetPosition(pos))
#define EEV_GET_DEFROST_POSITION() (g_eev_service.defrostTargetPosition())
#else
#define EEV_SET_DEFROST_POSITION(pos) (eev_controller.setDefrostTargetPosition(pos))
#define EEV_GET_DEFROST_POSITION() (eev_controller.getDefrostTargetPosition())
#endif

// Принудительные состояния (для var.ino)
#if FF_S4_EEV_SERVICE
#define EEV_FORCE_STATE(state) (g_eev_service.forceState(state))
#else
#define EEV_FORCE_STATE(state) (eev_controller.forceState(state))
#endif

#endif
```

### Шаг 2: Расширить EevService

```cpp
class EevService {
public:
  void initialize();
  EevOutput update(const EevSensors& sensors, const EevControl& control);
  EevState state() const;
  
  // Defrost координация
  void setDefrostTargetPosition(int position);
  int defrostTargetPosition() const;
  
  // Принудительные состояния
  void forceState(EevState state);
  
  // Проверки для компрессора
  bool isCompressorAllowedToChange(const EevSensors& sensors) const;
  
  // Адаптивные параметры
  float getAdaptiveTargetSH() const;
  void resetAdaptiveSettings(float initial_temp);
};
```

### Риски EEV миграции
- 🔴 **Критично**: Координация с defrost в `recup_124.ino:980`
- 🟡 **Средне**: Принудительные состояния в `var.ino:726,754`
- 🟡 **Средне**: MQTT публикация состояния

## Compressor Service под FF_S4_COMPRESSOR_SERVICE

### Текущая архитектура
```cpp
// Глобальная переменная
int HZ1;

// Прямое управление
HZ1 = regulator.getResult();
sendComp1(HZ1);
```

### Целевая архитектура
```cpp
// Через service interface
CompressorState comp_state = COMPRESSOR_UPDATE(regulator_output);
COMPRESSOR_SEND_COMMAND(comp_state.hz);
```

### Шаг 1: Создать compressor_legacy_shim.h

```cpp
#ifndef COMPRESSOR_LEGACY_SHIM_H
#define COMPRESSOR_LEGACY_SHIM_H

#include "domain_feature_flags.h"

#if FF_S4_COMPRESSOR_SERVICE
#include "compressor_service.h"
#endif

// Глобальное состояние компрессора
#if FF_S4_COMPRESSOR_SERVICE
#define COMPRESSOR_GET_HZ() (g_compressor_service.getCurrentHz())
#define COMPRESSOR_SET_HZ(hz) (g_compressor_service.setTargetHz(hz))
#else
extern int HZ1;
#define COMPRESSOR_GET_HZ() (HZ1)
#define COMPRESSOR_SET_HZ(hz) (HZ1 = (hz))
#endif

// Управление состоянием
#if FF_S4_COMPRESSOR_SERVICE
#define COMPRESSOR_UPDATE(regulator_hz) (g_compressor_service.update(regulator_hz))
#define COMPRESSOR_SEND_COMMAND() (g_compressor_service.sendCommand())
#else
#define COMPRESSOR_UPDATE(regulator_hz) (HZ1 = (regulator_hz))
#define COMPRESSOR_SEND_COMMAND() (sendComp1(HZ1))
#endif

// Специальные режимы
#if FF_S4_COMPRESSOR_SERVICE
#define COMPRESSOR_SHUTDOWN() (g_compressor_service.shutdown())
#define COMPRESSOR_DEFROST_MODE(speed) (g_compressor_service.setDefrostMode(speed))
#else
#define COMPRESSOR_SHUTDOWN() (HZ1 = -1)
#define COMPRESSOR_DEFROST_MODE(speed) (HZ1 = (speed))
#endif

#endif
```

### Шаг 2: Расширить CompressorService

```cpp
class CompressorService {
public:
  struct State {
    int current_hz;
    int target_hz;
    bool is_running;
    uint32_t last_change_ms;
  };

  // Основное управление
  State update(int regulator_hz);
  void sendCommand();
  
  // Состояние
  int getCurrentHz() const;
  void setTargetHz(int hz);
  
  // Специальные режимы
  void shutdown();
  void setDefrostMode(int speed);
  
  // Ограничения
  int applyLimits(int hz, int hz_min, int hz_max);
  
private:
  State state_;
  void sendComp1Internal(int hz);
};

extern CompressorService g_compressor_service;
```

### Риски Compressor миграции
- 🔴 **Критично**: HZ1 используется в 15+ местах
- 🔴 **Критично**: Логика отключения при F1_min
- 🔴 **Критично**: Координация с defrost режимами
- 🟡 **Средне**: Transport вызовы sendComp1()

## Координация между сервисами

### Критическая точка: Defrost → EEV → Compressor

```cpp
// В recup_124.ino:980 (текущий код)
eev_controller.setDefrostTargetPosition(dout.eevPosition);

// В recup_124.ino:983-993 (управление компрессором при defrost)
if (dout.compressorMode == DefrostCompressorMode::OFF) {
    HZ1 = 0;
} else if (dout.compressorMode == DefrostCompressorMode::MIN_SPEED) {
    HZ1 = F1_min;
}
```

### Решение: Координированный интерфейс

```cpp
// Новый подход через domain contracts
struct DefrostCoordinationCommand {
  int eev_position;
  DefrostCompressorMode compressor_mode;
  int compressor_speed;
};

// В defrost_service.cpp
void DefrostService::applyCoordination(const DefrostCoordinationCommand& cmd) {
  EEV_SET_DEFROST_POSITION(cmd.eev_position);
  
  switch (cmd.compressor_mode) {
    case DefrostCompressorMode::OFF:
      COMPRESSOR_DEFROST_MODE(0);
      break;
    case DefrostCompressorMode::MIN_SPEED:
      COMPRESSOR_DEFROST_MODE(F1_min);
      break;
    // ...
  }
}
```

## Этапы внедрения

### Этап 1: EEV Service (FF_S4_EEV_SERVICE)
1. Создать `eev_legacy_shim.h`
2. Расширить `EevService` с недостающими методами
3. Заменить прямые вызовы на макросы в `recup_124.ino`, `var.ino`
4. Тестирование с FF_S4_EEV_SERVICE=1

### Этап 2: Compressor Service (FF_S4_COMPRESSOR_SERVICE)
1. Создать `compressor_legacy_shim.h`
2. Реализовать полный `CompressorService`
3. Заменить прямые обращения к HZ1 на макросы
4. Вынести `sendComp1()` в transport слой
5. Тестирование с FF_S4_COMPRESSOR_SERVICE=1

### Этап 3: Координация
1. Реализовать `DefrostCoordinationCommand`
2. Обновить defrost логику для использования координации
3. Тестирование всех режимов оттайки

## Критерии готовности

- ✅ Поведение при всех FF_S4_* = 0 идентично baseline
- ✅ Нет прямых вызовов Serial2/MQTT из domain модулей
- ✅ Все сценарии defrost/manual/auto работают корректно
- ✅ EEV-регуляция эквивалентна baseline
- ✅ Компрессор соблюдает все ограничения и таймеры

---
*Подготовлено: senior-domain-control-migrator для верификаторов S4*
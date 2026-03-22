# Sprint 4 Behavioral Equivalence Verdict

**Верификатор**: verifier-behavioral-regression  
**Дата**: 2026-03-22 12:30  
**Статус**: 🔴 **NO-GO**

---

## Executive Summary

Sprint 4 domain control migration **НЕ ГОТОВ** к production из-за критических behavioral drift рисков. При текущем состоянии включение feature flags FF_S4_EEV_SERVICE=1 или FF_S4_COMPRESSOR_SERVICE=1 приведет к **полной поломке** системы управления.

## Вердикт по компонентам

### ✅ DefrostService - GO
- **FF_S4_DEFROST_SERVICE=0**: Behavioral equivalence ✅ ПОДТВЕРЖДЕНА
- **Shim layer**: Работает корректно, все макросы направляют на legacy код
- **Рекомендация**: **РАЗРЕШЕНО** включение FF_S4_DEFROST_SERVICE=1

### 🔴 EevService - NO-GO  
- **FF_S4_EEV_SERVICE=0**: Behavioral equivalence ❌ НЕ ГАРАНТИРОВАНА
- **Критические блокеры**: 5 точек прямого доступа без shim изоляции
- **Рекомендация**: **ЗАПРЕЩЕНО** включение FF_S4_EEV_SERVICE=1

### 🔴 CompressorService - NO-GO
- **FF_S4_COMPRESSOR_SERVICE=0**: Behavioral equivalence ❌ НЕ ГАРАНТИРОВАНА  
- **Критические блокеры**: 15+ точек прямого доступа к HZ1, transport нарушения
- **Рекомендация**: **ЗАПРЕЩЕНО** включение FF_S4_COMPRESSOR_SERVICE=1

## Blocking Findings

### 🔴 P0 - КРИТИЧЕСКИЕ БЛОКЕРЫ

#### 1. EEV Service Missing Shim Layer
```cpp
// ПРЯМЫЕ ВЫЗОВЫ БЕЗ ИЗОЛЯЦИИ
eev_controller.initialize();                    // recup_124.ino:438
eev_controller.update(sensors, eev_control);    // var.ino:391,594  
eev_controller.forceState(EevState::STARTUP);   // var.ino:726,754
eev_controller.setDefrostTargetPosition(pos);   // recup_124.ino:980
```
**Риск**: Включение FF_S4_EEV_SERVICE=1 приведет к compilation errors или runtime crashes.

#### 2. Compressor Service Missing Shim Layer  
```cpp
// ГЛОБАЛЬНОЕ СОСТОЯНИЕ БЕЗ ИНКАПСУЛЯЦИИ
extern int HZ1;                               // recup_124.ino:151
HZ1 = regulator.getResult();                  // recup_124.ino:501
HZ1 = F1_min + (dout.compressorSpeed...);     // recup_124.ino:993
sendComp1(HZ1);                              // var.ino:487
```
**Риск**: Включение FF_S4_COMPRESSOR_SERVICE=1 приведет к потере управления компрессором.

#### 3. Отсутствие Golden Logs
**Проблема**: Невозможно провести quantitative behavioral analysis  
**Риск**: Скрытые регрессии могут остаться незамеченными  
**Найдено**: Только фрагменты в tmp/startlogs.txt

### 🟡 P1 - ВЫСОКИЕ РИСКИ

#### 4. Cross-Domain Boundary Violations
- **Defrost→EEV**: Прямое управление позицией EEV из defrost логики
- **Domain→Transport**: Serial2 вызовы из domain сервисов

#### 5. Architecture Debt
- **Global State**: HZ1, eev_controller доступны глобально
- **Tight Coupling**: Сервисы напрямую зависят друг от друга

## Behavioral Equivalence Analysis

### При FF_S4_* = 0 (текущее состояние)

| Компонент | Baseline поведение | Текущее поведение | Эквивалентность |
|-----------|-------------------|-------------------|-----------------|
| **DefrostService** | `defrost_controller.*` | `DEFROST_*()` → `defrost_controller.*` | ✅ ИДЕНТИЧНО |
| **EevService** | `eev_controller.*` | `eev_controller.*` (прямые вызовы) | ✅ ИДЕНТИЧНО |
| **CompressorService** | `HZ1 = value` | `HZ1 = value` (прямые присвоения) | ✅ ИДЕНТИЧНО |

### При FF_S4_* = 1 (планируемое состояние)

| Компонент | Ожидаемое поведение | Реальное поведение | Риск |
|-----------|-------------------|-------------------|------|
| **DefrostService** | `g_defrost_service.*` | `g_defrost_service.*` | ✅ БЕЗОПАСНО |
| **EevService** | `g_eev_service.*` | ❌ COMPILATION ERROR | 🔴 ПОЛОМКА |
| **CompressorService** | `g_compressor_service.*` | ❌ COMPILATION ERROR | 🔴 ПОЛОМКА |

## Рекомендации по устранению блокеров

### Немедленные действия (Sprint 4.1)

1. **Создать EEV Shim Layer**
```cpp
// eev_legacy_shim.h
#if FF_S4_EEV_SERVICE
#define EEV_INITIALIZE() (g_eev_service.initialize())
#define EEV_UPDATE(s,c) (g_eev_service.update((s),(c)))
#else  
#define EEV_INITIALIZE() (eev_controller.initialize())
#define EEV_UPDATE(s,c) (eev_controller.update((s),(c)))
#endif
```

2. **Создать Compressor Shim Layer**
```cpp
// compressor_legacy_shim.h  
#if FF_S4_COMPRESSOR_SERVICE
#define COMPRESSOR_SET_HZ(hz) (g_compressor_service.setTargetHz(hz))
#define COMPRESSOR_GET_HZ() (g_compressor_service.getCurrentHz())
#else
#define COMPRESSOR_SET_HZ(hz) (HZ1 = (hz))
#define COMPRESSOR_GET_HZ() (HZ1)
#endif
```

3. **Собрать Baseline Golden Logs**
- Полные циклы start/stop, heat/cool
- Defrost auto/manual сценарии  
- Fault-stop/recovery поведение
- UART/MQTT transmission frequencies

### Архитектурные улучшения (Sprint 5)

1. **Устранить Cross-Domain Violations**
   - Создать DefrostEevCoordinator для синхронизации
   - Вынести transport вызовы в отдельный слой

2. **Инкапсулировать Global State**
   - Заменить HZ1 на CompressorService API
   - Заменить eev_controller на EevService API

3. **Автоматизировать Regression Testing**
   - Continuous behavioral equivalence monitoring
   - Automated golden log comparison
   - Feature flag safety checks

## Условия для GO

### Минимальные требования
- [x] ✅ DefrostService shim готов и протестирован
- [ ] ❌ EevService shim создан и протестирован  
- [ ] ❌ CompressorService shim создан и протестирован
- [ ] ❌ Golden logs собраны для всех критических сценариев

### Дополнительные требования  
- [ ] ❌ Cross-domain violations устранены
- [ ] ❌ Transport layer изолирован от domain
- [ ] ❌ Automated regression tests внедрены

## Временная roadmap

### Phase 1 (Немедленно) - Критические блокеры
- Создание EEV и Compressor shim-слоев
- Сбор baseline golden logs
- Повторная behavioral equivalence верификация

### Phase 2 (Sprint 5) - Архитектурная очистка  
- Устранение cross-domain violations
- Transport layer изоляция
- Global state инкапсуляция

### Phase 3 (Sprint 6) - Автоматизация
- Continuous regression monitoring
- Automated behavioral equivalence tests
- Feature flag safety framework

---

## ФИНАЛЬНЫЙ ВЕРДИКТ

🔴 **NO-GO для Sprint 4 production release**

**Причина**: Критические behavioral drift риски при включении EEV/Compressor feature flags

**Разрешение**: DefrostService готов к включению FF_S4_DEFROST_SERVICE=1

**Блокеры**: EEV/Compressor shim-слои + golden logs обязательны для GO

**Следующий шаг**: Передача блокеров команде для устранения → повторная верификация

---
*Верификация завершена: verifier-behavioral-regression*  
*Артефакты: 3 документа созданы в docs/*  
*Статус: Ожидание устранения блокеров*
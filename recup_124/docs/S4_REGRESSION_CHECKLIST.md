# Sprint 4 Regression Checklist

**Дата**: 2026-03-22  
**Верификатор**: verifier-behavioral-regression  
**Статус**: 🔴 **FAIL** - Критические блокеры

## Behavioral Equivalence Tests (FF_S4_* = 0 vs baseline)

### ✅ PASS: DefrostService
- [x] Start/Stop циклы идентичны baseline
- [x] State transitions через DEFROST_GET_STATE() корректны  
- [x] Update логика через DEFROST_UPDATE() эквивалентна
- [x] MQTT публикация состояний без изменений
- [x] Shim-макросы корректно направляют на legacy код

### 🔴 FAIL: EevService  
- [ ] ❌ **НЕТ SHIM** - прямые вызовы eev_controller.*
- [ ] ❌ **КРИТИЧНО** - initialize(), update(), forceState() без изоляции
- [ ] ❌ **КРИТИЧНО** - setDefrostTargetPosition() нарушает границы
- [ ] ❌ **КРИТИЧНО** - isCompressorAllowedToChange() без shim

### 🔴 FAIL: CompressorService
- [ ] ❌ **НЕТ SHIM** - глобальная переменная HZ1
- [ ] ❌ **КРИТИЧНО** - 15+ прямых доступов к HZ1
- [ ] ❌ **КРИТИЧНО** - sendComp1() в domain логике  
- [ ] ❌ **КРИТИЧНО** - регулятор напрямую устанавливает HZ1

## Golden Log Analysis

### 🔴 FAIL: Отсутствие baseline данных
- [ ] ❌ **БЛОКЕР** - нет golden logs для сравнения
- [ ] ❌ **БЛОКЕР** - нет метрик UART/MQTT частот
- [ ] ❌ **БЛОКЕР** - невозможен quantitative analysis

### Доступные фрагменты
- [x] Частичные EEV state transitions в tmp/startlogs.txt
- [ ] ❌ Отсутствуют полные циклы heat/cool
- [ ] ❌ Отсутствуют defrost auto/manual циклы  
- [ ] ❌ Отсутствуют fault-stop/recovery сценарии

## Critical Architecture Violations

### 🔴 Cross-Domain Boundaries
- [ ] ❌ **recup_124.ino:980** - Defrost→EEV прямое управление
- [ ] ❌ **var.ino:103** - Domain→Transport прямые вызовы
- [ ] ❌ **15+ мест** - HZ1 глобальное состояние без инкапсуляции

### 🔴 Missing Isolation Layers
- [ ] ❌ **eev_legacy_shim.h** - не существует
- [ ] ❌ **compressor_legacy_shim.h** - не существует  
- [ ] ❌ **transport layer** - domain напрямую вызывает Serial2

## Blocking Findings

| Приоритет | Блокер | Файлы | Статус |
|-----------|--------|-------|--------|
| 🔴 **P0** | EEV Service Missing Shim | recup_124.ino, var.ino | КРИТИЧНО |
| 🔴 **P0** | Compressor Service Missing Shim | recup_124.ino, var.ino | КРИТИЧНО |  
| 🔴 **P0** | Отсутствие Golden Logs | - | КРИТИЧНО |
| 🟡 **P1** | Cross-Domain Violations | recup_124.ino:980, var.ino:103 | ВЫСОКИЙ |
| 🟡 **P1** | Global State Pollution | HZ1, eev_controller | ВЫСОКИЙ |

## Готовность к Production

### ✅ ГОТОВ: DefrostService
- **FF_S4_DEFROST_SERVICE=1** - РАЗРЕШЕНО к включению
- **Behavioral equivalence** - ПОДТВЕРЖДЕНА
- **Shim layer** - РАБОТАЕТ корректно

### 🔴 НЕ ГОТОВ: EevService
- **FF_S4_EEV_SERVICE=1** - ❌ ЗАПРЕЩЕНО к включению
- **Риск** - Полная поломка EEV регулирования
- **Требуется** - Создание eev_legacy_shim.h

### 🔴 НЕ ГОТОВ: CompressorService  
- **FF_S4_COMPRESSOR_SERVICE=1** - ❌ ЗАПРЕЩЕНО к включению
- **Риск** - Полная поломка компрессорного управления
- **Требуется** - Создание compressor_legacy_shim.h + инкапсуляция HZ1

## Финальный вердикт

🔴 **NO-GO** - Sprint 4 НЕ ГОТОВ к production

**Условия для GO**:
1. ✅ Создать EEV shim-слой
2. ✅ Создать Compressor shim-слой  
3. ✅ Собрать baseline golden logs
4. ✅ Повторная верификация behavioral equivalence

**Временное разрешение**:
- DefrostService готов к включению
- Остальные сервисы заблокированы до устранения критических блокеров

---
*Checklist: 1/3 сервисов готовы, 3 критических блокера*
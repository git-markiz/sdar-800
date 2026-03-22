# Поручение: sprint-remediation-proxy (S4, 2-й цикл NO-GO)

Скопируй в чат с агентом **sprint-remediation-proxy**.

---

## Контекст

- **Sprint:** 4
- **Gate Decision:** NO-GO (документ: `docs/S4_GATE_DECISION_2026-03-22.md`)
- **Trigger:** Формальная re-verification после первого remediation

## Blocking Findings (1)

### Feature-flag guards в EEVController

**Файл:** `eev_controller.cpp`

**Проблема:** Добавленные в S4 guards меняют поведение при `FF_S4_*=0`, нарушая behavioural equivalence (Gate A).

**Guard 1 — строки 123–129:**
```cpp
// Guard (S4): не переходить в DEFROST из SAFETY_HOLD — защита имеет приоритет
if (sensors.defrost_mode) {
    if (current_state == EevState::SAFETY_HOLD) {
        output.status_message = "EEV: DEFROST blocked, in SAFETY_HOLD";
        // не переходим в DEFROST
    } else if (current_state != EevState::DEFROST) {
```
При FF_S4_EEV_SERVICE=0 должно вести себя как baseline — без блокировки DEFROST из SAFETY_HOLD.

**Guard 2 — строки 968–974:**
```cpp
// Guard (S4): не прерывать defrost принудительными переходами
if (current_state == EevState::DEFROST && new_state != EevState::DEFROST) {
    Serial.println("forceState blocked: EEV in DEFROST");
    return;
}
```
При FF_S4_EEV_SERVICE=0 forceState() должен работать как раньше (без блокировки).

**Требуемое решение:**
- Окружить оба guard `#if FF_S4_EEV_SERVICE` / `#endif`
- В ветке `#else` (FF=0) — legacy-поведение: без guard, как до S4

## Scope

- Только минимальные изменения для устранения blocking finding
- Никаких дополнительных рефакторингов
- Compile-sanity обязателен после правок

## После remediation

1. Прогнать `.\compile.ps1`
2. Инициировать повторную верификацию через sprint-verification-proxy (или Lead запустит verifiers)
3. Вернуть Re-Verification Verdict: GO / NO-GO

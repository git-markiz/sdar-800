# Agent Orchestration Runbook (Resume-Safe)

Цель: сохранить устойчивый процесс командной работы агентов по 6-спринтовому рефакторингу так, чтобы после прерывания можно было продолжить с последнего валидного gate.

## 1) Состав команды

- Lead: `lead-embedded-strangler-orchestrator`
- HR/Staffing: `hr-agent`
- Executors:
  - `senior-core-runtime-refactorer`
  - `senior-io-adapter-dispatch-engineer`
  - `senior-safety-mode-architect`
  - `senior-domain-control-migrator`
  - `middle-config-governance-engineer`
- Verifiers:
  - `verifier-behavioral-regression`
  - `verifier-safety-sync`
  - `verifier-timing-jitter-watchdog`
  - `verifier-fsm-defrost-eev-sync`
  - `embedded-resource-monitor`
- NO-GO remediator:
  - `sprint-remediation-proxy`
- Compile sanity:
  - локальный `recup_124/compile.ps1` (Arduino CLI; FQBN с `PartitionScheme=huge_app`)
  - **Arduino CLI в sandbox недоступен:** включить compile для агентов — см. `docs/AGENT_COMPILE_SETUP.md` (Command Allowlist)

## 2) Compile-sanity (Arduino CLI)

Перед verification и после remediation обязательно:

1. `cd recup_124`
2. `.\compile.ps1` (или `arduino-cli compile -b esp32:esp32:esp32:PartitionScheme=huge_app .`)
3. Если FAIL — передать вывод в `sprint-remediation-proxy` как blocking finding.
4. Если агент сообщает «Arduino CLI недоступен» — добавить команду в Command Allowlist (см. `docs/AGENT_COMPILE_SETUP.md`).

Агенты `sprint-verification-proxy` и `sprint-remediation-proxy` должны включать результат compile в Gate C.

## 3) Обязательные артефакты каждого спринта

Перед переходом к следующему спринту должны быть сформированы:

1. Sprint Brief
2. Interface Contract (DTO/events/ownership)
3. Migration Diff Plan
4. Verification Report(s)
5. Gate Decision (Go/No-Go + risk register)

## 4) Gate-модель (что обязательно пройти)

- Gate A: Behavioral equivalence (golden logs/checklist)
- Gate B: Safety and sync consistency
- Gate C: Timing/watchdog/resource budget
- Gate D: Architectural contracts/isolation

Переход к следующему спринту:
- всегда требуется `A + B`
- `C` обязателен для S1, S4, S6
- `D` обязателен для S2, S4, S5

## 5) Ownership по спринтам

### Sprint 1
- Executor: `senior-core-runtime-refactorer`
- Verifiers: `verifier-behavioral-regression`, `verifier-timing-jitter-watchdog`, `embedded-resource-monitor`
- Выход: core skeleton, scheduler periods, baseline timing/resource snapshot

### Sprint 2
- Executor: `senior-io-adapter-dispatch-engineer`
- Verifiers: `verifier-behavioral-regression`, `embedded-resource-monitor`
- Выход: adapter contracts, unified command mapping, UART/MQTT compatibility report

### Sprint 3
- Executor: `senior-safety-mode-architect`
- Verifiers: `verifier-safety-sync`, `verifier-fsm-defrost-eev-sync`, `verifier-behavioral-regression`
- Выход: fault priority matrix, mode transitions, sync verdict

### Sprint 4
- Executor: `senior-domain-control-migrator`
- Verifiers: `verifier-fsm-defrost-eev-sync`, `verifier-safety-sync`, `verifier-behavioral-regression`, `verifier-timing-jitter-watchdog`, `embedded-resource-monitor`
- Выход: service contracts, ownership matrix, defrost/EEV sync report, timing impact

### Sprint 5
- Executor: `middle-config-governance-engineer`
- Verifiers: `verifier-behavioral-regression`, `embedded-resource-monitor`
- Выход: ConfigStore schema, precedence policy, persistence/validation report

### Sprint 6
- Executor: `senior-core-runtime-refactorer`
- Verifiers: `verifier-timing-jitter-watchdog`, `embedded-resource-monitor`, `verifier-behavioral-regression`, `verifier-fsm-defrost-eev-sync`, `verifier-safety-sync`
- Выход: delay-removal audit, final timing/resource gate, final regression gate

## 6) Правила параллельности

- Допустимо параллелить только verifiers после завершения executor-части спринта.
- Межспринтовая последовательность:
  - S1 -> S2 -> S3 -> S4 -> S5 -> S6
- Жесткие зависимости:
  - S2 не стартует до стабильного core API из S1
  - S3 не стартует до контрактов dispatcher из S2
  - S4 не стартует до стабильных safety/mode интерфейсов из S3
  - S5 не стартует до заморозки service contracts из S4

## 7) Минимальный протокол оркестрации (каждый спринт)

1. Lead формирует Sprint Brief + инварианты "без изменения поведения".
2. Назначенный Executor делает реализацию в границах спринта.
3. Lead передает артефакты в нужные verifier-агенты.
4. Verifier-агенты возвращают pass/fail и блокирующие замечания.
5. Lead выносит Gate Decision:
   - Go: переход на следующий спринт
   - No-Go: запуск `sprint-remediation-proxy` -> повторная проверка через `sprint-verification-proxy`

## 7.1) Обязательный NO-GO цикл

При любом `NO-GO` запрещено править вручную из оркестратора.

Порядок:
1. Передать findings в `sprint-remediation-proxy`.
2. Remediation proxy вносит только минимальные blocking-фиксы.
3. Remediation proxy инициирует повторную верификацию через `sprint-verification-proxy`.
4. Только после `GO` продолжать спринт/переход.

## 8) Чеклист восстановления после прерывания

При возобновлении:

1. Определить последний спринт со статусом `Go`.
2. Проверить наличие 5 обязательных артефактов для этого спринта.
3. Если gate закрыт не полностью:
   - не переходить дальше
   - доработать только текущий спринт
4. Перезапустить процесс с шага "Lead -> Sprint Brief" для активного спринта.
5. Обновить risk register перед новым запуском verifier-ов.

## 9) Формат статуса (короткий)

Использовать один и тот же шаблон статуса, чтобы легко продолжать работу:

- Active Sprint: Sx
- Executor: <agent>
- Verifiers: <list>
- Gates: A[ ] B[ ] C[ ] D[ ]
- Blocking Findings: <n>
- Next Action: <one line>

## 10) Политика безопасности изменений

- Никаких функциональных улучшений вне scope текущего спринта.
- Любой drift поведения требует explicit decision от Lead.
- Любой риск по timing/watchdog/FSM sync = блокирующий до исправления.


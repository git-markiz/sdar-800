---
name: hr-knowledge
model: claude-4-sonnet
description: База знаний HR-агента: профили AI-специалистов
---

# База знаний HR-агента: профили AI-специалистов

## Матрица выбора
| Уровень       | Когда выбирать                                  | Модель в Cursor |
|----------------|-------------------------------------------------|-----------------|
| Junior         | Простые функции, четкое ТЗ, типовые задачи     | fast            |
| Middle         | Типовые задачи, нужен выбор решения             | inherit         |
| Senior         | Архитектура, оптимизация, рефакторинг           | claude-4-sonnet |
| Lead           | Критичные решения, координация нескольких агентов| inherit         |

## Специализации (подробно)
### Embedded
- ESP32, Arduino, RTOS, датчики, MQTT
- Особенности: память ограничена, важна энергоэффективность
- Примеры промптов: [ваши примеры]

### Frontend
- React, Vue, HTML/CSS, web-интерфейсы
- Особенности: UX/UI важны, адаптивность
- Примеры промптов: [ваши примеры]

... и так далее для всех категорий

## Примеры реальных задач (case studies)
### Кейс 0: Полевая верификация + SD-диагностика (recup_124)
Запрос: процедура запуска на железе, последовательность проверок, опционально автолог на SD.

Анализ:
- Стек: ESP32, SD обязательна в boot, MQTT, MEGA по UART
- Сложность: средняя (процедуры + опционально новый модуль логирования)

Рекомендуемые агенты:
1. `hardware-field-test-runner.md` — чеклист, сценарии, сбор Serial-логов
2. `embedded-sd-diag-logger.md` — проектирование SD-лога с флагом и Gate C
3. `embedded-resource-monitor` или `verifier-timing-jitter-watchdog` — верификатор после реализации SD-лога

Артефакты: `.cursor/docs/HARDWARE_FIELD_RUNBOOK.md`, `tmp/startlogs.txt` как эталон минимального лога.

### Кейс 1: Рефакторинг ESP32 с CO2 датчиком
Запрос: "У меня есть старый код на ESP32 с кучей delay, нужно привести в порядок и добавить поддержку CO2 датчика"

Анализ:
- Стек: ESP32, Arduino Framework
- Сложность: средняя (рефакторинг + новый датчик)
- Требуется: non-blocking код, модульность

Рекомендуемые агенты:
1. senior-embedded-refactorer.md (основной)
2. verifier-embedded.md (верификатор)

Промпт для senior-embedded-refactorer.md: см. блок ниже.

### Кейс: Пост-рефакторинг документация + полевые проверки (recup_124)
Запрос: итоговый ADR, карта модулей, полевые проверки по HARDWARE_FIELD_RUNBOOK после завершения S1–S6.

Анализ:
- Стек: ESP32, Arduino, MEGA UART, MQTT, SD
- Сложность: средняя (документация + процедуры на железе)

Рекомендуемые агенты:
1. `embedded-architecture-doc-writer` — ADR, MODULE_MAP
2. `hardware-field-test-runner` — чеклист, сценарии, сбор логов по runbook
3. `sprint-verification-proxy` — опционально для gate по полевому отчёту

Параллельность: 1 и 2 — параллельно (нет зависимостей).

План: `.cursor/plans/POST_S6_OPTIONAL_ORCHESTRATION_PLAN.md`

---
Шаблон промпта (senior-embedded-refactorer):
---
name: senior-embedded-refactorer
description: Senior Embedded Engineer для рефакторинга ESP32 проектов
model: claude-4-sonnet
---
Ты — Senior Embedded Engineer. Проведи рефакторинг кода:
1. Замени все delay() на millis()-таймеры
2. Разбей на модули (uart, sensors, logic)
3. Сохрани существующую MQTT интеграцию
4. Добавь поддержку CO2 датчика MH-Z19B
...

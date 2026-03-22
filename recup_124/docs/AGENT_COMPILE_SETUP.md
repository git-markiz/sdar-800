# Включение compile для агентов (Arduino CLI)

Агенты (executors, verifiers, remediation) часто запускаются в изолированном окружении (sandbox/WSL2), где Arduino CLI недоступен или не в PATH. Чтобы дать им возможность проверять сборку:

## Решение: Command Allowlist

Добавь команду compile в **Command Allowlist** Cursor. Allowlisted-команды выполняются **вне sandbox** (на хост-системе Windows) и имеют доступ к Arduino CLI.

### Шаги

1. **Cursor Settings** → **Cursor Settings** → **Agents** → **Auto-Run** → **Protection settings** → **Command Allowlist**
2. Нажми **Edit in settings.json** или добавь вручную.
3. Добавь в массив `cursor.terminal.allowList` (или эквивалентный ключ в твоей версии):

```json
{
  "cursor.terminal.allowList": [
    ".\\compile.ps1",
    "compile.ps1",
    "Set-Location"
  ]
}
```

**Вариант минимальный** (если allowlist работает по prefix match):
- `compile.ps1` — покроет вызовы вида `.\compile.ps1` из `recup_124`
- `Set-Location` — если агент делает `Set-Location "путь"; .\compile.ps1`

4. **Альтернатива через UI:** когда агент попытается запустить compile и получит блокировку — в диалоге выбери **«Add to allowlist»**. Команда автоматически попадёт в allowlist.

### Альтернатива: sandbox.json

Если нужно дать доступ к конкретному пути (например, к Arduino CLI), но это сложнее — allowlist проще.

### Требования к системе

Arduino CLI должен быть установлен и в PATH **на хост-системе** (Windows):

1. Скачать: https://github.com/arduino/arduino-cli/releases
2. Добавить в PATH
3. `arduino-cli core update-index`
4. `arduino-cli core install esp32:esp32`

Скрипт `compile.ps1` при старте обновляет PATH из реестра, но для allowlisted-команд это уже host-окружение.

---

## Для агентов

Используй **единую команду** для compile-sanity:

```
Set-Location "C:\Users\bigpu\Yandex.Disk\дом\вент\git\sdar-800\recup_124"; .\compile.ps1
```

Или из корня workspace:

```
cd recup_124; .\compile.ps1
```

Если команда отклонена — в отчёте укажи: **«Compile-sanity: BLOCKED (требует allowlist — см. docs/AGENT_COMPILE_SETUP.md)»**. Родительский чат/оркестратор может выполнить compile вручную.

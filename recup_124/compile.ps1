<#
.SYNOPSIS
  Верификация сборки проекта recup_124 для ESP32.
  Используется агентами (sprint-verification-proxy, sprint-remediation-proxy) для compile-sanity проверки.

.DESCRIPTION
  Требуется Arduino CLI с поддержкой ESP32. Установка:
  1. Скачать: https://github.com/arduino/arduino-cli/releases
  2. Добавить в PATH или разместить в текущей папке
  3. Выполнить: arduino-cli core update-index
  4. Выполнить: arduino-cli core install esp32:esp32

.EXAMPLE
  .\compile.ps1
  .\compile.ps1 -Verbose
#>

param(
    [switch]$Verbose,
    [string]$FQBN = "esp32:esp32:esp32:PartitionScheme=huge_app"
)

$ErrorActionPreference = "Stop"

# Обновить PATH из реестра (агенты часто стартуют с пустым PATH)
$env:Path = [System.Environment]::GetEnvironmentVariable("Path", "Machine") + ";" + [System.Environment]::GetEnvironmentVariable("Path", "User")

# Путь к скетчу (папка с recup_124.ino)
$sketchPath = $PSScriptRoot

# Проверка arduino-cli
$arduinoCli = Get-Command arduino-cli -ErrorAction SilentlyContinue
if (-not $arduinoCli) {
    Write-Error @"
Arduino CLI не найден. Агенты не могут проверить компиляцию.

Для включения compile-verification:
1. Установи Arduino CLI: https://github.com/arduino/arduino-cli/releases
2. Добавь arduino-cli в PATH
3. Установи ESP32 core:
   arduino-cli core update-index
   arduino-cli core install esp32:esp32
4. После этого агенты смогут запускать: .\compile.ps1
"@
    exit 1
}

$args = @(
    "compile",
    "-b", $FQBN,
    "--quiet"
)
if ($Verbose) {
    $args = $args | Where-Object { $_ -ne "--quiet" }
    $args += "--verbose"
}

Push-Location $sketchPath
try {
    & arduino-cli $args
    $exitCode = $LASTEXITCODE
    if ($exitCode -eq 0) {
        Write-Host "OK: Сборка успешна" -ForegroundColor Green
        exit 0
    } else {
        Write-Host "FAIL: Ошибка сборки (exit $exitCode)" -ForegroundColor Red
        exit $exitCode
    }
} finally {
    Pop-Location
}

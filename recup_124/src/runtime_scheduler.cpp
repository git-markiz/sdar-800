#include "runtime_scheduler.h"
#include "io/uart_mega_adapter.h"
#include "domain/heat_pump_regulator.h"

// External references to legacy functions and variables
extern void sendRelaySet();
extern void sendDigitalOut();
extern void sendAnalogOUT();
extern void sendComp1(int hz);
extern void workERV();
extern void initWiFi();
extern void Send_data_to_server();
extern void StopBLE();
extern void sendERV(int steps);
extern void legacy_ble_notify_tick_166ms();

// External global variables
extern int co;
extern int HZ1, currentHz1, F1_min;
extern bool SET_ON, FlagZashita_OK, Permit_Ottaika, Flag_OttaikaON;
extern bool wifi;
extern bool TENs, dogrevT6, wifi_permit, BLE_permit, BLE_connect, deviceConnected;
extern int modeHP, modeHP_ONstart;
extern bool startREG, sR7, sR2, sR1, sR6, sR5, sR8;
extern int TypeHP, T0_min_to_Dogrev, AnalogUstav4, BLE_count, wifi_count, Timer_to_server;
extern float st0, st6;
extern int currentERV;
extern String erv_s;

RuntimeScheduler g_runtime_scheduler;

RuntimeScheduler::RuntimeScheduler() 
    : eev_init_state_(EEVInitState::IDLE)
    , eev_init_start_time_(0)
    , shutdown_state_(ShutdownState::IDLE)
    , shutdown_start_time_(0)
    , shutdown_type_hp_(0)
    , tasks_registered_(false) {
}

void RuntimeScheduler::init() {
    if (tasks_registered_) {
        return;
    }
    
    // Register all runtime tasks with their periods
    g_scheduler.addPeriodicTask(166, taskMainSecondary);      // Main secondary systems
    g_scheduler.addPeriodicTask(1000, taskSafetyCheck);       // Safety protection check
    g_scheduler.addPeriodicTask(5000, taskTENControl);        // TEN heater control
    g_scheduler.addPeriodicTask(5000, taskModeReversalCheck); // Mode reversal check
    g_scheduler.addPeriodicTask(1000, taskDefrostFSM);        // Defrost FSM
    g_scheduler.addPeriodicTask(100, taskMainAlgorithm);      // Main algorithm
    g_scheduler.addPeriodicTask(6000, taskWiFiInit);          // WiFi initialization
    g_scheduler.addPeriodicTask(1000, taskServerComm);        // Server communication (checked internally)
    
    // State machine tasks for delayed operations
    g_scheduler.addPeriodicTask(100, taskEEVInit);            // EEV init state machine
    g_scheduler.addPeriodicTask(1000, taskShutdownSequence);  // Shutdown sequence state machine
    
    tasks_registered_ = true;
    Serial.println("[RuntimeScheduler] All tasks registered");
}

void RuntimeScheduler::tick(uint32_t now_ms) {
    // TaskScheduler handles all timing automatically
    g_scheduler.tick(now_ms);
}

void RuntimeScheduler::startEEVInitSequence() {
    if (eev_init_state_ == EEVInitState::IDLE) {
        eev_init_state_ = EEVInitState::CLOSING;
        eev_init_start_time_ = millis();
        Serial.println("[RuntimeScheduler] Starting EEV init sequence");
    }
}

void RuntimeScheduler::startShutdownSequence(int typeHP) {
    if (shutdown_state_ == ShutdownState::IDLE) {
        shutdown_state_ = ShutdownState::WAITING_FIRST_DELAY;
        shutdown_start_time_ = millis();
        shutdown_type_hp_ = typeHP;
        Serial.println("[RuntimeScheduler] Starting shutdown sequence");
    }
}

// Task callback implementations
void RuntimeScheduler::taskMainSecondary() {
    // Original previousMillis logic (166ms cycle)
    if (co == 1) {
        sendRelaySet();
    } else if (co == 2) {
        sendDigitalOut();
    } else if (co == 3) {
        sendAnalogOUT();
    } else if (co == 4) {
        if (HZ1 == 0 && currentHz1 <= F1_min) {
            HZ1 = -1;
        }
        sendComp1(HZ1);
    } else if (co == 5) {
        HeatPumpRegulator::tick();
    } else if (co == 6) {
        workERV();
    } else if (co == 7) {
        BLE_count += 1;
        if (BLE_count == 40 && !deviceConnected) {
            StopBLE();
            wifi_permit = 1;
            BLE_permit = 0;
        }
        if (BLE_count == 180 && BLE_connect) {
            StopBLE();
            wifi_permit = 1;
            BLE_permit = 0;
        }
    }

    legacy_ble_notify_tick_166ms();

    co++;
    if (co >= 8) {
        co = 1;
    }
}

void RuntimeScheduler::taskSafetyCheck() {
    // Original previousMillis1 logic (1000ms cycle)
    if (millis() > 10000) {  // Original condition
        // Wave 2 Phase C: Mega receive must be wired through UartMegaAdapter.
        g_uart_adapter.processIncomingMegaLegacy();
        // Safety check logic would be called here
        // (moved to separate safety manager in Sprint 3)
    }
}

void RuntimeScheduler::taskTENControl() {
    // Wave 2 Phase C: TEN single source of truth.
    // TEN updates (sR1/sR2 and AnalogUstav4) are applied only in recup_124.ino
    // via the lastTENMs (5000ms) guard. This task intentionally does nothing
    // to avoid a second 5s periodic writer (periodic mix) in safety/defrost/TEN paths.
}

void RuntimeScheduler::taskModeReversalCheck() {
    // Original previousMillis7 logic (5000ms cycle)
    if (modeHP != modeHP_ONstart) {
        startREG = 0;
        HZ1 = 0;
        if (currentHz1 < 3) {
            // ESP.restart(); // Would be handled by safety manager
        }
    }
}

void RuntimeScheduler::taskDefrostFSM() {
    // Original previousMillis8 logic (1000ms cycle)
    if (SET_ON && Permit_Ottaika && TypeHP == 3 && FlagZashita_OK) {
        // Defrost FSM logic would be called here
        // (handled by DefrostController in Sprint 4)
    }
}

void RuntimeScheduler::taskMainAlgorithm() {
    // Original previousMillis9 logic (100ms cycle)
    // Main heat pump algorithm logic would be here
    // This is the core control loop that needs highest frequency
}

void RuntimeScheduler::taskWiFiInit() {
    // Original previousMillis_initWifi logic (6000ms cycle)
    if (!wifi) {
        if (wifi_count == 10) {
            // ESP.restart(); // Would be handled by safety manager
        } else if (wifi_permit) {
            wifi_count += 1;
            initWiFi();
        }
    } else {
        wifi_count = 0;
    }
}

void RuntimeScheduler::taskServerComm() {
    // Original previousMillis_toServer logic (variable cycle)
    static uint32_t last_server_send = 0;
    uint32_t server_interval = Timer_to_server * 1100;
    
    if (millis() - last_server_send >= server_interval) {
        last_server_send = millis();
        if (wifi) {
            Send_data_to_server();
        }
        
        if (millis() > 4000000000UL) {
            // ESP.restart(); // Would be handled by safety manager
        }
    }
}

void RuntimeScheduler::taskEEVInit() {
    g_runtime_scheduler.runTaskEEVInit();
}

void RuntimeScheduler::runTaskEEVInit() {
    // Non-blocking EEV initialization state machine
    uint32_t now = millis();
    
    switch (eev_init_state_) {
        case EEVInitState::IDLE:
            // Nothing to do
            break;
            
        case EEVInitState::CLOSING:
            Serial.println("Отработка ЭРВ");
            currentERV = 0;
            sendERV(-250);  // Close completely
            Serial.println(erv_s);
            eev_init_state_ = EEVInitState::WAITING_CLOSE;
            eev_init_start_time_ = now;
            break;
            
        case EEVInitState::WAITING_CLOSE:
            if (now - eev_init_start_time_ >= 10000) {  // Wait 10 seconds
                eev_init_state_ = EEVInitState::OPENING;
            }
            break;
            
        case EEVInitState::OPENING:
            currentERV = 200;
            sendERV(200);
            Serial.println(erv_s);
            eev_init_state_ = EEVInitState::WAITING_OPEN;
            eev_init_start_time_ = now;
            break;
            
        case EEVInitState::WAITING_OPEN:
            if (now - eev_init_start_time_ >= 5000) {  // Wait 5 seconds
                eev_init_state_ = EEVInitState::COMPLETE;
            }
            break;
            
        case EEVInitState::COMPLETE:
            eev_init_state_ = EEVInitState::IDLE;  // Reset for next use
            break;
    }
}

void RuntimeScheduler::taskShutdownSequence() {
    g_runtime_scheduler.runTaskShutdownSequence();
}

void RuntimeScheduler::runTaskShutdownSequence() {
    // Non-blocking shutdown sequence state machine
    uint32_t now = millis();
    
    switch (shutdown_state_) {
        case ShutdownState::IDLE:
            // Nothing to do
            break;
            
        case ShutdownState::WAITING_FIRST_DELAY:
            if (now - shutdown_start_time_ >= 15000) {  // Wait 15 seconds
                if (shutdown_type_hp_ == 0) {  // Geo
                    Serial.println("Выключение насоса входящего");
                    sR6 = 0;
                    // pumpIN = "0"; // Would be handled by pump controller
                    shutdown_state_ = ShutdownState::PUMP_IN_OFF;
                    shutdown_start_time_ = now;
                } else {
                    shutdown_state_ = ShutdownState::COMPLETE;
                }
            }
            break;
            
        case ShutdownState::PUMP_IN_OFF:
            // Immediate transition to next delay
            shutdown_state_ = ShutdownState::WAITING_SECOND_DELAY;
            shutdown_start_time_ = now;
            break;
            
        case ShutdownState::WAITING_SECOND_DELAY:
            if (now - shutdown_start_time_ >= 15000) {  // Wait another 15 seconds
                Serial.println("Выключение насоса исходящего");
                sR5 = 0;
                // pumpOUT = "0"; // Would be handled by pump controller
                shutdown_state_ = ShutdownState::COMPLETE;
            }
            break;
            
        case ShutdownState::COMPLETE:
            shutdown_state_ = ShutdownState::IDLE;  // Reset for next use
            break;
    }
}
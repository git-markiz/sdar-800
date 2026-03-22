#ifndef RUNTIME_SCHEDULER_H
#define RUNTIME_SCHEDULER_H

#include <Arduino.h>
#include "task_scheduler.h"

// Runtime task scheduling for Sprint 6 delay removal
class RuntimeScheduler {
public:
    RuntimeScheduler();
    void init();
    void tick(uint32_t now_ms);
    
    // State management for delayed operations
    void startEEVInitSequence();
    void startShutdownSequence(int typeHP);
    bool isEEVInitInProgress() const { return eev_init_state_ != EEVInitState::IDLE; }
    bool isShutdownInProgress() const { return shutdown_state_ != ShutdownState::IDLE; }
    
private:
    enum class EEVInitState {
        IDLE = 0,
        CLOSING = 1,
        WAITING_CLOSE = 2,
        OPENING = 3,
        WAITING_OPEN = 4,
        COMPLETE = 5
    };
    
    enum class ShutdownState {
        IDLE = 0,
        WAITING_FIRST_DELAY = 1,
        PUMP_IN_OFF = 2,
        WAITING_SECOND_DELAY = 3,
        PUMP_OUT_OFF = 4,
        COMPLETE = 5
    };
    
    // Task callbacks
    static void taskMainSecondary();
    static void taskSafetyCheck();
    static void taskTENControl();
    static void taskModeReversalCheck();
    static void taskDefrostFSM();
    static void taskMainAlgorithm();
    static void taskWiFiInit();
    static void taskServerComm();
    static void taskEEVInit();
    static void taskShutdownSequence();
    
    // Instance runners (called by static task callbacks)
    void runTaskEEVInit();
    void runTaskShutdownSequence();
    
    // State machines for delayed operations
    EEVInitState eev_init_state_;
    uint32_t eev_init_start_time_;
    
    ShutdownState shutdown_state_;
    uint32_t shutdown_start_time_;
    int shutdown_type_hp_;
    
    // Task registration tracking
    bool tasks_registered_;
};

extern RuntimeScheduler g_runtime_scheduler;

#endif // RUNTIME_SCHEDULER_H
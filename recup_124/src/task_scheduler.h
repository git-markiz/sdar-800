#ifndef TASK_SCHEDULER_H
#define TASK_SCHEDULER_H

#include <Arduino.h>

class TaskScheduler {
 public:
  using TaskCallback = void (*)();

  TaskScheduler();
  void reset();
  bool addPeriodicTask(uint32_t period_ms, TaskCallback callback);
  void tick(uint32_t now_ms);

 private:
  struct Slot {
    uint32_t period_ms;
    uint32_t last_run_ms;
    TaskCallback callback;
    bool used;
  };

  static const uint8_t kMaxTasks = 16;
  Slot slots_[kMaxTasks];
};

extern TaskScheduler g_scheduler;

#endif
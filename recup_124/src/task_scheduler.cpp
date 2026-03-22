#include "task_scheduler.h"

TaskScheduler g_scheduler;

TaskScheduler::TaskScheduler() {
  reset();
}

void TaskScheduler::reset() {
  for (uint8_t i = 0; i < kMaxTasks; ++i) {
    slots_[i].period_ms = 0;
    slots_[i].last_run_ms = 0;
    slots_[i].callback = nullptr;
    slots_[i].used = false;
  }
}

bool TaskScheduler::addPeriodicTask(uint32_t period_ms, TaskCallback callback) {
  if (period_ms == 0 || callback == nullptr) {
    return false;
  }

  for (uint8_t i = 0; i < kMaxTasks; ++i) {
    if (!slots_[i].used) {
      slots_[i].period_ms = period_ms;
      slots_[i].last_run_ms = 0;
      slots_[i].callback = callback;
      slots_[i].used = true;
      return true;
    }
  }

  return false;
}

void TaskScheduler::tick(uint32_t now_ms) {
  for (uint8_t i = 0; i < kMaxTasks; ++i) {
    if (!slots_[i].used) {
      continue;
    }

    Slot &slot = slots_[i];
    if (now_ms - slot.last_run_ms >= slot.period_ms) {
      slot.last_run_ms = now_ms;
      slot.callback();
    }
  }
}
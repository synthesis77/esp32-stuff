//
//  esp-diagnostics-helpers.h
//  
//
//  https://share.google/aimode/H0k2giPjsSZIzbdFI
//


#pragma once
#include "esphome.h"
#include "esp_freertos_hooks.h"
#include "esp_timer.h"
#include "lwip/stats.h"
#include <atomic>

static std::atomic<uint32_t> s_idle_ticks[2] = {0, 0};
static std::atomic<uint32_t> s_api_updates{0};
static std::atomic<uint32_t> s_ble_events{0};

static bool IRAM_ATTR idle_hook_core0() {
  s_idle_ticks[0].fetch_add(1, std::memory_order_relaxed);
  return true; // Called once per FreeRTOS tick (typically 1000 Hz)
}

static bool IRAM_ATTR idle_hook_core1() {
  s_idle_ticks[1].fetch_add(1, std::memory_order_relaxed);
  return true;
}

inline void diag_ble_event() {
  s_ble_events.fetch_add(1, std::memory_order_relaxed);
}

inline void diag_init() {
  esp_register_freertos_idle_hook_for_cpu(idle_hook_core0, 0);
#if portNUM_PROCESSORS > 1
  esp_register_freertos_idle_hook_for_cpu(idle_hook_core1, 1);
#endif

  // Hooks every entity state publish in ESPHome (which triggers HA API state packets)
  App.add_on_state_callback([](EntityBase *entity) {
    // Exclude our own diagnostic sensors from inflating the count
    if (entity->get_object_id().rfind("diag_", 0) != 0) {
      s_api_updates.fetch_add(1, std::memory_order_relaxed);
    }
  });
}

inline float diag_get_cpu_load(int core) {
  static int64_t last_us[2] = {0, 0};
  int64_t now = esp_timer_get_time();
  uint32_t idle = s_idle_ticks[core].exchange(0, std::memory_order_relaxed);

  if (last_us[core] == 0) {
    last_us[core] = now;
    return 0.0f;
  }

  float elapsed_s = (now - last_us[core]) / 1000000.0f;
  last_us[core] = now;
  if (elapsed_s <= 0.0f) return 0.0f;

  // CONFIG_FREERTOS_HZ is 1000 by default in ESPHome ESP-IDF
  float expected_ticks = elapsed_s * (float)CONFIG_FREERTOS_HZ;
  float idle_pct = (idle / expected_ticks) * 100.0f;
  if (idle_pct > 100.0f) idle_pct = 100.0f;
  if (idle_pct < 0.0f) idle_pct = 0.0f;
  return 100.0f - idle_pct;
}

inline float diag_get_api_rate() {
  static int64_t last_us = 0;
  int64_t now = esp_timer_get_time();
  uint32_t count = s_api_updates.exchange(0, std::memory_order_relaxed);
  if (last_us == 0) { last_us = now; return 0.0f; }
  float dt = (now - last_us) / 1000000.0f;
  last_us = now;
  return dt > 0 ? (count / dt) : 0.0f;
}

inline float diag_get_ble_rate() {
  static int64_t last_us = 0;
  int64_t now = esp_timer_get_time();
  uint32_t count = s_ble_events.exchange(0, std::memory_order_relaxed);
  if (last_us == 0) { last_us = now; return 0.0f; }
  float dt = (now - last_us) / 1000000.0f;
  last_us = now;
  return dt > 0 ? (count / dt) : 0.0f;
}

inline float diag_get_lwip_rx_rate() {
  static int64_t last_us = 0;
  static uint32_t last_cnt = 0;
  int64_t now = esp_timer_get_time();
  uint32_t cur = lwip_stats.link.recv;
  if (last_us == 0) { last_us = now; last_cnt = cur; return 0.0f; }
  float dt = (now - last_us) / 1000000.0f;
  uint32_t diff = cur - last_cnt;
  last_us = now; last_cnt = cur;
  return dt > 0 ? (diff / dt) : 0.0f;
}

inline float diag_get_lwip_tx_rate() {
  static int64_t last_us = 0;
  static uint32_t last_cnt = 0;
  int64_t now = esp_timer_get_time();
  uint32_t cur = lwip_stats.link.xmit;
  if (last_us == 0) { last_us = now; last_cnt = cur; return 0.0f; }
  float dt = (now - last_us) / 1000000.0f;
  uint32_t diff = cur - last_cnt;
  last_us = now; last_cnt = cur;
  return dt > 0 ? (diff / dt) : 0.0f;
}

inline float diag_get_udp_rx_rate() {
  static int64_t last_us = 0;
  static uint32_t last_cnt = 0;
  int64_t now = esp_timer_get_time();
  uint32_t cur = lwip_stats.udp.recv;
  if (last_us == 0) { last_us = now; last_cnt = cur; return 0.0f; }
  float dt = (now - last_us) / 1000000.0f;
  uint32_t diff = cur - last_cnt;
  last_us = now; last_cnt = cur;
  return dt > 0 ? (diff / dt) : 0.0f;
}

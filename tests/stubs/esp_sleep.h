#pragma once
#include "WiFi.h"
#define ESP_GPIO_WAKEUP_GPIO_LOW 0
inline uint64_t esp_sleep_get_gpio_wakeup_status(){return hw->wokeBy;}
inline void esp_sleep_enable_timer_wakeup(uint64_t){hw->rearm=1;}
inline void esp_deep_sleep_enable_gpio_wakeup(uint64_t m,int){hw->armed=m;}
[[noreturn]] void esp_deep_sleep_start();   // in host.cpp

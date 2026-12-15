#pragma once
#include "WiFi.h"
struct esp_timer_create_args_t{void(*callback)(void*);const char*name;};typedef void(*esp_timer_handle_t)(void*);
#define ESP_ERROR_CHECK(x) (x)
inline int esp_timer_create(esp_timer_create_args_t*a,esp_timer_handle_t*t){*t=a->callback;return 0;}
inline int esp_timer_start_periodic(esp_timer_handle_t t,int us){std::thread([=]{for(;;){t(nullptr);std::this_thread::sleep_for(std::chrono::microseconds(us));}}).detach();return 0;}
inline int esp_timer_stop(esp_timer_handle_t){return 0;}

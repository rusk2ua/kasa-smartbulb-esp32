#pragma once
#include "WiFi.h"
#define ESP_RST_DEEPSLEEP 8
inline int esp_reset_reason(){return hw->fromSleep?8:1;}

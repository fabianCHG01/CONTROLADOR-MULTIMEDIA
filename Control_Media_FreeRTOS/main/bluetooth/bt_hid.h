#ifndef BT_HID_H
#define BT_HID_H

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

void bt_hid_init(QueueHandle_t cola_hid);

#endif

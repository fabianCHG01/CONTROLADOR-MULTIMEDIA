#ifndef ENCODER_H
#define ENCODER_H

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

void encoder_init(QueueHandle_t cola_cruda);

#endif

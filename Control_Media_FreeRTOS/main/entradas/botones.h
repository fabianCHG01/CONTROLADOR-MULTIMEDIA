#ifndef BOTONES_H
#define BOTONES_H

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

void botones_init(QueueHandle_t cola_cruda);

#endif

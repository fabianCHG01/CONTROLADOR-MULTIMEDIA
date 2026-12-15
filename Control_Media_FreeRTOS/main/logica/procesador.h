#ifndef PROCESADOR_H
#define PROCESADOR_H

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

void procesador_init(QueueHandle_t cola_cruda, QueueHandle_t cola_hid);

#endif

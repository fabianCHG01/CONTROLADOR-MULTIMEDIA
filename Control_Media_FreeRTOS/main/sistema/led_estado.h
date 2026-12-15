#ifndef LED_ESTADO_H
#define LED_ESTADO_H

#include <stdbool.h>

void led_estado_init(void);
void led_estado_set_conectado(bool conectado);
void led_estado_parpadear_cambio_modo(void);

#endif

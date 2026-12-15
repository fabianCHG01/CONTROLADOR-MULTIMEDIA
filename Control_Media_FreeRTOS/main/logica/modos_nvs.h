#ifndef MODOS_NVS_H
#define MODOS_NVS_H

#include "tipos_sistema.h"

void modos_nvs_init(void);
modo_operacion_t modos_nvs_obtener_actual(void);
modo_operacion_t modos_nvs_siguiente(void);
const char *modos_nvs_nombre(modo_operacion_t modo);

#endif

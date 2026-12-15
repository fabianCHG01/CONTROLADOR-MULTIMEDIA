#include "modos_nvs.h"
#include "esp_log.h"

static const char *TAG = "MODOS_NVS";
static modo_operacion_t s_modo_actual = MODO_YOUTUBE;

void modos_nvs_init(void) {
    s_modo_actual = MODO_YOUTUBE;
    ESP_LOGI(TAG, "Modo inicial temporal: %s", modos_nvs_nombre(s_modo_actual));
}

modo_operacion_t modos_nvs_obtener_actual(void) {
    return s_modo_actual;
}

modo_operacion_t modos_nvs_siguiente(void) {
    s_modo_actual = (modo_operacion_t)((s_modo_actual + 1) % MODO_TOTAL);
    ESP_LOGI(TAG, "Modo cambiado en RAM: %s", modos_nvs_nombre(s_modo_actual));
    return s_modo_actual;
}

const char *modos_nvs_nombre(modo_operacion_t modo) {
    switch (modo) {
        case MODO_YOUTUBE:      return "YouTube";
        case MODO_SISTEMA:      return "Sistema";
        case MODO_PRESENTACION: return "Presentacion";
        default:                return "Desconocido";
    }
}

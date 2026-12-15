#include "modos_nvs.h"
#include "nvs.h"
#include "esp_log.h"

static const char *TAG = "MODOS_NVS";
static const char *NVS_NAMESPACE = "ctrl_media";
static const char *NVS_KEY_MODO = "modo_actual";
static modo_operacion_t s_modo_actual = MODO_YOUTUBE;

static void guardar_modo_en_nvs(modo_operacion_t modo) {
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err == ESP_OK) {
        nvs_set_u8(handle, NVS_KEY_MODO, (uint8_t)modo);
        nvs_commit(handle);
        nvs_close(handle);
    } else {
        ESP_LOGW(TAG, "No se pudo abrir NVS para guardar modo (0x%x)", err);
    }
}

void modos_nvs_init(void) {
    nvs_handle_t handle;
    uint8_t valor = (uint8_t)MODO_YOUTUBE;

    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle) == ESP_OK) {
        if (nvs_get_u8(handle, NVS_KEY_MODO, &valor) == ESP_OK && valor < MODO_TOTAL) {
            s_modo_actual = (modo_operacion_t)valor;
        }
        nvs_close(handle);
    }

    ESP_LOGI(TAG, "Modo cargado desde NVS: %s", modos_nvs_nombre(s_modo_actual));
}

modo_operacion_t modos_nvs_obtener_actual(void) {
    return s_modo_actual;
}

modo_operacion_t modos_nvs_siguiente(void) {
    s_modo_actual = (modo_operacion_t)((s_modo_actual + 1) % MODO_TOTAL);
    guardar_modo_en_nvs(s_modo_actual);
    ESP_LOGI(TAG, "Cambio de modo guardado en NVS: %s", modos_nvs_nombre(s_modo_actual));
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

#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "tipos_sistema.h"
#include "modos_nvs.h"
#include "led_estado.h"
#include "encoder.h"
#include "botones.h"
#include "procesador.h"
#include "bt_hid.h"

static const char *TAG = "MAIN";

void app_main(void) {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_LOGI(TAG, "Iniciando Controlador Multimedia BLE (ESP32-C3 + FreeRTOS)");

    QueueHandle_t cola_cruda = xQueueCreate(TAM_COLA_CRUDA, sizeof(evento_crudo_t));
    QueueHandle_t cola_hid = xQueueCreate(TAM_COLA_HID, sizeof(comando_hid_t));

    if (cola_cruda == NULL || cola_hid == NULL) {
        ESP_LOGE(TAG, "Error critico al crear las colas FreeRTOS");
        return;
    }

    ESP_ERROR_CHECK(gpio_install_isr_service(0));

    modos_nvs_init();
    led_estado_init();
    encoder_init(cola_cruda);
    botones_init(cola_cruda);
    procesador_init(cola_cruda, cola_hid);
    bt_hid_init(cola_hid);
}

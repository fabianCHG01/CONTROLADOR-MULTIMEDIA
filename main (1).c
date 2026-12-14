#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "esp_gatt_defs.h"
#include "esp_hidd_prf_api.h"
#include "esp_bt_defs.h"
#include "hid_dev.h"

#define PIN_ENC_CLK 0
#define PIN_ENC_DT  1
#define PIN_ENC_SW  2
#define PIN_BTN_1   3
#define PIN_BTN_2   4
#define PIN_BTN_3   5
#define PIN_LED     8

#define DEBOUNCE_BTN_US 45000
#define DEBOUNCE_ENC_US 8000

static const char *TAG = "CONTROL_MEDIA";
static uint16_t hid_conn_id = 0;
static bool sec_conn = false;
static QueueHandle_t cola_eventos = NULL;
static volatile int64_t ultimo_tiempo_enc = 0;
static volatile int64_t ultimo_tiempo_btn = 0;

typedef enum {
    EV_VOL_UP = 1,
    EV_VOL_DOWN,
    EV_PLAY_PAUSE,
    EV_BTN_1,
    EV_BTN_2,
    EV_BTN_3
} evento_t;

static uint8_t hidd_service_uuid128[] = {
    0xfb, 0x34, 0x9b, 0x5f, 0x80, 0x00, 0x00, 0x80,
    0x00, 0x10, 0x00, 0x00, 0x12, 0x18, 0x00, 0x00,
};

static esp_ble_adv_data_t hidd_adv_data = {
    .set_scan_rsp = false,
    .include_name = true,
    .include_txpower = true,
    .min_interval = 0x0006,
    .max_interval = 0x0010,
    .appearance = 0x03c0,
    .manufacturer_len = 0,
    .p_manufacturer_data = NULL,
    .service_data_len = 0,
    .p_service_data = NULL,
    .service_uuid_len = sizeof(hidd_service_uuid128),
    .p_service_uuid = hidd_service_uuid128,
    .flag = 0x6,
};

static esp_ble_adv_params_t hidd_adv_params = {
    .adv_int_min       = 0x20,
    .adv_int_max       = 0x30,
    .adv_type          = ADV_TYPE_IND,
    .own_addr_type     = BLE_ADDR_TYPE_PUBLIC,
    .channel_map       = ADV_CHNL_ALL,
    .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};

static void IRAM_ATTR isr_encoder(void *arg) {
    int64_t ahora = esp_timer_get_time();
    if (ahora - ultimo_tiempo_enc < DEBOUNCE_ENC_US) {
        return;
    }
    ultimo_tiempo_enc = ahora;
    evento_t ev = (gpio_get_level(PIN_ENC_DT) != gpio_get_level(PIN_ENC_CLK)) ? EV_VOL_UP : EV_VOL_DOWN;
    xQueueSendFromISR(cola_eventos, &ev, NULL);
}

static void IRAM_ATTR isr_botones(void *arg) {
    int64_t ahora = esp_timer_get_time();
    if (ahora - ultimo_tiempo_btn < DEBOUNCE_BTN_US) {
        return;
    }
    ultimo_tiempo_btn = ahora;
    uint32_t pin = (uint32_t)(uintptr_t)arg;
    evento_t ev = 0;
    if (pin == PIN_ENC_SW) {
        ev = EV_PLAY_PAUSE;
    } else if (pin == PIN_BTN_1) {
        ev = EV_BTN_1;
    } else if (pin == PIN_BTN_2) {
        ev = EV_BTN_2;
    } else if (pin == PIN_BTN_3) {
        ev = EV_BTN_3;
    }
    if (ev != 0) {
        xQueueSendFromISR(cola_eventos, &ev, NULL);
    }
}

static void hidd_event_callback(esp_hidd_cb_event_t event, esp_hidd_cb_param_t *param) {
    switch (event) {
        case ESP_HIDD_EVENT_BLE_CONNECT:
            ESP_LOGI(TAG, "Conexion BLE iniciada");
            hid_conn_id = param->connect.conn_id;
            break;
        case ESP_HIDD_EVENT_BLE_DISCONNECT:
            ESP_LOGW(TAG, "Desconectado");
            sec_conn = false;
            gpio_set_level(PIN_LED, 1);
            esp_ble_gap_start_advertising(&hidd_adv_params);
            break;
        default:
            break;
    }
}

static void gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param) {
    switch (event) {
        case ESP_GAP_BLE_ADV_DATA_SET_COMPLETE_EVT:
            esp_ble_gap_start_advertising(&hidd_adv_params);
            break;
        case ESP_GAP_BLE_SEC_REQ_EVT:
            esp_ble_gap_security_rsp(param->ble_security.ble_req.bd_addr, true);
            break;
        case ESP_GAP_BLE_AUTH_CMPL_EVT:
            sec_conn = param->ble_security.auth_cmpl.success;
            if (sec_conn) {
                ESP_LOGI(TAG, "Emparejamiento completado");
                gpio_set_level(PIN_LED, 0);
            } else {
                ESP_LOGW(TAG, "Fallo de autenticacion: 0x%x", param->ble_security.auth_cmpl.fail_reason);
                gpio_set_level(PIN_LED, 1);
            }
            break;
        default:
            break;
    }
}

static void enviar_consumidor(uint16_t codigo) {
    esp_hidd_send_consumer_value(hid_conn_id, codigo, true);
    vTaskDelay(pdMS_TO_TICKS(30));
    if (sec_conn) {
        esp_hidd_send_consumer_value(hid_conn_id, codigo, false);
    }
}

static void enviar_tecla(uint8_t tecla) {
    uint8_t vacio = 0;
    esp_hidd_send_keyboard_value(hid_conn_id, 0, &tecla, 1);
    vTaskDelay(pdMS_TO_TICKS(40));
    if (sec_conn) {
        esp_hidd_send_keyboard_value(hid_conn_id, 0, &vacio, 0);
    }
}

static void tarea_control(void *pvParameter) {
    evento_t ev;
    while (1) {
        if (xQueueReceive(cola_eventos, &ev, portMAX_DELAY) == pdTRUE) {
            if (!sec_conn) {
                continue;
            }
            if (ev == EV_VOL_UP) {
                enviar_consumidor(HID_CONSUMER_VOLUME_UP);
            } else if (ev == EV_VOL_DOWN) {
                enviar_consumidor(HID_CONSUMER_VOLUME_DOWN);
            } else if (ev == EV_PLAY_PAUSE) {
                enviar_consumidor(HID_CONSUMER_PLAY);
            } else if (ev == EV_BTN_1) {
                enviar_tecla(HID_KEY_J);
            } else if (ev == EV_BTN_2) {
                enviar_tecla(HID_KEY_L);
            } else if (ev == EV_BTN_3) {
                enviar_consumidor(HID_CONSUMER_MUTE);
            }
            vTaskDelay(pdMS_TO_TICKS(20));
        }
    }
}

static void configurar_gpio(void) {
    gpio_config_t led_cfg = {
        .pin_bit_mask = (1ULL << PIN_LED),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&led_cfg);
    gpio_set_level(PIN_LED, 1);

    gpio_config_t in_cfg = {
        .pin_bit_mask = (1ULL << PIN_ENC_CLK) | (1ULL << PIN_ENC_DT) |
                        (1ULL << PIN_ENC_SW) | (1ULL << PIN_BTN_1) |
                        (1ULL << PIN_BTN_2) | (1ULL << PIN_BTN_3),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_NEGEDGE
    };
    gpio_config(&in_cfg);

    gpio_install_isr_service(0);
    gpio_isr_handler_add(PIN_ENC_CLK, isr_encoder, NULL);
    gpio_isr_handler_add(PIN_ENC_SW, isr_botones, (void *)PIN_ENC_SW);
    gpio_isr_handler_add(PIN_BTN_1, isr_botones, (void *)PIN_BTN_1);
    gpio_isr_handler_add(PIN_BTN_2, isr_botones, (void *)PIN_BTN_2);
    gpio_isr_handler_add(PIN_BTN_3, isr_botones, (void *)PIN_BTN_3);
}

void app_main(void) {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    cola_eventos = xQueueCreate(20, sizeof(evento_t));
    configurar_gpio();

    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));
    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_bt_controller_init(&bt_cfg));
    ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_BLE));
    ESP_ERROR_CHECK(esp_bluedroid_init());
    ESP_ERROR_CHECK(esp_bluedroid_enable());

    esp_hidd_profile_init();
    esp_ble_gap_register_callback(gap_event_handler);
    esp_hidd_register_callbacks(hidd_event_callback);

    esp_ble_gap_set_device_name("Controlador_Media_Vivi");
    esp_ble_gap_config_adv_data(&hidd_adv_data);

    esp_ble_auth_req_t auth_req = ESP_LE_AUTH_BOND;
    esp_ble_io_cap_t iocap = ESP_IO_CAP_NONE;
    uint8_t key_size = 16;
    uint8_t init_key = ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK;
    uint8_t rsp_key = ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK;

    esp_ble_gap_set_security_param(ESP_BLE_SM_AUTHEN_REQ_MODE, &auth_req, sizeof(uint8_t));
    esp_ble_gap_set_security_param(ESP_BLE_SM_IOCAP_MODE, &iocap, sizeof(uint8_t));
    esp_ble_gap_set_security_param(ESP_BLE_SM_MAX_KEY_SIZE, &key_size, sizeof(uint8_t));
    esp_ble_gap_set_security_param(ESP_BLE_SM_SET_INIT_KEY, &init_key, sizeof(uint8_t));
    esp_ble_gap_set_security_param(ESP_BLE_SM_SET_RSP_KEY, &rsp_key, sizeof(uint8_t));

    xTaskCreate(tarea_control, "tarea_control", 3072, NULL, 5, NULL);
}

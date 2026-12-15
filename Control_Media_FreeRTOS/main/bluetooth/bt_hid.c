#include "bt_hid.h"
#include "tipos_sistema.h"
#include <string.h>
#include "driver/gpio.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "esp_gatt_defs.h"
#include "esp_hidd_prf_api.h"
#include "esp_bt_defs.h"
#include "hid_dev.h"

static const char *TAG = "Control_BT";
static uint16_t s_hid_conn_id = 0;
static bool s_sec_conn = false;
static QueueHandle_t s_cola_hid = NULL;

static uint8_t hidd_service_uuid128[] = {
    0xfb, 0x34, 0x9b, 0x5f, 0x80, 0x00, 0x00, 0x80,
    0x00, 0x10, 0x00, 0x00, 0x12, 0x18, 0x00, 0x00,
};

static esp_ble_adv_data_t hidd_adv_data = {
    .set_scan_rsp = false,
    .include_name = true,
    .include_txpower = true,
    .min_interval = 0x0010,
    .max_interval = 0x0020,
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

static void hidd_event_callback(esp_hidd_cb_event_t event, esp_hidd_cb_param_t *param) {
    switch (event) {
        case ESP_HIDD_EVENT_BLE_CONNECT: {
            ESP_LOGI(TAG, "Conexion BLE iniciada, negociando parametros...");
            s_hid_conn_id = param->connect.conn_id;

            esp_ble_conn_update_params_t conn_params = {0};
            memcpy(conn_params.bda, param->connect.remote_bda, sizeof(esp_bd_addr_t));
            conn_params.latency = 0;
            conn_params.max_int = 0x20;
            conn_params.min_int = 0x10;
            conn_params.timeout = 400;
            esp_ble_gap_update_conn_params(&conn_params);
            break;
        }
        case ESP_HIDD_EVENT_BLE_DISCONNECT:
            ESP_LOGW(TAG, "Desconectado");
            s_sec_conn = false;
            gpio_set_level(PIN_LED_ESTADO, 1);
            esp_ble_gap_start_advertising(&hidd_adv_params);
            break;
        default:
            break;
    }
}

static void gap_event_handler(esp_gap_ble_cb_event_t event, esp_gap_ble_cb_param_t *param) {
    switch (event) {
        case ESP_GAP_BLE_ADV_DATA_SET_COMPLETE_EVT:
            esp_ble_gap_start_advertising(&hidd_adv_params);
            break;
        case ESP_GAP_BLE_SEC_REQ_EVT:
            esp_ble_gap_security_rsp(param->ble_security.ble_req.bd_addr, true);
            break;
        case ESP_GAP_BLE_AUTH_CMPL_EVT:
            s_sec_conn = param->ble_security.auth_cmpl.success;
            if (s_sec_conn) {
                ESP_LOGI(TAG, "Conectado y cifrado listo");
                gpio_set_level(PIN_LED_ESTADO, 0);
            } else {
                ESP_LOGW(TAG, "Fallo de autenticacion: 0x%x", param->ble_security.auth_cmpl.fail_reason);
                gpio_set_level(PIN_LED_ESTADO, 1);
            }
            break;
        default:
            break;
    }
}

static void tarea_multimedia(void *pvParameter) {
    (void)pvParameter;
    comando_hid_t cmd;

    while (1) {
        if (xQueueReceive(s_cola_hid, &cmd, portMAX_DELAY) == pdTRUE) {
            if (!s_sec_conn) {
                continue;
            }

            if (cmd.tipo == CMD_HID_CONSUMIDOR) {
                esp_hidd_send_consumer_value(s_hid_conn_id, cmd.codigo, true);
                vTaskDelay(pdMS_TO_TICKS(30));
                if (s_sec_conn) {
                    esp_hidd_send_consumer_value(s_hid_conn_id, cmd.codigo, false);
                }
            } else if (cmd.tipo == CMD_HID_TECLADO) {
                uint8_t tecla = cmd.codigo;
                uint8_t vacio = 0;
                esp_hidd_send_keyboard_value(s_hid_conn_id, cmd.modificador, &tecla, 1);
                vTaskDelay(pdMS_TO_TICKS(40));
                if (s_sec_conn) {
                    esp_hidd_send_keyboard_value(s_hid_conn_id, 0, &vacio, 0);
                }
            }
            vTaskDelay(pdMS_TO_TICKS(30));
        }
    }
}

void bt_hid_init(QueueHandle_t cola_hid) {
    s_cola_hid = cola_hid;

    gpio_config_t led_cfg = {
        .pin_bit_mask = (1ULL << PIN_LED_ESTADO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    ESP_ERROR_CHECK(gpio_config(&led_cfg));
    gpio_set_level(PIN_LED_ESTADO, 1);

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

    xTaskCreate(tarea_multimedia, "tarea_multimedia", 3072, NULL, 10, NULL);
}

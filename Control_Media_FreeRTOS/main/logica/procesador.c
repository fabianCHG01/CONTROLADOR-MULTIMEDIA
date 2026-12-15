#include "procesador.h"
#include "tipos_sistema.h"
#include "modos_nvs.h"
#include "led_estado.h"
#include "driver/gpio.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "hid_dev.h"

static const char *TAG = "PROCESADOR";
static QueueHandle_t s_cola_cruda = NULL;
static QueueHandle_t s_cola_hid = NULL;
static int64_t s_ultimo_evento_ms[10] = {0};

static bool verificar_pulsacion_larga_btn3(void) {
    int64_t inicio = esp_timer_get_time() / 1000;
    while (gpio_get_level(PIN_BTN_3) == 0) {
        vTaskDelay(pdMS_TO_TICKS(20));
        if (((esp_timer_get_time() / 1000) - inicio) >= PULSACION_LARGA_MS) {
            return true;
        }
    }
    return false;
}

static void enviar_hid(tipo_comando_hid_t tipo, uint16_t codigo, uint8_t modificador) {
    comando_hid_t cmd = {
        .tipo = tipo,
        .codigo = codigo,
        .modificador = modificador
    };
    xQueueSend(s_cola_hid, &cmd, pdMS_TO_TICKS(10));
}

static void despachar_evento(tipo_evento_crudo_t tipo) {
    modo_operacion_t modo = modos_nvs_obtener_actual();

    switch (tipo) {
        case EV_CRUDO_ENC_HORARIO:
            enviar_hid(CMD_HID_CONSUMIDOR, HID_CONSUMER_VOLUME_UP, 0);
            break;

        case EV_CRUDO_ENC_ANTIHORARIO:
            enviar_hid(CMD_HID_CONSUMIDOR, HID_CONSUMER_VOLUME_DOWN, 0);
            break;

        case EV_CRUDO_ENC_SW:
            if (modo == MODO_PRESENTACION) {
                enviar_hid(CMD_HID_TECLADO, HID_KEY_F5, 0);
            } else {
                enviar_hid(CMD_HID_CONSUMIDOR, HID_CONSUMER_PLAY, 0);
            }
            break;

        case EV_CRUDO_BTN_1:
            if (modo == MODO_YOUTUBE) {
                enviar_hid(CMD_HID_TECLADO, HID_KEY_J, 0);
            } else {
                enviar_hid(CMD_HID_TECLADO, HID_KEY_LEFT_ARROW, 0);
            }
            break;

        case EV_CRUDO_BTN_2:
            if (modo == MODO_YOUTUBE) {
                enviar_hid(CMD_HID_TECLADO, HID_KEY_L, 0);
            } else {
                enviar_hid(CMD_HID_TECLADO, HID_KEY_RIGHT_ARROW, 0);
            }
            break;

        case EV_CRUDO_BTN_3:
            if (verificar_pulsacion_larga_btn3()) {
                modos_nvs_siguiente();
                led_estado_parpadear_cambio_modo();
            } else {
                enviar_hid(CMD_HID_CONSUMIDOR, HID_CONSUMER_MUTE, 0);
            }
            break;

        case EV_CRUDO_BTN_4:
            if (modo == MODO_PRESENTACION) {
                enviar_hid(CMD_HID_TECLADO, HID_KEY_ESCAPE, 0);
            } else {
                enviar_hid(CMD_HID_CONSUMIDOR, HID_CONSUMER_SCAN_PREV_TRK, 0);
            }
            break;

        case EV_CRUDO_BTN_5:
            if (modo == MODO_PRESENTACION) {
                enviar_hid(CMD_HID_TECLADO, HID_KEY_SPACEBAR, 0);
            } else {
                enviar_hid(CMD_HID_CONSUMIDOR, HID_CONSUMER_SCAN_NEXT_TRK, 0);
            }
            break;

        default:
            break;
    }
}

static void tarea_procesador(void *pvParameter) {
    (void)pvParameter;
    evento_crudo_t ev;

    while (1) {
        if (xQueueReceive(s_cola_cruda, &ev, portMAX_DELAY) == pdTRUE) {
            int64_t ahora_ms = ev.timestamp_us / 1000;
            bool es_encoder = (ev.tipo == EV_CRUDO_ENC_HORARIO || ev.tipo == EV_CRUDO_ENC_ANTIHORARIO);

            if (!es_encoder && ev.tipo < 10) {
                if ((ahora_ms - s_ultimo_evento_ms[ev.tipo]) < DEBOUNCE_BTN_MS) {
                    continue;
                }
                s_ultimo_evento_ms[ev.tipo] = ahora_ms;
            }

            despachar_evento(ev.tipo);
        }
    }
}

void procesador_init(QueueHandle_t cola_cruda, QueueHandle_t cola_hid) {
    s_cola_cruda = cola_cruda;
    s_cola_hid = cola_hid;
    xTaskCreate(tarea_procesador, "tarea_procesador", 3072, NULL, 8, NULL);
    ESP_LOGI(TAG, "Tarea procesadora iniciada (antirebote=%d ms)", DEBOUNCE_BTN_MS);
}

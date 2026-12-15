#include "encoder.h"
#include "tipos_sistema.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_log.h"

static const char *TAG = "ENCODER";
static QueueHandle_t s_cola_cruda = NULL;
static volatile int64_t s_ultimo_giro_us = 0;
static volatile int64_t s_ultimo_sw_us = 0;

static void IRAM_ATTR isr_encoder_clk(void *arg) {
    (void)arg;
    int64_t ahora = esp_timer_get_time();
    if ((ahora - s_ultimo_giro_us) < DEBOUNCE_ENC_US) {
        return;
    }
    s_ultimo_giro_us = ahora;

    evento_crudo_t ev;
    ev.timestamp_us = ahora;
    if (gpio_get_level(PIN_ENC_DT) != gpio_get_level(PIN_ENC_CLK)) {
        ev.tipo = EV_CRUDO_ENC_HORARIO;
    } else {
        ev.tipo = EV_CRUDO_ENC_ANTIHORARIO;
    }

    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    xQueueSendFromISR(s_cola_cruda, &ev, &xHigherPriorityTaskWoken);
    if (xHigherPriorityTaskWoken) {
        portYIELD_FROM_ISR();
    }
}

static void IRAM_ATTR isr_encoder_sw(void *arg) {
    (void)arg;
    int64_t ahora = esp_timer_get_time();
    if ((ahora - s_ultimo_sw_us) < 20000) {
        return;
    }
    s_ultimo_sw_us = ahora;

    evento_crudo_t ev = {
        .tipo = EV_CRUDO_ENC_SW,
        .timestamp_us = ahora
    };

    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    xQueueSendFromISR(s_cola_cruda, &ev, &xHigherPriorityTaskWoken);
    if (xHigherPriorityTaskWoken) {
        portYIELD_FROM_ISR();
    }
}

void encoder_init(QueueHandle_t cola_cruda) {
    s_cola_cruda = cola_cruda;

    gpio_config_t cfg_clk_sw = {
        .pin_bit_mask = (1ULL << PIN_ENC_CLK) | (1ULL << PIN_ENC_SW),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_NEGEDGE
    };
    ESP_ERROR_CHECK(gpio_config(&cfg_clk_sw));

    gpio_config_t cfg_dt = {
        .pin_bit_mask = (1ULL << PIN_ENC_DT),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    ESP_ERROR_CHECK(gpio_config(&cfg_dt));

    ESP_ERROR_CHECK(gpio_isr_handler_add(PIN_ENC_CLK, isr_encoder_clk, NULL));
    ESP_ERROR_CHECK(gpio_isr_handler_add(PIN_ENC_SW, isr_encoder_sw, NULL));

    ESP_LOGI(TAG, "Encoder KY-040 listo (CLK=%d, DT=%d, SW=%d)", PIN_ENC_CLK, PIN_ENC_DT, PIN_ENC_SW);
}

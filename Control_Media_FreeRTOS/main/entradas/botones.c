#include "botones.h"
#include "tipos_sistema.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_log.h"

static const char *TAG = "BOTONES";
static QueueHandle_t s_cola_cruda = NULL;

static void IRAM_ATTR isr_boton(void *arg) {
    uint32_t pin = (uint32_t)(uintptr_t)arg;
    evento_crudo_t ev = {
        .tipo = EV_CRUDO_NINGUNO,
        .timestamp_us = esp_timer_get_time()
    };

    switch (pin) {
        case PIN_BTN_1: ev.tipo = EV_CRUDO_BTN_1; break;
        case PIN_BTN_2: ev.tipo = EV_CRUDO_BTN_2; break;
        case PIN_BTN_3: ev.tipo = EV_CRUDO_BTN_3; break;
        case PIN_BTN_4: ev.tipo = EV_CRUDO_BTN_4; break;
        case PIN_BTN_5: ev.tipo = EV_CRUDO_BTN_5; break;
        default: return;
    }

    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    xQueueSendFromISR(s_cola_cruda, &ev, &xHigherPriorityTaskWoken);
    if (xHigherPriorityTaskWoken) {
        portYIELD_FROM_ISR();
    }
}

void botones_init(QueueHandle_t cola_cruda) {
    s_cola_cruda = cola_cruda;

    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << PIN_BTN_1) | (1ULL << PIN_BTN_2) |
                        (1ULL << PIN_BTN_3) | (1ULL << PIN_BTN_4) |
                        (1ULL << PIN_BTN_5),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_NEGEDGE
    };
    ESP_ERROR_CHECK(gpio_config(&cfg));

    ESP_ERROR_CHECK(gpio_isr_handler_add(PIN_BTN_1, isr_boton, (void *)(uintptr_t)PIN_BTN_1));
    ESP_ERROR_CHECK(gpio_isr_handler_add(PIN_BTN_2, isr_boton, (void *)(uintptr_t)PIN_BTN_2));
    ESP_ERROR_CHECK(gpio_isr_handler_add(PIN_BTN_3, isr_boton, (void *)(uintptr_t)PIN_BTN_3));
    ESP_ERROR_CHECK(gpio_isr_handler_add(PIN_BTN_4, isr_boton, (void *)(uintptr_t)PIN_BTN_4));
    ESP_ERROR_CHECK(gpio_isr_handler_add(PIN_BTN_5, isr_boton, (void *)(uintptr_t)PIN_BTN_5));

    ESP_LOGI(TAG, "5 botones inicializados (GPIOs %d, %d, %d, %d, %d)",
             PIN_BTN_1, PIN_BTN_2, PIN_BTN_3, PIN_BTN_4, PIN_BTN_5);
}

#include "led_estado.h"
#include "tipos_sistema.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static volatile bool s_conectado = false;
static volatile bool s_pulso_modo = false;

static void tarea_led_estado(void *pvParameter) {
    (void)pvParameter;
    bool estado_parpadeo = false;

    while (1) {
        if (s_pulso_modo) {
            s_pulso_modo = false;
            for (int i = 0; i < 3; i++) {
                gpio_set_level(PIN_LED_ESTADO, 0);
                vTaskDelay(pdMS_TO_TICKS(90));
                gpio_set_level(PIN_LED_ESTADO, 1);
                vTaskDelay(pdMS_TO_TICKS(90));
            }
        }

        if (s_conectado) {
            gpio_set_level(PIN_LED_ESTADO, 0);
            vTaskDelay(pdMS_TO_TICKS(250));
        } else {
            estado_parpadeo = !estado_parpadeo;
            gpio_set_level(PIN_LED_ESTADO, estado_parpadeo ? 0 : 1);
            vTaskDelay(pdMS_TO_TICKS(500));
        }
    }
}

void led_estado_init(void) {
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << PIN_LED_ESTADO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    ESP_ERROR_CHECK(gpio_config(&cfg));
    gpio_set_level(PIN_LED_ESTADO, 1);

    xTaskCreate(tarea_led_estado, "tarea_led", 2048, NULL, 3, NULL);
}

void led_estado_set_conectado(bool conectado) {
    s_conectado = conectado;
}

void led_estado_parpadear_cambio_modo(void) {
    s_pulso_modo = true;
}

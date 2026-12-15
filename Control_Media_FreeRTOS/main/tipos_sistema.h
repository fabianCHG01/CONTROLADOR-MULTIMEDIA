#ifndef TIPOS_SISTEMA_H
#define TIPOS_SISTEMA_H

#include <stdint.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#define PIN_ENC_CLK     0
#define PIN_ENC_DT      1
#define PIN_ENC_SW      2
#define PIN_BTN_1       3
#define PIN_BTN_2       4
#define PIN_BTN_3       5
#define PIN_BTN_5       7
#define PIN_LED_ESTADO  8
#define PIN_BTN_4       10

#define DEBOUNCE_BTN_MS         65
#define DEBOUNCE_ENC_US         4000
#define PULSACION_LARGA_MS      800

#define TAM_COLA_CRUDA          24
#define TAM_COLA_HID            24

typedef enum {
    MODO_YOUTUBE = 0,
    MODO_SISTEMA = 1,
    MODO_PRESENTACION = 2,
    MODO_TOTAL = 3
} modo_operacion_t;

typedef enum {
    EV_CRUDO_NINGUNO = 0,
    EV_CRUDO_ENC_HORARIO,
    EV_CRUDO_ENC_ANTIHORARIO,
    EV_CRUDO_ENC_SW,
    EV_CRUDO_BTN_1,
    EV_CRUDO_BTN_2,
    EV_CRUDO_BTN_3,
    EV_CRUDO_BTN_4,
    EV_CRUDO_BTN_5
} tipo_evento_crudo_t;

typedef struct {
    tipo_evento_crudo_t tipo;
    int64_t timestamp_us;
} evento_crudo_t;

typedef enum {
    CMD_HID_CONSUMIDOR = 0,
    CMD_HID_TECLADO
} tipo_comando_hid_t;

typedef struct {
    tipo_comando_hid_t tipo;
    uint16_t codigo;
    uint8_t modificador;
} comando_hid_t;

#endif

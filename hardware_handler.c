// hardware_handler.c
#include "hardware_handler.h"
#include "pico/stdlib.h"
#include "hardware/adc.h"

void hardware_init(void) {
    adc_init();
    // Inicializa GPIOs para o joystick
    adc_gpio_init(26); // Eixo Y
    adc_gpio_init(27); // Eixo X
    // Habilita o sensor de temperatura interno
    adc_set_temp_sensor_enabled(true);
}

float hardware_read_onboard_temperature(void) {
    const float factor = 3.3f / (1 << 12);
    adc_select_input(4); // Canal 4 é o sensor de temperatura
    uint16_t raw = adc_read();
    float voltage = raw * factor;
    return 27.0f - (voltage - 0.706f) / 0.001721f;
}

const char* hardware_get_joystick_direction(void) {
    adc_select_input(0); // GPIO 26 - eixo Y
    uint adc_y_raw = adc_read();
    adc_select_input(1); // GPIO 27 - eixo X
    uint adc_x_raw = adc_read();

    const uint bar_width = 3;
    const uint adc_max = (1 << 12) - 1;
    uint bar_x_pos = adc_x_raw * bar_width / adc_max;
    uint bar_y_pos = adc_y_raw * bar_width / adc_max;

    if (bar_x_pos == 1) {
        if (bar_y_pos == 0) return "Baixo";
        if (bar_y_pos == 2) return "Cima";
    } else if (bar_y_pos == 1) {
        if (bar_x_pos == 0) return "Esquerda";
        if (bar_x_pos == 2) return "Direita";
    }

    return "Nenhuma";
}
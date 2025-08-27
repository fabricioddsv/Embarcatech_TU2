// hardware_handler.h
#ifndef HARDWARE_HANDLER_H
#define HARDWARE_HANDLER_H

// Inicializa todos os periféricos de hardware necessários (ADC, GPIOs).
void hardware_init(void);

// Lê a temperatura do sensor interno do microcontrolador.
float hardware_read_onboard_temperature(void);

// Lê a posição do joystick e retorna a direção como uma string.
const char* hardware_get_joystick_direction(void);

#endif // HARDWARE_HANDLER_H
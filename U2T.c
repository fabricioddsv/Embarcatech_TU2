// main.c
#include "pico/stdlib.h"
#include "hardware_handler.h"
#include "mqtt_manager.h"

// -------------------------------------------------------------
// Unidade 2 – Comunicação em IoT
// Projeto: U2T (Versão Modular)
// Software Embarcado
// Matrícula: 202521511920022
// Autor: Fabrício Domingos da Silva
// -------------------------------------------------------------

int main() {
    // Inicializa a serial para debug
    stdio_init_all();
    sleep_ms(1000); // Aguarda a porta serial

    // Inicializa os periféricos de hardware
    hardware_init();

    // Inicia o cliente Wi-Fi e MQTT (esta função contém o loop principal)
    mqtt_run_client();

    return 0; // O código normalmente não chega aqui
}
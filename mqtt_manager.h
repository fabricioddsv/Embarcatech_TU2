// mqtt_manager.h
#ifndef MQTT_MANAGER_H
#define MQTT_MANAGER_H

// Conecta ao Wi-Fi, resolve o DNS do broker e inicia o cliente MQTT.
// Esta função contém o loop principal e não retorna.
void mqtt_run_client(void);

#endif // MQTT_MANAGER_H
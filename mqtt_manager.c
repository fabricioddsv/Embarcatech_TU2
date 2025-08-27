// mqtt_manager.c

#include <stdio.h>
#include <string.h>
#include <math.h> 
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "pico/unique_id.h"
#include "lwip/dns.h"
#include "lwip/apps/mqtt.h"
#include "lwip/altcp_tls.h"

// Inclui os cabeçalhos dos nossos próprios módulos
#include "mqtt_manager.h"
#include "hardware_handler.h"

// --- Definições e Macros (movidas do código original) ---
#define MQTT_SERVER "mqtt.iot.natal.br"
#define MQTT_DEVICE_NAME "pico"
#define TOPIC_LEN 100
#define MQTT_UNIQUE_TOPIC 0
#define MQTT_KEEP_ALIVE_S 60
#define MQTT_PUBLISH_QOS 1
#define MQTT_PUBLISH_RETAIN 1
#define MQTT_WILL_TOPIC "/online"
#define MQTT_WILL_MSG "0"
#define MQTT_WILL_QOS 1

#define MQTT_SERVER "mqtt.iot.natal.br"
#define MQTT_USERNAME "desafio15"
#define MQTT_PASSWORD "desafio15.laica"
#define WIFI_SSID "DIOCLECIO MARINHO"
#define WIFI_PASSWORD "francyleyde"

#define INFO_printf printf
#define ERROR_printf printf

// --- Estrutura de Dados do Cliente MQTT ---
typedef struct MQTT_CLIENT_DATA_T {
    mqtt_client_t* mqtt_client_inst;
    struct mqtt_connect_client_info_t mqtt_client_info;
    ip_addr_t mqtt_server_address;
    bool connect_done;
} MQTT_CLIENT_DATA_T;

// --- Protótipos de Funções Estáticas (privadas a este arquivo) ---
static void pub_request_cb(__unused void *arg, err_t err);
static const char *full_topic(MQTT_CLIENT_DATA_T *state, const char *name);
static void control_led(MQTT_CLIENT_DATA_T *state, bool on);
static void publish_temperature(MQTT_CLIENT_DATA_T *state);
static void publish_joystick(MQTT_CLIENT_DATA_T *state);
static void temperature_worker_fn(async_context_t *context, async_at_time_worker_t *worker);
static void joystick_worker_fn(async_context_t *context, async_at_time_worker_t *worker);
static void mqtt_connection_cb(mqtt_client_t *client, void *arg, mqtt_connection_status_t status);
static void start_client(MQTT_CLIENT_DATA_T *state);
static void dns_found(const char *hostname, const ip_addr_t *ipaddr, void *arg);

// --- Variáveis Estáticas Globais (privadas a este arquivo) ---
static async_at_time_worker_t temperature_worker = { .do_work = temperature_worker_fn };
static async_at_time_worker_t joystick_worker = { .do_work = joystick_worker_fn };


// --- Implementação das Funções ---

static void pub_request_cb(__unused void *arg, err_t err) {
    if (err != 0) {
        ERROR_printf("pub_request_cb failed %d\n", err);
    }
}

static const char *full_topic(MQTT_CLIENT_DATA_T *state, const char *name) {
#if MQTT_UNIQUE_TOPIC
    static char full_topic_buf[TOPIC_LEN];
    snprintf(full_topic_buf, sizeof(full_topic_buf), "/%s%s", state->mqtt_client_info.client_id, name);
    return full_topic_buf;
#else
    return name;
#endif
}

static void control_led(MQTT_CLIENT_DATA_T *state, bool on) {
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, on);
}

static void publish_temperature(MQTT_CLIENT_DATA_T *state) {
    static float old_temperature = 0.0f;
    const char *temperature_key = full_topic(state, "ha/desafio15/fabricio.silva/temp");
    
    // MODIFICADO: Usa a função do hardware_handler
    float temperature = hardware_read_onboard_temperature();

    // Compara com uma pequena margem para evitar publicações por ruído
    if (fabs(temperature - old_temperature) > 0.1) {
        old_temperature = temperature;
        
        char temp_str[16];
        snprintf(temp_str, sizeof(temp_str), "%.1f", temperature);
        INFO_printf("Publicando %s em %s\n", temp_str, temperature_key);
        
        mqtt_publish(state->mqtt_client_inst, temperature_key, temp_str, strlen(temp_str), MQTT_PUBLISH_QOS, MQTT_PUBLISH_RETAIN, pub_request_cb, state);
    }
}

static void publish_joystick(MQTT_CLIENT_DATA_T *state) {
    const char *joystick_key = full_topic(state, "ha/desafio15/fabricio.silva/joy");
    static char last_sent[16] = "Nenhuma";
    
    // MODIFICADO: Usa a função do hardware_handler para obter a direção
    const char *current = hardware_get_joystick_direction();

    if (strcmp(current, "Nenhuma") != 0 && strcmp(last_sent, "Nenhuma") == 0) {
        control_led(state, true);
        INFO_printf("Publicando direção: %s em %s\n", current, joystick_key);
        mqtt_publish(state->mqtt_client_inst, joystick_key, current, strlen(current), MQTT_PUBLISH_QOS, MQTT_PUBLISH_RETAIN, pub_request_cb, state);
        sleep_ms(50);
        control_led(state, false);
    }
    
    strncpy(last_sent, current, sizeof(last_sent) - 1);
    last_sent[sizeof(last_sent) - 1] = '\0';
}

static void temperature_worker_fn(async_context_t *context, async_at_time_worker_t *worker) {
    MQTT_CLIENT_DATA_T* state = (MQTT_CLIENT_DATA_T*)worker->user_data;
    publish_temperature(state);
    async_context_add_at_time_worker_in_ms(context, worker, 2000);
}

static void joystick_worker_fn(async_context_t *context, async_at_time_worker_t *worker) {
    MQTT_CLIENT_DATA_T* state = (MQTT_CLIENT_DATA_T*)worker->user_data;
    publish_joystick(state);
    async_context_add_at_time_worker_in_ms(context, worker, 200);
}

static void mqtt_connection_cb(mqtt_client_t *client, void *arg, mqtt_connection_status_t status) {
    MQTT_CLIENT_DATA_T* state = (MQTT_CLIENT_DATA_T*)arg;
    if (status == MQTT_CONNECT_ACCEPTED) {
        state->connect_done = true;
        INFO_printf("MQTT conectado com sucesso!\n");

        if (state->mqtt_client_info.will_topic) {
            mqtt_publish(state->mqtt_client_inst, state->mqtt_client_info.will_topic, "1", 1, MQTT_WILL_QOS, true, pub_request_cb, state);
        }

        temperature_worker.user_data = state;
        async_context_add_at_time_worker_in_ms(cyw43_arch_async_context(), &temperature_worker, 0);

        joystick_worker.user_data = state;
        async_context_add_at_time_worker_in_ms(cyw43_arch_async_context(), &joystick_worker, 0);
    } else {
        ERROR_printf("Falha na conexão MQTT, status: %d\n", status);
        state->connect_done = false; // Permite que o loop principal saia
    }
}

static void start_client(MQTT_CLIENT_DATA_T *state) {
#if LWIP_ALTCP && LWIP_ALTCP_TLS
    const int port = 8883; // Porta padrão para MQTTS
#else
    const int port = 1883; // Porta padrão para MQTT
#endif

    state->mqtt_client_inst = mqtt_client_new();
    if (!state->mqtt_client_inst) {
        panic("Erro ao criar instância do cliente MQTT");
    }

    INFO_printf("Conectando ao servidor MQTT em %s\n", ipaddr_ntoa(&state->mqtt_server_address));

    cyw43_arch_lwip_begin();
    mqtt_client_connect(state->mqtt_client_inst, &state->mqtt_server_address, port, mqtt_connection_cb, state, &state->mqtt_client_info);
    cyw43_arch_lwip_end();
}

static void dns_found(const char *hostname, const ip_addr_t *ipaddr, void *arg) {
    MQTT_CLIENT_DATA_T *state = (MQTT_CLIENT_DATA_T*)arg;
    if (ipaddr) {
        state->mqtt_server_address = *ipaddr;
        start_client(state);
    } else {
        panic("Falha na requisição de DNS");
    }
}


// --- Função Pública Principal do Módulo ---
void mqtt_run_client(void) {
    static MQTT_CLIENT_DATA_T state = {0};

    if (cyw43_arch_init()) {
        panic("Falha ao inicializar CYW43");
    }

    // Gera um nome único para o dispositivo
    char unique_id_buf[5];
    pico_get_unique_board_id_string(unique_id_buf, sizeof(unique_id_buf));
    for(int i=0; i < sizeof(unique_id_buf) - 1; i++) {
        unique_id_buf[i] = tolower(unique_id_buf[i]);
    }

    char client_id_buf[sizeof(MQTT_DEVICE_NAME) + sizeof(unique_id_buf)];
    snprintf(client_id_buf, sizeof(client_id_buf), "%s%s", MQTT_DEVICE_NAME, unique_id_buf);
    INFO_printf("Device name: %s\n", client_id_buf);

    // Configura informações do cliente MQTT
    state.mqtt_client_info.client_id = client_id_buf;
    state.mqtt_client_info.keep_alive = MQTT_KEEP_ALIVE_S;
#if defined(MQTT_USERNAME) && defined(MQTT_PASSWORD)
    state.mqtt_client_info.client_user = MQTT_USERNAME;
    state.mqtt_client_info.client_pass = MQTT_PASSWORD;
#else
    state.mqtt_client_info.client_user = NULL;
    state.mqtt_client_info.client_pass = NULL;
#endif
    
    static char will_topic[TOPIC_LEN];
    strncpy(will_topic, full_topic(&state, MQTT_WILL_TOPIC), sizeof(will_topic));
    state.mqtt_client_info.will_topic = will_topic;
    state.mqtt_client_info.will_msg = MQTT_WILL_MSG;
    state.mqtt_client_info.will_qos = MQTT_WILL_QOS;
    state.mqtt_client_info.will_retain = true;

    // Conecta ao Wi-Fi
    cyw43_arch_enable_sta_mode();
    if (cyw43_arch_wifi_connect_timeout_ms(WIFI_SSID, WIFI_PASSWORD, CYW43_AUTH_WPA2_AES_PSK, 30000)) {
        panic("Falha ao conectar ao Wi-Fi");
    }
    INFO_printf("Conectado ao Wi-Fi: %s\n", WIFI_SSID);

    // Resolve o endereço IP do servidor MQTT via DNS
    cyw43_arch_lwip_begin();
    int err = dns_gethostbyname(MQTT_SERVER, &state.mqtt_server_address, dns_found, &state);
    cyw43_arch_lwip_end();

    if (err == ERR_OK) {
        start_client(&state);
    } else if (err != ERR_INPROGRESS) {
        panic("Falha na requisição de DNS");
    }

    // Loop principal da aplicação
    while (true) {
        cyw43_arch_poll();
        cyw43_arch_wait_for_work_until(make_timeout_time_ms(1000));
    }
}
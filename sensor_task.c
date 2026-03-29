

#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "driver/gpio.h"
#include "esp_log.h"

#include "openthread/udp.h"
#include "openthread/ip6.h"
#include "esp_openthread.h"

/* ---------------- CONFIG ---------------- */
#define TAG "SENSOR_TASK"

#define UART_PORT      UART_NUM_1
#define UART_TX_PIN    9      // ✅ SAFE PIN
#define UART_RX_PIN    8      // ✅ SAFE PIN
#define UART_BAUD      9600

#define RE_PIN         4      // ✅ SAFE PIN
#define DE_PIN         5      // ✅ SAFE PIN
#define TIMEOUT_MS     300

#define DEST_IP        "fd41:e4ec:e9d9:2a98:1342:56eb:91e:7ad"
#define DEST_PORT      1234

/* ---------------- MODBUS FRAMES ---------------- */
static const uint8_t moisture[]     = {0x01,0x03,0x00,0x12,0x00,0x01,0x24,0x0F};
static const uint8_t temperature[]  = {0x01,0x03,0x00,0x13,0x00,0x01,0x75,0xCF};
static const uint8_t conductivity[] = {0x01,0x03,0x00,0x15,0x00,0x01,0x95,0xCE};
static const uint8_t phFrame[]      = {0x01,0x03,0x00,0x06,0x00,0x01,0x64,0x0B};
static const uint8_t nitrogen[]     = {0x01,0x03,0x00,0x1E,0x00,0x01,0xE4,0x0C};
static const uint8_t phosphorus[]   = {0x01,0x03,0x00,0x1F,0x00,0x01,0xB5,0xCC};
static const uint8_t potassium[]    = {0x01,0x03,0x00,0x20,0x00,0x01,0x85,0xC0};

static uint8_t response[11];

/* ---------------- OPENTHREAD ---------------- */
static otUdpSocket udpSocket;
static otInstance *otInst;

/* ---------------- MODBUS QUERY ---------------- */
static int16_t query_sensor(const uint8_t *frame, uint8_t len)
{
    uart_flush(UART_PORT);

    /* TX mode */
    gpio_set_level(DE_PIN, 1);
    gpio_set_level(RE_PIN, 1);
    vTaskDelay(pdMS_TO_TICKS(2));

    uart_write_bytes(UART_PORT, (const char *)frame, len);
    uart_wait_tx_done(UART_PORT, pdMS_TO_TICKS(100));

    /* RX mode */
    gpio_set_level(DE_PIN, 0);
    gpio_set_level(RE_PIN, 0);

    int rx_len = uart_read_bytes(
        UART_PORT,
        response,
        sizeof(response),
        pdMS_TO_TICKS(TIMEOUT_MS)
    );

    if (rx_len >= 7 && response[0] == 0x01 && response[1] == 0x03) {
        int16_t val = (response[3] << 8) | response[4];
        ESP_LOGI(TAG, "Modbus OK: %d", val);
        return val;
    }

    ESP_LOGW(TAG, "Modbus FAIL");
    return -1;
}

/* ---------------- UDP SEND ---------------- */
static void udp_send(const char *payload)
{
    otMessage *msg = otUdpNewMessage(otInst, NULL);
    if (!msg) return;

    otMessageAppend(msg, payload, strlen(payload));

    otMessageInfo info = {0};
    otIp6AddressFromString(DEST_IP, &info.mPeerAddr);
    info.mPeerPort = DEST_PORT;

    otUdpSend(otInst, &udpSocket, msg, &info);
}

/* ---------------- TASK ---------------- */
static void sensor_task(void *arg)
{
    ESP_LOGI(TAG, "Sensor task started");

    while (1) {
        int16_t t  = query_sensor(temperature,  sizeof(temperature));
        vTaskDelay(pdMS_TO_TICKS(50));

        int16_t m  = query_sensor(moisture,     sizeof(moisture));
        vTaskDelay(pdMS_TO_TICKS(50));

        int16_t ec = query_sensor(conductivity, sizeof(conductivity));
        vTaskDelay(pdMS_TO_TICKS(50));

        int16_t ph = query_sensor(phFrame,      sizeof(phFrame));
        vTaskDelay(pdMS_TO_TICKS(50));

        int16_t n  = query_sensor(nitrogen,     sizeof(nitrogen));
        int16_t p  = query_sensor(phosphorus,   sizeof(phosphorus));
        int16_t k  = query_sensor(potassium,    sizeof(potassium));

        if (t < 0 || m < 0 || ec < 0) {
            ESP_LOGW(TAG, "Invalid sensor data, skipping UDP");
            vTaskDelay(pdMS_TO_TICKS(3000));
            continue;
        }

        float temp  = t  / 10.0f;
        float moist = m  / 10.0f;
        float phVal = ph / 100.0f;

        char payload[128];
        snprintf(payload, sizeof(payload),
                 "{\"temp\":%.2f,\"moist\":%.2f,\"ec\":%d,"
                 "\"ph\":%.2f,\"N\":%d,\"P\":%d,\"K\":%d}",
                 temp, moist, ec, phVal, n, p, k);

        udp_send(payload);
        ESP_LOGI(TAG, "Sent: %s", payload);

        vTaskDelay(pdMS_TO_TICKS(3000));
    }
}

/* ---------------- START ---------------- */
void sensor_task_start(void)
{
    gpio_set_direction(RE_PIN, GPIO_MODE_OUTPUT);
    gpio_set_direction(DE_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(RE_PIN, 0);
    gpio_set_level(DE_PIN, 0);

    uart_config_t uart_cfg = {
        .baud_rate = UART_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE
    };

    uart_driver_install(UART_PORT, 256, 0, 0, NULL, 0);
    uart_param_config(UART_PORT, &uart_cfg);
    uart_set_pin(
        UART_PORT,
        UART_TX_PIN,
        UART_RX_PIN,
        UART_PIN_NO_CHANGE,
        UART_PIN_NO_CHANGE
    );

    otInst = esp_openthread_get_instance();
    otUdpOpen(otInst, &udpSocket, NULL, NULL);

    xTaskCreate(sensor_task, "sensor_task", 4096, NULL, 5, NULL);
}
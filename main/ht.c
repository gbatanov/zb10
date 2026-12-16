#include "settings.h"
#ifdef USE_HT
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "zb10.h"

#ifndef USE_ZIGBEE
static const char *TAG = "GSB_ZB_10";
#endif

// Настройки I2C для ESP32-H2
#define I2C_MASTER_SCL_IO 4
#define I2C_MASTER_SDA_IO 3
#define I2C_MASTER_NUM I2C_NUM_0
#define I2C_MASTER_FREQ_HZ 100000

// Параметры датчика SHT21
#define SHT21_SENSOR_ADDR 0x40
#define SHT21_CMD_TRIGGER_T_NOHOLD 0xF3
#define SHT21_CMD_TRIGGER_RH_NOHOLD 0xF5
#define SHT21_CMD_SOFT_RESET 0xFE

i2c_master_dev_handle_t sht21_handle = NULL;

float room_temp = 0.0f, room_hum = 0.0f;

// Инициализация шины и устройства
esp_err_t sht21_init(void)
{
    i2c_master_bus_config_t bus_config = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = I2C_MASTER_NUM,
        .scl_io_num = I2C_MASTER_SCL_IO,
        .sda_io_num = I2C_MASTER_SDA_IO,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true, // Включаем внутреннюю подтяжку в дополнение к внешней
    };
    i2c_master_bus_handle_t bus_handle;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &bus_handle));

    i2c_device_config_t dev_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = SHT21_SENSOR_ADDR,
        .scl_speed_hz = I2C_MASTER_FREQ_HZ,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus_handle, &dev_config, &sht21_handle));

    // Программный сброс датчика при старте
    uint8_t reset_cmd = SHT21_CMD_SOFT_RESET;
    esp_err_t ret = i2c_master_transmit(sht21_handle, &reset_cmd, 1, 100);
    vTaskDelay(pdMS_TO_TICKS(20)); // После сброса SHT21 требуется до 15 мс
    return ret;
}

// Чтение температуры и влажности
static esp_err_t sht21_read(float *temperature, float *humidity)
{
    uint8_t cmd;
    uint8_t data[3];
    esp_err_t ret;

    // 1. Замер температуры
    cmd = SHT21_CMD_TRIGGER_T_NOHOLD;
    ret = i2c_master_transmit(sht21_handle, &cmd, 1, 100);
    if (ret != ESP_OK)
        return ret;

    vTaskDelay(pdMS_TO_TICKS(90)); // Время преобразования 14-бит T (макс. 85 мс)

    ret = i2c_master_receive(sht21_handle, data, 3, 100);
    if (ret != ESP_OK)
        return ret;

    uint16_t raw_t = ((uint16_t)data[0] << 8) | (data[1] & 0xFC); // Обнуляем 2 младших бита статуса
    *temperature = -46.85f + 175.72f * ((float)raw_t / 65536.0f);

    // 2. Замер влажности
    cmd = SHT21_CMD_TRIGGER_RH_NOHOLD;
    ret = i2c_master_transmit(sht21_handle, &cmd, 1, 100);
    if (ret != ESP_OK)
        return ret;

    vTaskDelay(pdMS_TO_TICKS(35)); // Время преобразования 12-бит RH (макс. 29 мс)

    ret = i2c_master_receive(sht21_handle, data, 3, 100);
    if (ret != ESP_OK)
        return ret;

    uint16_t raw_rh = ((uint16_t)data[0] << 8) | (data[1] & 0xFC);
    *humidity = -6.0f + 125.0f * ((float)raw_rh / 65536.0f);

    return ESP_OK;
}

void temp_humidity_task(void *pvParameters)
{

    if (sht21_init() == ESP_OK)
    {
        ESP_LOGI(TAG, "Датчик SHT21 успешно инициализирован");

        while (1)
        {
            if (sht21_read(&room_temp, &room_hum) == ESP_OK)
            {
                ESP_LOGI(TAG, "Температура: %.2f °C | Влажность: %.2f %%", room_temp, room_hum);
            }
            else
            {
                ESP_LOGW(TAG, "Ошибка чтения данных с датчика");
            }
            vTaskDelay(pdMS_TO_TICKS(2000));
        }
    }
    else
    {
        ESP_LOGE(TAG, "Ошибка инициализации SHT21. Проверьте подключение и резисторы!");
    }
    vTaskDelete(NULL);
}
/*
void app_main(void) {
    // Установка целевого чипа: idf.py set-target esp32h2
    if (sht21_init() != ESP_OK) {
        ESP_LOGE(TAG, "Ошибка инициализации SHT21. Проверьте подключение и резисторы!");
        return;
    }
    ESP_LOGI(TAG, "Датчик SHT21 успешно инициализирован");

    float temp = 0.0f, hum = 0.0f;
    while (1) {
        if (sht21_read(&temp, &hum) == ESP_OK) {
            ESP_LOGI(TAG, "Температура: %.2f °C | Влажность: %.2f %%", temp, hum);
        } else {
            ESP_LOGW(TAG, "Ошибка чтения данных с датчика");
        }
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}
*/

#endif

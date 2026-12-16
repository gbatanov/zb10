#include "settings.h"
#ifdef USE_HT
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "zb10.h"

//#ifndef USE_ZIGBEE
static const char *TAG = "GSB_ZB_10";
//#endif

// Настройки I2C для ESP32-H2
#define I2C_MASTER_SCL_IO 4
#define I2C_MASTER_SDA_IO 3
#define I2C_MASTER_NUM I2C_NUM_0
#define I2C_MASTER_FREQ_HZ 100000

// Параметры датчика HDC1080
#define HDC1080_SENSOR_ADDR 0x40
#define HDC1080_REG_TEMP 0x00
#define HDC1080_REG_CONFIG 0x02
#define HDC1080_REG_MANUF_ID 0xFE

i2c_master_dev_handle_t hdc1080_handle = NULL;

float room_temp = 0.0f, room_hum = 0.0f;
int16_t room_temperature = -100;
uint16_t room_humidity = 0;

// Инициализация шины и устройства
esp_err_t HDC1080_init(void)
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
    /*
        // Проверка наличия датчика по адресу 0x40
        esp_err_t probe = i2c_master_probe(bus_handle, HDC1080_SENSOR_ADDR, 100);
        if (probe == ESP_OK)
        {
            ESP_LOGI(TAG, "Датчик HDC1080 найден на шине (0x40)!");
        }
        else
        {
            ESP_LOGE(TAG, "Датчик НЕ найден на шине! Ошибка: %s", esp_err_to_name(probe));
            return probe;
        }
    */
    i2c_device_config_t dev_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = HDC1080_SENSOR_ADDR,
        .scl_speed_hz = I2C_MASTER_FREQ_HZ,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus_handle, &dev_config, &hdc1080_handle));
    /*
    // Проверка регистров HDC1080 / CHT8305 (адрес 0x40)
    uint8_t reg = 0xFE; // Регистр Manufacturer ID у HDC1080 (должен вернуть 0x54, 0x49 -> "TI")
    uint8_t id[2] = {0};
    if (i2c_master_transmit_receive(HDC1080_handle, &reg, 1, id, 2, 100) == ESP_OK) {
        ESP_LOGI(TAG, "ID датчика (reg 0xFE): 0x%02X 0x%02X", id[0], id[1]);
    }
    */
    // Настройка конфигурации: 0x1000 -> одновременный замер T и RH в 14-битном разрешении
    uint8_t config_data[3] = {HDC1080_REG_CONFIG, 0x10, 0x00};
    esp_err_t ret = i2c_master_transmit(hdc1080_handle, config_data, 3, 100);
    vTaskDelay(pdMS_TO_TICKS(15));
    return ret;
}

// Чтение температуры и влажности
static esp_err_t HDC1080_read(int16_t *room_t, uint16_t *room_h)
{
    uint8_t reg = HDC1080_REG_TEMP;
    uint8_t data[4] = {0};

    //  Записываем указатель на регистр 0x00 для запуска замера T + RH
    esp_err_t ret = i2c_master_transmit(hdc1080_handle, &reg, 1, 100);
    if (ret != ESP_OK)
        return ret;

    //  Ждём завершения преобразования (по даташиту ~6.5 мс на T + 6.5 мс на RH = 13 мс)
    vTaskDelay(pdMS_TO_TICKS(20));

    //  Читаем 4 байта (2 байта T + 2 байта RH)
    ret = i2c_master_receive(hdc1080_handle, data, 4, 100);
    if (ret != ESP_OK)
        return ret;

    // Пересчёт по формулам из даташита HDC1080
    uint16_t raw_t = ((uint16_t)data[0] << 8) | data[1];
    uint16_t raw_rh = ((uint16_t)data[2] << 8) | data[3];

    float temperature = ((float)raw_t / 65536.0f) * 165.0f - 40.0f;
    float humidity = ((float)raw_rh / 65536.0f) * 100.0f;
    *room_t = (int16_t)temperature*100;
    *room_h = (uint16_t)humidity*100;

    return ESP_OK;
}

void temp_humidity_task(void *pvParameters)
{

    if (HDC1080_init() == ESP_OK)
    {
//        ESP_LOGI(TAG, "Датчик HDC1080 успешно инициализирован");

        while (1)
        {
            if (HDC1080_read(&room_temperature, &room_humidity) == ESP_OK)
            {
 //               ESP_LOGI(TAG, "Температура: %.2f °C | Влажность: %.2f %%", room_temp, room_hum);
            }
            else
            {
 //               ESP_LOGW(TAG, "Ошибка чтения данных с датчика");
            }
            vTaskDelay(pdMS_TO_TICKS(30000));
        }
    }
    else
    {
        ESP_LOGE(TAG, "Ошибка инициализации HDC1080. Проверьте подключение и резисторы!");
    }
    vTaskDelete(NULL);
}

#endif

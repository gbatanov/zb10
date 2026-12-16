// 2024-2026 GSB zb10 v10.0.5
//

#include "settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_check.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "ezbee/zha.h"
#include "iot_button.h"
#include "button_gpio.h" // Конфигурация для GPIO под v6.0
#include "driver/gpio.h" // для использования пинов на ввод/вывод
#include "rom/gpio.h"

#ifdef USE_TEMP_CHIP
#include "temp_chip.h"
#endif

#include "zb10.h"

#if !defined CONFIG_ZB_ZED
#error Define CONFIG_ZB_ZED in idf.py menuconfig to compile light (End Device) source code.
#endif

static const char *TAG = "GSB_ZB_10";

bool connected = false; // подключен ли Zigbee

bool motion_state = false; //  датчик движения
// bool motion_state_act = false; //  датчик движения
bool light_state = false; //  датчик освещения
// bool light_state_act = false;  //  датчик освещения

#if defined USE_TEMP_CHIP
int16_t chip_temperature = -100;
float chip_temp = 0;
bool chip_temp_change = false;
#endif

#ifdef USE_HT
extern float room_temp;
extern float room_hum;
extern int16_t room_temperature;
extern uint16_t room_humidity;

#endif

uint8_t down = 0;
uint8_t up = 1;
// uint8_t single = 2;
#ifdef USE_HT
uint8_t down_HT = 0;
uint8_t up_HT = 1;

#endif

// Обработчик датчика движения (имитация кнопки с длительным нажатием)
void button_click(void *arg, void *usr_data)
{
    uint8_t motion_state = *(uint8_t *)usr_data;
#ifndef USE_ZIGBEE
    ESP_LOGI(TAG, "Motion state %d", motion_state);
#endif
    send_onoff_cmd(ZB10_ENDPOINT_1, (uint8_t)motion_state);
    set_attribute();
}

// Обработчик датчика освещения (имитация кнопки с длительным нажатием)
void cb_light_state(void *arg, void *usr_data)
{
    uint8_t light_state = *(uint8_t *)usr_data;
#ifndef USE_ZIGBEE
    ESP_LOGI(TAG, "Light state %d", light_state);
#endif
    send_onoff_cmd(ZB10_ENDPOINT_3, (uint8_t)light_state);
    set_attribute();
}

// Регистрация кнопок (датчик движения)
void register_buttons_motion()
{
    // create gpio button
    button_config_t btn_cfg = {
        .long_press_time = CONFIG_BUTTON_LONG_PRESS_TIME_MS, // 1500ms
                                                             //        .short_press_time = CONFIG_BUTTON_SHORT_PRESS_TIME_MS // 180ms
    };

    const button_gpio_config_t gpio_cfg = {
        .gpio_num = MOTION_PIN_NUM, // Номер пина на датчик движения
        .active_level = 0,          // 0 = активное состояние - нулевой уровень
    };

    button_handle_t btn_handle = NULL;
    esp_err_t ret = iot_button_new_gpio_device(&btn_cfg, &gpio_cfg, &btn_handle);

    if (ret != ESP_OK || btn_handle == NULL)
    {
#ifndef USE_ZIGBEE
        ESP_LOGE(TAG, "Ошибка создания GPIO кнопки!");
#endif
        return;
    }

    //   iot_button_register_cb(btn_handle, BUTTON_SINGLE_CLICK, NULL, button_click, (void *)&single);
    iot_button_register_cb(btn_handle, BUTTON_LONG_PRESS_START, NULL, button_click, (void *)&down);
    iot_button_register_cb(btn_handle, BUTTON_LONG_PRESS_UP, NULL, button_click, (void *)&up);
}
// Регистрация кнопок (датчик освещения)
void register_buttons_light()
{
    // create gpio button
    button_config_t btn_cfg = {
        .long_press_time = CONFIG_BUTTON_LONG_PRESS_TIME_MS, // 1500ms
                                                             //        .short_press_time = CONFIG_BUTTON_SHORT_PRESS_TIME_MS // 180ms
    };

    const button_gpio_config_t gpio_cfg = {
        .gpio_num = LIGHT_PIN_NUM, // Номер пина на датчик движения
        .active_level = 0,         // 0 = активное состояние - нулевой уровень
    };

    button_handle_t btn_handle = NULL;
    esp_err_t ret = iot_button_new_gpio_device(&btn_cfg, &gpio_cfg, &btn_handle);

    if (ret != ESP_OK || btn_handle == NULL)
    {
#ifndef USE_ZIGBEE
        ESP_LOGE(TAG, "Ошибка создания GPIO кнопки!");
#endif
        return;
    }

    //   iot_button_register_cb(btn_handle, BUTTON_SINGLE_CLICK, NULL, button_click, (void *)&single);
    iot_button_register_cb(btn_handle, BUTTON_LONG_PRESS_START, NULL, cb_light_state, (void *)&down_HT);
    iot_button_register_cb(btn_handle, BUTTON_LONG_PRESS_UP, NULL, cb_light_state, (void *)&up_HT);
}

void app_main(void)
{
    esp_rom_gpio_pad_select_gpio(MOTION_PIN_NUM);        // GPIO1 - на Motion sensor
    gpio_set_direction(MOTION_PIN_NUM, GPIO_MODE_INPUT); // Motion pin - input
    esp_rom_gpio_pad_select_gpio(LIGHT_PIN_NUM);         // GPIO2 - на Light sensor
    gpio_set_direction(LIGHT_PIN_NUM, GPIO_MODE_INPUT);  // Light pin - input

    light_driver_init(LIGHT_DEFAULT_ON);
    register_buttons_motion();
    register_buttons_light();

#ifdef USE_ZIGBEE
    nvs_flash_init_partition("zb_storage");
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    xTaskCreate(ezb_task, "Zigbee_main", 4096, NULL, 5, NULL);

#endif
    // xTaskCreate(TaskFunction, NameFunction, StackDepth, void* Parameters, Priority, TaskHandle)

#ifdef USE_TEMP_CHIP
    xTaskCreate(temp_chip_task, "temp_chip_task", 4096, NULL, 3, NULL);
#endif
#ifdef USE_HT
    xTaskCreate(temp_humidity_task, "temp_himidity_task", 4096, NULL, 3, NULL);
#endif
    light_driver_set_green(45);
    light_driver_set_red(10);
    light_driver_set_blue(20);
    light_driver_set_power(1);
}

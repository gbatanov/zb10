idf_component_register(
    SRCS
   "zb10.c"
    "light_driver.c"
    "zigbee.c"
    "temp_chip.c"
    "ht.c"
INCLUDE_DIRS  "../components" "../managed_components" 
REQUIRES nvs_flash espressif__button esp_driver_tsens esp_timer esp_driver_i2c
)

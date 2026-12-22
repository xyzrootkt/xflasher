idf_component_register(SRCS "main.c" "usb.c" "commands.c"
                            "picoflasher.c" "xbox.c" "spiex.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES xfproto log esp_timer esp_driver_gpio esp_driver_spi)

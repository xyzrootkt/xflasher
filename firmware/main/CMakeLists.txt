idf_component_register(SRCS "main.c" "usb.c" "commands.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES xfproto log)

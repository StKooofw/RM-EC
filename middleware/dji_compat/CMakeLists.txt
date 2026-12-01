add_library(rmec_middleware_dji STATIC ../rmec_services.c)
target_link_libraries(rmec_middleware_dji PUBLIC rmec_middleware rmec_dji_motor)

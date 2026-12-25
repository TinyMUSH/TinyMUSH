add_library(api MODULE api.c api_json.c api_json.h)
add_dependencies(api netmush)
target_link_libraries(api netmush)
install(TARGETS api DESTINATION modules)

add_library(api MODULE api.c api_json.c api_json.h api_requests.c api_requests.h)
add_dependencies(api netmush)
target_link_libraries(api netmush)
install(TARGETS api DESTINATION ${TINYMUSH_MODULES_DIRECTORY})

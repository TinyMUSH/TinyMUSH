add_library(api MODULE api.c)
add_dependencies(api netmush)
target_link_libraries(api netmush)
install(TARGETS api DESTINATION ${TINYMUSH_MODULES_DIRECTORY})

add_library(sql MODULE sql.c)
add_dependencies(sql netmush)
target_link_libraries(sql netmush)
install(TARGETS sql DESTINATION ${TINYMUSH_MODULES_DIRECTORY})

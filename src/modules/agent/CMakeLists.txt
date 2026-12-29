add_library(agent MODULE agent.c)
add_dependencies(agent netmush)
target_link_libraries(agent netmush)
install(TARGETS agent DESTINATION ${TINYMUSH_MODULES_DIRECTORY})

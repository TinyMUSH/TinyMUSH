add_library(skeleton MODULE skeleton.c)
add_dependencies(skeleton netmush)
target_link_libraries(skeleton netmush)
install(TARGETS skeleton DESTINATION modules)

# One server for all the games of the computer: program, modules and common texts.
# tinymush-create makes the directory of each game, with its configuration and its data.

# Values for the templates. tinymush-create replaces @GAME_DIRECTORY@
set(TINYMUSH_ROOT_DIRECTORY "@GAME_DIRECTORY@")
set(GAME_DIRECTORY "@GAME_DIRECTORY@") # Keeps this mark in tinymush-create
set(TINYMUSH_SHARED_SETTINGS "#
# -- The program, the modules and the common texts are those of the system. A text of
#    text_home replaces the common one with the same name.
#
# modules_home      ${TINYMUSH_MODULES_DIRECTORY}
# common_text_home  ${TINYMUSH_COMMON_TEXT_DIRECTORY}
#")
configure_file(${CMAKE_SOURCE_DIR}/src/configs/netmush.conf.example.in ${CMAKE_BINARY_DIR}/configs/netmush.conf.in)
configure_file(${CMAKE_SOURCE_DIR}/src/systemd/tinymush@.service.in ${CMAKE_BINARY_DIR}/systemd/tinymush@.service)
configure_file(${CMAKE_SOURCE_DIR}/cmake/tinymush-create.in ${CMAKE_BINARY_DIR}/tinymush-create @ONLY)

install(PROGRAMS ${CMAKE_BINARY_DIR}/tinymush-create DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY ${CMAKE_SOURCE_DIR}/src/docs DESTINATION ${TINYMUSH_SHARE_DIRECTORY})
install(FILES
    ${CMAKE_BINARY_DIR}/configs/netmush.conf.in
    ${CMAKE_SOURCE_DIR}/src/configs/alias.conf
    ${CMAKE_SOURCE_DIR}/src/configs/compat.conf
    DESTINATION ${TINYMUSH_SHARE_DIRECTORY}/configs)
install(DIRECTORY ${CMAKE_SOURCE_DIR}/src/scripts DESTINATION ${TINYMUSH_SHARE_DIRECTORY}
    FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
install(FILES ${CMAKE_BINARY_DIR}/systemd/tinymush@.service DESTINATION lib/systemd/system)
install(FILES ${CMAKE_SOURCE_DIR}/src/ufw/tinymush DESTINATION ${TINYMUSH_SHARE_DIRECTORY}/ufw)

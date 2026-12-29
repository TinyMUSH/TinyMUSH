# One game with its own server, in the directory CMAKE_INSTALL_PREFIX

option(TINYMUSH_PRESERVE_CONFIGS "Preserve existing config files during install" ON)
option(TINYMUSH_BACKUP_CONFIGS "Backup existing configs before install when preserving" ON)

# Values for the templates of the configuration and of the service
set(TINYMUSH_ROOT_DIRECTORY ${CMAKE_INSTALL_PREFIX})
set(TINYMUSH_SHARED_SETTINGS "binary_home         ${TINYMUSH_BINARY_DIRECTORY}
modules_home        ${TINYMUSH_MODULES_DIRECTORY}
scripts_home        ${TINYMUSH_SCRIPTS_DIRECTORY}")
configure_file(${CMAKE_SOURCE_DIR}/src/configs/netmush.conf.example.in ${CMAKE_BINARY_DIR}/configs/netmush.conf)
configure_file(${CMAKE_SOURCE_DIR}/src/configs/netmush.conf.example.in ${CMAKE_BINARY_DIR}/configs/netmush.conf.example)
configure_file(${CMAKE_SOURCE_DIR}/src/systemd/tinymush.service.in ${CMAKE_BINARY_DIR}/systemd/tinymush.service)

# This code runs at install time: \${...} is a variable of that moment, ${...} one of
# the configuration. DESTDIR is empty, except when a package is built.
function(install_config_if_missing src filename)
    install(CODE "
        if(EXISTS \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/configs/${filename}\")
            message(\"-- Preserved existing ${filename}\")
        else()
            file(INSTALL DESTINATION \"\${CMAKE_INSTALL_PREFIX}/configs\" TYPE FILE FILES \"${src}\")
        endif()
    ")
endfunction()

# A relative link, which stays right when the game directory is moved or copied
function(install_symlink target name)
    install(CODE "
        file(CREATE_LINK \"${target}\" \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${name}\" SYMBOLIC)
        message(\"-- Created symlink: \${CMAKE_INSTALL_PREFIX}/${name} -> ${target}\")
    ")
endfunction()

install(DIRECTORY ${CMAKE_SOURCE_DIR}/src/docs DESTINATION . USE_SOURCE_PERMISSIONS)
install(DIRECTORY DESTINATION backups)
install(DIRECTORY DESTINATION db)
install(DIRECTORY DESTINATION logs)

if(TINYMUSH_PRESERVE_CONFIGS)
    if(TINYMUSH_BACKUP_CONFIGS)
        install(CODE "
            set(cfg_dir \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/configs\")
            file(GLOB existing \"\${cfg_dir}/*.conf\")
            if(existing)
                string(TIMESTAMP ts \"%Y%m%d%H%M%S\" UTC)
                set(backup_dir \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/backups/upgrade-\${ts}\")
                file(COPY \${existing} DESTINATION \"\${backup_dir}\")
                message(\"-- Backed up existing configs to \${backup_dir}\")
            endif()
        ")
    endif()
    install(FILES ${CMAKE_BINARY_DIR}/configs/netmush.conf.example DESTINATION configs)
    install_config_if_missing("${CMAKE_SOURCE_DIR}/src/configs/alias.conf" "alias.conf")
    install_config_if_missing("${CMAKE_SOURCE_DIR}/src/configs/compat.conf" "compat.conf")
    install_config_if_missing("${CMAKE_BINARY_DIR}/configs/netmush.conf" "netmush.conf")
else()
    install(FILES
        ${CMAKE_SOURCE_DIR}/src/configs/alias.conf
        ${CMAKE_SOURCE_DIR}/src/configs/compat.conf
        ${CMAKE_BINARY_DIR}/configs/netmush.conf
        ${CMAKE_BINARY_DIR}/configs/netmush.conf.example
        DESTINATION configs)
endif()

install_symlink(netmush recover)
install_symlink(netmush dbconvert)
install(DIRECTORY ${CMAKE_SOURCE_DIR}/src/scripts DESTINATION . USE_SOURCE_PERMISSIONS)
install(DIRECTORY ${CMAKE_BINARY_DIR}/systemd DESTINATION . USE_SOURCE_PERMISSIONS)
install(FILES ${CMAKE_SOURCE_DIR}/src/ufw/tinymush DESTINATION ufw)

# Erases the game. A directory that is not one, such as /usr/local or a home directory, is refused
add_custom_target(install-fresh
    COMMAND ${CMAKE_COMMAND} -DGAME=${CMAKE_INSTALL_PREFIX} -P ${CMAKE_SOURCE_DIR}/cmake/erase_game.cmake
    COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target install
    COMMENT "Fresh install: erase ${CMAKE_INSTALL_PREFIX}, then install"
    VERBATIM
)

# Every account must be able to read a system installation, whatever the umask of the one that
# installs: CMake obeys it for directories. Those that exist already do not change.
set(directories "${CMAKE_INSTALL_PREFIX}")

foreach(directory ${TINYMUSH_BINARY_DIRECTORY} ${TINYMUSH_MODULES_DIRECTORY} ${TINYMUSH_SHARE_DIRECTORY}/docs
        ${TINYMUSH_SHARE_DIRECTORY}/configs ${TINYMUSH_SHARE_DIRECTORY}/scripts ${TINYMUSH_SHARE_DIRECTORY}/ufw ${CMAKE_INSTALL_PREFIX}/lib/systemd/system)
    set(parents "")

    while(NOT directory STREQUAL CMAKE_INSTALL_PREFIX AND NOT directory STREQUAL "/")
        list(PREPEND parents "${directory}")
        get_filename_component(directory "${directory}" DIRECTORY)
    endwhile()

    list(APPEND directories ${parents})
endforeach()

install(CODE "
    foreach(directory ${directories})
        if(NOT EXISTS \"\$ENV{DESTDIR}\${directory}\")
            file(MAKE_DIRECTORY \"\$ENV{DESTDIR}\${directory}\")
            file(CHMOD \"\$ENV{DESTDIR}\${directory}\" PERMISSIONS
                OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
        endif()
    endforeach()
")

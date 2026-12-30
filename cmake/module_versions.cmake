# The server and its modules share the structures of the memory: a module of another version crashes the server.
# Each module gets the version of the server that it is compiled with, and the server refuses the others.

configure_file(${CMAKE_SOURCE_DIR}/src/netmush/module_build.c.in ${CMAKE_BINARY_DIR}/module_build.c)

# Give the version to the modules of a directory, and to those of its subdirectories. Their files are added to `files`
function(add_module_versions directory files)
    get_property(targets DIRECTORY ${directory} PROPERTY BUILDSYSTEM_TARGETS)
    get_property(subdirectories DIRECTORY ${directory} PROPERTY SUBDIRECTORIES)
    set(found ${${files}})

    foreach(target ${targets})
        get_target_property(type ${target} TYPE)

        if(type STREQUAL "MODULE_LIBRARY")
            target_sources(${target} PRIVATE ${CMAKE_BINARY_DIR}/module_build.c)
            list(APPEND found "$<TARGET_FILE_NAME:${target}>")
        endif()
    endforeach()

    foreach(subdirectory ${subdirectories})
        add_module_versions(${subdirectory} found)
    endforeach()

    set(${files} ${found} PARENT_SCOPE)
endfunction()

set(TINYMUSH_MODULE_FILES "")
add_module_versions(${CMAKE_SOURCE_DIR} TINYMUSH_MODULE_FILES)

# This code runs at install time: tell which files of the modules directory are not from this installation
install(CODE "
    file(GLOB module_files RELATIVE \"\$ENV{DESTDIR}${TINYMUSH_MODULES_DIRECTORY}\" \"\$ENV{DESTDIR}${TINYMUSH_MODULES_DIRECTORY}/lib*.so\")
    list(REMOVE_ITEM module_files ${TINYMUSH_MODULE_FILES})
    if(module_files)
        list(JOIN module_files \", \" module_files)
        message(WARNING \"Modules that this installation did not write: \${module_files}, in ${TINYMUSH_MODULES_DIRECTORY}. \"
            \"The server refuses them if they are from another version. Compile them again, or remove them. \"
            \"If netmush.conf has a line 'module <name>' for one of them, change it too.\")
    endif()
")

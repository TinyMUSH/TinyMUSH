# Writes the files of the web client in a header: cmake -DOUTPUT=... -DDIRECTORY=... -P client.cmake
set(text "/* Made by client.cmake: do not change it */\n")

foreach(file index.html client.css client.js panels.js messages.js sounds.js)
    file(READ ${DIRECTORY}/${file} bytes HEX)
    string(REGEX REPLACE "(..)" "0x\\1," bytes "${bytes}")
    string(REGEX REPLACE "((0x..,){40})" "\\1\n" bytes "${bytes}")
    string(REGEX REPLACE "[^a-z]" "_" name "${file}")
    string(APPEND text "static const unsigned char ${name}[] = {\n${bytes}};\n")
endforeach()

file(WRITE ${OUTPUT} "${text}")

cmake_minimum_required(VERSION 3.20)
project(oltv LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_executable(oltv WIN32
    src/main.cpp
    src/catalog.cpp
    src/player.cpp
    src/voice.cpp
    src/update.cpp
)
target_link_libraries(oltv PRIVATE
    ole32 oleaut32 uuid mfplat mf mfreadwrite mfuuid evr avrt comctl32 shell32 propsys wininet
)
target_compile_definitions(oltv PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
if(MSVC)
    target_compile_options(oltv PRIVATE /W3 /utf-8)
endif()

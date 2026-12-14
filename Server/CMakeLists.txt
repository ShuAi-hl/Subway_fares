cmake_minimum_required(VERSION 3.22)

set(CMAKE_C_COMPILER "/usr/local/arm/5.4.0/usr/bin/arm-linux-gcc")
set(CMAKE_CXX_COMPILER "/usr/local/arm/5.4.0/usr/bin/arm-linux-g++")

project(Server)

set(SOURCE_FILES
    ./Src/main.c
    ./Src/Server.c
    ./Src/Log.c
    ./Src/Bemfa.c
)

set(HEAD_FILES
    ./Inc/
)

add_executable(Server ${SOURCE_FILES})

include_directories(${HEAD_FILES})

target_link_libraries(Server pthread)
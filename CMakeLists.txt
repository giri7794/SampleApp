cmake_minimum_required(VERSION 3.14)

project(ModulatorApp CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Project root on the include path so headers resolve as
# #include "common/Types.h", "module/serialport/...", etc.
include_directories(${CMAKE_SOURCE_DIR})

set(SOURCES
    main.cpp
    module/serialport/dp_wrp_serialport.cpp
    module/communication/dp_app_communication.cpp
)

add_executable(${PROJECT_NAME} ${SOURCES})

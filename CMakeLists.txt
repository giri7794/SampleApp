cmake_minimum_required(VERSION 3.14)

project(ModulatorApp CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Qt MOC / UIC / RCC automation
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# AUTOUIC searches for .ui files in the same directory as the source
set(CMAKE_AUTOUIC_SEARCH_PATHS ${CMAKE_SOURCE_DIR}/ui)

# Locate Qt6 — set prefix if not passed via -DCMAKE_PREFIX_PATH on the command line
if(NOT DEFINED CMAKE_PREFIX_PATH)
    set(CMAKE_PREFIX_PATH "C:/Qt/6.10.2/mingw_64")
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets Sql Test)

# Include root so headers resolve as "common/...", "ui/...", "module/..."
include_directories(
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/ui
)

set(SOURCES
    main.cpp

    # Logging framework (Phase 5.6)
    module/logging/dp_wrp_loggingpro.h
    module/logging/dp_wrp_logging.cpp

    # Common infrastructure
    common/Checksum.cpp

    # Serial port wrapper
    module/serialport/dp_wrp_serialport.cpp

    # Communication module
    module/communication/dp_app_communication.cpp

    # UI — authentication
    ui/dp_app_loginwindow.h
    ui/dp_app_loginwindow.cpp

    # UI — home window
    ui/dp_app_homewindow.h
    ui/dp_app_homewindow.cpp

    # UI — about page
    ui/dp_app_aboutpage.h
    ui/dp_app_aboutpage.cpp

    # Phase 5 — configuration database utility
    module/configdb/dp_app_configdb.h
    module/configdb/dp_app_configdb.cpp

    # Qt resources (SQL migration scripts, icons, etc.)
    resources.qrc

    # Phase 5 — administrator panel and config tabs
    ui/dp_app_adminpage.h
    ui/dp_app_adminpage.cpp
    ui/dp_app_adcconfig.h
    ui/dp_app_adcconfig.cpp
    ui/dp_app_dacconfig.h
    ui/dp_app_dacconfig.cpp
    ui/dp_app_discreteout.h
    ui/dp_app_discreteout.cpp
    ui/dp_app_discretein.h
    ui/dp_app_discretein.cpp

    # Phase 5.7 — maintenance panel
    ui/dp_app_maintenancepage.h
    ui/dp_app_maintenancepage.cpp
    ui/dp_app_mntmanualtab.h
    ui/dp_app_mntmanualtab.cpp
    ui/dp_app_mnterrorlogtab.h
    ui/dp_app_mnterrorlogtab.cpp
    ui/dp_app_mntactionlogtab.h
    ui/dp_app_mntactionlogtab.cpp

    # Phase 5.7 Part 7 — register file generator
    module/configdb/dp_app_regfilegenerator.h
    module/configdb/dp_app_regfilegenerator.cpp

    # Phase 5.7 Part 8 — product wrapper
    module/communication/dp_wrp_productpro.h
    module/communication/dp_wrp_product.cpp

    # Phase 5.7 Part 9 — home screen
    ui/dp_app_authdialog.h
    ui/dp_app_authdialog.cpp
    ui/dp_app_interlockdialog.h
    ui/dp_app_interlockdialog.cpp
    ui/dp_app_acquisitionthread.h
    ui/dp_app_acquisitionthread.cpp
    ui/dp_app_homepage.h
    ui/dp_app_homepage.cpp

    # Phase 5 Part 10 — configuration page (role update + interlock/DAC config)
    ui/dp_app_configpage.h
    ui/dp_app_configpage.cpp
)

configure_file(${CMAKE_SOURCE_DIR}/settings.ini ${CMAKE_BINARY_DIR}/settings.ini COPYONLY)
configure_file(${CMAKE_SOURCE_DIR}/settings.ini ${CMAKE_BINARY_DIR}/Debug/settings.ini COPYONLY)

add_executable(${PROJECT_NAME} ${SOURCES})

target_link_libraries(${PROJECT_NAME} PRIVATE Qt6::Widgets Qt6::Sql)

# ---- Unit Tests ----
enable_testing()

add_executable(test_interlockstate
    tests/unit/test_interlockstate.cpp
)
target_include_directories(test_interlockstate PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(test_interlockstate PRIVATE Qt6::Test)
set_target_properties(test_interlockstate PROPERTIES AUTOMOC ON)
add_test(NAME InterlockState COMMAND test_interlockstate)

add_executable(test_checksum
    tests/unit/test_checksum.cpp
    common/Checksum.cpp
)
target_include_directories(test_checksum PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(test_checksum PRIVATE Qt6::Test)
set_target_properties(test_checksum PROPERTIES AUTOMOC ON)
add_test(NAME Checksum COMMAND test_checksum)

add_executable(test_euparser
    tests/unit/test_euparser.cpp
)
target_include_directories(test_euparser PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(test_euparser PRIVATE Qt6::Test)
set_target_properties(test_euparser PROPERTIES AUTOMOC ON)
add_test(NAME EuParser COMMAND test_euparser)

add_executable(test_configdb
    tests/unit/test_configdb.cpp
    module/configdb/dp_app_configdb.cpp
    module/logging/dp_wrp_logging.cpp
)
target_include_directories(test_configdb PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(test_configdb PRIVATE Qt6::Test Qt6::Sql)
set_target_properties(test_configdb PROPERTIES AUTOMOC ON)
add_test(NAME ConfigDb COMMAND test_configdb)
configure_file(${CMAKE_SOURCE_DIR}/settings.ini
    ${CMAKE_BINARY_DIR}/tests/unit/settings.ini COPYONLY)

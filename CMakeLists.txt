cmake_minimum_required(VERSION 3.10)
project(SoapyTweak VERSION 1.2.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SoapySDR "0.8.0" NO_MODULE REQUIRED)
find_package(Threads REQUIRED)

include_directories(${CMAKE_CURRENT_SOURCE_DIR})
add_definitions(-DSOAPYTWEAK_VERSION="${PROJECT_VERSION}")

SOAPY_SDR_MODULE_UTIL(
    TARGET tweakSupport
    SOURCES
        SoapyTweak.cpp
        Registration.cpp
    LIBRARIES
        Threads::Threads
)

# Configure version into Python GUI script
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/soapytweak_gui.py.in"
    "${CMAKE_CURRENT_BINARY_DIR}/soapytweak_gui.py"
    @ONLY
)

# Install GTK 3 GUI utility into /usr/local/bin/soapytweak
install(
    PROGRAMS "${CMAKE_CURRENT_BINARY_DIR}/soapytweak_gui.py"
    DESTINATION bin
    RENAME soapytweak
)

# Install desktop entry and icon for KDE/GNOME Wayland integration
install(
    FILES "${CMAKE_CURRENT_SOURCE_DIR}/soapytweak.desktop"
    DESTINATION share/applications
)
install(
    FILES "${CMAKE_CURRENT_SOURCE_DIR}/soapytweak.svg"
    DESTINATION share/icons/hicolor/scalable/apps
)

# Inline uninstall target (no external .in file needed)
if(NOT TARGET uninstall)
    add_custom_target(uninstall
        COMMAND ${CMAKE_COMMAND} -E echo "Uninstalling files from install_manifest.txt..."
        COMMAND xargs -a "${CMAKE_CURRENT_BINARY_DIR}/install_manifest.txt" rm -vf
        COMMENT "Uninstall SoapyTweak"
    )
endif()

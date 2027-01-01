# Test-only firmware: the production components on an emulated ESP32 with an
# emulated Ethernet port instead of Wi-Fi. Never flashed to hardware.
cmake_minimum_required(VERSION 3.16)
set(EXTRA_COMPONENT_DIRS "../../components")
set(SDKCONFIG_DEFAULTS "${CMAKE_CURRENT_LIST_DIR}/../../sdkconfig.defaults;${CMAKE_CURRENT_LIST_DIR}/sdkconfig.extra")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
set(PROJECT_VER "1.1.0-test")
project(cvismo)

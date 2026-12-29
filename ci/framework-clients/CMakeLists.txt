cmake_minimum_required(VERSION 3.22)
project(CutefishFramework VERSION 1.0 LANGUAGES CXX)

# Configure only the clients subtree. The full framework also requires PDFium.
if(NOT IS_DIRECTORY "${CUTEFISH_FRAMEWORK_SOURCE_DIR}/clients")
    message(FATAL_ERROR "Set CUTEFISH_FRAMEWORK_SOURCE_DIR to the framework checkout")
endif()
set(PROJECT_SOURCE_DIR "${CUTEFISH_FRAMEWORK_SOURCE_DIR}")
include(GNUInstallDirs)
include(CTest)
include("${PROJECT_SOURCE_DIR}/cmake/CutefishFrameworkHelpers.cmake")
add_subdirectory("${PROJECT_SOURCE_DIR}/clients" clients)

cmake_minimum_required(VERSION 3.16)
project(InventoryManagementSystem VERSION 1.0.0 LANGUAGES CXX)

set(APP_VERSION "${PROJECT_VERSION}" CACHE STRING "Release version string (e.g. 1.0.0)")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Shared headless Inventory engine
add_library(inventory_core STATIC
    src/Inventory.cpp
    src/ReportsAndBarcode.cpp
)
target_include_directories(inventory_core PUBLIC include)
target_compile_definitions(inventory_core PUBLIC "APP_VERSION=\"${APP_VERSION}\"")

# Console CLI executable
add_executable(inventory
    src/main.cpp
)
target_link_libraries(inventory PRIVATE inventory_core)

# Native Win32 + GDI+ Desktop ERP Suite (zero external GUI frameworks)
if(WIN32)
    add_executable(inventory-gui WIN32
        src/gui_main.cpp
        resources/app.rc
    )
    target_link_libraries(inventory-gui PRIVATE inventory_core gdiplus ole32 shell32 comctl32 comdlg32 gdi32 user32)
    target_compile_definitions(inventory-gui PRIVATE UNICODE _UNICODE "APP_VERSION=\"${APP_VERSION}\"")

    if(MINGW)
        # Override MinGW's implicit default-manifest.o so resources/app.rc is the sole manifest
        set(NO_MANIFEST_DIR "${CMAKE_BINARY_DIR}/no-default-manifest")
        file(MAKE_DIRECTORY "${NO_MANIFEST_DIR}")
        file(TOUCH "${NO_MANIFEST_DIR}/default-manifest.o")
        target_link_options(inventory-gui PRIVATE "-B${NO_MANIFEST_DIR}/")

        # Link GCC/C++ runtimes statically so end users need no DLLs or dev tools installed
        target_link_options(inventory-gui PRIVATE -static-libgcc -static-libstdc++ -static)
        target_link_options(inventory PRIVATE -static-libgcc -static-libstdc++ -static)
    endif()
endif()

if(MSVC)
    target_compile_options(inventory_core PRIVATE /W4)
    target_compile_options(inventory PRIVATE /W4)
    if(TARGET inventory-gui)
        target_compile_options(inventory-gui PRIVATE /W4)
    endif()
else()
    target_compile_options(inventory_core PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(inventory PRIVATE -Wall -Wextra -Wpedantic)
    if(TARGET inventory-gui)
        target_compile_options(inventory-gui PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()

# Automated Business-Logic Unit Tests
enable_testing()
add_executable(inventory_tests tests/run_tests.cpp)
target_link_libraries(inventory_tests PRIVATE inventory_core)
if(WIN32)
    target_link_libraries(inventory_tests PRIVATE gdiplus ole32 comdlg32 gdi32 user32)
    if(MINGW)
        target_link_options(inventory_tests PRIVATE -static-libgcc -static-libstdc++ -static)
    endif()
endif()
add_test(NAME InventoryBusinessLogicTests COMMAND inventory_tests)

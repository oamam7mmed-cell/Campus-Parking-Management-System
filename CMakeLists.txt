cmake_minimum_required(VERSION 3.16)
project(CampusParkingManagementSystem VERSION 3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CPMS_CORE_SOURCES
    src/Models.cpp
    src/Repositories.cpp
    src/ExternalServices.cpp
    src/Services.cpp
    src/View.cpp
    src/Controller.cpp
    src/WebServer.cpp
    src/WebController.cpp
)

add_library(cpms_core STATIC ${CPMS_CORE_SOURCES})
target_include_directories(cpms_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

if(WIN32)
    target_link_libraries(cpms_core PUBLIC ws2_32)
endif()

if(MSVC)
    target_compile_options(cpms_core PRIVATE /W4)
else()
    target_compile_options(cpms_core PRIVATE -Wall -Wextra)
endif()

add_executable(cpms src/main.cpp)
target_link_libraries(cpms PRIVATE cpms_core)

add_executable(test_cpms tests/test_cpms.cpp)
target_link_libraries(test_cpms PRIVATE cpms_core)

enable_testing()
add_test(NAME CPMSAcceptanceAndUnitTests COMMAND test_cpms)

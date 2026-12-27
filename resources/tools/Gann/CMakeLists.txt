cmake_minimum_required(VERSION 3.20)
project(Gann LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(gann STATIC Gann.cpp GannGenetics.cpp GannPopulation.cpp)
add_library(flappy STATIC World.cpp FlappyTraining.cpp GannPrint.cpp)
target_link_libraries(flappy PUBLIC gann)

find_package(Threads REQUIRED)

add_executable(flappy_sim flappy_sim.cpp)
target_link_libraries(flappy_sim PRIVATE flappy Threads::Threads)

add_executable(flappy_validate flappy_validate.cpp)
target_link_libraries(flappy_validate PRIVATE flappy Threads::Threads)

find_package(SDL3 CONFIG QUIET)
if(SDL3_FOUND)
    add_executable(flappy_demo flappy_demo.cpp)
    target_link_libraries(flappy_demo PRIVATE flappy SDL3::SDL3)
endif()

find_package(Catch2 3 CONFIG QUIET)
if(Catch2_FOUND)
    enable_testing()
    foreach(test_name Gann GannGenetics GannPopulation flappy)
        add_executable(test_${test_name} test_${test_name}.cpp)
        target_link_libraries(test_${test_name} PRIVATE flappy Catch2::Catch2WithMain)
        add_test(NAME ${test_name} COMMAND test_${test_name})
    endforeach()
endif()

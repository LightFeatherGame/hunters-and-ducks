cmake_minimum_required(VERSION 3.16)

project(hunters_and_ducks VERSION 1.10.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -pedantic)
endif()

add_subdirectory(deps/lightfeather-engine)

add_executable(HuntersAndDucks WIN32
    include/game_config.h
    include/profiler.h
    include/hunters_and_ducks.h
    include/game_audio.h
    src/main.cpp
    src/profiler.cpp
    src/hunters_and_ducks.cpp
    src/game_config.cpp
    src/asset_loader.cpp
    src/game_audio.cpp
    src/game_simulation.cpp
    src/game_scene.cpp
    src/game_ui.cpp
)

target_include_directories(HuntersAndDucks PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(HuntersAndDucks PRIVATE lightfeather_engine)

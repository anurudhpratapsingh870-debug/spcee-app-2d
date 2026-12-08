cmake_minimum_required(VERSION 3.22.1)
project(forgebox_engine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(forgebox_engine SHARED
    engine/Materials.cpp
    engine/PhysicsWorld.cpp
    renderer/WorkshopRenderer.cpp
    jni/ForgeboxJniBridge.cpp
)

target_include_directories(forgebox_engine PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_options(forgebox_engine PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -Werror
    -O3
    -ffast-math
)

find_library(log-lib log)
find_library(android-lib android)
find_library(egl-lib EGL)
find_library(gles3-lib GLESv3)

target_link_libraries(forgebox_engine
    ${log-lib}
    ${android-lib}
    ${egl-lib}
    ${gles3-lib}
)

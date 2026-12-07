cmake_minimum_required(VERSION 3.22.1)
project(orbital_native LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(orbital_native SHARED
    engine/Orbit.cpp
    engine/Atmosphere.cpp
    engine/Parts.cpp
    engine/PhysicsEngine.cpp
    engine/Missions.cpp
    renderer/GlRenderer.cpp
    renderer/VulkanBackend.cpp
    jni/OrbitalJniBridge.cpp
)

target_include_directories(orbital_native PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

find_library(log-lib log)
find_library(android-lib android)
find_library(egl-lib EGL)
find_library(gles3-lib GLESv3)
find_library(vulkan-lib vulkan)

if(vulkan-lib)
    target_compile_definitions(orbital_native PRIVATE ORBITAL_HAS_VULKAN=1)
    target_link_libraries(orbital_native ${vulkan-lib})
endif()

target_link_libraries(orbital_native
    ${android-lib}
    ${egl-lib}
    ${gles3-lib}
    ${log-lib}
)

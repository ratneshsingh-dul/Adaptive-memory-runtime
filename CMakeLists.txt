cmake_minimum_required(VERSION 3.20)

project(AdaptiveMemoryRuntime
    VERSION 0.1.0
    DESCRIPTION "A measured, adaptive C++ memory allocator"
    LANGUAGES CXX
)

# Make a normal first build useful for performance work; select Debug explicitly
# when debugging (for example, -DCMAKE_BUILD_TYPE=Debug).
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

add_library(amr STATIC
    src/os_memory.cpp
    src/bump_arena.cpp
    src/size_class_pool.cpp
    src/free_list_allocator.cpp
    src/lifetime_model.cpp
    src/adaptive_runtime.cpp
)
target_include_directories(amr PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(amr PUBLIC cxx_std_20)

add_executable(amr_demo src/main.cpp)
target_link_libraries(amr_demo PRIVATE amr)

option(AMR_BUILD_BASELINE "Build the dependency-free system allocator baseline" ON)
if(AMR_BUILD_BASELINE)
    add_executable(amr_baseline benchmarks/baseline.cpp)
    target_link_libraries(amr_baseline PRIVATE amr)
endif()

if(MSVC)
    target_compile_options(amr PRIVATE /W4 /permissive-)
    target_compile_options(amr_demo PRIVATE /W4 /permissive-)
    if(AMR_BUILD_BASELINE)
        target_compile_options(amr_baseline PRIVATE /W4 /permissive-)
    endif()
else()
    target_compile_options(amr PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(amr_demo PRIVATE -Wall -Wextra -Wpedantic)
    if(AMR_BUILD_BASELINE)
        target_compile_options(amr_baseline PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()

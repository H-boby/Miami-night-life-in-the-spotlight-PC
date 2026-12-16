cmake_minimum_required(VERSION 3.16)
project(MiamiNightsPC VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Core gameplay library (platform-independent, testable without display)
add_library(miami_core STATIC
    src/game/GameData.cpp
    src/game/GameState.cpp
    src/engine/SaveSystem.cpp
)
target_include_directories(miami_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

# Unit & integration tests
enable_testing()
add_executable(miami_tests tests/test_engine.cpp)
target_link_libraries(miami_tests PRIVATE miami_core)
add_test(NAME MiamiCoreTests COMMAND miami_tests WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

# Native PC SDL2 executable
find_package(SDL2 CONFIG QUIET)
if(NOT SDL2_FOUND)
    find_package(SDL2 QUIET)
endif()

if(SDL2_FOUND)
    add_executable(MiamiNightsPC
        src/main.cpp
        src/engine/PlatformSDL.cpp
        src/engine/AudioSystem.cpp
    )
    set_target_properties(MiamiNightsPC PROPERTIES OUTPUT_NAME "MiamiNights")
    target_link_libraries(MiamiNightsPC PRIVATE miami_core)
    if(TARGET SDL2::SDL2)
        target_link_libraries(MiamiNightsPC PRIVATE SDL2::SDL2)
        if(WIN32 AND TARGET SDL2::SDL2main)
            target_link_libraries(MiamiNightsPC PRIVATE SDL2::SDL2main)
        endif()
    else()
        target_include_directories(MiamiNightsPC PRIVATE ${SDL2_INCLUDE_DIRS})
        target_link_libraries(MiamiNightsPC PRIVATE ${SDL2_LIBRARIES})
    endif()

    if(MSVC)
        target_compile_options(MiamiNightsPC PRIVATE /W4 /utf-8)
    else()
        target_compile_options(MiamiNightsPC PRIVATE -Wall -Wextra)
    endif()

    # Copy assets next to executable
    add_custom_command(TARGET MiamiNightsPC POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:MiamiNightsPC>/assets
    )
    if(WIN32 AND TARGET SDL2::SDL2)
        add_custom_command(TARGET MiamiNightsPC POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:SDL2::SDL2>
                $<TARGET_FILE_DIR:MiamiNightsPC>
        )
    endif()
else()
    message(WARNING "SDL2 development headers not found; building miami_core and miami_tests only.")
endif()

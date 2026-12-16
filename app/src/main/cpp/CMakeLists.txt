cmake_minimum_required(VERSION 3.22.1)
project(FreeFireNative LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(ANDROID)
    add_library(freefire_native SHARED
        native-lib.cpp
        ../../../../engine/src/GameEngine.cpp
        ../../../../engine/src/ObjLoader.cpp
        ../../../../engine/src/GameRules.cpp
        ../../../../engine/src/stb_image_impl.cpp
    )
    target_include_directories(freefire_native PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}/../../../../engine/include
        ${CMAKE_CURRENT_LIST_DIR}/../../../../third_party
    )
    target_compile_options(freefire_native PRIVATE -Wall -Wextra -Wno-unused-parameter)
    find_library(android-lib android)
    find_library(log-lib log)
    find_library(gles-lib GLESv3)
    target_link_libraries(freefire_native ${android-lib} ${log-lib} ${gles-lib})
else()
    include(CTest)
    add_library(game_rules STATIC
        ../../../../engine/src/GameRules.cpp
    )
    target_include_directories(game_rules PUBLIC
        ${CMAKE_CURRENT_LIST_DIR}/../../../../engine/include
    )
    add_executable(game_rules_tests
        ../../../../engine/tests/GameRulesTests.cpp
    )
    target_link_libraries(game_rules_tests PRIVATE game_rules)
    add_test(NAME game_rules_tests COMMAND game_rules_tests)
endif()

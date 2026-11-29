cmake_minimum_required(VERSION 3.26)
project(QueueDesk LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
    add_compile_options(-Wall -Wextra)
endif()

add_library(queuedesk_core STATIC
    src/CallForecast.cpp
    src/DeskState.cpp
    src/FindById.cpp
    src/Input.cpp
    src/LinkedQueue.cpp
    src/Messages.cpp
    src/Operations.cpp
    src/Stack.cpp
    src/TypeStats.cpp
    src/Validation.cpp
    src/Visitor.cpp
    src/WaitTime.cpp
)
target_include_directories(queuedesk_core PUBLIC src)

add_executable(queuedesk src/main.cpp)
target_link_libraries(queuedesk PRIVATE queuedesk_core)

option(QUEUEDESK_BUILD_WEB "Build the local HTTP API server (server/)" OFF)
if(QUEUEDESK_BUILD_WEB)
    add_subdirectory(server)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(visitor_test tests/visitor_test.cpp)
    target_link_libraries(visitor_test PRIVATE queuedesk_core)
    add_test(NAME visitor_output COMMAND visitor_test)
    set_tests_properties(visitor_output PROPERTIES LABELS core)

    add_executable(test_core tests/test_core.cpp)
    target_link_libraries(test_core PRIVATE queuedesk_core)
    add_test(NAME core_tests COMMAND test_core)
    set_tests_properties(core_tests PROPERTIES LABELS core)

    add_executable(test_extras tests/test_extras.cpp)
    target_link_libraries(test_extras PRIVATE queuedesk_core)
    add_test(NAME extras_tests COMMAND test_extras)
    set_tests_properties(extras_tests PROPERTIES LABELS extras)
endif()

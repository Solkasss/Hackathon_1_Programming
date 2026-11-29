# Local HTTP API over queuedesk_core. Enabled with -DQUEUEDESK_BUILD_WEB=ON.
# cpp-httplib v0.18.3 (MIT) is vendored as a single header in third_party/.

find_package(Threads REQUIRED)

add_executable(queuedesk_web
    main.cpp
    DeskApi.cpp
    Json.cpp
    Sessions.cpp
)
target_include_directories(queuedesk_web PRIVATE . third_party)
target_link_libraries(queuedesk_web PRIVATE queuedesk_core Threads::Threads)
target_compile_definitions(queuedesk_web PRIVATE
    QUEUEDESK_FRONTEND_DIR="${PROJECT_SOURCE_DIR}/frontend")
if(WIN32)
    target_link_libraries(queuedesk_web PRIVATE ws2_32)
endif()

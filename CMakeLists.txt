cmake_minimum_required(VERSION 3.20)
project(isro_server_reconstruction_v2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (MSVC)
    add_compile_options(/W4 /permissive-)
endif()

add_library(isro_common
    src/common/types.cpp
    src/common/logger.cpp
    src/common/config.cpp
    src/common/blowfish.cpp
    src/common/md5.cpp
)

add_library(isro_db
    src/db/sqlserver.cpp
)
target_link_libraries(isro_db PUBLIC isro_common odbc32)
target_include_directories(isro_db PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_library(isro_character
    src/character/character_list.cpp
)
target_link_libraries(isro_character PUBLIC isro_common)
target_include_directories(isro_character PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_include_directories(isro_common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_library(isro_protocol
    src/protocol/packet.cpp
    src/protocol/massive_message.cpp
)
target_link_libraries(isro_protocol PUBLIC isro_common)
target_include_directories(isro_protocol PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_library(isro_security
    src/security/security.cpp
)
target_link_libraries(isro_security PUBLIC isro_protocol isro_common)
target_include_directories(isro_security PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_library(isro_network
    src/network/tcp_listener.cpp
    src/network/session.cpp
)
target_link_libraries(isro_network PUBLIC isro_protocol isro_security)
target_include_directories(isro_network PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_library(isro_server_core
    src/server/service_base.cpp
    src/gateway/gateway_protocol.cpp
    src/gateway/gateway_server.cpp
    src/agent/agent_server.cpp
    src/agent/agent_protocol.cpp
    src/agent/session_store2.cpp
    src/db/log_store.cpp
    src/download/download_manager.cpp
    src/game/game_server.cpp
)
target_link_libraries(isro_server_core PUBLIC isro_network isro_db)
target_include_directories(isro_server_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_executable(isro_server src/main.cpp)
target_link_libraries(isro_server PRIVATE isro_server_core)

enable_testing()
add_subdirectory(tests)
add_executable(isro_client_loader tools/client_loader/main.cpp)
target_compile_features(isro_client_loader PRIVATE cxx_std_17)

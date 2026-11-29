# Test configuration for isro_server_reconstruction_v2
# Tests verify packet framing and serialization logic
# against evidence gathered from client binary analysis

add_executable(test_packet_framing
    ../src/protocol/packet.cpp
    ../src/common/types.cpp
    ../src/common/logger.cpp
    test_packet_framing.cpp
)
target_link_libraries(test_packet_framing PRIVATE isro_common)
target_include_directories(test_packet_framing PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)

add_executable(test_packet_serialization
    ../src/protocol/packet.cpp
    ../src/common/types.cpp
    ../src/common/logger.cpp
    test_packet_serialization.cpp
)
target_link_libraries(test_packet_serialization PRIVATE isro_common)
target_include_directories(test_packet_serialization PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)

add_test(test_packet_framing test_packet_framing)
add_test(test_packet_serialization test_packet_serialization)

add_executable(test_massive_message
    ../src/protocol/packet.cpp
    ../src/protocol/massive_message.cpp
    ../src/common/types.cpp
    ../src/common/logger.cpp
    test_massive_message.cpp
)
target_link_libraries(test_massive_message PRIVATE isro_common)
target_include_directories(test_massive_message PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
add_test(test_massive_message test_massive_message)

add_executable(test_session_store
    ../src/agent/session_store2.cpp
    test_session_store.cpp
)
target_link_libraries(test_session_store PRIVATE isro_db isro_common)
target_include_directories(test_session_store PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
add_test(test_session_store test_session_store)

add_executable(test_log_store
    ../src/db/log_store.cpp
    test_log_store.cpp
)
target_link_libraries(test_log_store PRIVATE isro_db isro_common)
target_include_directories(test_log_store PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
add_test(test_log_store test_log_store)

add_executable(test_gateway_packets
    ../src/gateway/gateway_protocol.cpp
    ../src/protocol/packet.cpp
    test_gateway_packets.cpp
)
target_link_libraries(test_gateway_packets PRIVATE isro_common)
target_include_directories(test_gateway_packets PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
add_test(test_gateway_packets test_gateway_packets)

# Non-blocking send helper: partial sends, would-block, and errors.
add_executable(test_send_path test_send_path.cpp)
target_include_directories(test_send_path PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
add_test(test_send_path test_send_path)

add_executable(test_md5 test_md5.cpp)
target_link_libraries(test_md5 PRIVATE isro_common)
add_test(test_md5 test_md5)

# Agent wire layouts from the Build 692 client decompilation
add_executable(test_agent_packets
    ../src/agent/agent_protocol.cpp
    ../src/common/types.cpp
    ../src/common/logger.cpp
    test_agent_packets.cpp
)
target_link_libraries(test_agent_packets PRIVATE isro_common)
target_include_directories(test_agent_packets PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
add_test(test_agent_packets test_agent_packets)

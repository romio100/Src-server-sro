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
add_executable(test_session_store
    ../src/agent/session_store2.cpp
    ../src/common/types.cpp
    ../src/common/logger.cpp
    test_session_store.cpp
)
target_link_libraries(test_session_store PRIVATE isro_common)
target_include_directories(test_session_store PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
add_test(test_session_store test_session_store)

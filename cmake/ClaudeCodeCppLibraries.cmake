# The ClaudeCodeCpp libraries CowTerm uses, built from its source tree:
# TextLines, JsonFields and AgentHostProtocol. Its own top-level CMakeLists is not run,
# because it fetches its own eacp, and CowTerm's must be the only one.
include(${ClaudeCodeCpp_SOURCE_DIR}/cmake/StrictWarnings.cmake)

add_subdirectory(${ClaudeCodeCpp_SOURCE_DIR}/Lib/TextLines
        ${CMAKE_BINARY_DIR}/_deps/claudecodecpp-build/TextLines EXCLUDE_FROM_ALL)
add_subdirectory(${ClaudeCodeCpp_SOURCE_DIR}/Lib/AgentHostProtocol
        ${CMAKE_BINARY_DIR}/_deps/claudecodecpp-build/AgentHostProtocol EXCLUDE_FROM_ALL)
add_subdirectory(${ClaudeCodeCpp_SOURCE_DIR}/Lib/JsonFields
        ${CMAKE_BINARY_DIR}/_deps/claudecodecpp-build/JsonFields EXCLUDE_FROM_ALL)

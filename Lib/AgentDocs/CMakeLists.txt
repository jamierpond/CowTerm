# `ct docs`: docs/AgentDocs.md, embedded at build time, which both the headless
# ct and the app's ct mode print.
find_package(ResEmbed REQUIRED)

add_library(CowTermAgentDocs STATIC AgentDocs.cpp)

target_include_directories(CowTermAgentDocs PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)

res_embed_add(CowTermAgentDocs
        FILES ${PROJECT_SOURCE_DIR}/docs/AgentDocs.md
        NAMESPACE AgentDocs
        CATEGORY AgentDocs)

add_library(CowTerm::AgentDocs ALIAS CowTermAgentDocs)

set_default_target_setting(CowTermAgentDocs)

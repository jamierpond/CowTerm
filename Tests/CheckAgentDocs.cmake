# ctest, in script mode: `<ct> docs` exits 0, prints docs/AgentDocs.md exactly,
# and starts with the `## ct:` heading every pond tool's docs start with.
execute_process(
        COMMAND "${TESTED_EXECUTABLE}" docs
        OUTPUT_VARIABLE printedDocs
        RESULT_VARIABLE exitCode)

file(READ "${AGENT_DOCS_FILE}" expectedDocs)

# Windows prints \n as \r\n, and a checkout there may store the file that way.
string(REPLACE "\r\n" "\n" printedDocs "${printedDocs}")
string(REPLACE "\r\n" "\n" expectedDocs "${expectedDocs}")

if (NOT exitCode EQUAL 0)
    message(FATAL_ERROR "`ct docs` exited ${exitCode}")
endif ()

if (NOT printedDocs STREQUAL expectedDocs)
    message(FATAL_ERROR "`ct docs` printed:\n${printedDocs}\nnot ${AGENT_DOCS_FILE}:\n${expectedDocs}")
endif ()

if (NOT printedDocs MATCHES "^## ct: ")
    message(FATAL_ERROR "`ct docs` does not start with a `## ct: ` line")
endif ()

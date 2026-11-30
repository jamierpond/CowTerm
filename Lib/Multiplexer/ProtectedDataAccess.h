#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

// Whether the process may read files macOS keeps behind Full Disk Access.
// macOS charges a shell's commands to the app that started the daemon holding
// it, so the daemon answers for every pane.
namespace term
{
enum class ProtectedDataAccess
{
    granted,
    refused,

    // The file the check reads is missing, so nothing can be said.
    undetermined
};

// Never prompts. Every platform but macOS answers granted.
ProtectedDataAccess checkProtectedDataAccess();

// Opens the file for reading: refused when the system says no, undetermined
// when it does not exist.
ProtectedDataAccess checkReadAccessOfFile(const std::filesystem::path& file);

// "protected-data-access" asks the daemon; it answers with the same verb and
// formatProtectedDataAccess's word.
inline constexpr auto protectedDataAccessVerb = "protected-data-access";

// The first daemon protocol version that answers protectedDataAccessVerb.
inline constexpr auto protectedDataAccessProtocolVersion = 6;

std::string formatProtectedDataAccess(ProtectedDataAccess access);
std::optional<ProtectedDataAccess> parseProtectedDataAccess(std::string_view word);
} // namespace term

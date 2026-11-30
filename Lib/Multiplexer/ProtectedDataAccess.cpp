#include "ProtectedDataAccess.h"

#include <array>
#include <cerrno>
#include <cstdio>
#include <memory>

namespace term
{
namespace
{
struct AccessWord
{
    ProtectedDataAccess access;
    std::string_view word;
};

constexpr auto accessWords = std::array {
    AccessWord {ProtectedDataAccess::granted, "granted"},
    AccessWord {ProtectedDataAccess::refused, "refused"},
    AccessWord {ProtectedDataAccess::undetermined, "undetermined"},
};

struct FileCloser
{
    void operator()(std::FILE* file) const { std::fclose(file); }
};
} // namespace

ProtectedDataAccess checkReadAccessOfFile(const std::filesystem::path& file)
{
    errno = 0;
    const auto opened = std::unique_ptr<std::FILE, FileCloser> {std::fopen(file.string().c_str(), "rb")};

    if (opened != nullptr)
        return ProtectedDataAccess::granted;

    if (errno == ENOENT)
        return ProtectedDataAccess::undetermined;

    return ProtectedDataAccess::refused;
}

std::string formatProtectedDataAccess(ProtectedDataAccess access)
{
    for (const auto& [candidate, word]: accessWords)
    {
        if (candidate == access)
            return std::string {word};
    }

    return {};
}

std::optional<ProtectedDataAccess> parseProtectedDataAccess(std::string_view word)
{
    for (const auto& [access, candidate]: accessWords)
    {
        if (candidate == word)
            return access;
    }

    return std::nullopt;
}
} // namespace term

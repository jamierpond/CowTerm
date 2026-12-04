#include "StandardStreams.h"

#include <array>

namespace term::bridge
{
namespace
{
constexpr auto readChunkBytes = std::size_t {65536};
} // namespace

bool writeAllToStandardOutput(const std::string& bytes)
{
    auto written = std::size_t {0};

    while (written < bytes.size())
    {
        const auto result = writeStandardOutput(bytes.data() + written, bytes.size() - written);

        if (result <= 0)
            return false;

        written += static_cast<std::size_t>(result);
    }

    return true;
}

std::optional<std::string> readStandardInputToEnd(std::size_t mostBytesWanted)
{
    auto input = std::string {};
    auto buffer = std::array<char, readChunkBytes> {};

    while (input.size() <= mostBytesWanted)
    {
        const auto count = readStandardInput(buffer.data(), buffer.size());

        if (count < 0)
            return std::nullopt;

        if (count == 0)
            break;

        input.append(buffer.data(), static_cast<std::size_t>(count));
    }

    return input;
}
} // namespace term::bridge

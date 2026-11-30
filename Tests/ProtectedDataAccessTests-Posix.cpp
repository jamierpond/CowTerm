#include <Multiplexer/ProtectedDataAccess.h>

#include <NanoTest/NanoTest.h>

#include <filesystem>
#include <fstream>
#include <unistd.h>

using namespace nano;
using namespace term;

namespace fs = std::filesystem;

auto tRefusedFileIsRefused = test("ProtectedDataAccess/aFileTheSystemWillNotOpenIsRefused") = []
{
    constexpr auto rootUserId = 0u;

    if (geteuid() == rootUserId)
        return;

    const auto folder = fs::temp_directory_path() / "cowterm-protected-data-refused";
    fs::remove_all(folder);
    fs::create_directories(folder);
    const auto file = folder / "unreadable";
    std::ofstream {file} << "data";
    fs::permissions(file, fs::perms::none);

    check(checkReadAccessOfFile(file) == ProtectedDataAccess::refused);

    fs::permissions(file, fs::perms::owner_all);
};

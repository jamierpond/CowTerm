#include <Multiplexer/ProtectedDataAccess.h>

#include <NanoTest/NanoTest.h>

#include <filesystem>
#include <fstream>

using namespace nano;
using namespace term;

namespace fs = std::filesystem;

namespace
{
fs::path makeEmptyFolder(const std::string& name)
{
    const auto folder = fs::temp_directory_path() / name;
    fs::remove_all(folder);
    fs::create_directories(folder);
    return folder;
}
} // namespace

auto tReadableFileIsGranted = test("ProtectedDataAccess/aFileThisProcessCanReadIsGranted") = []
{
    const auto file = makeEmptyFolder("cowterm-protected-data-readable") / "readable";
    std::ofstream {file} << "data";

    check(checkReadAccessOfFile(file) == ProtectedDataAccess::granted);
};

auto tMissingFileIsUndetermined = test("ProtectedDataAccess/aMissingFileSaysNothingEitherWay") = []
{
    const auto file = makeEmptyFolder("cowterm-protected-data-missing") / "missing";

    check(checkReadAccessOfFile(file) == ProtectedDataAccess::undetermined);
};

auto tWordsReadBack = test("ProtectedDataAccess/eachAnswerReadsBackFromItsWord") = []
{
    for (const auto access: {ProtectedDataAccess::granted, ProtectedDataAccess::refused, ProtectedDataAccess::undetermined})
        check(parseProtectedDataAccess(formatProtectedDataAccess(access)) == access);
};

auto tUnknownWordIsNoAnswer = test("ProtectedDataAccess/aWordFromNoKnownAnswerIsNoAnswer") = []
{
    check(!parseProtectedDataAccess("maybe").has_value());
    check(!parseProtectedDataAccess("").has_value());
};

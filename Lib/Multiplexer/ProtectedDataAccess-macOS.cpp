#include "ProtectedDataAccess.h"

namespace term
{
// The system TCC database: present on every macOS since 10.14, and only Full
// Disk Access opens it. macOS 27 has no per-user one.
constexpr auto fileOnlyFullDiskAccessOpens = "/Library/Application Support/com.apple.TCC/TCC.db";

ProtectedDataAccess checkProtectedDataAccess()
{
    return checkReadAccessOfFile(fileOnlyFullDiskAccessOpens);
}
} // namespace term

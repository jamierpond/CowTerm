#include "ProcessTree.h"

#include <eacp/Core/Utils/WinInclude.h>

#include <tlhelp32.h>

#include <string>

namespace term
{
namespace
{
std::string convertToUtf8(const wchar_t* wide)
{
    const auto bytes = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);

    if (bytes <= 1)
        return {};

    auto text = std::string(static_cast<std::size_t>(bytes - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide, -1, text.data(), bytes, nullptr, nullptr);
    return text;
}
} // namespace

std::vector<ProcessTableEntry> readProcessTable()
{
    auto table = std::vector<ProcessTableEntry> {};
    auto* snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);

    if (snapshot == INVALID_HANDLE_VALUE)
        return table;

    auto entry = PROCESSENTRY32W {};
    entry.dwSize = sizeof entry;

    for (auto hasEntry = Process32FirstW(snapshot, &entry) != 0; hasEntry;
         hasEntry = Process32NextW(snapshot, &entry) != 0)
    {
        table.push_back({static_cast<long>(entry.th32ProcessID),
                         static_cast<long>(entry.th32ParentProcessID),
                         convertToUtf8(entry.szExeFile)});
    }

    CloseHandle(snapshot);
    return table;
}

std::string findExecutablePath(long processId)
{
    auto* process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(processId));

    if (process == nullptr)
        return {};

    auto path = std::wstring(MAX_PATH, L'\0');
    auto length = static_cast<DWORD>(path.size());
    const auto hasPath = QueryFullProcessImageNameW(process, 0, path.data(), &length) != 0;
    CloseHandle(process);

    if (!hasPath)
        return {};

    path.resize(length);
    return convertToUtf8(path.c_str());
}
} // namespace term

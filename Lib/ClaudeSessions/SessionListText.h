#pragma once

#include "SessionList.h"

#include <cstdint>
#include <string>

// The words of a session list row, the same on the Mac and the phone.
namespace term::claude
{
struct SessionRowText
{
    // "▲ waiting on you"
    std::string status;
    std::string title;

    // "big-cow · ~/projects/CowTerm"
    std::string place;

    // "2 min ago"; empty when the host gave no time.
    std::string age;

    // "▣ in a pane" for a session running in one of CowTerm's panes, else empty.
    std::string paneMark;
};

SessionRowText describeSessionRow(const ListedSession& session, std::int64_t nowMilliseconds);

// "~/projects/CowTerm" for a folder under /Users/<name> or /home/<name>.
std::string shortenHomeFolder(const std::string& folder);
} // namespace term::claude

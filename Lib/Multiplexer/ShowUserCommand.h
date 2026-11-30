#pragma once

#include "DefaultAskingPane.h"

#include <string>
#include <vector>

// `ct show-user <file.html> [--title <text>] [--pane <id>]`: shows a page the
// agent in a pane wrote in a CowTerm window on the machine showing that pane,
// and prints what the page's script passed to cowterm.respond.
namespace term::cli
{
// Returns ct's exit code: 0 the page answered (its JSON printed on stdout),
// 1 the window was closed without an answer, 2 a usage error or a page that
// cannot be read or is too large, 4 CowTerm could not be reached.
// --pane overrides defaultPane.
int runShowUserCommand(const std::vector<std::string>& args, const DefaultAskingPane& defaultPane);
} // namespace term::cli

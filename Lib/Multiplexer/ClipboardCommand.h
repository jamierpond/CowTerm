#pragma once

#include <string>
#include <vector>

// `ct copy` and `ct paste`: pbcopy and pbpaste for the clipboard of the
// machine showing CowTerm's window, from a local pane or a remote one.
namespace term::cli
{
// Reads stdin to its end and puts it on that clipboard byte for byte.
// Returns ct's exit code: 0 copied, 1 the clipboard refused it or stdin could
// not be read, 2 arguments given or input over the size limit, 4 CowTerm
// could not be reached.
int runCopyCommand(const std::vector<std::string>& args);

// Writes that clipboard's text to stdout byte for byte; nothing when it holds
// no text. Returns 0 written, 1 the text is over the size limit or stdout
// stopped taking it, 2 arguments given, 4 CowTerm could not be reached.
int runPasteCommand(const std::vector<std::string>& args);
} // namespace term::cli

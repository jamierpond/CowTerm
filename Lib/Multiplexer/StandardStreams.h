#pragma once

#include <cstddef>
#include <optional>
#include <string>

// ct's raw stdin and stdout, unbuffered and binary: ct bridge's byte pipe to
// ssh, and the bytes ct copy reads and ct paste writes.
namespace term::bridge
{
// Binary mode on Windows (no CRLF translation); a vanished reader is an
// error from write rather than a SIGPIPE on POSIX.
void prepareStandardStreams();

// Bytes read, 0 at end of input, negative on error. Blocks.
long readStandardInput(char* buffer, std::size_t size);

// Bytes written, negative on error.
long writeStandardOutput(const char* bytes, std::size_t size);

// False when stdout stopped taking bytes before all of them were written.
bool writeAllToStandardOutput(const std::string& bytes);

// Everything on stdin up to its end, or nothing on a read error. Stops as soon
// as more than mostBytesWanted bytes have arrived, so a caller can tell input
// that is too large without holding all of it.
std::optional<std::string> readStandardInputToEnd(std::size_t mostBytesWanted);
} // namespace term::bridge

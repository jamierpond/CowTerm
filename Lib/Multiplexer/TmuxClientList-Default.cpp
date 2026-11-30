#include "TmuxClientList.h"

namespace term
{
std::optional<std::vector<TmuxClientActivity>> listClientsOfTmuxSession(const std::string&, const std::string&)
{
    return std::nullopt;
}
} // namespace term

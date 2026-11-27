#pragma once

#include "OverviewLayout.h"

#include <optional>
#include <string>
#include <string_view>

// Sessions on three machines, two of them waiting and one machine down, for
// the overview launched with --overview before the daemons feed it.
namespace cowterm::mobile
{
// Invented name failures for screenshots (--sample-name-failure=): every
// machine's name failing under each network state the phone can read, or
// only some machines' names failing, with and without saved addresses.
enum class SampleNameFailure
{
    None,
    EveryNameWithNoNetwork,
    EveryNameWithTailscaleOff,
    EveryNameWithTailscaleOn,
    SomeNamesWithTailscaleOn,
    SomeNamesWithTailscaleOff,
    EveryNameAndSavedAddressWithTailscaleOn,
    SomeNamesWithSavedAddresses
};

std::optional<SampleNameFailure> parseSampleNameFailure(std::string_view name);

OverviewInputs makeSampleOverviewInputs(SampleNameFailure nameFailure);

// The pane screen's note for the sample pane's host under that failure.
std::string describeSampleNameFailureOnPane(SampleNameFailure nameFailure);
} // namespace cowterm::mobile

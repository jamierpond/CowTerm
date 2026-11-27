#include "OverviewSamples.h"

#include "Multiplexer/RemoteLocation.h"

#include <algorithm>
#include <chrono>
#include <span>

namespace cowterm::mobile
{
using term::overview::OverviewRow;

namespace
{
constexpr auto oneMinute = std::int64_t {60'000};
constexpr auto laptop = "jamiepond@tamby";
constexpr auto rack = "jamiepond@macprorack";
constexpr auto desk = "jamiepond@big-cow";
constexpr auto sampleHostCount = 3;
constexpr auto nameFailureReason = "unreachable (ssh: Could not resolve hostname jamies-mac-mini.tail8acf23.ts.net: "
                                   "nodename nor servname provided, or not known)";
constexpr auto nameNotFound = term::BridgeFailureKind::NameNotFound;
constexpr auto savedAddressFailedToo = term::BridgeFailureKind::NameNotFoundAndSavedAddressFailed;

// Few enough that the machines' rows above them are on screen without scrolling.
constexpr auto sessionsShownBesideNameFailures = std::size_t {3};

struct SampleNameFailureEntry
{
    SampleNameFailure failure;
    std::string_view name;
    term::phone::PhoneNetworkFacts facts;
    bool isEveryNameFailing;
    term::BridgeFailureKind failedHostKind;

    // tamby answers, reached by its saved address.
    bool isLaptopReachedBySavedAddress;
};

constexpr SampleNameFailureEntry sampleNameFailures[] = {
    {SampleNameFailure::None, "none", {true, true}, false, nameNotFound, false},
    {SampleNameFailure::EveryNameWithNoNetwork, "every-name-no-network", {false, false}, true, nameNotFound, false},
    {SampleNameFailure::EveryNameWithTailscaleOff, "every-name-tailscale-off", {true, false}, true, nameNotFound, false},
    {SampleNameFailure::EveryNameWithTailscaleOn, "every-name-tailscale-on", {true, true}, true, nameNotFound, false},
    {SampleNameFailure::SomeNamesWithTailscaleOn, "some-names-tailscale-on", {true, true}, false, nameNotFound, false},
    {SampleNameFailure::SomeNamesWithTailscaleOff, "some-names-tailscale-off", {true, false}, false, nameNotFound, false},
    {SampleNameFailure::EveryNameAndSavedAddressWithTailscaleOn,
     "every-name-and-saved-address-tailscale-on",
     {true, true},
     true,
     savedAddressFailedToo,
     false},
    {SampleNameFailure::SomeNamesWithSavedAddresses,
     "some-names-saved-addresses",
     {true, true},
     false,
     savedAddressFailedToo,
     true},
};

const SampleNameFailureEntry& findSampleNameFailure(SampleNameFailure failure)
{
    return *std::ranges::find(sampleNameFailures, failure, &SampleNameFailureEntry::failure);
}

OverviewInputs makeEveryNameFailingInputs(term::BridgeFailureKind kind)
{
    auto inputs = OverviewInputs {};

    for (const auto* host: {laptop, rack, desk})
        inputs.unreachableHosts.push_back({host, nameFailureReason, kind});

    inputs.hostCount = static_cast<int>(inputs.unreachableHosts.size());
    return inputs;
}

struct SampleSession
{
    const char* host;
    const char* name;
    bool isClaude;
    bool isWaiting;
    const char* stateLine;
    int minutesSinceTyping;
};

constexpr SampleSession sampleSessions[] = {
    {desk, "CowTerm", true, true, "waiting: Run the full test suite now?", 2},
    {laptop, "tamber-web", true, true, "waiting: Push jp/shader-refactor to origin?", 9},
    {desk, "Grazer", true, false, "working, 4 min", 1},
    {rack, "miro", false, false, "finished 12 min ago", 12},
    {desk, "eacp", true, false, "finished 20 min ago", 20},
    {laptop, "basic-cpp-server", false, false, "idle", 35},
    {desk, "dotfiles", false, false, "idle", 48},
    {rack, "Rudder", true, false, "finished 1 h ago", 61},
    {desk, "DiffView", false, false, "idle", 75},
    {laptop, "iac", false, false, "idle", 90},
    {desk, "codehealth", true, false, "finished 2 h ago", 130},
    {rack, "emberstore", false, false, "idle", 180},
    {desk, "ScreenCap", false, false, "idle", 240},
    {laptop, "text-buffer", false, false, "idle", 300},
};

std::int64_t getMillisecondsSinceEpochNow()
{
    const auto sinceEpoch = std::chrono::system_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::milliseconds>(sinceEpoch).count();
}

OverviewRow makeRow(const SampleSession& sample, std::int64_t now)
{
    auto row = OverviewRow {};
    row.host = sample.host;
    row.sessionName = sample.name;
    row.paneIds = {std::string {sample.name} + "-1"};
    row.isClaude = sample.isClaude;
    row.isWaiting = sample.isWaiting;
    row.stateLine = sample.stateLine;
    row.lastUsedMilliseconds = now - sample.minutesSinceTyping * oneMinute;
    return row;
}
} // namespace

std::optional<SampleNameFailure> parseSampleNameFailure(std::string_view name)
{
    const auto* found = std::ranges::find(sampleNameFailures, name, &SampleNameFailureEntry::name);

    if (found == std::end(sampleNameFailures))
        return std::nullopt;

    return found->failure;
}

OverviewInputs makeSampleOverviewInputs(SampleNameFailure nameFailure)
{
    const auto& entry = findSampleNameFailure(nameFailure);

    if (entry.isEveryNameFailing)
    {
        auto inputs = makeEveryNameFailingInputs(entry.failedHostKind);
        inputs.nowMilliseconds = getMillisecondsSinceEpochNow();
        inputs.networkFacts = entry.facts;
        return inputs;
    }

    auto inputs = OverviewInputs {};
    inputs.nowMilliseconds = getMillisecondsSinceEpochNow();
    inputs.hostCount = sampleHostCount + 1;
    inputs.networkFacts = entry.facts;
    inputs.unreachableHosts = {{"jamie@thinkpad", "ssh: connect timed out after 5 s", term::BridgeFailureKind::Other}};

    auto sessionCount = std::size(sampleSessions);

    if (nameFailure != SampleNameFailure::None)
    {
        ++inputs.hostCount;
        inputs.unreachableHosts.push_back({"jamiepond@studio", nameFailureReason, entry.failedHostKind});
        sessionCount = sessionsShownBesideNameFailures;
    }

    if (entry.isLaptopReachedBySavedAddress)
        inputs.hostsReachedBySavedAddress = {laptop};

    for (const auto& sample: std::span {sampleSessions}.first(sessionCount))
        inputs.sessions.push_back(makeRow(sample, inputs.nowMilliseconds));

    return inputs;
}

std::string describeSampleNameFailureOnPane(SampleNameFailure nameFailure)
{
    if (nameFailure == SampleNameFailure::None)
        return {};

    const auto& entry = findSampleNameFailure(nameFailure);
    auto situation = term::phone::NameFailureSituation {};
    situation.facts = entry.facts;
    situation.isEveryHostFailingByName = entry.isEveryNameFailing;
    situation.hasSavedAddressFailedToo = entry.failedHostKind == savedAddressFailedToo;
    return term::phone::describeShownHostNameFailing(
        term::remote::getHostLabel(laptop), entry.failedHostKind, situation);
}
} // namespace cowterm::mobile

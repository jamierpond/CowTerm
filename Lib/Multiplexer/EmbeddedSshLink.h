#pragma once

#include "BridgeLink.h"
#include "RemoteLocation.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace term
{
struct EmbeddedSshConnection;

inline constexpr int defaultSshPort = 22;

// Where to ssh: "user@host", "user@host:port", or "user@host=address[:port]"
// for a machine known by one name and reached at another address
// ("jamiepond@tamby=jamies-mac-mini.tail8acf23.ts.net"). Any of these may end
// in "|savedAddress", the machine's Tailscale IP address that pairing saved
// ("jamiepond@tamby=jamies-mac-mini.tail8acf23.ts.net|100.101.7.9").
struct SshDestination
{
    std::string user;

    // The machine's name, which sessions, host colours and frecency key on.
    std::string host;
    int port = defaultSshPort;

    // What to dial and check the host key against; empty dials the name.
    std::string address;

    // Dialled, on the same port, only when the name or address above does not
    // resolve; the host key is still checked under that name or address.
    // Empty: no second try.
    std::string savedAddress;
};

// Empty when text has no user, no host, or a port that is not a number.
std::optional<SshDestination> parseSshDestination(const std::string& text);

// The address when there is one, else the name.
const std::string& getAddressToDial(const SshDestination& destination);

// The name the host key is looked up under in known_hosts: always the address
// to dial, never the saved address, so a second try accepts only the key
// already trusted for the machine.
const std::string& getKnownHostsName(const SshDestination& destination);

// What the link authenticates and checks the host with. The app reads these
// at its edge; the link never looks at the environment or the home folder.
struct SshCredentials
{
    // An ssh agent's socket (SSH_AUTH_SOCK); empty skips the agent.
    std::string agentSocketPath;

    // A private key file, tried after the agent; empty skips it.
    std::string privateKeyPath;

    // The OpenSSH known_hosts file the host's key must be listed in.
    std::string knownHostsPath;

    // The private key's public half ("<key>.pub"). libssh2 on mbedTLS can
    // derive it only from an RSA key, so an ECDSA key file needs it; empty
    // lets libssh2 derive it.
    std::string publicKeyPath;
};

// A remote session daemon reached by running `ct bridge` on an ssh exec
// channel opened inside this process (libssh2), for platforms that cannot
// start the system ssh. Its own thread does all the ssh work and hands the
// channel's bytes to the main thread.
class EmbeddedSshLink final : public BridgeLink
{
public:
    // remoteCommand runs `ct bridge` there; a test instance passes its own.
    EmbeddedSshLink(const SshDestination& destination,
                    const SshCredentials& credentials,
                    const std::string& remoteCommand = remote::bridgeCommand);
    ~EmbeddedSshLink() override;

private:
    void writeBytes(const std::string& bytes) override;
    void stopTransport() override;
    void handleEnd(int exitCode, const std::string& errorOutput, BridgeFailureKind kind);

    std::shared_ptr<EmbeddedSshConnection> connection;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
};
// Any command on an ssh exec channel opened inside this process, its output
// handed to the main thread as it arrives: what the phone runs
// claude-agent-host --stdio through. Main-thread object.
class EmbeddedSshCommand
{
public:
    EmbeddedSshCommand(const SshDestination& destination,
                       const SshCredentials& credentials,
                       const std::string& remoteCommand);
    ~EmbeddedSshCommand();

    EmbeddedSshCommand(const EmbeddedSshCommand&) = delete;
    EmbeddedSshCommand& operator=(const EmbeddedSshCommand&) = delete;

    // onOutput and onEnded are taken as they are when start is called.
    void start();
    void write(const std::string& bytes);

    std::function<void(const std::string& bytes)> onOutput = [](const std::string&) {};

    // The command's exit code, or sshFailedExitCode with ssh's words for why
    // no channel opened.
    std::function<void(int exitCode, const std::string& errorOutput)> onEnded = [](int, const std::string&) {};

private:
    SshDestination destination;
    SshCredentials credentials;
    std::string remoteCommand;
    std::shared_ptr<EmbeddedSshConnection> connection;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
};
} // namespace term

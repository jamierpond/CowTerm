#!/usr/bin/env python3
"""Checks which pane ct names from inside tmux, on a separate daemon instance
(COWTERM_INSTANCE=asking-pane-check) and a private tmux server, never yours.

Opens two panes in that daemon: one attached to the tmux session "asked", one
plain shell. Then runs `ct pane-state` (which names its pane the same way
`ct notify-user` and `ct show-user` do) with the environment a claude in tmux
has, a stale $COWTERM_PANE included, and reads back which pane the daemon
marked:
  - inside "asked": the pane showing it, not the stale one;
  - inside "lonely", which no pane shows: no pane (exit 2);
  - inside "asked" with --pane: the pane given;
  - outside tmux: $COWTERM_PANE.
No window opens. Quits the daemon and the tmux server at the end.

usage: scripts/check-asking-pane-in-tmux.py <ct or CowTerm executable>
Exit 0 when every case named the pane it should.
"""
import importlib.util
import os
import select
import subprocess
import sys
import time

INSTANCE = "asking-pane-check"
TMUX_SOCKET_NAME = f"asking-pane-check-{os.getpid()}"
SHOWN_SESSION = "asked"
UNSHOWN_SESSION = "lonely"
STALE_PANE = "1553c48abdddd476"
TMUX_PANE_ID = "tmuxpane"
PLAIN_PANE_ID = "plainpane"
SESSION_SECONDS = "600"
TIMEOUT_SECONDS = 20
POLL_SECONDS = 0.2
READ_BYTES = 65536
PANE_COLUMN = 0
STATE_COLUMN = 3
EXIT_OK = 0
EXIT_USAGE = 2

sys.dont_write_bytecode = True
probe_path = os.path.join(os.path.dirname(__file__), "probe-bridge.py")
probe_spec = importlib.util.spec_from_file_location("probe_bridge", probe_path)
probe_bridge = importlib.util.module_from_spec(probe_spec)
probe_spec.loader.exec_module(probe_bridge)


def run_tmux(*arguments):
    return subprocess.run(["tmux", "-L", TMUX_SOCKET_NAME, *arguments],
                          capture_output=True, text=True, check=True).stdout.strip()


class DaemonBridge:
    def __init__(self, ct):
        environment = dict(os.environ, COWTERM_INSTANCE=INSTANCE)
        self.process = subprocess.Popen([ct, "bridge"], stdin=subprocess.PIPE,
                                        stdout=subprocess.PIPE, env=environment)
        self.decoder = probe_bridge.Decoder()
        self.wait_for(b"bridge-hello")

    def send(self, message):
        self.process.stdin.write(probe_bridge.frame(message))
        self.process.stdin.flush()

    def wait_for(self, verb):
        deadline = time.time() + TIMEOUT_SECONDS
        while time.time() < deadline:
            if not select.select([self.process.stdout], [], [], POLL_SECONDS)[0]:
                continue
            for message in self.decoder.append(os.read(self.process.stdout.fileno(), READ_BYTES)):
                message_verb, _, payload = message.partition(b"\n")
                if message_verb.startswith(verb):
                    return payload
        raise RuntimeError(f"the daemon sent no {verb.decode()}")

    def read_pane_states(self):
        self.send("activity")
        states = {}
        for line in self.wait_for(b"activity").decode().splitlines():
            columns = line.split("\t")
            states[columns[PANE_COLUMN]] = columns[STATE_COLUMN] if len(columns) > STATE_COLUMN else ""
        return states

    def close(self):
        for pane in (TMUX_PANE_ID, PLAIN_PANE_ID):
            self.send(f"kill {pane}")
        self.send("quit-server")
        self.process.stdin.close()
        self.process.wait(timeout=TIMEOUT_SECONDS)


def wait_until_attached():
    deadline = time.time() + TIMEOUT_SECONDS
    while time.time() < deadline:
        if run_tmux("list-clients", "-t", SHOWN_SESSION):
            return
        time.sleep(POLL_SECONDS)
    raise RuntimeError("the pane never attached to the tmux session")


def make_environment_inside(session):
    socket = run_tmux("display-message", "-p", "-t", session, "#{socket_path}")
    server = run_tmux("display-message", "-p", "-t", session, "#{pid}")
    pane = run_tmux("display-message", "-p", "-t", session, "#{pane_id}")
    return dict(os.environ, COWTERM_INSTANCE=INSTANCE, COWTERM_PANE=STALE_PANE,
                TMUX=f"{socket},{server},0", TMUX_PANE=pane)


def make_environment_outside(pane):
    environment = dict(os.environ, COWTERM_INSTANCE=INSTANCE, COWTERM_PANE=pane)
    environment.pop("TMUX", None)
    environment.pop("TMUX_PANE", None)
    return environment


def report_pane_state(ct, environment, state, *arguments):
    return subprocess.run([ct, "pane-state", state, *arguments], env=environment).returncode


class Checks:
    def __init__(self):
        self.failures = 0

    def expect(self, actual, expected, description):
        if actual == expected:
            print(f"ok: {description}")
        else:
            print(f"FAILED: {description} (expected {expected!r}, got {actual!r})")
            self.failures += 1


def run_cases(ct, bridge, checks):
    inside_shown = make_environment_inside(SHOWN_SESSION)
    inside_unshown = make_environment_inside(UNSHOWN_SESSION)

    checks.expect(report_pane_state(ct, inside_shown, "waiting"), EXIT_OK, "inside tmux, ct reached the daemon")
    states = bridge.read_pane_states()
    checks.expect(states.get(TMUX_PANE_ID), "waiting", "inside tmux, the pane showing the session is named")
    checks.expect(STALE_PANE in states, False, "the stale $COWTERM_PANE is not named")

    checks.expect(report_pane_state(ct, inside_unshown, "waiting"), EXIT_USAGE,
                  "inside a tmux session no pane shows, there is no pane")

    report_pane_state(ct, inside_shown, "working", "--pane", PLAIN_PANE_ID)
    checks.expect(bridge.read_pane_states().get(PLAIN_PANE_ID), "working", "inside tmux, --pane wins")

    report_pane_state(ct, make_environment_outside(PLAIN_PANE_ID), "finished")
    checks.expect(bridge.read_pane_states().get(PLAIN_PANE_ID), "finished", "outside tmux, $COWTERM_PANE is named")


def main():
    if len(sys.argv) != 2:
        print(__doc__, file=sys.stderr)
        return EXIT_USAGE

    ct = os.path.abspath(sys.argv[1])
    run_tmux("new-session", "-d", "-s", SHOWN_SESSION, "sleep", SESSION_SECONDS)
    run_tmux("new-session", "-d", "-s", UNSHOWN_SESSION, "sleep", SESSION_SECONDS)
    checks = Checks()

    try:
        bridge = DaemonBridge(ct)
    except RuntimeError:
        subprocess.run(["tmux", "-L", TMUX_SOCKET_NAME, "kill-server"], capture_output=True)
        raise

    try:
        attach = f"tmux -L {TMUX_SOCKET_NAME} attach -t {SHOWN_SESSION}"
        bridge.send(f"spawn {TMUX_PANE_ID} 80 24 {INSTANCE}\n/tmp\n{attach}")
        bridge.send(f"spawn {PLAIN_PANE_ID} 80 24 {INSTANCE}\n/tmp")
        wait_until_attached()
        run_cases(ct, bridge, checks)
    finally:
        bridge.close()
        subprocess.run(["tmux", "-L", TMUX_SOCKET_NAME, "kill-server"], capture_output=True)

    return 1 if checks.failures else 0


if __name__ == "__main__":
    sys.exit(main())

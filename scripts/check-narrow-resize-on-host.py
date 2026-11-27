#!/usr/bin/env python3
"""Shows whether a pane on a host survives being resized to a few columns and
back, as the Mac briefly does when it takes a pane over from the phone.

It talks to a separate daemon on the host ($COWTERM_INSTANCE), never the
user's: opens one pane there, optionally starts a program in it, resizes it to
each width in turn, and prints whether the pane's program exited. The test
daemon is told to quit at the end.

usage: scripts/check-narrow-resize-on-host.py <user@host> [--command <text>]
                                               [--widths 8 150] [--narrow-rows 2]
Exit 0 when the pane survived every resize, 1 when its program exited.
"""
import argparse
import os
import select
import subprocess
import sys
import time

INSTANCE = "narrow-resize-check"
PANE = f"narrowresize{os.getpid()}"
REMOTE_CT = "~/.local/libexec/cowterm-remote/ct"
START_COLUMNS = 45
ROWS = 35
READ_BYTES = 65536
POLL_SECONDS = 0.25
HELLO_TIMEOUT_SECONDS = 30
SECONDS_FOR_THE_PROGRAM_TO_START = 12.0
SECONDS_TO_WATCH_AFTER_EACH_RESIZE = 6.0


def frame(message: bytes) -> bytes:
    return str(len(message)).encode() + b"\n" + message


class Bridge:
    def __init__(self, host):
        command = f"COWTERM_INSTANCE={INSTANCE} {REMOTE_CT} bridge"
        self.process = subprocess.Popen(["ssh", "-o", "BatchMode=yes", host, command],
                                        stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self.buffer = b""

    def send(self, message: str, payload: bytes = b""):
        body = message.encode()
        if payload:
            body += b"\n" + payload
        self.process.stdin.write(frame(body))
        self.process.stdin.flush()

    def receive(self, timeout):
        ready, _, _ = select.select([self.process.stdout], [], [], timeout)
        if not ready:
            return []
        data = os.read(self.process.stdout.fileno(), READ_BYTES)
        if not data:
            raise RuntimeError("the bridge closed its output")
        self.buffer += data
        verbs = []
        while b"\n" in self.buffer:
            line, rest = self.buffer.split(b"\n", 1)
            length = int(line)
            if len(rest) < length:
                break
            verbs.append(rest[:length].partition(b"\n")[0].decode(errors="replace"))
            self.buffer = rest[length:]
        return verbs

    def has_pane_exited_within(self, seconds):
        deadline = time.time() + seconds
        while time.time() < deadline:
            if any(verb.startswith("exit") for verb in self.receive(POLL_SECONDS)):
                return True
        return False

    def wait_for_hello(self):
        deadline = time.time() + HELLO_TIMEOUT_SECONDS
        while time.time() < deadline:
            if any(verb.startswith("bridge-hello") for verb in self.receive(POLL_SECONDS)):
                return
        raise RuntimeError("the host's bridge never said hello")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("host")
    parser.add_argument("--command", default="")
    parser.add_argument("--widths", type=int, nargs="+", default=[8, 150])
    parser.add_argument("--narrow-rows", type=int, default=ROWS)
    arguments = parser.parse_args()

    bridge = Bridge(arguments.host)
    bridge.wait_for_hello()
    bridge.send(f"spawn {PANE} {START_COLUMNS} {ROWS} narrow-resize-check")
    exited = False

    if arguments.command:
        bridge.send(f"write {PANE}", (arguments.command + "\r").encode())

    if bridge.has_pane_exited_within(SECONDS_FOR_THE_PROGRAM_TO_START):
        print(f"the pane's program exited before any resize, at {START_COLUMNS} columns")
        exited = True

    for width in arguments.widths:
        if exited:
            break
        rows = arguments.narrow_rows if width < START_COLUMNS else ROWS
        bridge.send(f"resize {PANE} {width} {rows}")
        exited = bridge.has_pane_exited_within(SECONDS_TO_WATCH_AFTER_EACH_RESIZE)
        outcome = "its program exited" if exited else "still running"
        print(f"resized to {width} columns x {rows} rows: {outcome}")

    if not exited:
        bridge.send(f"kill {PANE}")
    bridge.send("quit-server")
    time.sleep(1)
    bridge.process.stdin.close()
    return 1 if exited else 0


if __name__ == "__main__":
    sys.exit(main())

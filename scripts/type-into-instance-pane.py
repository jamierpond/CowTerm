#!/usr/bin/env python3
"""Types text into the one pane of a development CowTerm instance, through
that instance's daemon (`ct bridge` with COWTERM_INSTANCE set), as the pane's
own keyboard input. Only for a throwaway instance a check opened itself: it
never touches the installed CowTerm's daemon.

usage: COWTERM_INSTANCE=<name> scripts/type-into-instance-pane.py <ct> <text>... [--pause <seconds>]
       COWTERM_INSTANCE=<name> scripts/type-into-instance-pane.py <ct> --stop-instance

Each text is written after the pause (default 3 s); write "\\r" for Enter.
--stop-instance kills the instance's panes and ends its daemon.
"""
import os
import select
import subprocess
import sys
import time

TIMEOUT_SECONDS = 30
POLL_SECONDS = 0.5
READ_BYTES = 65536
DEFAULT_PAUSE_SECONDS = 3.0


def frame(message: str) -> bytes:
    data = message.encode()
    return str(len(data)).encode() + b"\n" + data


def read_messages(bridge, buffer):
    ready, _, _ = select.select([bridge.stdout], [], [], POLL_SECONDS)
    if not ready:
        return buffer, []
    buffer += os.read(bridge.stdout.fileno(), READ_BYTES)
    messages = []
    while b"\n" in buffer:
        line, rest = buffer.split(b"\n", 1)
        length = int(line)
        if len(rest) < length:
            break
        messages.append(rest[:length])
        buffer = rest[length:]
    return buffer, messages


def find_pane_ids(bridge):
    send = lambda message: (bridge.stdin.write(frame(message)), bridge.stdin.flush())
    buffer = b""
    deadline = time.time() + TIMEOUT_SECONDS
    while time.time() < deadline:
        buffer, messages = read_messages(bridge, buffer)
        for message in messages:
            verb, _, payload = message.partition(b"\n")
            if verb.startswith(b"bridge-hello"):
                send("info")
            if verb == b"info":
                return [line.split(b"\t")[0].decode() for line in payload.splitlines() if line]
    raise RuntimeError("the instance's daemon did not list its panes")


def main():
    arguments = sys.argv[1:]
    pause = DEFAULT_PAUSE_SECONDS
    if "--pause" in arguments:
        index = arguments.index("--pause")
        pause = float(arguments[index + 1])
        del arguments[index:index + 2]
    if not os.environ.get("COWTERM_INSTANCE"):
        print("set COWTERM_INSTANCE: this only types into a development instance")
        return 2
    bridge = subprocess.Popen([arguments[0], "bridge"], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    send = lambda message: (bridge.stdin.write(frame(message)), bridge.stdin.flush())
    panes = find_pane_ids(bridge)
    if "--stop-instance" in arguments:
        status = stop_instance(send, panes)
    else:
        status = type_texts(send, panes, arguments[1:], pause)
    time.sleep(1)
    bridge.stdin.close()
    bridge.wait(timeout=5)
    return status


def stop_instance(send, panes):
    for pane in panes:
        send(f"kill {pane}")
    send("quit-server")
    return 0


def type_texts(send, panes, texts, pause):
    if len(panes) != 1:
        print(f"expected one pane in the instance, found {len(panes)}")
        return 1
    for text in texts:
        time.sleep(pause)
        send(f"write {panes[0]} input\n" + text.replace("\\r", "\r"))
    print(f"typed {len(texts)} texts into pane {panes[0]}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

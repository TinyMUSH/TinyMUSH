#!/usr/bin/env python3
"""
TinyMUSH regression test runner.

Reads a config file listing commands to run, each with a text that its output
must contain. There are two ways to talk to the game:

- the agent module, with --socket. The game tells when a command is done, so
  nothing is lost and nobody waits. This is much faster, and only needs Python.
- Telnet, without --socket. It works with a remote game, and tests what a player
  receives. Nothing marks the end of an output: the runner waits for a silence.

Dependencies:
- the agent module in the game, for --socket (see src/modules/agent/README.md)
- telnetlib3, for Telnet only (install with: pip install -r scripts/requirements.txt)

Env vars:
    TINY_SOCKET (optional, same as --socket)
    TINY_HOST   (default: 127.0.0.1, Telnet only)
    TINY_PORT   (default: 6250, Telnet only)
    TINY_USER   (default: #1)
    TINY_PASS   (default: potrzebie)
    TINY_TIMEOUT (optional, seconds, default: 7)
    TINY_CONFIG_FILE (optional, path to config file; default: scripts/regression/commands_messaging.conf)

Usage:
    python3 scripts/regression_test.py --socket game/netmush.sock -c scripts/regression/functions_math.conf
    python3 scripts/regression_test.py --config scripts/regression/commands_messaging.conf

Config file format:
    - One command per line.
    - Optional expected substring after a pipe ("|").
        Example:  say hello world | You say
    - Blank lines and lines starting with "#" are ignored.

Notes:
- If no expected substring is provided, any output is considered OK.
- Use --allow-disconnect to run commands that terminate the session (quit/logout/etc.).
"""

import argparse
import os
import re
import sys
import time

from typing import List, Tuple

from tinymush_client import ApiError, TinyMUSH

HOST = os.getenv("TINY_HOST", "127.0.0.1")
PORT = int(os.getenv("TINY_PORT", "6250"))
# Default to developer debug account (#1 potrzebie) unless overridden.
USER = os.getenv("TINY_USER", "#1")
PASS = os.getenv("TINY_PASS", "potrzebie")
# Increase default timeout to reduce occasional read races; override with TINY_TIMEOUT.
TIMEOUT = float(os.getenv("TINY_TIMEOUT", "7"))
DEFAULT_CONFIG = os.getenv("TINY_CONFIG_FILE", "scripts/regression/commands_messaging.conf")

DISCONNECTING = {
    "quit",
    "logout",
    "@reboot",
    "@shutdown",
}


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="TinyMUSH regression test runner")
    parser.add_argument("--config", "-c", default=DEFAULT_CONFIG, help="Path to the test config file")
    parser.add_argument("--socket", "-s", default=os.getenv("TINY_SOCKET"), help="Socket of the agent module, such as game/netmush.sock (default: use Telnet)")
    parser.add_argument("--allow-disconnect", action="store_true", help="Run commands that may close the session")
    parser.add_argument("--auto-shutdown", action="store_true", help="Automatically issue a @shutdown command when the test suite concludes")
    parser.add_argument("--delay", "-d", type=float, default=0.2, help="Delay between commands in seconds, with Telnet (default: 0.2)")
    parser.add_argument("--verbose", "-v", action="store_true", help="Show detailed output for debugging")
    return parser.parse_args()


def load_commands(path: str) -> List[Tuple[str, str]]:
    commands: List[Tuple[str, str]] = []

    if not os.path.exists(path):
        sys.stderr.write(f"Config file not found: {path}\n")
        sys.exit(1)

    with open(path, "r", encoding="utf-8") as cfg:
        for raw_line in cfg:
            line = raw_line.strip()
            if not line or line.startswith("#"):
                continue

            if line.startswith(">"): # send line literally without splitting at |
                cmd = line[1:].strip()
                commands.append((cmd, ""))

            elif "|" in line:
                cmd, expected = line.split("|", 1)
                commands.append((cmd.strip(), expected.strip()))
            else:
                commands.append((line, ""))

    if not commands:
        sys.stderr.write("No commands found in config file.\n")
        sys.exit(1)

    return commands


class TelnetSession:
    """Talks to the game like the Telnet client of a player."""

    def __init__(self, delay: float):
        try:
            from telnetlib3 import Telnet  # pylint: disable=import-outside-toplevel
        except ImportError:
            sys.exit("telnetlib3 is required for Telnet, but not installed.\n"
                     "Install it with: pip install -r scripts/requirements.txt, or use --socket.")

        self.name = f"{HOST}:{PORT}"
        self.delay = delay
        self.tn = Telnet(HOST, PORT, timeout=TIMEOUT)

    def login(self) -> str:
        return self.read_some(TIMEOUT) + self.run(f"connect {USER} {PASS}")

    def read_some(self, timeout: float) -> str:
        """Read until no data arrives for a short idle window or timeout expires."""
        chunks: List[str] = []
        end_time = time.time() + timeout
        last_data = None
        idle_grace = 0.3

        while time.time() < end_time:
            data = self.tn.read_very_eager()
            if data:
                chunks.append(data.decode(errors="replace"))
                last_data = time.time()
                continue

            # If we've seen data and have been idle long enough, stop.
            if last_data is not None and (time.time() - last_data) > idle_grace:
                break

            # Avoid busy loop; small sleep before next check.
            time.sleep(0.02)

        return "".join(chunks)

    def run(self, cmd: str, expected: str = "") -> str:
        """Run a command, and return its output."""
        del expected
        self.tn.write((cmd + "\n").encode())
        time.sleep(0.1)  # Let the server start its work
        response = self.read_some(TIMEOUT)
        time.sleep(self.delay)
        # Read once more, in case the end of the output was late
        return response + self.read_some(0.5)

    def close(self, shutdown: bool) -> None:
        self.tn.write(b"@shutdown\n" if shutdown else b"QUIT\n")
        self.tn.close()


class ApiSession:
    """Talks to the game through its agent module."""

    def __init__(self, path: str):
        self.name = path
        self.game = TinyMUSH(path, TIMEOUT)
        self.count = 0

    def login(self) -> str:
        return "\n".join(self.game.login(USER, PASS)["output"])

    def run(self, cmd: str, expected: str = "") -> str:
        """Run a command, and return its output with the one of the commands that it queued."""
        lines = self.game.command(cmd, color=True)

        # The queue runs in order: when this mark arrives, what the command queued is done.
        # eval works even while a @program waits for an input.
        self.count += 1
        mark = f"<regression test {self.count}>"
        self.game.eval(f"[wait(0,think {mark})]")
        end = time.monotonic() + TIMEOUT
        marked = False

        # Queued commands can queue others: if the expected text is missing, wait for it.
        while not marked or expected not in "\n".join(lines):
            event = next(self.game.events(end - time.monotonic()), None)

            if event is None:
                break

            if event.get("text") == mark:
                marked = True
            elif event["event"] == "text":
                lines.append(event["text"])

        return "\n".join(lines)

    def close(self, shutdown: bool) -> None:
        if shutdown:
            try:
                self.game.command("@shutdown")
            except (ApiError, OSError):
                pass  # The game may close the session before it answers

        self.game.close()


def main() -> None:
    args = parse_args()
    commands_with_expectations = load_commands(args.config)

    try:
        session = ApiSession(args.socket) if args.socket else TelnetSession(args.delay)
        print(f"Connected to {session.name} as {USER}")
        print(f"Using config: {args.config}")
        login_resp = session.login()
    except (ApiError, OSError) as error:
        sys.exit(f"Cannot connect to the game: {error}")

    if args.verbose:
        print("[login]\n" + login_resp.strip())

    # Activate ANSI colors for testing
    for flag in ["ANSI", "!COLOR256", "!COLOR24BIT"]:
        flag_resp = session.run(f"@set me={flag}")
        if args.verbose:
            print(f"[set {flag}]\n" + flag_resp.strip())

    commands = []
    skipped_disconnect = []
    for cmd, expected in commands_with_expectations:
        base = cmd.split()[0].lower()
        if (base in DISCONNECTING) and not args.allow_disconnect:
            skipped_disconnect.append(cmd)
            continue
        commands.append((cmd, expected))

    if skipped_disconnect:
        print(f"Skipping {len(skipped_disconnect)} disconnecting commands (enable with --allow-disconnect): {', '.join(skipped_disconnect)}")

    results = []
    obj_id = None
    for cmd, expected in commands:
        create = cmd.startswith("@create testobj")

        if create:
            expected = "created as object"
        elif obj_id:
            # The other commands use the number of this object
            cmd = cmd.replace("testobj", f"#{obj_id}")
            expected = expected.replace("testobj", f"#{obj_id}")

        expected = expected.replace("¢", "\033")

        try:
            resp = session.run(cmd, expected)
            # Without expectation, any answer is right, even an empty one
            status = "OK" if expected in resp else "ERR"
        except (ApiError, OSError) as error:
            resp = f"{type(error).__name__}: {error}"
            status = "ERR"

        if create:
            match = re.search(r"created as object #(\d+)", resp)
            obj_id = match.group(1) if match else obj_id

        if args.verbose or status == "ERR":
            print(f"[{status}] {cmd}\n{resp.strip()}\n")
        results.append((cmd, expected, status, resp))

    try:
        session.close(args.auto_shutdown)
    except OSError:
        pass

    # Summary
    failures = [(cmd, expected, resp) for (cmd, expected, status, resp) in results if status != "OK"]
    print(f"Summary: {len(results) - len(failures)} OK, {len(failures)} failed out of {len(results)} commands")

    if failures:
        print("Failures:")
        for cmd, expected, resp in failures:
            trimmed = resp.strip()
            preview = trimmed.splitlines()[0] if trimmed else "<no output>"
            expectation = f" (expected contains: '{expected}')" if expected else ""
            print(f" - {cmd}: {preview}{expectation}")

        sys.exit(1)


if __name__ == "__main__":
    main()

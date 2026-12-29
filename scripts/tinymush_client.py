#!/usr/bin/env python3
"""
Python client for the agent module of TinyMUSH.

As a library:

    with TinyMUSH("game/netmush.sock") as game:
        game.login("Joe", "password")
        print(game.command("look"))         # list of lines
        for event in game.events(timeout=1):
            print(event)                    # {"event": "text", "text": "..."}

From a shell, each argument is a command. Without one, they are read from the
standard input. The password is read from TINYMUSH_PASSWORD, or asked:

    scripts/tinymush_client.py --name Joe game/netmush.sock look "say Hello"

The protocol is described in src/modules/agent/README.md.
"""

import argparse
import collections
import getpass
import json
import os
import re
import select
import socket
import sys
import time

ANSI = re.compile(r"\x1b\[[0-9;:]*m")


class ApiError(Exception):
    """The game refused a request."""

    def __init__(self, response):
        super().__init__(f"{response.get('error')}: {response.get('message')}")
        self.code = response.get("error")
        self.response = response


class TinyMUSH:
    """A session with the game."""

    def __init__(self, path, timeout=30):
        self.timeout = timeout
        self.pending = collections.deque()
        self.data = b""
        self.last_id = 0
        self.sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)

        try:
            self.sock.settimeout(timeout)
            self.sock.connect(path)
            self.hello = self._read(time.monotonic() + timeout)

            if self.hello.get("event") != "hello":
                raise ConnectionError(f"the game refused the session: {self.hello.get('reason')}")

            if self.hello.get("protocol") != 1:
                raise ConnectionError(f"unknown protocol: {self.hello.get('protocol')}")
        except BaseException:
            self.sock.close()
            raise

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()

    def close(self):
        self.sock.close()

    def _read(self, end):
        """The next message. Raises TimeoutError if there is none in time."""
        while b"\n" not in self.data:
            left = end - time.monotonic()

            if left < 0 or not select.select([self.sock], [], [], left)[0]:
                raise TimeoutError("no message from the game")

            data = self.sock.recv(65536)

            if not data:
                raise ConnectionError("the game closed the session")

            self.data += data

        line, self.data = self.data.split(b"\n", 1)
        return json.loads(line)

    def request(self, op, **fields):
        """Send a request, and return its response. Events are kept for later."""
        self.last_id += 1
        self.sock.sendall(json.dumps({"id": self.last_id, "op": op, **fields}).encode() + b"\n")
        end = time.monotonic() + self.timeout

        while True:
            message = self._read(end)

            if "event" in message:
                self.pending.append(message)
            elif message["id"] in (self.last_id, None):
                if not message["ok"]:
                    raise ApiError(message)

                return message

    def login(self, name, password):
        """Log in as this player. Returns {"player": "#12", "name": ..., "output": [...]}."""
        return self.request("login", name=name, password=password)

    def command(self, text, color=False):
        """Run a command, and return the lines of its output."""
        lines = self.request("command", text=text)["output"]
        return lines if color else [ANSI.sub("", line) for line in lines]

    def eval(self, text, color=False):
        """Evaluate a text, like 'think', and return its value."""
        value = self.request("eval", text=text)["value"]
        return value if color else ANSI.sub("", value)

    def get(self, thing, attribute):
        """The value of an attribute, None if it is not set or not visible."""
        return self.request("get", object=thing, attribute=attribute)["value"]

    def set(self, thing, attribute, value):
        """Set an attribute, without evaluating the value. An empty value clears it."""
        self.request("set", object=thing, attribute=attribute, value=value)

    def examine(self, thing):
        """Describe an object: {"object": "#12", "type": "thing", "name": ...}."""
        return self._result("examine", object=thing)

    def who(self):
        """The players online: [{"player": "#12", "name": ..., "idle": 3}, ...]."""
        return self.request("who")["players"]

    def _result(self, op, **fields):
        response = self.request(op, **fields)
        return {name: value for name, value in response.items() if name not in ("id", "ok", "output")}

    def events(self, timeout=0):
        """The events received until now, and during the next seconds."""
        end = time.monotonic() + timeout

        while True:
            while self.pending:
                yield self.pending.popleft()

            try:
                message = self._read(end)
            except (TimeoutError, ConnectionError):
                return

            yield message


def main():
    parser = argparse.ArgumentParser(description="Run commands in a TinyMUSH game")
    parser.add_argument("socket", help="socket of the game, such as game/netmush.sock")
    parser.add_argument("commands", nargs="*", help="commands to run (default: read them from the standard input)")
    parser.add_argument("--name", required=True, help="name of the player")
    parser.add_argument("--wait", type=float, default=0, help="seconds to wait for events at the end (default: 0)")
    args = parser.parse_args()
    password = os.environ.get("TINYMUSH_PASSWORD") or getpass.getpass()

    try:
        with TinyMUSH(args.socket) as game:
            game.login(args.name, password)

            for command in args.commands or map(str.strip, sys.stdin):
                for line in game.command(command):
                    print(line)

            for event in game.events(args.wait):
                if event["event"] == "text":
                    print("*", ANSI.sub("", event["text"]))
    except (ApiError, OSError) as error:
        sys.exit(f"Error: {error}")


if __name__ == "__main__":
    main()

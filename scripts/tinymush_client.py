#!/usr/bin/env python3
"""
Python client for TinyMUSH: the agent module, or the public API.

As a library:

    with TinyMUSH("game/netmush.sock") as game:
        game.login("Joe", "password")
        print(game.command("look"))         # list of lines
        for event in game.events(timeout=1):
            print(event)                    # {"event": "text", "text": "..."}

From another computer, if the game has an api_port:

    with TinyMUSH("wss://your.game.address:6224") as game:

From a shell, each argument is a command. Without one, they are read from the
standard input. The password is read from TINYMUSH_PASSWORD, or asked:

    scripts/tinymush_client.py --name Joe game/netmush.sock look "say Hello"

The protocol is described in docs/API.md.
"""

import argparse
import base64
import collections
import getpass
import json
import os
import re
import socket
import ssl
import sys
import time
import urllib.parse

ANSI = re.compile(r"\x1b\[[0-9;:]*m")


class ApiError(Exception):
    """The game refused a request."""

    def __init__(self, response):
        super().__init__(f"{response.get('error')}: {response.get('message')}")
        self.code = response.get("error")
        self.response = response


class WebSocket:
    """A connection with WebSocket (RFC 6455) that looks like a socket: a line is a message."""

    def __init__(self, url, timeout, context=None):
        parts = urllib.parse.urlsplit(url)
        secure = parts.scheme == "wss"
        self.data = b""
        self.sock = socket.create_connection((parts.hostname, parts.port or (443 if secure else 80)), timeout)

        try:
            if secure:
                if not context:
                    context = ssl.create_default_context()
                    context.minimum_version = ssl.TLSVersion.TLSv1_2

                self.sock = context.wrap_socket(self.sock, server_hostname=parts.hostname)

            key = base64.b64encode(os.urandom(16)).decode()
            self.sock.sendall((f"GET {parts.path or '/'} HTTP/1.1\r\nHost: {parts.netloc}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                               f"Sec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n\r\n").encode())

            while b"\r\n\r\n" not in self.data:
                self._more()

            answer, self.data = self.data.split(b"\r\n\r\n", 1)

            if answer.split()[1:2] != [b"101"]:
                raise ConnectionError(f"no WebSocket there: {answer.splitlines()[0].decode(errors='replace')}")
        except BaseException:
            self.sock.close()
            raise

    def _more(self):
        data = self.sock.recv(65536)

        if not data:
            raise ConnectionError("the game closed the session")

        self.data += data

    def _send(self, kind, data):
        mask = os.urandom(4)
        size = len(data)
        length = bytes([0x80 | size]) if size < 126 else b"\xfe" + size.to_bytes(2, "big") if size < 65536 else b"\xff" + size.to_bytes(8, "big")
        repeated = (mask * (size // 4 + 1))[:size]
        content = (int.from_bytes(data, "big") ^ int.from_bytes(repeated, "big")).to_bytes(size, "big")
        self.sock.sendall(bytes([0x80 | kind]) + length + mask + content)

    def sendall(self, lines):
        for line in lines.splitlines():
            self._send(1, line)

    def settimeout(self, timeout):
        self.sock.settimeout(timeout)

    def recv(self, _):
        """The content of the next frame, with a line end after the last one of a message. Empty at the end."""
        while True:
            # A timeout can come at any time: remove a frame only when it is complete
            data = self.data

            if len(data) >= 2:
                size, start = data[1] & 0x7f, 2

                if size >= 126:
                    start += 2 if size == 126 else 8
                    size = int.from_bytes(data[2:start], "big") if len(data) >= start else 1 << 62

                if len(data) >= start + size:
                    first, content, self.data = data[0], data[start:start + size], data[start + size:]
                    kind = first & 0xf

                    if kind == 8:
                        return b""

                    if kind == 9:
                        self._send(10, content)
                    elif kind < 8:
                        return content + (b"\n" if first & 0x80 else b"")

                    continue

            try:
                self._more()
            except ConnectionError:
                return b""

    def close(self):
        self.sock.close()


class TinyMUSH:
    """A session with the game: the path of its socket, or its address such as "wss://your.game.address:6224"."""

    def __init__(self, path, timeout=30, context=None):
        self.timeout = timeout
        self.pending = collections.deque()
        self.data = b""
        self.last_id = 0
        web = path.startswith(("ws://", "wss://"))
        self.sock = WebSocket(path, timeout, context) if web else socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)

        try:
            if not web:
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
        """The next message. Raises TimeoutError if there is none in time. Reads at least once what is already there."""
        late = False

        while b"\n" not in self.data:
            if late:
                raise TimeoutError("no message from the game")

            left = end - time.monotonic()
            late = left < 0

            self.sock.settimeout(max(left, 0.001))

            try:
                data = self.sock.recv(65536)
            except socket.timeout as error:
                # Another error than TimeoutError before Python 3.10
                raise TimeoutError("no message from the game") from error
            finally:
                self.sock.settimeout(self.timeout)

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

    def login(self, name, password, ai=None):
        """Log in as this player. Returns {"player": "#12", "name": ..., "output": [...]}. An AI must tell its model in ai."""
        return self.request("login", name=name, password=password, **({"ai": ai} if ai else {}))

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
    parser.add_argument("socket", help="socket of the game, such as game/netmush.sock, or its address, such as wss://your.game.address:6224")
    parser.add_argument("commands", nargs="*", help="commands to run (default: read them from the standard input)")
    parser.add_argument("--name", required=True, help="name of the player")
    parser.add_argument("--ai", metavar="MODEL", help="an AI uses this program: its model, needed for a character made with @pcreate/agent")
    parser.add_argument("--wait", type=float, default=0, help="seconds to wait for events at the end (default: 0)")
    args = parser.parse_args()
    password = os.environ.get("TINYMUSH_PASSWORD") or getpass.getpass()

    try:
        with TinyMUSH(args.socket) as game:
            game.login(args.name, password, ai=args.ai)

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

#!/usr/bin/env python3
"""Check a system installation: several games that share one server.

Usage: scripts/system_install_test.py [--port PORT] [cmake options]

Builds a copy of the server and installs it in a temporary directory. Nothing else changes.
"""

import glob
import os
import subprocess
import sys
import tempfile

import server_tests
from server_tests import Checks, Client, Server, god, read_file, wait_for, write_file

SOURCES = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


class SharedServer(Server):
    """A game made by tinymush-create, that uses the installed server."""

    def __init__(self, root, directory, port):  # pylint: disable=super-init-not-called
        self.dir = directory
        self.name = os.path.basename(directory)
        self.port = port
        self.process = None
        self.env = {}
        self.config = os.path.join(directory, "configs", "netmush.conf")
        self.root = root

    def launch(self, args=()):
        """As the service does it: by the full path of the program, from the directory of the game."""
        with open(os.path.join(self.dir, "logs", "output.log"), "ab") as out:
            self.process = subprocess.Popen(
                [os.path.join(self.root, "bin", "netmush"), "-d", *args],
                cwd=self.dir, env=dict(os.environ, ASAN_OPTIONS="detect_leaks=0"), stdin=subprocess.DEVNULL, stdout=out, stderr=out)


def run(*command, **options):
    return subprocess.run(command, capture_output=True, text=True, check=False, **options)


def content(root):
    """Files of the installation, with the date of their last change."""
    return {path: os.stat(path).st_mtime_ns for path in glob.glob(os.path.join(root, "**"), recursive=True)}


def check_creation(checks, create, games):
    checks.check("no argument: refused", run(create).returncode == 1)
    checks.check("wrong port: refused", run(create, os.path.join(games, "wrong"), "70000").returncode == 1)
    checks.check("space in the path: refused", run(create, os.path.join(games, "a game")).returncode == 1)
    first = os.path.join(games, "first")
    before = read_file(os.path.join(first, "configs", "netmush.conf"))
    checks.check("existing game: refused", run(create, first).returncode == 1 and read_file(os.path.join(first, "configs", "netmush.conf")) == before)
    checks.check("only for its owner", os.stat(first).st_mode & 0o077 == 0)


def check_games(checks, root, servers, install):
    first, second = servers
    before = content(root)
    write_file(os.path.join(first.dir, "docs", "connect.txt"), "Welcome to the first game\n")

    for server in servers:
        server.start()

    visitor = Client(first)
    checks.check("text of the first game", b"Welcome to the first game" in visitor.read_until(b"first game"))
    visitor.close()
    visitor = Client(second)
    checks.check("common text for the second game", b"Welcome to TinyMUSH" in visitor.read_until(b"news"))
    visitor.close()
    clients = [god(server) for server in servers]

    for server, client in zip(servers, clients):
        client.run(f"@name here=Room of {server.name}")
        checks.check(f"{server.name}: help", "Command: " in client.run("help @link"))
        checks.check(f"{server.name}: modules", all(f"Module {name}" in client.run("@version") for name in ("mail", "comsys")))

    checks.check("separate databases", all(f"Room of {server.name}" in client.run("look") for server, client in zip(servers, clients)))
    checks.check("nothing written in the installation", content(root) == before)

    # An upgrade while the games run, then a restart of each game
    checks.check("upgrade while the games run", install())
    checks.check("both still answer", all("alive" in client.run("think alive") for client in clients))

    for server, client in zip(servers, clients):
        client.send("@restart")
        client.read_until(b"Restart finished.")
        checks.check(f"{server.name}: kept after @restart", f"Room of {server.name}" in client.run("look"))
        client.close()

    clients = [god(server) for server in servers]
    clients[0].run("@backup")
    checks.check("backup", wait_for(lambda: glob.glob(os.path.join(first.dir, "backups", "*.txz"))))

    # After @restart, the server is in the background
    for server, client in zip(servers, clients):
        client.send("@shutdown")
        checks.check(f"{server.name}: stopped", wait_for(lambda s=server: not server_tests.is_running(s.pid())))
        client.close()

    flat = os.path.join(first.dir, "export.FLAT")
    result = run(os.path.join(root, "bin", "netmush"), "--dbconvert", "--file", flat, "db/netmush.db", cwd=first.dir)
    checks.check("dbconvert", result.returncode == 0 and "Room of first" in read_file(flat), result.stderr[-300:])


def main():
    args = sys.argv[1:]
    port = 20900

    if args[:1] == ["--port"]:
        port = int(args[1])
        args = args[2:]

    checks = Checks()
    servers = []

    with tempfile.TemporaryDirectory(prefix="tinymush-system-") as work:
        root, build, games = (os.path.join(work, name) for name in ("root", "build", "games"))
        create = os.path.join(root, "bin", "tinymush-create")

        def install():
            return run("cmake", "--install", build, umask=0o077).returncode == 0

        for command in (["cmake", "-S", SOURCES, "-B", build, "-DTINYMUSH_INSTALL=system", f"-DCMAKE_INSTALL_PREFIX={root}", *args],
                        ["cmake", "--build", build, "-j", str(os.cpu_count())]):
            result = run(*command)

            if result.returncode:
                sys.exit(result.stdout[-3000:] + result.stderr[-3000:])

        checks.check("installation", install())
        checks.check("every account can read it", all(os.stat(path).st_mode & 0o004 for path in [root, *content(root)]))
        checks.check("profile for UFW", os.path.exists(os.path.join(root, "share", "tinymush", "ufw", "tinymush")))
        checks.check("no install-fresh target", run("cmake", "--build", build, "--target", "install-fresh").returncode != 0)

        try:
            for i, name in enumerate(("first", "second")):
                directory = os.path.join(games, name)
                result = run(create, directory, str(port + i))
                checks.check(f"{name}: created", result.returncode == 0, result.stderr)
                servers.append(SharedServer(root, directory, port + i))

            check_creation(checks, create, games)
            check_games(checks, root, servers, install)
        except (server_tests.Failure, OSError) as failure:
            checks.failed.append(f"{type(failure).__name__}: {failure}")
        finally:
            for server in servers:
                server.kill()

    print(f"{checks.passed} passed, {len(checks.failed)} failed")

    for failure in checks.failed:
        print(f"  - {failure}")

    return 1 if checks.failed else 0


if __name__ == "__main__":
    server_tests.TIMEOUT = max(server_tests.TIMEOUT, 20)
    sys.exit(main())

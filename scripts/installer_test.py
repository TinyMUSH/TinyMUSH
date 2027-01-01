#!/usr/bin/env python3
"""Check install.sh: a new game, its settings, its updates, and the import of a game.

Usage: scripts/installer_test.py [--port PORT] [--packages] [--mudcore REPOSITORY]

Everything is in a temporary directory: a small git repository with false versions of these
sources, and the games. --packages lets the installer install what is missing on this
computer. --mudcore also makes a game with MudCore, from this repository.
"""

import argparse
import contextlib
import glob
import os
import pty
import re
import select
import shutil
import subprocess
import sys
import tempfile
import time

from server_tests import Checks, read_file, write_file

SOURCES = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PASSWORD = "S3cret;[x]%b=y"


class Installer:
    """Runs the installer, or the command of a game."""

    def __init__(self, work, port, packages):
        self.work, self.port, self.packages = work, port, packages
        self.repository = os.path.join(work, "repository")
        self.script = os.path.join(work, "install.sh")
        self.env = dict(os.environ, XDG_CONFIG_HOME=os.path.join(work, "config"), GIT_CONFIG_GLOBAL=os.path.join(work, "gitconfig"), TMPDIR=os.path.join(work, "tmp"))
        self.env.pop("TINYMUSH_PASSWORD", None)
        os.mkdir(self.env["TMPDIR"])

    def git(self, *args):
        return subprocess.run(["git", "-C", self.repository, *args], env=self.env, check=True, capture_output=True, text=True).stdout.strip()

    def version(self, number, changes):
        """Publish a version: {file: (old text, new text)}"""
        for name, (old, new) in changes.items():
            path = os.path.join(self.repository, name)
            text = read_file(path)

            if old not in text:
                sys.exit(f"{name} no longer has {old!r}: correct this test")

            write_file(path, text.replace(old, new, 1))

        self.git("add", "-A")
        self.git("commit", "-q", "--allow-empty", "-m", f"Version {number}")
        self.git("tag", f"v4.0.0.{number}")

    def make_repository(self):
        write_file(self.env["GIT_CONFIG_GLOBAL"], "[user]\nname = Test\nemail = test@example.com\n[uploadpack]\nallowFilter = true\n[init]\ndefaultBranch = master\n")
        os.mkdir(self.repository)
        self.git("init", "-q")
        self.version(0, {})
        files = subprocess.run(["git", "-C", SOURCES, "ls-files", "-z"], check=True, capture_output=True, text=True).stdout.split("\0")

        for name in filter(None, files):
            os.makedirs(os.path.dirname(os.path.join(self.repository, name)), exist_ok=True)
            shutil.copy(os.path.join(SOURCES, name), os.path.join(self.repository, name))

        shutil.copy(os.path.join(SOURCES, "install.sh"), self.script)
        # The optimizer of the linker takes most of the time
        self.version(1, {"CMakeLists.txt": ('for Release builds" ON)', 'for Release builds" OFF)')})

    def install(self, directory, port, *options, **env):
        """Install without a question."""
        return self.run("sh", self.script, "--yes", "--repository", "file://" + self.repository, "--set", "DIRECTORY=" + directory, "--set", f"PORT={port}",
                        "--set", f"SSH_PORT={port + 1}", "--set", "BOOT=n", "--set", "MUDCORE=n", *([] if self.packages else ["--set", "PACKAGES=n"]), *options, **env)

    def run(self, *command, **env):
        return subprocess.run(command, env=dict(self.env, **env), stdin=subprocess.DEVNULL, capture_output=True, text=True, check=False, start_new_session=True)

    def talk(self, command, answers, limit=900):
        """Run a command in a terminal. answers: list of (question, answer), in order.

        Returns the exit status and what the terminal shows."""
        pid, terminal = pty.fork()

        if pid == 0:
            os.execvpe("sh", ["sh", "-c", command], self.env)

        seen, start, end = "", 0, time.monotonic() + limit
        answers = list(answers)

        while time.monotonic() < end:
            if select.select([terminal], [], [], 1)[0]:
                try:
                    data = os.read(terminal, 65536)
                except OSError:
                    break

                if not data:
                    break

                seen += data.decode("utf-8", "replace")

            if answers and answers[0][0] in seen[start:]:
                start = seen.index(answers[0][0], start) + len(answers[0][0])
                time.sleep(0.05)
                os.write(terminal, answers.pop(0)[1].encode() + b"\n")
        else:
            os.kill(pid, 9)

        os.close(terminal)
        return os.waitstatus_to_exitcode(os.waitpid(pid, 0)[1]), seen + "".join(f"\nNOT ASKED: {question}" for question, _ in answers)


def game_says(port, login, *commands):
    """What the game answers to a player, or nothing if the game or the login is refused."""
    import socket  # pylint: disable=import-outside-toplevel

    try:
        with socket.create_connection(("127.0.0.1", port), 5) as game:
            game.settimeout(10)
            game.sendall("".join(line + "\r\n" for line in (login, *commands, "think THE-[add(40,2)]-END")).encode())
            seen = b""

            while b"THE-42-END" not in seen:
                data = game.recv(65536)

                if not data:
                    return ""

                seen += data

            return seen.decode("utf-8", "replace")
    except OSError:
        return ""


def running(directory):
    """Number of the process of the game, or None."""
    with contextlib.suppress(OSError, ValueError):
        pid = int(read_file(os.path.join(directory, "game", "netmush.pid")))
        os.kill(pid, 0)
        return pid

    return None


def setting(directory, name):
    match = re.search(rf"^{name}[ \t]+(.*)$", read_file(os.path.join(directory, "game", "configs", "netmush.conf")), re.M)
    return match and match[1]


def content(directory):
    """Every file with its content, but not the log and the number of the process."""
    result = {}

    for path in glob.glob(os.path.join(directory, "**"), recursive=True):
        if os.path.isfile(path):
            with open(path, "rb") as f:
                result[path] = f.read()

    return result


def check_questions(checks, installer, one):
    """The installation of a new game, as "curl | sh" does it: the script is the standard input."""
    port = installer.port
    status, seen = installer.talk(f"cat {installer.script} | sh -s -- --repository file://{installer.repository} --set BOOT=n --set MUDCORE=n --set PACKAGES={'y' if installer.packages else 'n'}", [
        ("Your choice", "7"), ("number from 1 to 3", "1"),
        ("Directory", os.path.join(installer.work, "a game")), ("does not accept a space", one),
        ("mail:", ""), ("comsys:", "maybe"), ("answer y or n", "y"), ("bbs:", "y"), ("space:", ""), ("sql:", ""), ("agent:", ""),
        ("Name of the game", "Test & \\1 Café"), ("Address of the administrator", ""),
        ("by Telnet", "80"), ("from 1024", str(port)), ("by SSH", str(port)), ("already uses this port", str(port + 1)),
        ("IPv6", "n"), ("create their character", "n"),
        ("Password of God", "short"), ("Again", "short"), ("at least 8", PASSWORD), ("Again", "another one"), ("are different", PASSWORD), ("Again", PASSWORD),
        ("backup each day", ""), ("Start the game now", "")])
    checks.check("new game: installed", status == 0 and "NOT ASKED" not in seen, seen[-1500:])
    checks.check("new game: the password is not shown", PASSWORD not in seen)
    checks.check("new game: runs", running(one))
    checks.check("new game: password of God", "THE-42-END" in game_says(port, "connect #1 " + PASSWORD) and not game_says(port, "connect #1 potrzebie"))
    checks.check("new game: daily backup", "@backup" in game_says(port, "connect #1 " + PASSWORD, "examine me/daily"))
    checks.check("new game: settings", setting(one, "mush_name").encode("latin-1").decode() == "Test & \\1 Café" and setting(one, "ipv6") == "no" and setting(one, "ssh_port") == str(port + 1), repr([setting(one, name) for name in ("mush_name", "ipv6", "ssh_port")]))
    checks.check("new game: visitors cannot create", "register_site\t0.0.0.0/0\nregister_site\t::/0\n" in read_file(os.path.join(one, "game", "configs", "netmush.conf")))
    checks.check("new game: modules", re.findall(r"^module\s+(\w+)", read_file(os.path.join(one, "game", "configs", "netmush.conf")), re.M) == ["mail", "comsys", "bbs"])
    checks.check("new game: only for its owner", os.stat(one).st_mode & 0o077 == 0)
    kept = [path for path, data in content(one).items() if PASSWORD.encode() in data and not path.endswith("/source/scripts/installer_test.py")]
    checks.check("new game: the password is not kept", not kept, repr(kept))
    checks.check("new game: nothing temporary", not os.path.exists(os.path.join(one, "import")) and not os.path.exists(os.path.join(one, "game", "configs", "install.conf")))
    status, seen = installer.talk(f"sh {installer.script}", [("Your choice", "3"), ("from 1 to 2", "")])
    checks.check("second installation: proposes to update the first game", status == 0 and f"1) update {one}" in seen and "last version" in seen, seen)
    status, seen = installer.talk(f"sh {installer.script}", [("Your choice", "2"), ("What do you want", "\x03")])
    checks.check("second installation: another game", "NOT ASKED" not in seen and status != 0, seen)
    result = installer.install(one, port + 5)
    checks.check("second installation: directory in use", result.returncode != 0 and running(one), result.stdout + result.stderr)


def check_settings(checks, installer, one):
    port, tinymush = installer.port, os.path.join(one, "tinymush")
    result = installer.run(tinymush)
    checks.check("status", result.returncode == 0 and "v4.0.0.1" in result.stdout and "running" in result.stdout, result.stdout + result.stderr)
    result = installer.run(tinymush, "stop")
    checks.check("stop", result.returncode == 0 and not running(one), result.stderr)
    result = installer.run(tinymush, "start")
    checks.check("start", result.returncode == 0 and running(one), result.stderr)
    status, seen = installer.talk(f"set -m; {tinymush} start & wait $!", [], 30)
    checks.check("in the background of a terminal", status == 0 and "already runs" in seen, seen)
    pid = running(one)
    result = installer.run(tinymush, "configure", "--yes", "--set", "MODULE_space=y", "--set", "MODULE_bbs=n", "--set", "VISITORS_CREATE=y", "--set", "SSH_PORT=no")
    checks.check("configure", result.returncode == 0 and running(one) not in (None, pid), result.stdout + result.stderr)
    text = read_file(os.path.join(one, "game", "configs", "netmush.conf"))
    checks.check("configure: written", re.findall(r"^module\s+(\w+)", text, re.M) == ["mail", "comsys", "space"] and not re.search("^(register_site|ssh_port)", text, re.M), text)
    result = installer.run(tinymush, "configure", "--yes")
    checks.check("configure: the present values are proposed", "Nothing changed" in result.stdout, result.stdout + result.stderr)
    checks.check("configure: the game still answers", "THE-42-END" in game_says(port, "connect #1 " + PASSWORD))
    result = installer.run(tinymush, "configure", "--set", "PORT=80")
    checks.check("no terminal: refused", result.returncode != 0 and "--yes" in result.stderr, result.stderr)
    pid = running(one)
    status, seen = installer.talk(f"{tinymush} password", [("Password of God", "Another-1"), ("Again", "Another-1"), ("must stop for a moment", "y")])
    checks.check("password: changed", status == 0 and running(one) not in (None, pid) and "Another-1" not in seen, seen)
    checks.check("password: new and old", "THE-42-END" in game_says(port, "connect #1 Another-1") and not game_says(port, "connect #1 " + PASSWORD))
    result = installer.run(tinymush, "password", "--yes", TINYMUSH_PASSWORD=PASSWORD)
    checks.check("password: from the environment", result.returncode == 0 and "THE-42-END" in game_says(port, "connect #1 " + PASSWORD), result.stdout + result.stderr)


def check_updates(checks, installer, one):
    port, tinymush = installer.port, os.path.join(one, "tinymush")
    docs = os.path.join(one, "game", "docs")
    result = installer.run(tinymush, "update", "--yes")
    checks.check("update: nothing new", result.returncode == 0 and "last version" in result.stdout, result.stdout + result.stderr)
    game_says(port, "connect #1 " + PASSWORD, "@create Witness")
    write_file(os.path.join(docs, "connect.txt"), "My own screen\n")
    number = int(re.search(r"^INSTALLER_VERSION=(\d+)$", read_file(installer.script), re.M)[1])
    installer.version(2, {"install.sh": (f"INSTALLER_VERSION={number}", f"INSTALLER_VERSION={number + 1}"), "src/docs/motd.txt": ("", "New message of the day\n")})
    write_file(os.path.join(installer.repository, "src", "docs", "connect.txt"), "New screen of the version 2\n")
    status, seen = installer.talk(f"cat {installer.script} | sh", [("Your choice", ""), ("Update the game?", "")])
    checks.check("update, with the command of the installation", status == 0 and "NOT ASKED" not in seen and "updated itself" in seen and "version v4.0.0.2" in seen, seen)
    checks.check("update: new script", f"INSTALLER_VERSION={number + 1}" in read_file(tinymush))
    checks.check("update: the game runs with its data", "Witness" in game_says(port, "connect #1 " + PASSWORD, "inventory"))
    checks.check("update: texts", read_file(os.path.join(docs, "connect.txt")) == "My own screen\n" and "New message" in read_file(os.path.join(docs, "motd.txt")))
    checks.check("update: the game was saved", glob.glob(os.path.join(one, "game", "backups", "before-*", "netmush.db.FLAT")))
    checks.check("update: nothing temporary", not os.path.exists(os.path.join(one, "previous")) and not os.path.exists(os.path.join(one, ".lock")))

    pid = running(one)
    installer.version(3, {"src/netmush/core_main.c": ("#include", "#error this version cannot be built\n#include")})
    result = installer.run(tinymush, "update", "--yes")
    checks.check("version that cannot be built: the game does not notice", result.returncode != 0 and pid and running(one) == pid, result.stdout + result.stderr)

    installer.version(4, {"src/netmush/core_main.c": ("#error this version cannot be built\n", ""),
                          "src/netmush/core_signals.c": ("#include", "#include <stdlib.h>\n__attribute__((constructor)) static void refuse(void) { if (!getenv(\"NEVER\")) exit(1); }\n#include")})
    result = installer.run(tinymush, "update", "--yes")
    checks.check("version that does not start: refused", result.returncode != 0 and "previous version" in result.stderr, result.stdout + result.stderr)
    checks.check("version that does not start: the old one is back", "Witness" in game_says(port, "connect #1 " + PASSWORD, "inventory"))
    checks.check("version that does not start: status", "v4.0.0.2" in installer.run(tinymush).stdout)

    # The script does not change in this one
    installer.version(5, {"src/netmush/core_signals.c": ("static void refuse(void) {", "static void refuse(void) { return;")})
    result = installer.run(tinymush, "update", "--yes")
    checks.check("update without a new script", result.returncode == 0 and "version v4.0.0.5" in result.stdout and "updated itself" not in result.stdout, result.stdout + result.stderr)
    checks.check("update without a new script: status", "v4.0.0.5" in installer.run(tinymush).stdout and "last version" in installer.run(tinymush, "update", "--yes").stdout)


def check_import(checks, installer, one):
    port, two = installer.port + 2, os.path.join(installer.work, "two")

    def refused(name, old, *options):
        result = installer.install(two, port, "--set", "ACTION=2", "--set", "OLD=" + old, *options)
        checks.check(f"import: {name}", result.returncode != 0 and not os.path.exists(two), result.stdout[-500:] + result.stderr)

    # The version 4 does not start
    installer.git("tag", "-d", "v4.0.0.3", "v4.0.0.4")
    flat = glob.glob(os.path.join(one, "game", "backups", "before-*", "netmush.db.FLAT"))[0]
    cut, junk = (os.path.join(installer.work, name) for name in ("cut.flat", "junk.flat"))
    write_file(cut, read_file(flat)[:-60])
    write_file(junk, "This is not a game\n")
    refused("path that does not exist", os.path.join(installer.work, "nothing"))
    refused("file that is cut", cut)
    refused("file that is not a game", junk)
    refused("game that runs", one)
    checks.check("import: the old game still runs", running(one))
    installer.run(os.path.join(one, "tinymush"), "stop")
    before = content(os.path.join(one, "game"))
    result = installer.install(two, port, "--set", "ACTION=2", "--set", "OLD=" + one)
    checks.check("import", result.returncode == 0 and running(two), result.stdout + result.stderr)
    checks.check("import: data and password", "Witness" in game_says(port, "connect #1 " + PASSWORD, "inventory"))
    checks.check("import: configuration", setting(two, "mush_name") == setting(one, "mush_name") and setting(two, "database_home") == os.path.join(two, "game", "db"))
    checks.check("import: modules", re.findall(r"^module\s+(\w+)", read_file(os.path.join(two, "game", "configs", "netmush.conf")), re.M) == ["mail", "comsys", "space"])
    checks.check("import: texts", read_file(os.path.join(two, "game", "docs", "connect.txt")) == "My own screen\n")
    checks.check("import: the old game did not change", content(os.path.join(one, "game")) == before)
    checks.check("import: no copy of the database stays", not os.path.exists(os.path.join(two, "import")))

    # An archive of @backup. tbz was the extension by default, without a line in the configuration
    game_says(port, "connect #1 " + PASSWORD, "@backup")
    archives, end = [], time.time() + 60

    while not archives and time.time() < end:
        time.sleep(1)
        archives = glob.glob(os.path.join(two, "game", "backups", "netmush_*.txz"))

    old, three = os.path.join(installer.work, "old.tbz"), os.path.join(installer.work, "archived")
    shutil.copy(archives[0], old)
    result = installer.install(three, port + 6, "--set", "ACTION=2", "--set", "OLD=" + old)
    checks.check("import of an archive", result.returncode == 0 and running(three), result.stdout[-1500:] + result.stderr)
    checks.check("import of an archive: data and password", "Witness" in game_says(port + 6, "connect #1 " + PASSWORD, "inventory"))
    checks.check("import of an archive: texts", read_file(os.path.join(three, "game", "docs", "connect.txt")) == "My own screen\n")


def check_move(checks, installer, one):
    moved = os.path.join(installer.work, "moved")
    os.rename(one, moved)
    result = installer.run(os.path.join(moved, "tinymush"), "start")
    checks.check("moved game: starts", result.returncode == 0 and running(moved), result.stdout + result.stderr)
    checks.check("moved game: its place is known", moved in read_file(os.path.join(installer.work, "config", "tinymush", "installations")) and one + "\n" not in read_file(os.path.join(installer.work, "config", "tinymush", "installations")))
    checks.check("moved game: data", "Witness" in game_says(installer.port, "connect #1 " + PASSWORD, "inventory"))


def check_adopt(checks, installer, source):
    """A game installed by hand gets the command, and stays in its place."""
    hand, manager, port = os.path.join(installer.work, "byhand", "mygame"), os.path.join(installer.work, "manager"), installer.port + 6
    installer.run(os.path.join(source, "tinymush"), "stop")
    os.mkdir(os.path.dirname(hand))
    shutil.copytree(os.path.join(source, "game"), hand, symlinks=True)
    conf = os.path.join(hand, "configs", "netmush.conf")
    text = read_file(conf).replace(os.path.join(source, "game"), hand)
    text = re.sub(r"^(text_home\s.*)$", r"\1  # the texts", text, flags=re.M)
    write_file(conf, re.sub(r"^port\s.*$", f"port {port} # above the others", text, flags=re.M))
    write_file(os.path.join(hand, "docs", "mine.txt"), "My own file\n")
    write_file(os.path.join(hand, "docs", "connect.txt"), "My own screen\n")

    def files():
        return {path: data for path, data in content(hand).items() if "/db/" not in path and "/logs/" not in path}

    def adopt(*options):
        return installer.run("sh", installer.script, "--yes", "--set", "ACTION=3", "--set", "DIRECTORY=" + manager, "--set", "PACKAGES=n", "--set", "OLD=" + hand,
                             *(options or ("--repository", "file://" + installer.repository)))

    def refused(name, reason, *options):
        result = adopt(*options)
        checks.check(f"adoption: {name}", result.returncode != 0 and reason in result.stderr and not os.path.exists(manager), result.stdout[-500:] + result.stderr)

    # A stranger to the repository of the sources: another server
    other = os.path.join(installer.work, "other")
    subprocess.run(["git", "init", "-q", "--bare", other], env=installer.env, check=True)
    subprocess.run(["git", "-C", other, "fetch", "-q", "file://" + installer.repository, "refs/tags/v4.0.0.1:refs/tags/v4.0.0.1"], env=installer.env, check=True)
    subprocess.run(["./netmush", conf], cwd=hand, stdin=subprocess.DEVNULL, capture_output=True, check=True)
    os.symlink(hand, os.path.join(installer.work, "game"))
    end = time.monotonic() + 30

    while "Witness" not in (seen := game_says(port, "connect #1 " + PASSWORD, "inventory")) and time.monotonic() < end:
        time.sleep(1)

    checks.check("adoption: the old game runs", "Witness" in seen, seen)
    pid, before = running(installer.work), files()
    refused("changed server", "published version", "--repository", "file://" + other)
    write_file(conf, before[conf].decode("latin-1") + "module mine\n")
    refused("unknown module", "its module mine")
    write_file(conf, before[conf].decode("latin-1").replace(hand + "/docs", source + "/game/docs"))
    refused("other places", "text_home")
    write_file(conf, before[conf].decode("latin-1"))
    refused("directory without a game", "no game", "--set", "OLD=" + installer.repository, "--repository", "file://" + installer.repository)
    refused("game with its command", "already has its command", "--set", "OLD=" + source, "--repository", "file://" + installer.repository)
    result = adopt()
    checks.check("adoption", result.returncode == 0 and "Version:   v4.0.0.5" in result.stdout and hand in result.stdout, result.stdout + result.stderr)
    checks.check("adoption: the game did not change, nor stop", files() == before and running(installer.work) == pid, repr([path for path in set(files()) ^ set(before)]))
    refused_again = installer.run("sh", installer.script, "--yes", "--set", "ACTION=3", "--set", "DIRECTORY=" + manager + "2", "--set", "OLD=" + hand)
    checks.check("adoption: only once", "already has its command" in refused_again.stderr, refused_again.stderr)
    tinymush = os.path.join(manager, "tinymush")
    checks.check("adopted game: stop", installer.run("sh", "-c", f"cd {hand} && {tinymush} stop").returncode == 0 and not running(installer.work))
    checks.check("adopted game: start", installer.run(tinymush, "start").returncode == 0 and running(installer.work))
    installer.version(6, {"src/docs/motd.txt": ("New message", "Newer message")})
    places = read_file(os.path.join(installer.work, "config", "tinymush", "installations")).splitlines()
    choice = [place for place in places if os.path.exists(os.path.join(place, "install.conf"))].index(manager) + 1
    status, seen = installer.talk(f"sh {installer.script}", [(f"{choice}) update {hand}", str(choice)), ("Update the game?", "")], limit=300)
    checks.check("adopted game: update", status == 0 and "version v4.0.0.6" in seen, seen)
    docs = os.path.join(hand, "docs")
    checks.check("adopted game: its files", [read_file(os.path.join(docs, name))[:13] for name in ("mine.txt", "connect.txt", "motd.txt")] == ["My own file\n", "My own screen", "Newer message"] and files()[conf] == before[conf])
    checks.check("adopted game: data", "Witness" in game_says(port, "connect #1 " + PASSWORD, "inventory"))


def check_mudcore(checks, installer, repository):
    three, port = os.path.join(installer.work, "three"), installer.port + 4
    write_file(installer.env["GIT_CONFIG_GLOBAL"], read_file(installer.env["GIT_CONFIG_GLOBAL"]) + f'[url "{repository}"]\ninsteadOf = https://github.com/TinyMUSH/MudCore.git\n')
    result = installer.install(three, port, "--set", "MUDCORE=y", TINYMUSH_PASSWORD=PASSWORD)
    checks.check("MudCore: installed", result.returncode == 0, result.stdout + result.stderr)
    checks.check("MudCore: its commands work", "MudCore" in game_says(port, "connect #1 " + PASSWORD, "$help mudcore"))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--port", type=int, default=20950)
    parser.add_argument("--packages", action="store_true")
    parser.add_argument("--mudcore", metavar="REPOSITORY")
    options = parser.parse_args()

    if os.getuid() == 0:
        sys.exit("This test needs an ordinary account: as root, the installer makes one.")

    checks = Checks()

    with tempfile.TemporaryDirectory(prefix="tinymush-installer-") as work:
        work = os.path.realpath(work)
        installer = Installer(work, options.port, options.packages)
        installer.make_repository()
        one = os.path.join(work, "one")

        try:
            check_questions(checks, installer, one)
            check_settings(checks, installer, one)
            check_updates(checks, installer, one)
            check_import(checks, installer, one)
            check_move(checks, installer, one)
            check_adopt(checks, installer, os.path.join(work, "moved"))

            if options.mudcore:
                check_mudcore(checks, installer, options.mudcore)
        except (OSError, IndexError, TypeError) as failure:
            checks.failed.append(f"{type(failure).__name__}: {failure}")
        finally:
            for directory in glob.glob(os.path.join(work, "*", "game")) + [os.path.join(work, "game")]:
                pid = running(os.path.dirname(directory))

                if pid:
                    os.kill(pid, 3)

                    while running(os.path.dirname(directory)):
                        time.sleep(0.2)

    print(f"{checks.passed} passed, {len(checks.failed)} failed")

    for failure in checks.failed:
        print(f"  - {failure}")

    return 1 if checks.failed else 0


if __name__ == "__main__":
    sys.exit(main())

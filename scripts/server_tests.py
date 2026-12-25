#!/usr/bin/env python3
"""
TinyMUSH server tests: what the regression configs cannot check.

Every test starts its own server, on a copy of an installed game directory and
its own port. The original directory is never modified.

Tests:
    escapes      malformed ANSI escape sequences, before and after login
    malformed    random network input from many short connections
    passwords    old password formats, conversion, password changes
    connections  connections closed by QUIT, @boot or a piped command
    flatfile     --load-flatfile with good, missing, invalid and truncated files
    formats      text with printf() conversions, on channels and elsewhere
    shutdown     SIGTERM, restarts and crashes: nothing lost, nothing left behind
    regression   all the scripts/*.conf files (needs telnetlib3)

A test also fails if the server stops, hangs, or if AddressSanitizer reports an
error (when the server is built with -fsanitize=address).

Usage:
    python3 scripts/server_tests.py game
    python3 scripts/server_tests.py game --only escapes passwords
    python3 scripts/server_tests.py game --only regression --jobs 8
"""

import argparse
import glob
import os
import random
import re
import shutil
import signal
import socket
import subprocess
import sys
import tempfile
import threading
import time
from concurrent.futures import ThreadPoolExecutor

SCRIPTS = os.path.dirname(os.path.abspath(__file__))
GOD_PASSWORD = "potrzebie"
TIMEOUT = 20
# Last line of WHO: "2 Players logged in, 3 record, no maximum."
WHO_END = b" logged in, "
# Running a file fails while another thread is still writing its copy.
COPY_LOCK = threading.Lock()


class Failure(Exception):
    """The server did not behave as expected."""


class Server:
    """A server running on its own copy of the game directory."""

    def __init__(self, game, workdir, name, port, args=(), start=True):
        self.dir = os.path.join(workdir, name)
        self.name = name
        self.port = port
        self.process = None

        with COPY_LOCK:
            shutil.copytree(game, self.dir, symlinks=True)

        for data in ("db", "logs", "backups"):
            shutil.rmtree(os.path.join(self.dir, data), ignore_errors=True)
            os.mkdir(os.path.join(self.dir, data))

        self.config = os.path.join(self.dir, "configs", "netmush.conf")

        with open(self.config, encoding="latin-1") as f:
            text = f.read()

        # The installed configuration has absolute paths: use our copy instead.
        home = re.search(r"(?m)^binary_home\s+(\S+)", text).group(1)
        text = text.replace(home, self.dir)
        text = re.sub(r"(?m)^port\s.*", f"port {port}", text)

        with open(self.config, "w", encoding="latin-1") as f:
            f.write(text)

        if start:
            self.start(args)

    def launch(self, args=()):
        """Run the server in the foreground, without waiting for it."""
        env = dict(os.environ)
        env["ASAN_OPTIONS"] = f"detect_leaks=0:log_path={self.dir}/asan"

        with COPY_LOCK, open(os.path.join(self.dir, "output.log"), "ab") as out:
            self.process = subprocess.Popen(
                ["./netmush", "-d", *args, self.config],
                cwd=self.dir, env=env, stdin=subprocess.DEVNULL, stdout=out, stderr=out)

    def start(self, args=()):
        """Run the server and wait until it accepts connections."""
        self.launch(args)
        end = time.time() + 60

        while time.time() < end:
            if self.process.poll() is not None:
                raise Failure(f"server exited at startup (status {self.process.returncode})")

            try:
                socket.create_connection(("127.0.0.1", self.port), 1).close()
                return
            except OSError:
                time.sleep(0.1)

        raise Failure("server does not accept connections")

    def refuses_to_start(self, args):
        """True if the server exits with an error instead of starting."""
        self.launch(args)

        try:
            return self.process.wait(TIMEOUT) != 0
        except subprocess.TimeoutExpired:
            self.kill()
            return False

    def stop(self):
        """Stop the server cleanly, so that it saves its database."""
        if self.process.poll() is not None:
            raise Failure(f"server stopped by itself (status {self.process.returncode})")

        self.process.terminate()

        try:
            self.process.wait(TIMEOUT)
        except subprocess.TimeoutExpired:
            self.kill()
            raise Failure("server hangs, it does not stop") from None

    def kill(self):
        if self.process and self.process.poll() is None:
            self.process.kill()
            self.process.wait()

        # After a crash, the server starts again by itself in the background.
        try:
            with open(os.path.join(self.dir, "netmush.pid"), encoding="ascii") as f:
                pid = int(f.read())

            command = subprocess.run(["ps", "-o", "args=", "-p", str(pid)], capture_output=True, text=True, check=False)

            if self.dir in command.stdout:
                os.kill(pid, signal.SIGKILL)
        except (OSError, ValueError):
            pass

    def pid(self):
        """The current process: it changes when the server restarts itself."""
        with open(os.path.join(self.dir, "netmush.pid"), encoding="ascii") as f:
            return int(f.read())

    def sanitizer_errors(self):
        errors = set()

        for path in glob.glob(os.path.join(self.dir, "asan*")):
            with open(path, errors="replace") as f:
                text = f.read()

            for kind in re.findall(r"ERROR: AddressSanitizer: (\S+)", text):
                where = re.search(r"#\d+ \S+ in (\w+) \S*?(\w+\.c:\d+)", text)
                errors.add(f"{kind} in {where.group(1)} ({where.group(2)})" if where else kind)

        return sorted(errors)


class Client:
    """A telnet connection, reduced to what the tests need."""

    count = 0

    def __init__(self, server, login=None):
        self.sock = socket.create_connection(("127.0.0.1", server.port), TIMEOUT)

        if login:
            self.send("connect {} {}".format(*login))

    def send(self, line):
        self.sock.sendall((line if isinstance(line, bytes) else line.encode("latin-1")) + b"\n")

    def read_until(self, marker, timeout=TIMEOUT):
        """Return everything received until marker."""
        data = b""
        end = time.time() + timeout

        while marker not in data:
            self.sock.settimeout(max(0.01, end - time.time()))

            try:
                chunk = self.sock.recv(65536)
            except socket.timeout:
                raise Failure(f"no answer from the server, received {data[-200:]!r}") from None
            except OSError:
                chunk = b""

            if not chunk:
                raise Failure(f"connection closed, received {data[-200:]!r}")

            data += chunk

        return data

    def run(self, command):
        """Run a command when logged in, and return its output."""
        Client.count += 1
        marker = f"<done {Client.count}>"
        self.send(command)
        self.send("think " + marker)
        return self.read_until(marker.encode()).decode("latin-1")

    def close(self):
        self.sock.close()


def god(server):
    client = Client(server, ("#1", GOD_PASSWORD))
    client.run("think ready")
    return client


def can_login(server, name, password):
    client = Client(server, (name, password))

    try:
        # WHO works before and after login: it tells that connect was handled.
        client.send("think me=%#")
        client.send("WHO")
        return b"me=#" in client.read_until(WHO_END)
    finally:
        client.close()


class Checks:
    """Collects the results of a test."""

    def __init__(self):
        self.passed = 0
        self.failed = []

    def check(self, name, condition, detail=""):
        if condition:
            self.passed += 1
        else:
            self.failed.append(f"{name} {detail}".strip())


# ---------------------------------------------------------------------------
# Tests. Each one gets a function that creates servers, and a Checks object.
# ---------------------------------------------------------------------------

BAD_ESCAPES = ["\x1bX", "\x1b", "\x1b[31", "\x1b[", "\x1b\x1b\x1b[31m", "\x1b[1;2X"]

FUNCTIONS = """after ansipos before border center columns comp cborder decrypt delete edit elements
encrypt escape first insert iter last lcstr ldelete left ljust lpos merge mid pos rest reverse
revwords right rjust scramble secure setunion shuffle sort squish strcat stripansi strlen strmatch
strtrunc table tr translate trim ucstr wordpos words""".split()


def test_escapes(new_server, checks):
    server = new_server("main")

    for bad in BAD_ESCAPES:
        client = Client(server)
        client.send(f"OUTPUTPREFIX {bad}abc")
        client.send("WHO")
        client.read_until(WHO_END)
        checks.check(f"login screen {bad!r}", True)
        client.close()

    for flag in ("!ANSI", "ANSI", "COLOR256", "COLOR24BIT"):
        client = god(server)
        client.run(f"@set me={flag}")

        for bad in BAD_ESCAPES:
            client.run(f"say {bad}abc")
            checks.check(f"say with {flag} {bad!r}", True)

        client.close()

    client = god(server)

    for command in ("&NOTE me=", "@doing "):
        for bad in BAD_ESCAPES:
            client.run(f"{command}ab{bad}")
            checks.check(f"{command} {bad!r}", True)

    client.close()

    for function in FUNCTIONS:
        client = god(server)

        try:
            for args in ("{0}", "{0},5", "{0},1,2", "{0},20,{0}", "{0},{0}", "{0},{0},{0}", "{0},2,3,{0}"):
                calls = "".join(f"[{function}({args.format(bad + 'a')})]" for bad in BAD_ESCAPES)
                client.run(f"think {calls}")

            checks.check(function, True)
        except Failure as error:
            checks.check(f"{function}()", False, str(error))
            return
        finally:
            client.close()

    server.stop()


def test_malformed(new_server, checks):
    server = new_server("main")
    seed = 90
    rng = random.Random(seed)
    pieces = [b"connect ", b"create ", b"WHO ", b'"', b"\\", b"\xff\xfa\x18\x00", b"\xff\xf0", b"\xff\xfb\x1f",
              b"\xff\xfd", b"\r\n", b"\n", b"#1 ", b"A" * 9000, b"\x00", b"OUTPUTPREFIX ", b"OUTPUTSUFFIX ",
              b"INFO", b"QUIT", b"LOGOUT", b"\x08\x7f", b"%s%n", b"\x1b", b"\x1b[31m"]
    end = time.time() + 20
    count = 0

    while time.time() < end:
        data = b""

        for _ in range(rng.randrange(1, 25)):
            if rng.random() < 0.7:
                data += rng.choice(pieces)
            else:
                data += bytes(rng.randrange(256) for _ in range(rng.randrange(60)))

        try:
            with socket.create_connection(("127.0.0.1", server.port), TIMEOUT) as sock:
                sock.sendall(data + b"\n")
                sock.settimeout(0.02)

                try:
                    sock.recv(65536)
                except socket.timeout:
                    pass
        except ConnectionResetError:
            pass
        except OSError as error:
            raise Failure(f"connection {count} (seed {seed}): {error}") from None

        count += 1

    checks.check("server still answers", can_login(server, "#1", GOD_PASSWORD))
    server.stop()


# name: (password, value stored in the database, is it converted at login?)
OLD_PASSWORDS = {
    "Des": ("Abc12-ef", "XX.e7gOLfcm0k", True),
    "Fixedsalt": ("Sha12-longer", "$6$rounds=5000$saltsaltsaltsalt$4e2LA8zuEmp9yz8rv.xwJKYmHF.phHlk42Rr6j2TblRSNhL."
                  "hnVATR7c.c.tkZuDczsWnEi1I4aj3nAW2BoTY.", True),
    "Shasalt": ("Sha12-longer", "$6$rounds=5000$Zq8vT1mNc4Lp0RsW$DlJhhiKYcuw8dW2BPFj/TVJAdCgyCEyNqvs5tpwzwjxO0Ja"
                "COryvGyvryxpF1xRdWovS5vKo5ZhApdi4N2r5t1", False),
    "Bcrypt": ("Bcr12-longer", "$2b$12$abcdefghijklmnopqrstuuusa5NbMO3PmOhmYUBHzKQJuwzyTb/Xm", False),
    "Plain": ("Plain12-xy", "Plain12-xy", True),
    "Dollar": ("$ecret12-Ab", "$ecret12-Ab", True),
}


def dump_flatfile(server, client):
    """Stop the server and return the content of an up to date flatfile."""
    path = os.path.join(server.dir, "backups", "netmush.db.FLAT")
    client.run("@dump/flatfile")
    client.close()
    server.stop()

    with open(path, encoding="latin-1", newline="") as f:
        text = f.read()

    if not text.endswith("***END OF DUMP***\n"):
        raise Failure("the flatfile is incomplete")

    return text


def stored_password(flatfile, dbref):
    return re.search(rf'(?ms)^!{dbref}\n.*?^>5\n"([^\n]*)"\n', flatfile).group(1)


def test_passwords(new_server, checks):
    server = new_server("create")
    client = god(server)
    dbrefs = {}

    for name in [*OLD_PASSWORDS, "Broken", "Twina", "Twinb"]:
        client.run(f"@pcreate {name}=Same12-pass")
        dbrefs[name] = int(re.search(r"n=#(\d+)", client.run(f"think n=[num(*{name})]")).group(1))

    text = dump_flatfile(server, client)
    twins = [stored_password(text, dbrefs[name]) for name in ("Twina", "Twinb")]
    checks.check("random salts", twins[0] != twins[1])
    checks.check("bcrypt is used", all(re.fullmatch(r"\$2b\$\d\d\$.{53}", twin) for twin in twins), str(twins))
    god_hash = stored_password(text, 1)

    # "*0" is what a failed crypt() returns.
    for name, stored in [*((n, v[1]) for n, v in OLD_PASSWORDS.items()), ("Broken", "*0")]:
        text = re.sub(rf'(?ms)(^!{dbrefs[name]}\n.*?^>5\n")[^\n]*"', lambda m, s=stored: m.group(1) + s + '"', text, count=1)

    path = os.path.join(server.dir, "old.flat")

    with open(path, "w", encoding="latin-1", newline="") as f:
        f.write(text)

    server = new_server("old", ["--load-flatfile", path])
    checks.check("#1 can connect", can_login(server, "#1", GOD_PASSWORD))
    checks.check("#1 wrong password", not can_login(server, "#1", GOD_PASSWORD + "x"))
    checks.check("#1 hash refused", not can_login(server, "#1", god_hash))
    checks.check("failed hash refused", not can_login(server, "Broken", "*0"))

    for name, (password, stored, _) in OLD_PASSWORDS.items():
        checks.check(f"{name} wrong password", not can_login(server, name, password + "x"))

        if stored != password:
            checks.check(f"{name} hash refused", not can_login(server, name, stored))

        checks.check(f"{name} can connect", can_login(server, name, password))
        checks.check(f"{name} can connect again", can_login(server, name, password))
        checks.check(f"{name} wrong password afterwards", not can_login(server, name, password + "x"))

    client = Client(server, ("Des", OLD_PASSWORDS["Des"][0]))
    checks.check("@password wrong", "Sorry" in client.run("@password wrong=New12-pass"))
    checks.check("@password", "Password changed" in client.run(f"@password {OLD_PASSWORDS['Des'][0]}=New12-pass"))
    client.close()
    checks.check("new password works", can_login(server, "Des", "New12-pass"))
    checks.check("previous password refused", not can_login(server, "Des", OLD_PASSWORDS["Des"][0]))

    client = god(server)
    checks.check("@newpassword", "Password changed" in client.run("@newpassword Broken=Fixed12-pass"))
    checks.check("reset password works", can_login(server, "Broken", "Fixed12-pass"))
    text = dump_flatfile(server, client)

    for name, (_, stored, converted) in OLD_PASSWORDS.items():
        now = stored_password(text, dbrefs[name])
        checks.check(f"{name} conversion", now.startswith("$2b$") and now != stored if converted else now == stored, now)

    server.start()
    checks.check("password kept after a restart", can_login(server, "Plain", OLD_PASSWORDS["Plain"][0]))
    server.stop()


def test_connections(new_server, checks):
    server = new_server("main")
    client = god(server)

    for i in range(4):
        client.run(f"@pcreate Player{i}=Same12-pass")

    def player(i):
        other = Client(server, (f"Player{i}", "Same12-pass"))
        other.run("think ready")
        return other

    other = player(0)
    other.run("OUTPUTSUFFIX end")
    other.send("QUIT")
    client.run("think after QUIT")

    # The connections before and after the one that runs the command
    before = [player(i) for i in range(4)]
    booter = god(server)
    after = [player(i) for i in range(4)]

    for i in range(4):
        booter.run(f"@boot Player{i}")

    checks.check("still connected after @boot", "here" in booter.run("think here"))
    booter.close()

    # A player who closes all of their own connections, including this one
    own = [player(1) for _ in range(3)]
    own[1].send("@boot me")
    client.run("think after own @boot")

    client.run("&PROG me=@pemit %#=got %0")
    client.send("@program me=me/PROG")
    client.send("|think <piped>")
    client.read_until(b"<piped>")
    client.send("|QUIT")
    client = god(server)
    client.send("LOGOUT")
    client.send(f"connect #1 {GOD_PASSWORD}")
    checks.check("LOGOUT then connect", "me=#1" in client.run("think me=%#"))
    checks.check("center()", "123451234abc12345123" in client.run("think center(abc,20,12345)"))
    server.stop()
    del before, after


def test_flatfile(new_server, checks):
    query = "think <s=[stats()] n=[get(num(Item2)/NOTE)] p=[parent(num(Item3))] z=[pmatch(Zoe)]>"

    def content(server, command=query):
        client = god(server)
        found = re.search(r"<s=.*?>", client.run(command))
        client.close()
        return found.group(0) if found else None

    source = new_server("source")
    client = god(source)
    client.run("@pcreate Zoe=Same12-pass")

    for i in range(4):
        client.run(f"@create Item{i}")

    client.run("&NOTE Item2=hello world")
    client.run("@parent Item3=Item2")
    expected = re.search(r"<s=.*?>", client.run(query)).group(0)
    checks.check("reference content", "n=hello world" in expected and "z=#2" in expected, expected)
    text = dump_flatfile(source, client)
    files = {"missing": None, "invalid": "this is not a database\n", "truncated": text[:len(text) * 2 // 3]}
    good = os.path.join(source.dir, "good.flat")

    with open(good, "w", encoding="latin-1", newline="") as f:
        f.write(text)

    def existing(name):
        server = new_server(name)
        client = god(server)

        for i in range(8):
            client.run(f"@create Old{i}")

        client.run("&NOTE Old7=precious")
        client.close()
        server.stop()
        return server

    for name in ("empty", "existing"):
        if name == "empty":
            server = new_server(name, ["--load-flatfile", good])
        else:
            server = existing(name)
            server.start(["--load-flatfile", good])

        found = content(server)
        checks.check(f"{name}: content", found == expected, str(found))
        checks.check(f"{name}: player can connect", can_login(server, "Zoe", "Same12-pass"))
        client = god(server)
        client.run("&LATER Item3=kept")
        client.close()
        server.stop()
        server.start()
        found = content(server)
        checks.check(f"{name}: content after a restart", found == expected, str(found))
        client = god(server)
        checks.check(f"{name}: later changes kept", "v=kept" in client.run("think v=[get(num(Item3)/LATER)]"))
        client.close()
        server.stop()

    for name, data in files.items():
        path = os.path.join(source.dir, name + ".flat")

        if data is not None:
            with open(path, "w", encoding="latin-1", newline="") as f:
                f.write(data)

        server = new_server(name + "-empty", start=False)
        checks.check(f"{name}: refused without a database", server.refuses_to_start(["--load-flatfile", path]))
        checks.check(f"{name}: no database created", not os.listdir(os.path.join(server.dir, "db")))
        server = existing(name + "-existing")
        checks.check(f"{name}: refused with a database", server.refuses_to_start(["--load-flatfile", path]))
        server.start()
        client = god(server)
        checks.check(f"{name}: database intact", "v=precious" in client.run("think v=[get(num(Old7)/NOTE)]"))
        client.close()
        server.stop()


def test_formats(new_server, checks):
    """A text from a player must never be used as a printf() format."""
    server = new_server("main")
    client = god(server)
    client.run("@pcreate Joe=Same12-pass")
    client.run("@set me=NOSPOOF")
    client.run("@create Ear")
    client.run("@set Ear=PUPPET")
    client.run("drop Ear")
    client.run("@force Ear=addcom p=Public")
    client.run("addcom p=Public")
    player = Client(server, ("Joe", "Same12-pass"))
    player.run("think ready")
    text = "100%d %s %s %s %s %p %x %n %n"
    escaped = text.replace("%", "%%")

    for command in ("pub " + text, "pub :" + text, "comtitle pub=" + text, "pub hello", "allcom " + text, "say " + escaped,
                    ":" + escaped, "page Wizard=" + escaped, "@doing " + text, "whisper Wizard=" + escaped, "@emit " + escaped,
                    "&NOTE me=" + text, "@mail Wizard=" + text, "-" + text, "--"):
        player.run(command)

        for name, connection in (("sender", player), ("other", client)):
            seen = connection.run("think done")

            if name == "other" and command.startswith(("pub", "say", ":", "page", "@emit", "whisper", "allcom")):
                checks.check(f"{command!r} seen by others", text in seen, repr(seen[-300:]))

    long = "%n" * 8000
    player.run("pub " + long)
    checks.check("long message", long[:1000] in client.run("think done"))

    for command in ("@channel/header Public=" + escaped, "@cemit Public=" + text, "@cemit/noheader Public=" + text, "think [cemit(Public,lit(" + text + "))]",
                    "@attribute/access NOTE=visual", "@list attributes", "@list user_attributes", "@list functions", "@list commands"):
        client.run(command)
        checks.check(command, "x" in player.run("think x"))

    checks.check("header", text[:30] in client.run("@clist/header"))


def wait_for(condition):
    """Wait until condition() is true. Returns false if it never is."""
    end = time.time() + TIMEOUT

    while time.time() < end:
        try:
            if condition():
                return True
        except (OSError, ValueError):
            pass

        time.sleep(0.05)

    return False


def message_queues(pid):
    """Permissions of the System V message queues used by a process (Linux only)."""
    with open("/proc/sysvipc/msg", encoding="ascii") as f:
        rows = [line.split() for line in f][1:]

    return [row[2] for row in rows if str(pid) in row[5:7]]


def test_shutdown(new_server, checks):
    server = new_server("main")

    # Stop the server while it handles a disconnection: it must neither hang
    # nor lose the last change.
    for i in range(20):
        client = god(server)
        queues = message_queues(server.process.pid)
        client.run(f"&NOTE me=change {i}")
        client.close()
        time.sleep(i % 5 / 1000)
        server.stop()
        checks.check("one private message queue", queues == ["600"], str(queues))
        checks.check("queue removed after SIGTERM", not message_queues(server.process.pid))
        server.start()
        client = god(server)
        checks.check("last change saved", f"v=change {i}" in client.run("think v=[get(me/NOTE)]"))
        client.close()

    # Connections survive a restart, but the server gets a new process.
    client = god(server)

    for name, restart in (("SIGUSR1", lambda: os.kill(server.pid(), signal.SIGUSR1)),
                          ("@restart", lambda: client.send("@restart"))):
        client.run(f"&NOTE me=before {name}")
        old = server.pid()
        restart()
        client.read_until(b"Restart finished.")
        checks.check(f"{name}: change saved", f"v=before {name}" in client.run("think v=[get(me/NOTE)]"))
        checks.check(f"{name}: old queue removed", not message_queues(old))
        god(server).close()
        queues = message_queues(server.pid())
        checks.check(f"{name}: new queue", queues == ["600"], str(queues))

    old = server.pid()
    os.kill(old, signal.SIGHUP)
    checks.check("SIGHUP", "v=here" in client.run("think v=here"))
    client.send("@shutdown")
    checks.check("@shutdown", wait_for(lambda: not os.path.exists(f"/proc/{old}")))
    checks.check("queue removed after @shutdown", not message_queues(old))

    # After a crash, the server starts again by itself.
    server.start()
    god(server).close()
    old = server.pid()
    checks.check("queue before the crash", message_queues(old) == ["600"])
    os.kill(old, signal.SIGSEGV)
    checks.check("restart after a crash", wait_for(lambda: server.pid() != old))
    server.process.wait(TIMEOUT)
    client = god(server)
    checks.check("queue removed after a crash", not message_queues(old))
    client.close()


def regression_test(config):
    def test(new_server, checks):
        server = new_server("main")
        env = dict(os.environ, TINY_HOST="127.0.0.1", TINY_PORT=str(server.port), TINY_USER="#1", TINY_PASS=GOD_PASSWORD)
        result = subprocess.run([sys.executable, os.path.join(SCRIPTS, "regression_test.py"), "-c", config],
                                env=env, capture_output=True, text=True, timeout=600, check=False)
        summary = re.search(r"Summary: (\d+) OK, (\d+) failed", result.stdout)

        if not summary:
            raise Failure((result.stdout + result.stderr)[-500:])

        checks.passed += int(summary.group(1))

        if result.returncode != 0:
            checks.failed.append(result.stdout.split("Failures:")[-1].strip())

        server.stop()

    return test


TESTS = {
    "escapes": test_escapes,
    "malformed": test_malformed,
    "passwords": test_passwords,
    "connections": test_connections,
    "flatfile": test_flatfile,
    "formats": test_formats,
    "shutdown": test_shutdown,
}


def run_test(name, test, game, workdir, port):
    """Run one test. Returns its Checks object and how long it took."""
    checks = Checks()
    servers = []
    started = time.time()

    def new_server(part, args=(), start=True):
        server = Server(game, workdir, f"{name}-{part}", port + len(servers), start=False)
        servers.append(server)

        if start:
            server.start(args)

        return server

    try:
        test(new_server, checks)
    except Exception as error:  # pylint: disable=broad-except
        checks.failed.append(f"{type(error).__name__}: {error}")
    finally:
        for server in servers:
            server.kill()
            checks.failed.extend(f"{server.name}: AddressSanitizer: {e}" for e in server.sanitizer_errors())

    return checks, time.time() - started


def main():
    parser = argparse.ArgumentParser(description="TinyMUSH server tests")
    parser.add_argument("game", help="installed game directory (it is not modified)")
    parser.add_argument("--only", nargs="+", choices=[*TESTS, "regression"], default=list(TESTS),
                        help="tests to run (default: all but regression)")
    parser.add_argument("--jobs", type=int, default=5, help="tests to run at the same time (default: 5)")
    parser.add_argument("--port", type=int, default=20000, help="first port to use (default: 20000)")
    parser.add_argument("--keep", action="store_true", help="keep the server directories, to read their logs")
    args = parser.parse_args()
    game = os.path.abspath(args.game)

    if not os.path.exists(os.path.join(game, "netmush")):
        parser.error(f"{game} is not an installed game directory")

    tests = {name: TESTS[name] for name in args.only if name in TESTS}

    if "regression" in args.only:
        configs = sorted(glob.glob(os.path.join(SCRIPTS, "*.conf")), key=os.path.getsize, reverse=True)
        tests.update({os.path.basename(c)[:-5]: regression_test(c) for c in configs})

    workdir = tempfile.mkdtemp(prefix="tinymush-tests-")
    failed = 0

    try:
        with ThreadPoolExecutor(args.jobs) as pool:
            running = [(name, pool.submit(run_test, name, test, game, workdir, args.port + i * 20))
                       for i, (name, test) in enumerate(tests.items())]

            for name, future in running:
                checks, seconds = future.result()
                failed += bool(checks.failed)
                state = "FAILED" if checks.failed else "ok"
                print(f"{state:6} {name}: {checks.passed} passed, {len(checks.failed)} failed ({seconds:.0f}s)", flush=True)

                for line in checks.failed:
                    print(f"       - {line}", flush=True)
    finally:
        if args.keep:
            print(f"Server directories: {workdir}")
        else:
            shutil.rmtree(workdir, ignore_errors=True)

    print(f"{len(tests) - failed} of {len(tests)} tests passed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

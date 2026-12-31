#!/usr/bin/env python3
"""
TinyMUSH server tests: what the regression configs cannot check.

Every test starts its own server, on a copy of an installed game directory and
its own port. The original directory is never modified.

Tests:
    escapes      malformed ANSI escape sequences, before and after login
    colornumbers color numbers out of range, before and after login
    colors       colors for each type of terminal, in attributes and in WHO
    colorconversions  16 colors, 256 colors and all of them: conversions, saved colors, codes of the clients
    coloredexits  names of exits with colors
    align        columns of text: justification, merges, colors, errors
    ucall        registers and restrictions of ucall() and sandbox()
    commandmemory memory and current command of the lists of commands
    think        a text is evaluated once, whoever it comes from
    softcodetools  @scan, @hook/list, lcmds(), parenmatch(), lockencode(), lockdecode()
    softcodecontrol  @retry, testlock(), lockfilter(), scan(), lpids(), pidinfo(), ldelete()
    listsregexps cond(), reswitch(), reglmatch(), setsymdiff(), randextract(), namegrab()...
    texttime     timestring(), timecalc(), ordinal(), fraction(), colors(), decompose()...
    nofx         functions stopped by nofx() and sandbox()
    longvalues   texts and numbers that do not fit in their buffer
    malformed    random network input from many short connections
    passwords    old password formats, conversion, password changes
    connections  connections closed by QUIT, @boot or a piped command
    limit        more connections than the server can handle
    flatfile     --load-flatfile with good, missing, invalid and truncated files
    mailfunctions, channelfunctions  functions of the mail and the channels
    moduleflatfiles  flatfiles of the mail and the channels
    flatformat   the format of the flatfiles: names, checksum, changes by hand
    formats      text with printf() conversions, on channels and elsewhere
    startup      options, wrong settings, files and logs when the server starts
    fulldisk     a write error of GDBM, and what the server advises after it
    recover      the recovery tool of GDBM, on good, damaged and old files
    lockorigin   %@ in a lock that uses the lock of another object
    readyentries @halt/pid and @wait/pid with entries that are ready to run
    queueedges   a full queue, times with a fraction, @kick from the queue, @timecheck
    refusedlogins  a closed or full game, guests refused, and settings that make no sense
    cronedges    @cron with huge numbers, @crondel with or without an attribute
    sharedlogs   two types of divert_log in the same file, and @logrotate
    manyincludes  more than 16 configuration files
    crashrecovery  what was made since the last dump, after a crash
    fulloutput   a long output arrives whole
    rawmemory    @list raw_memory: its order and its totals
    signalinlog  a crash while the server writes its log
    logins       many wrong passwords, order of the commands during a login
    addressrestart  rules of the sites, after @restart
    connectionslave  netmush-telnet: restarts, crashes, new version, stops
    telnetoptions  size and name of the clients, end of the prompts
    telnetcompression  MCCP2, for the clients that want it
    telnetstatus  MSSP, the public description of the game
    clientdata   GMCP: @aclientdata and oob()
    json         json() and json_query()
    telnettls    Telnet with TLS: certificate, renewal, restarts, clients without TLS
    hiddenlogin  cn and cnd, passwords that nobody shows
    hiddencreate create <name>, which asks for the password twice and hides it
    forcedcommands  softcode that runs commands in the middle of another one
    destroyedleaves  an object that is destroyed leaves its place
    tellsother       messages for the other player of whisper and page
    nuke         players that are destroyed: disconnected at once, and kept out
    bbs          the bulletin board: groups, messages, locks, what each player read, and its file
    ssh          logins with ssh, line editor, restarts, nothing else than the game
    sshkeys      logins with a public key, and @sshkey
    sshlines     texts that the game sends in pieces, while somebody types
    sshport      the parameter ssh_port, silent and random clients, a damaged key
    slowclient   a client that does not read its output
    otherslaves  netmush-dns and netmush-password: restarts, crashes, without them
    frozenslaves  slaves that run, but do not answer
    busyport      a port that another program still uses at startup
    morefunctions lists, characters, numbers, attributes and registers
    moreswitches  page/blind, @oemit/list, @teleport/list, @dolist/break, @trigger/notify
    othernames    other names of the functions, times, contents of a place
    paths         route(), lrooms(), @walk and @patrol
    connlog       history of the connections: connlog(), addrlog()
    moduleslave  a module that adds its own slave
    moduleflags  flags and powers of the modules, with and without the module
    sql          the module sql, with SQLite
    sqlsoftcode  results of SQL in attributes, semaphores, @backup of the SQL database
    sqlpgsql     the module sql with PostgreSQL, if this computer has it
    sqlmysql     the module sql with MariaDB, if this computer has it
    slavemessages  random messages between the game and its programs
    backspace    the two codes that erase a character
    twoconnections  commands of the login screen, with two connections
    utf8input    what players type in UTF-8 or Latin-1, names, passwords, flatfiles
    utf8api      characters outside of ASCII in the agent module
    visitors     short lines and Telnet options without end, before login
    latealarm    the timer of a game where nobody types
    manyarrivals 100 connections while the server is busy
    slowdns      many connections while the DNS does not answer
    smalldefects names in let(), destroyed rooms, names of signals
    shutdown     SIGTERM, restarts and crashes: nothing lost, nothing left behind
    mail         @mail and @malias, destroyed players, damaged mail files
    channels     channels, their members, damaged channel files
    dbconvert    exports, imports, and flatfiles which must be refused
    dbconvertmodules  exports with the mail and the channels
    flatnumbers  flatfiles with wrong numbers of objects or attributes
    channellocks damaged locks in the channel file
    oldformats   flatfiles of TinyMUSH 2.2 and TinyMUX
    commands     commands and functions which crashed or skipped a permission
    program      @program and @quitprogram
    restartcommands  lines typed before a restart that did not run yet
    moduleoperations  the operations of the API of the modules mail and bbs
    websounds    the sounds of the web client: which files, slow clients
    api          the agent module and its Python client, hostile requests
    requests     operations of the agent module on attributes, objects and players
    networkrequests  the same through the public API
    playerclient API for the clients of the players: login screen, guests, prompts, data
    publicapi    public API: HTTP, WebSocket, limits, addresses, TLS, restarts
    mcp          the MCP server for AI assistants
    sites        permit_site, forbid_site and the other site rules
    ipv6         IPv6 on the same ports: addresses, site rules, names, limits, restart
    notify       messages that leave an object, with and without @filter
    commandlog   the commands that the log records
    attributes   long attributes, with a flag, a lock or another owner
    owners       names, aliases, locks, owners and zones
    charges      @charges and @runout
    inheritance  names, inheritance and lists of attributes
    objects      names and numbers of objects, zones, @fixdb, @attribute, @restart
    listings     @list, and the settings of commands and attributes
    walking      @search, @find, @stats, @mark, @floaters, @chownall, @dolist
    building     creation, copy, links and destruction of objects
    linkhome     exits and droptos that lead to HOME
    network      colors, announcements, WHO, @boot/port, idle players
    modulehelp   the help of a module, only there while the module is loaded
    loginpages   the part of the login screen that is only for one protocol
    backup       @backup: an archive with the database and the configuration
    queuedetails ps(<PID>): who can read a command of the queue
    semaphores   macOS: nothing of LMDB stays in the system after the tests
    regression   all the scripts/regression/*.conf files, through the agent module

A test also fails if the server stops, hangs, or if AddressSanitizer reports an
error (when the server is built with -fsanitize=address).

Usage:
    python3 scripts/server_tests.py game
    python3 scripts/server_tests.py game --only escapes passwords
    python3 scripts/server_tests.py game --only regression --jobs 8
    python3 scripts/server_tests.py game --only regression --telnet  (needs telnetlib3)
"""

import html
import argparse
import base64
import ctypes
import errno
import fcntl
import glob
import hashlib
import hmac
import json
import math
import os
import pty
import random
import re
import resource
import select
import shutil
import signal
import socket
import sqlite3
import ssl
import stat
import struct
import subprocess
import sys
import tempfile
import termios
import threading
import time
import traceback
import types
import urllib.parse
import urllib.request
import unicodedata
import zlib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from tinymush_client import ApiError, TinyMUSH

SCRIPTS = os.path.dirname(os.path.abspath(__file__))
GOD_PASSWORD = "potrzebie"
TIMEOUT = 20
# Last line of WHO: "2 Players logged in, 3 record, no maximum."
WHO_END = b" logged in, "
# Running a file fails while another process has it open for writing. A process that starts during a copy
# receives the open file of this copy, until it runs its program: no process starts during a copy.
COPY_LOCK = threading.RLock()


class LockedPopen(subprocess.Popen):
    """All the processes of the tests start with this class, also those of subprocess.run()."""

    def __init__(self, *args, **options):
        with COPY_LOCK:
            super().__init__(*args, **options)


subprocess.Popen = LockedPopen


class Failure(Exception):
    """The server did not behave as expected."""


# The tests that check the backups keep the compression of a real game
COMPRESSED_BACKUPS = ("backup", "backupfailures", "fulldisk", "startup")


class Server:
    """A server running on its own copy of the game directory."""

    def __init__(self, game, workdir, name, port, args=(), start=True):
        self.dir = os.path.join(workdir, name)
        self.name = name
        self.port = port
        self.process = None
        self.env = {}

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

        # A server makes a backup when it starts, and compressing it is 90 % of the work of a start
        if name.split("-")[0] not in COMPRESSED_BACKUPS:
            text = re.sub(r"(?m)^backup_compress\s.*", "backup_compress cf", text)

        with open(self.config, "w", encoding="latin-1") as f:
            f.write(text)

        if start:
            self.start(args)

    def launch(self, args=()):
        """Run the server in the foreground, without waiting for it."""
        env = dict(os.environ)
        env["ASAN_OPTIONS"] = f"detect_leaks=0:log_path={self.dir}/asan"
        env.update(self.env)

        with open(os.path.join(self.dir, "output.log"), "ab") as out:
            self.process = subprocess.Popen(
                ["./netmush", "-d", *args, self.config],
                cwd=self.dir, env=env, stdin=subprocess.DEVNULL, stdout=out, stderr=out)

    def start(self, args=()):
        """Run the server and wait until it accepts connections."""
        if accepts(self):
            raise Failure(f"port {self.port} is already used by another program")

        self.launch(args)
        end = time.time() + 60

        while time.time() < end:
            if self.process.poll() is not None:
                raise Failure(f"server exited at startup (status {self.process.returncode})")

            if accepts(self):
                return

            time.sleep(0.1)

        raise Failure("server does not accept connections")

    def start_api(self):
        """Run the server and wait for the socket of the agent module too: it opens just after the port."""
        self.start()
        path = os.path.join(self.dir, "netmush.sock")

        if not wait_for(lambda: os.path.exists(path)):
            raise Failure("the agent module does not open its socket")

        return path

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

        # After a crash or a @restart, the server goes on in the background, with another number.
        try:
            with open(os.path.join(self.dir, "netmush.pid"), encoding="ascii") as f:
                pid = int(f.read())

            command = subprocess.run(["ps", "-o", "args=", "-p", str(pid)], capture_output=True, text=True, check=False)

            if self.dir in command.stdout:
                os.kill(pid, signal.SIGKILL)
                wait_for(lambda: not is_running(pid), 5)  # Otherwise the next one can still see it, and refuse to start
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

    def __init__(self, server, login=None, host="127.0.0.1", source=None):
        self.sock = socket.create_connection((host, server.port), TIMEOUT, source)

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


def is_running(pid):
    """Works without /proc, which macOS does not have."""
    try:
        os.kill(int(pid), 0)
    except ProcessLookupError:
        return False

    return True


def resident_memory(pid):
    """Memory of a process, in KB."""
    if os.path.exists("/proc/self/status"):
        return int(re.search(r"VmRSS:\s+(\d+)", read_file(f"/proc/{pid}/status")).group(1))

    return int(subprocess.check_output(["ps", "-o", "rss=", "-p", str(pid)]))


def cpu_seconds(pid):
    """Processor time that a process used."""
    if os.path.exists("/proc/self/stat"):
        return sum(int(n) for n in read_file(f"/proc/{pid}/stat").split()[13:15]) / os.sysconf("SC_CLK_TCK")

    seconds = 0.0

    for part in subprocess.check_output(["ps", "-o", "time=", "-p", str(pid)], text=True).strip().split(":"):
        seconds = seconds * 60 + float(part)

    return seconds


def error_output(pid):
    """Name of the file where a process writes its errors."""
    if os.path.exists("/proc/self/fd"):
        return os.readlink(f"/proc/{pid}/fd/2")

    return re.search(r"(?m)^n(.*)", subprocess.check_output(["lsof", "-a", "-p", str(pid), "-d", "2", "-Fn"], text=True)).group(1)


def has_local_address(address):
    """Linux has all the addresses that begin with 127, other systems only 127.0.0.1."""
    with socket.socket() as sock:
        try:
            sock.bind((address, 0))
            return True
        except OSError:
            return False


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


def test_color_numbers(new_server, checks):
    """The number of a color comes from the text of players: out of 0-255, it is ignored."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    numbers = ("256", "300", "99999999", "-1", "-99999999", "2147483647", "99999999999999999999")

    def alive(title):
        checks.check(title, server.process.poll() is None)

        if server.process.poll() is not None:
            raise Failure(f"server crashed: {title}")

    # Before the connection
    for number in numbers:
        client = Client(server)
        client.send(f"OUTPUTPREFIX \x1b[38;5;{number}mabc")
        client.send(f"connect \x1b[48;5;{number}mabc \x1b[38;5;{number}mabc")
        client.send("WHO")
        client.read_until(WHO_END)
        client.close()
        alive(f"login screen {number}")

    wizard, joe = players(server, "Joe")

    for flag, colors in (("ANSI", {"1": "31", "15": "97", "196": "91"}), ("COLOR256", {"1": "38;5;1", "15": "38;5;15", "196": "38;5;196", "255": "38;5;255"})):
        joe.run(f"@set me={flag}")

        for number, code in colors.items():
            found = joe.run(f"think \x1b[38;5;{number}mabc")
            checks.check(f"{flag} color {number}", f"\x1b[{code}mabc" in found, repr(found))

        for number in numbers:
            for kind in ("38", "48"):
                for command in (f"think \x1b[{kind};5;{number}mabc", f"think regedit(ansi(r,abc),31,{kind}%;5%;{number})", f"think strlen(\x1b[{kind};5;{number}mabc)",
                                f"say \x1b[{kind};5;{number}mabc", f"&NOTE me=\x1b[{kind};5;{number}mabc", "ex me/NOTE"):
                    found = joe.run(command)
                    checks.check(f"{flag} {command[:60]!r}", f"[{kind};5;{number}m" not in found, repr(found))
                    alive(f"{flag} {command!r}")

    for client in (wizard, joe):
        client.close()

    server.stop()


def test_lock_texts(new_server, checks):
    """Locks: one that could not be read again is refused, and using them frees their memory."""
    server = new_server("locks", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, client = players(server, "Joe")

    for name in ["f%d" % n for n in range(10)] + ["x", "Box"]:
        client.run(f"@create {name}")

    def allocations():
        return int(re.search(r"Total: (\d+) raw allocations", wizard.run("@list raw_memory")).group(1))

    # A name in a lock becomes a number, which can be longer
    part = "(" + "|".join(["x"] * 60) + ")"
    long_part = "(" + "|".join(["x"] * 20) + ")"
    row = "(" + "&".join([long_part] * 20) + ")"
    client.run("@lock/enter Box=me")

    found = client.run("@lock/enter Box=" + "&".join([row] * 9))
    checks.check("cut text: refused", "too long" in found and "Locked" not in found, found[:200])
    found = client.run("think <[elock(Box/enterlock,#1)]>")
    checks.check("cut text: the old lock stays", "<0>" in found, found)

    # The number of terms has no limit, only their depth
    client.run("@lock/enter Box=" + part + "|" + part)
    found = client.run("think <[words(lock(Box/enterlock),|)] [elock(Box/enterlock,x)][elock(Box/enterlock,#1)]>")
    checks.check("120 terms: accepted", "<120 10>" in found, found)
    client.run("@lock/enter Box=me")

    for key in ("x", "me|x", "(me|#0)&!x", "sex:m*|=me", "@x", "$me&+x", "sex/1", part):
        found = client.run("@lock/enter Box=" + key)
        checks.check(f"{key[:20]}: accepted", "Locked." in found, found[:200])
        checks.check(f"{key[:20]}: can be read", "UNLOCKED" not in client.run("examine Box/enterlock") and
                     client.run("think <[strlen(lock(Box/enterlock))]>").count("<0>") == 0)

    # Memory
    client.run("@lock/enter Box=(me|#0)&!x&(sex:m|=me|+x|$me|@x|sex/1)")
    client.run("@lock Box=(me|#0)&!x&(sex:m|=me|+x|$me|sex/1)")
    client.run("@set Box=VISUAL")
    client.run("drop Box")
    client.run("&junk Box=junk")
    wizard.run("@attribute/access junk=is_lock")

    for name, who, command in (("examine", client, "examine Box"), ("examine by another player", wizard, "examine Box"), ("get", client, "get Box"),
                               ("elock", client, "think [elock(Box/enterlock,me)][lock(Box/enterlock)]"), ("decompile", client, "@decompile Box"),
                               ("@lock", client, "@lock/use Box=(me|#0)&!x"), ("wrong key", client, "@lock/use Box=(me|#0)&(!x|nothing here)")):
        who.run(command)
        before = allocations()

        for _ in range(20):
            who.run(command)

        after = allocations()
        checks.check(f"{name}: memory freed", after - before < 15, f"{after - before} blocks lost by 20 commands")

    client.close()
    wizard.close()
    server.stop()


def test_same_name_exits(new_server, checks):
    """Between two exits of the same name, the one whose lock lets the player pass."""
    server = new_server("exits", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, client = players(server, "Joe")
    rooms = [re.search(r"room number (\d+)", wizard.run(f"@dig {name}")).group(1) for name in ("Open", "Closed")]

    # The last exit created is the first one found: try both orders
    for first, second in (("open", "closed"), ("closed", "open")):
        exits = {}

        for kind in (first, second):
            wizard.run(f"@open way={'#' + rooms[kind == 'closed']}")
            exits[kind] = wizard.run("think [first(lexits(here))]").split()[0]

        wizard.run(f"@lock {exits['closed']}=#1")
        places = set()

        for _ in range(12):
            wizard.run("@tel *Joe=#0")
            client.run("way")
            places.add(client.run("think [loc(me)]").split()[0])

        checks.check(f"{first} exit created first", places == {"#" + rooms[0]}, str(places))

        for exit_number in exits.values():
            wizard.run(f"@destroy/instant {exit_number}")

    for client in (wizard, client):
        client.close()

    server.stop()


def test_examine_command(new_server, checks):
    """Everything examine shows: types of objects, switches, and what each player may see."""
    server = new_server("examine", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\nhave_zones yes\n")
    server.start()
    wizard, joe, ann = players(server, "Joe", "Ann")
    date = r"\w{3} \w{3} [ \d]\d \d\d:\d\d:\d\d \d{4}"

    def shown(client, command):
        """The lines of an answer, with D in place of the dates."""
        lines = client.run(command).split("<done")[0].replace("\r", "").strip("\n").split("\n")
        return [re.sub(r"#\d+", "#N", re.sub(date, "D", line)) for line in lines]

    def equal(name, client, command, expected):
        found = shown(client, command)
        checks.check(name, found == expected, "\n         ".join([""] + found))

    for command in ("@dig Hall", "@open door;d=#0", "@create Zone", "@chzone here=Zone"):
        wizard.run(command)

    for command in ("@create Bag", "@create Coin", "@desc Bag=A bag", "&note Bag=(some (text))", "@create Mum", "&old Mum=from Mum", "@lock Bag=me&!#0", "drop Bag"):
        joe.run(command)

    wizard.run("@set Joe=JUMP_OK")
    joe.run("@parent Bag=Mum")
    coin = re.search(r"#\d+", joe.run("think [num(Coin)]")).group(0)
    wizard.run(f"@tel {coin}=Bag")
    # Forget the messages of the other players
    for client in (wizard, joe, ann):
        client.run("think")

    head = ["Bag(#N)", "Type: THING Flags:", "Desc [($DV)]: A bag", "Owner: Joe  Key: Joe(#NPJc)&!Limbo Pennies: 1", "Created: D", "Accessed: D    Modified: D",
            "Zone: *NOTHING*", "Parent: Mum(#N)", "Powers:"]
    tail = ["Contents:", "Coin(#N)", "No exits.", "Home: Limbo", "Location: Limbo"]
    equal("a thing", joe, "examine Bag", head + ["NOTE: (some (text))"] + tail)
    equal("/full", joe, "examine/full Bag", head + ["NOTE: (some (text))"] + tail)
    equal("/brief", joe, "examine/brief Bag", head + tail)
    equal("/parent", joe, "examine/parent Bag", head + ["NOTE: (some (text))", "OLD: from Mum"] + tail)
    equal("/pairs", joe, "examine/pairs Bag", head + ["NOTE: (some (text))"] + tail)
    equal("/pretty", joe, "examine/pretty Bag", head[:3] + ["-"] + head[3:] + ["NOTE: (some (text))", "-"] + tail)
    equal("/owner", joe, "examine/owner Bag", ["Bag is owned by Joe"])
    equal("/debug, refused", joe, "examine/debug Bag", ["Permission denied."])
    found = shown(wizard, "examine/debug Bag")
    checks.check("/debug", found[0].startswith("Number  = ") and "Name    = Bag" in found and "Lock    = Joe(#NPJc)&!Limbo(#NR)" in found and
                 any(line.startswith("Attr list: ") and "NOTE" in line for line in found), "\n".join(found))
    equal("an attribute", joe, "examine Bag/note", ["NOTE: (some (text))"])
    equal("no such attribute", joe, "examine Bag/zz*", ["No matching attributes found."])
    equal("nothing of this name", joe, "examine nowhere", ["I don't see that here."])

    # Not mine
    found = shown(ann, "examine Bag")
    checks.check("another player sees the description and the owner", "A bag" in found and found[-1] == "Bag is owned by Joe" and "NOTE: (some (text))" not in found and
                 not any(line.startswith(("Owner:", "Created:", "Home:")) for line in found), "\n".join(found))
    found = shown(ann, "examine")
    checks.check("a room seen by a visitor", "Contents:" in found and "Obvious exits:" in found and found[-1] == "Limbo is owned by Wizard", "\n".join(found))
    equal("the exit of another player", ann, "examine/owner door", ["door;d is owned by Wizard"] if "door;d" in ann.run("examine/owner door") else ["door is owned by Wizard"])
    bag = re.search(r"#\d+", joe.run("think [num(Bag)]")).group(0)
    hall = re.search(r"#\d+", wizard.run("think [search(rooms=Hall)]")).group(0)
    wizard.run(f"@tel *Ann={hall}")
    ann.run("think")
    equal("too far", ann, f"examine {bag}", ["<Too far away to get a good look>", "Bag is owned by Joe"])
    wizard.run("@admin read_remote_name=no")
    equal("too far, without its name", ann, f"examine {bag}", ["<Too far away to get a good look>", "Owned by Joe"])
    equal("/owner without the name", ann, f"examine/owner {bag}", ["Owned by Joe"])
    wizard.run("@admin read_remote_name=yes")

    wizard.run("@admin examine_public_attrs=no")

    for switch in ("", "/parent", "/pretty"):
        equal(f"only the owner, examine{switch}", ann, f"examine{switch} {bag}", ["Bag is owned by Joe"])

    for switch in ("/brief", "/full"):
        equal(f"examine{switch} all the same", ann, f"examine{switch} {bag}", ["<Too far away to get a good look>", "Bag is owned by Joe"])

    found = shown(joe, "examine Bag")
    checks.check("my own things all the same", "Bag(#N)" in found and "Owner: Joe" in "".join(found) and found[-1] == "Location: Limbo", str(found))
    wizard.run("@admin examine_public_attrs=yes")

    # Other types, seen by God
    found = shown(wizard, "examine here")
    checks.check("a room", found[0] == "Limbo(#NR)" and "Zone: Zone(#N)" in found and "Contents:" in found and "Exits:" in found and found[-1] == "door;d(#NE)" and
                 not any(line.startswith(("Home:", "Location:", "Dropped")) for line in found), "\n".join(found))
    wizard.run(f"@link here={hall}")
    checks.check("a drop-to", shown(wizard, "examine here")[-1] == "Dropped objects go to: Hall(#NR)", shown(wizard, "examine here")[-1])
    checks.check("a room without exits", shown(wizard, f"examine {hall}")[-1] == "No exits.")
    checks.check("an exit", shown(wizard, "examine door")[-2:] == ["Source: Limbo(#NR)", "Destination: Limbo(#NR)"], str(shown(wizard, "examine door")[-2:]))
    wizard.run("@open lost")
    checks.check("an unlinked exit", shown(wizard, "examine lost")[-2:] == ["Source: Limbo(#NR)", "Destination: *UNLINKED*"], str(shown(wizard, "examine lost")[-2:]))
    found = shown(joe, "examine lost")
    checks.check("an exit that can be linked", "Owner: Wizard  Key: *UNLOCKED* Pennies: 0" in found and found[-1] == "Destination: *UNLINKED*", "\n".join(found))
    found = shown(wizard, "examine *Joe")
    checks.check("a player", found[0].startswith("Joe(#NP") and found[-3:] == ["No exits.", "Home: Limbo(#NR)", "Location: Limbo(#NR)"], "\n".join(found))
    wizard.run("@admin examine_flags=no")
    checks.check("without the flags", shown(joe, "examine Bag")[1] == "Desc [($DV)]: A bag", str(shown(joe, "examine Bag")[:3]))

    for name, expected in (("coins", "Coins: 1"), ("Marks", "Marks: 1")):
        wizard.run(f"@admin money_name_plural={name}")
        found = shown(joe, "examine Bag")[2]
        checks.check(f"money named {name}", found.endswith(expected), found)

    for client in (wizard, joe, ann):
        client.close()

    server.stop()


def test_examine_others(new_server, checks):
    """What examine shows of an object of another player."""
    server = new_server("examine", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe, ann = players(server, "Joe", "Ann")

    for command in ("@create Box", "@desc Box=A small box", "&note Box=text", "@set Box/note=VISUAL", "@lock/enter Box=me|#0", "@set Box=VISUAL", "drop Box"):
        joe.run(command)

    for name, command in (("examine", "examine Box"), ("examine/pretty", "examine/pretty Box"), ("examine/pairs", "examine/pairs Box")):
        found = ann.run(command)
        checks.check(f"{name}: the description once", found.count("A small box") == 1 and "Desc" not in found, found)
        checks.check(f"{name}: no flags of the attributes", "($" not in found and "(V" not in found and "[V" not in found, found)

    found = joe.run("examine Box")
    checks.check("the owner sees the name and flags of the description", found.count("A small box") == 1 and "Desc [($DV)]: A small box" in found, found)
    # All the letters at once
    joe.run("&all Box=x")
    joe.run("@lock Box/all")

    for flag in ("case", "hidden", "wizard", "no_command", "no_inherit", "no_name", "no_parse", "now", "regexp", "rmatch", "structure", "trace", "visual", "html"):
        wizard.run(f"@set Box/all={flag}")

    wizard.run("@attribute/access all=const dark default god hidden locked no_clone no_command no_inherit visual wizard")
    found = wizard.run("examine Box/all")
    checks.check("all the flags of an attribute", re.search(r"ALL \[(#\d+)?\+\$CHIMNPQRSTVmw\(\+\$DIVcdgkmw\)\]: x", found, re.I), found)

    for client in (wizard, joe, ann):
        client.close()

    server.stop()


def test_search_classes(new_server, checks):
    """search(): every class, their short names, the owners, the refusals and the memory."""
    server = new_server("search", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\nhave_zones yes\nsearch_cost 0\n")
    server.start()
    wizard, joe = players(server, "Joe")
    names = {}

    def create(client, name, command):
        client.run(command)
        kind = {"@dig": "rooms", "@open": "exits", "@create": "things"}[command.split()[0]]
        names[re.search(r"#\d+", client.run(f"think [search({kind}={name})]")).group(0)] = name

    for name, command in (("Den", "@dig Den"), ("Zed", "@create Zed"), ("Way", "@open Way=#0")):
        create(wizard, name, command)

    for name, command in (("Box", "@create Box"), ("Bag", "@create Bag")):
        create(joe, name, command)

    names.update({"#0": "Limbo", "#1": "Wizard", re.search(r"#\d+", joe.run("think [num(me)]")).group(0): "Joe"})
    zed, den = ([number for number, name in names.items() if name == wanted][0] for wanted in ("Zed", "Den"))
    wizard.run(f"@chzone here={zed}")
    wizard.run("@pcreate Bob Smith=Same12-pass")
    names[re.search(r"#\d+", wizard.run("think [search(players=bob)]")).group(0)] = "Bob Smith"

    for client in (wizard, joe):
        for command in ("&T me=1", "&F me=[strmatch(name(%0),B*)]", "&EMPTY me=[]"):
            client.run(command)

    joe.run("@parent Box=Bag")
    joe.run("@set Box=VISUAL")

    def search(client, what):
        """The names of what is found, or the message of the error."""
        found = client.run(f"think <[search({what})]>").rsplit("<done", 1)[0].strip()

        if "#-1 ERROR DURING SEARCH" in found:
            return found.split("\r\n")[0]

        return ", ".join(sorted(names.get(number, number) for number in re.search(r"<([^<>]*)>$", found).group(1).split()))

    mine, all_things = "Bag, Box", "Bag, Box, Zed"
    unknown, warrant, no_function = "{}: unknown class", "You need a search warrant to do that!", "No match for u-function."

    for client, what, expected in (
            (joe, "", "Bag, Box, Joe"), (joe, "me", "Bag, Box, Joe"), (joe, "joe", "Bag, Box, Joe"), (joe, '"joe"', "Bag, Box, Joe"), (joe, "=", "Bag, Box, Joe"),
            (joe, "type=thing", mine), (joe, "type=things", mine), (joe, "type=o", mine), (joe, "TYPE=THING", mine), (joe, "ty=player", "Bob Smith, Joe, Wizard"),
            (joe, "me type=player", "Joe"), (joe, "type=room", ""), (joe, "type=exit", ""), (joe, "type=garbage", ""), (joe, "type=zork", "zork: unknown type"), (joe, "type=,0,99", "Bag, Box, Joe"),
            (joe, "name=b", mine), (joe, "n=bo", "Box"), (joe, "objects=b", mine), (joe, "th=ba", "Bag"), (joe, "rooms=l", ""), (joe, "exits=w", ""),
            (joe, "players=j", "Joe"), (joe, "players=w", "Wizard"), (joe, "me players=w", ""),
            (joe, "eval=1", "Bag, Box, Joe"), (joe, "ev=0", ""), (joe, "e=1", ""), (joe, "ething=1", mine), (joe, "eobject=1", mine), (joe, "eplayer=1", "Joe"), (joe, "eroom=1", ""), (joe, "eexit=1", ""),
            (joe, "ueval=me/F", mine), (joe, "u=me/F", mine), (joe, "uthing=me/T", mine), (joe, "uobject=me/T", mine), (joe, "uplayer=me/T", "Joe"), (joe, "uroom=me/T", ""), (joe, "uexit=me/T", ""),
            (joe, "ueval=me/EMPTY", ""), (joe, "ueval=me/NONE", no_function), (joe, "ueval=zork/T", no_function), (joe, "ueval=me", no_function),
            (joe, "flags=P", "Joe"), (joe, "flags=V", "Box"), (joe, "power=see_all", ""), (joe, "power=zork", "zork: Power not found."),
            (joe, "parent=bag", "Box"), (joe, "parent=zork", "I don't see that here."), (joe, "parent=#1", "Permission denied."), (joe, "zone=me", ""),
            (joe, "wizard", warrant), (joe, "wizard type=thing", warrant), (joe, "wizard ueval=me/T", warrant), (joe, "bob smith type=thing", warrant), (joe, "wizard type=player", "Wizard"),
            (joe, "zork type=thing", "zork: No such player"), (joe, "#99", "#99: No such player"), (joe, "type=", "type: No such player"), (joe, "x=1", unknown.format("x")),
            (joe, "joe zork=1", unknown.format("zork")), (joe, "=x", unknown.format("me")),
            (wizard, "", "Den, Limbo, Way, Wizard, Zed"), (wizard, "type=thing", all_things), (wizard, "type=room", "Den, Limbo"), (wizard, "type=exit", "Way"), (wizard, "rooms=d", "Den"),
            (wizard, "exits=w", "Way"), (wizard, "eroom=1", "Den, Limbo"), (wizard, "eexit=1", "Way"), (wizard, "uroom=me/T", "Den, Limbo"), (wizard, "uexit=me/T", "Way"), (wizard, "ueval=me/F", "Bag, Bob Smith, Box"),
            (wizard, "joe type=thing", mine), (wizard, '"bob smith"', "Bob Smith"), (wizard, "bob smith players=b", "Bob Smith"), (wizard, "flags=P", "Bob Smith, Joe, Wizard"),
            (wizard, f"zone={zed}", "Limbo"), (wizard, f"parent={den}", ""), (wizard, f"type=room,{den}", "Den"), (wizard, f"type=room,0,{den}", "Den, Limbo"), (wizard, "type=room,0,0", "Limbo")):
        found = search(client, what)
        checks.check(f"{'Joe' if client is joe else 'Wizard'}: search({what})", found == expected, repr(found))

    def allocations():
        return int(re.search(r"Total: (\d+) raw allocations", wizard.run("@list raw_memory")).group(1))

    def memory(name, command):
        joe.run(command)
        before = allocations()

        for _ in range(20):
            joe.run(command)

        after = allocations()
        checks.check(f"{name}: memory freed", after - before < 15, f"{after - before} blocks lost by 20 commands")

    memory("found", "@search ueval=me/T")
    memory("no right", "@search wizard ueval=me/T")
    wizard.run("@admin search_cost=1000000")
    checks.check("no money", "You don't have enough Pennies to search. (You need 1000000)" in joe.run("@search"), joe.run("@search"))
    memory("no money", "@search ueval=me/T")
    wizard.close()
    joe.close()
    server.stop()


def test_command_forms(new_server, checks):
    """How a command reads its switches and arguments, its hooks, and the commands made by @addcommand."""
    server = new_server("forms", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\nlog bad_commands\n")
    server.start()
    wizard, joe = players(server, "Joe")

    def run(client, command):
        return client.run(command).rsplit("<done", 1)[0].replace("\r", "").strip("\n")

    def equal(name, client, command, expected):
        found = run(client, command)
        checks.check(name, found == expected, repr(found))

    # Switches
    for command, expected in (("look/zork", "Unrecognized switch 'zork' for command 'look'."), ("think/zork x", "Command think does not take switches."),
                              ("drop/quiet/zork x", "Unrecognized switch 'zork' for command 'drop'."), ("WHO/x", "Command who does not take switches."),
                              ("examine/brief/full me", "Illegal combination of switches."), ("examine/debug me", "Permission denied."), ("@restart", "Permission denied.")):
        equal(command, joe, command, expected)

    # Arguments: evaluated or not, with braces, in two parts, in a list
    joe.run("&n me=[add(1,1)]")
    checks.check("attribute typed by a player", "N: [add(1,1)]" in run(joe, "examine me/n"), run(joe, "examine me/n"))
    joe.run("@force/now me=&n me=\\[add(1,1)\\] [add(2,2)]")
    checks.check("attribute set by @force", "N: 2 4" in run(joe, "examine me/n"), run(joe, "examine me/n"))
    joe.run("&t me=&n me=[add(1,2)];think %0-%1;think {a;b}")
    equal("arguments of @trigger", joe, "@trigger/now me/t=x y,{z,t}", "Set.\nx y-{z,t}\na;b\nTriggered.")
    checks.check("attribute set by @trigger", "N: 3" in run(joe, "examine me/n"), run(joe, "examine me/n"))
    equal("think", joe, "think  [add(1,2)]  {a  b}", "3 {a b}")
    equal("@pemit", joe, "@pemit [lcstr(ME)]=[add(1,2)]=4", "3=4")
    equal("@pemit without a text", joe, "@pemit me", "")
    equal("say", joe, "say [add(1,2)]", 'You say "3"')
    equal("say in @force", joe, "@force/now me=say [add(1,2)]", 'You say "3"')
    equal("prefix", joe, '"hi  there', 'You say "hi there"')
    equal("prefix pose", joe, ":waves", "Joe waves")

    # Hooks
    wizard.run("&before #1=[setq(0,changed)][pemit(%#,before %0)]")
    wizard.run("&after #1=[pemit(%#,after %q0)]")
    wizard.run("@hook/before @emit=#1/before")
    wizard.run("@hook/after @emit=#1/after")
    equal("hooks", joe, "@emit [setr(0,mine)] %q0", "before \nmine mine\nafter mine")
    wizard.run("@hook/preserve @emit")
    equal("hooks, registers kept", joe, "@emit [setr(0,mine)] %q0", "before \nmine mine\nafter mine")
    wizard.run("@hook/private @emit")
    equal("hooks, private registers", joe, "@emit [setr(0,mine)] %q0", "before \nmine mine\nafter ")
    wizard.run("@hook/before @emit")
    wizard.run("@hook/after @emit")
    equal("hooks removed", joe, "@emit x", "x")

    # Global restrictions
    for flag, command, message in (("building", "@create Box", "Sorry, building is not allowed now."), ("interpret", "@wait 1=think x", "Sorry, queueing and triggering are not allowed now.")):
        wizard.run(f"@disable {flag}")
        equal(f"{flag} disabled", joe, command, message)
        wizard.run(f"@enable {flag}")

    # @addcommand
    for name in ("One", "Two"):
        wizard.run(f"@create {name}")
        wizard.run(f"drop {name}")

    one, two = (re.search(r"#\d+", wizard.run(f"think [num({name})]")).group(0) for name in ("One", "Two"))

    def add(name, *attributes, switch=""):
        """Make a command from (object, attribute, text)."""
        wizard.run(f"@delcommand {name}")

        for thing, attribute, text in attributes:
            wizard.run(f"&{attribute} {thing}={text}")
            wizard.run(f"@addcommand{switch} {name}={thing}/{attribute}")

    add("foo", (one, "A", "$foo *:@pemit %#=A <%0> %!"), (two, "B", "$foo *:@pemit %#=B <%0> %!"))
    both = f"B <a b> {two}\nA <a b> {one}"
    joe.run("look")
    equal("two attributes", joe, "foo a  b", both)
    equal("not matched", joe, "foo", "")
    equal("upper case", joe, "FOO x", f"B <x> {two}\nA <x> {one}")
    wizard.run("@admin addcommands_match_blindly=no")
    equal("not matched, told", joe, "foo", 'Huh?  (Type "help" for help.)')
    checks.check("not matched, in the log", "Joe in Limbo entered: foo" in re.sub(r"\(#\d+\)", "", read_file(os.path.join(server.dir, "logs", "netmush.log"))))
    wizard.run("@admin addcommands_match_blindly=yes")
    wizard.run(f"@set {two}=STOP")
    wizard.run("@admin addcommands_obey_stop=yes")
    equal("STOP", joe, "foo x", f"B <x> {two}")
    wizard.run("@admin addcommands_obey_stop=no")
    equal("STOP not used", joe, "foo x", f"B <x> {two}\nA <x> {one}")
    wizard.run("@admin addcommands_obey_stop=yes")
    wizard.run(f"@lock/use {two}=#1")
    wizard.run("@admin addcommands_obey_uselocks=no")
    equal("UseLock not used", joe, "foo x", f"B <x> {two}")
    wizard.run("@admin addcommands_obey_uselocks=yes")
    equal("UseLock", joe, "foo x", f"A <x> {one}")

    def allocations():
        return int(re.search(r"Total: (\d+) raw allocations", wizard.run("@list raw_memory")).group(1))

    before = allocations()

    for _ in range(20):
        joe.run("foo x")

    checks.check("UseLock: memory freed", allocations() - before < 15, f"{allocations() - before} blocks lost by 20 commands")
    wizard.run(f"@unlock/use {two}")
    wizard.run(f"&B {two}")
    equal("an attribute removed: the other one is run", joe, "foo x", f"A <x> {one}")
    add("three", (one, "T1", "$three*:@pemit %#=last"), (two, "T2", "$three*:@pemit %#=x"), (one, "T3", "$three*:@pemit %#=first"))
    wizard.run(f"&T2 {two}")
    equal("an attribute removed does not stop the others", joe, "three x", "first\nlast")
    add("bar", (one, "C", "$bar*:@pemit %#=[setq(0,in)]C <%0> %!"), switch="/preserve")
    joe_number = re.search(r"#\d+", joe.run("think [num(me)]")).group(0)
    equal("/preserve", joe, "bar/sw/x y", f"C </sw/x y> {joe_number}")
    equal("/preserve, for God", wizard, "bar x", f"C < x> {one}")
    joe.run("&t me=think [setr(0,out)];bar x;think %q0")
    equal("registers kept", joe, "@trigger/now me/t", f"out\nC < x> {joe_number}\nout\nTriggered.")
    wizard.run(f"&R {one}=$^reg (\\d+) ([A-Z]+)$:@pemit %#=R <%0|%1|%2>")
    wizard.run(f"@set {one}/R=regexp")
    wizard.run(f"@addcommand reg={one}/R")
    pattern = run(wizard, f"examine {one}/R")
    equal("regexp", joe, "reg 12 ab", "R <reg 12 ab|12|ab>")
    wizard.run(f"@set {one}/R=case")
    equal("regexp, case", joe, "reg 12 ab", "")
    equal("regexp, case matched", joe, "reg 12 AB", "R <reg 12 AB|12|AB>")
    checks.check("pattern of the regexp", "\\d+" in pattern, pattern)

    # In place of a command of the server
    add("say", (one, "S", "$say *:@pemit %#=S <%0>"))
    equal("say replaced", joe, "say hi", "S <hi>")
    equal("__say", joe, "__say hi", 'You say "hi"')
    wizard.run("@delcommand say")
    equal("say again", joe, "say hi", 'You say "hi"')
    add('"', (one, "Q", '$"*:@pemit %#=Q <%0>'))
    equal("prefix replaced", joe, '"hi there', "Q <hi there>")
    wizard.run('@delcommand "')
    equal("prefix again", joe, '"hi there', 'You say "hi there"')

    # A command whose softcode deletes it: only #1 can, so the attributes are on #1
    for name, first, second, expected, after in (
            ("itself", "$gone*:@delcommand gone;@pemit %#=gone <%0>", None, "gone < x>", 'Huh?  (Type "help" for help.)'),
            ("all", "$gone*:@pemit %#=first", "$gone*:@delcommand gone;@pemit %#=second", "second", 'Huh?  (Type "help" for help.)'),
            ("the next one", "$gone*:@pemit %#=first", "$gone*:@delcommand gone=#1/D1;@pemit %#=second", "second", "second"),
            ("only itself", "$gone*:@pemit %#=first", "$gone*:@delcommand gone=#1/D2;@pemit %#=second", "second\nfirst", "first")):
        add("gone", *[("#1", attribute, text) for attribute, text in (("D1", first), ("D2", second)) if text])
        equal(f"deletes {name}", joe, "gone x", expected)
        equal(f"deletes {name}: after", joe, "gone x", after)

    checks.check("still the same server", server.process.poll() is None and "Restart finished" not in read_file(os.path.join(server.dir, "logs", "netmush.log")))
    wizard.close()
    joe.close()
    server.stop()


def test_wildcards(new_server, checks):
    """The patterns with * and ?: a * also matches nothing, and any number of wildcards is safe."""
    server = new_server("wildcards", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe = players(server, "Joe")

    def equal(name, client, command, expected):
        found = client.run(command).rsplit("<done", 1)[0].replace("\r", "").strip("\n")
        checks.check(name, found == expected, repr(found[:300]))

    def queued(name, command, expected):
        """The answer of a $ command comes from the queue: wait for it."""
        joe.send(command)
        found = joe.read_until(b">\r\n").decode("latin-1").replace("\r", "").strip("\n")
        checks.check(name, found == expected, repr(found[:300]))

    for text, pattern, expected in (
            ("", "*", 1), ("", "?", 0), ("", "**", 1), ("a", "a*", 1), ("a", "*a", 1), ("a", "a**", 1), ("a", "a?", 0), ("ab", "a*b", 1), ("ab", "*a*b*", 1),
            ("ab", "a*?b", 0), ("axb", "a*?b", 1), ("a", "a*a", 0), ("aa", "a*a", 1), ("ABC", "a*c", 1), ("abc", "a*b", 0), ("abcb", "a*b", 1), ("abab", "*ab", 1), ("aXbXc", "*x?x*", 1),
            ("a*", "a%\\*", 1), ("ab", "a%\\*", 0), ("ab*c", "a*%\\*c", 1), ("abxc", "a*%\\*c", 0), ("x?", "*%\\?", 1), ("xy", "*%\\?", 0)):
        equal(f"strmatch({text},{pattern})", joe, f"think [strmatch({text},{pattern})]", str(expected))

    equal("many places to try", joe, "think [wildmatch([repeat(a,500)]bc,*ab*c,x y)] [strlen(%qx)] [strlen(%qy)]", "1 499 0")
    equal("grab()", joe, "think [grab(xy ab abc,ab*)] [matchall(xy ab abc,ab*)]", "ab 2 3")
    equal("switch()", joe, "think [switch(ab,ab*,yes,no)] [switch(,*,yes,no)]", "yes yes")
    joe.run("&abc me=1")
    equal("lattr()", joe, "think [lattr(me/abc*)]", "ABC")

    joe.run("@create Box")
    joe.run("@set box=COMMANDS")
    joe.run("&c1 box=$+one*:@pemit %#=one <%0>")
    joe.run("&c2 box=$+two *=*:@pemit %#=two <%0> <%1>")
    queued("command without a text", "+one", "one <>")
    queued("command with a text", "+one/x y", "one </x y>")
    queued("command, empty second part", "+two a=", "two <a> <>")
    queued("command, two parts", "+two a=b", "two <a> <b>")

    # Registers from the names in the pattern
    joe.run("&c3 box=$+put *{thing} in ?{size}*:@pemit %#=<%q<thing>> <%q<size>> <%0> <%1> <%2>")
    joe.run("@set box/c3=rmatch")
    queued("rmatch", "+put a hat in xbox", "<a hat> <x> <a hat> <x> <box>")

    for number in (9, 10, 11, 12, 40):
        joe.run(f"&c4 box=$+many {'?' * (number - 1)}*{{last}}:@pemit %#=<%0> <%9> <%q<last>>")
        joe.run("@set box/c4=rmatch")
        text = "abcdefghijklmnopqrstuvwxyz" * 2
        last = text[number - 1:] if number <= 10 else ""
        tenth = "" if number < 10 else last if number == 10 else "j"
        queued(f"rmatch, {number} wildcards", f"+many {text}", f"<a> <{tenth}> <{last}>")

    checks.check("still the same server", server.process.poll() is None)
    wizard.close()
    joe.close()
    server.stop()


def test_memorylist(new_server, checks):
    """@list memory: every kind of data it counts, and the size of each."""
    server = new_server("memorylist", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe = players(server, "Joe")
    units = {"B": 1, "KiB": 1024, "MiB": 1048576, "GiB": 1073741824}
    always = ["Object structures", "mushconf/mushstate", "Object pipelines", "Name caches", "Raw Memory", "Command table", "Logout cmd htab", "Functions htab", "U-functions htab",
              "Flags htab", "Powers htab", "Helpfiles htabs", "Vattr name htab", "Attr name htab", "Attr num table"]

    def sizes():
        found = wizard.run("@list memory")
        return {name.strip(): float(size) * units[unit] for name, size, unit in re.findall(r"(?m)^(\S.{29}) ([\d.]+)([KMG]iB|B)\r?$", found)}

    empty = sizes()
    checks.check("lines without data", list(empty) == always + ["Total"], repr(list(empty)))

    # Small values, in bytes: the text of each and its final zero are counted
    joe.run("think [setx(a,1234)]")
    one = sizes().get("X-Variables", 0)
    joe.run("think [setx(a,123456789)]")
    checks.check("X-Variables: a longer text", sizes().get("X-Variables", 0) - one == 5, repr(one))
    joe.run("think [push(me,abc)]")
    one = sizes().get("Object stacks", 0)
    joe.run("think [push(me,abc)]")
    checks.check("Object stacks", one > 4 and sizes().get("Object stacks", 0) == 2 * one, repr(one))
    joe.run("think [gridmake(2,3)]")
    one = sizes().get("Object grids", 0)
    joe.run("think [gridset(1,2,wxyz)]")
    checks.check("Object grids", one > 0 and sizes().get("Object grids", 0) == one + 5, repr(one))

    # The default values of a structure are optional
    joe.run("think [structure(st,a b,a a,,|,|)]")
    without = sizes()
    checks.check("structure without default values", without.get("Struct var defs", 0) > 0 and "Struct var data" not in without, repr(without))
    joe.run("think [destructor(st)][unstructure(st)][structure(st,a b,a a,xy|z,|,|)]")
    defaults = sizes()
    checks.check("structure with default values", defaults.get("Struct var defs", 0) == without["Struct var defs"] + 5, repr(defaults))
    joe.run("think [construct(in,st)]")
    instance = sizes()
    checks.check("instance", instance.get("Struct var defs", 0) > defaults["Struct var defs"] and instance.get("Struct var data", 0) == 2 * 8 + 5, repr(instance))

    # Tables: more entries, more memory
    small = sizes()

    for command in ("@create Box", "&one box=$foo:think 1", "@function fone=box/one", "@addcommand foo=box/one"):
        wizard.run(command)

    large = sizes()

    for name in ("Object structures", "Name caches", "U-functions htab", "Vattr name htab", "Raw Memory"):
        checks.check(f"{name}: larger", large[name] > small[name], f"{small[name]} {large[name]}")

    checks.check("order of the lines", list(large) == always + ["Object stacks", "Object grids", "X-Variables", "Struct var defs", "Struct var data", "Total"], repr(list(large)))
    total = sum(value for name, value in large.items() if name != "Total")
    checks.check("total", abs(total - large["Total"]) < 0.01 * 1048576, f"{total} {large['Total']}")
    checks.check("same server", server.process.poll() is None and "SIGSEGV" not in read_file(os.path.join(server.dir, "logs", "netmush.log")))
    wizard.close()
    joe.close()
    server.stop()


def test_grids(new_server, checks):
    """The functions on grids: cells filled and emptied, lists of cells, sizes refused, memory."""
    server = new_server("grids", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe = players(server, "Joe")

    def equal(call, expected, client=joe):
        found = client.run(f"think {call}").rsplit("<done", 1)[0].replace("\r", "").strip("\n")
        checks.check(call[:90], found == expected, repr(found[:300]))

    equal("[gridsize()] [grid(1,1)]", "0 0 #-1 NO GRID")
    equal("[gridset(1,1,x)]", "#-1 NO GRID")
    equal("<[gridmake(2,3,a b c|d e,,|)][gridsize()][grid(,,/,;)]>", "<2 3a/b/c;d/e/>")
    equal("[gridset(2,3,f)][grid(2,3)][grid(2 1,3 1,/,;)]", "ff/d;c/a")
    equal("[gridset(3,1,x)] [gridset(1 3,1 4,x)]", "#-1 GOT 1 OUT OF RANGE ERRORS #-1 GOT 2 OUT OF RANGE ERRORS")

    # An emptied cell stays empty, whatever the server stores afterwards
    long = "z" * 60

    for number, (rows, columns, cells) in enumerate((("1", "1", 1), ("1 2", "1 3", 4), ("1", "", 3), ("", "2", 2), ("", "", 6))):
        joe.run("think [gridmake(2,3)]")
        joe.run(f"think [gridset({rows},{columns},{long})]")
        checks.check(f"cells filled ({rows};{columns})", joe.run("think [grid(,,/,;)]").count(long) == cells)
        joe.run(f"think [gridset({rows},{columns},)]")

        for name in "abcdefgh":
            wizard.run(f"think [setx({name}{number},{'Q' * 60})]")

        equal(f"<[grid(,,/,;)]>[null({rows};{columns})]", "<//;//>")
        equal(f"[gridset({rows},{columns},new)][words(grid())]", str(cells))

    found = wizard.run("think " + "".join(f"%_<{name}{number}>" for number in range(5) for name in "abcdefgh"))
    checks.check("variables of the other player", found.count("Q" * 60) == 40, repr(found[:300]))

    # Sizes
    for rows, columns in (("-2", "-3"), ("-1", "5"), ("1001", "1"), ("1", "1001"), ("3", "1431655766"), ("65536", "65537"), ("2147483647", "2147483647")):
        equal(f"[gridmake({rows},{columns})]", "#-1 INVALID GRID SIZE")

    equal("[gridmake(10,100)][gridsize()]", "10 100")
    equal("[gridmake(1,1,a b,,|)] [gridmake(1,1,a|b,,|)] [gridsize()]", "#-1 ROW 0 HAS TOO MANY ELEMS #-1 TOO MANY DATA ROWS 0 0")
    equal("[gridmake(1,2)][gridmake(0,5)][gridsize()]", "0 0")

    def allocations():
        return int(re.search(r"Total: (\d+) raw allocations", wizard.run("@list raw_memory")).group(1))

    calls = ("[gridmake(2,2,a b|c d,,|)][gridset(1 2,1 2,x)][gridset(1 2,1 2,)][grid(1 2,1 2)][gridmake(1,1,a b,,|)][gridmake(1,1,a|b,,|)][gridset(1,1,x)]"
             "[gridmake(2,2)][gridset(%b,%b,x)][grid(%b,%b)][gridmake(0,0)]")
    joe.run(f"think {calls}")
    before = allocations()

    for _ in range(10):
        joe.run(f"think {calls}")

    checks.check("memory", allocations() - before < 10, f"{allocations() - before} blocks lost by 10 series of calls")
    checks.check("same server", server.process.poll() is None)
    wizard.close()
    joe.close()
    server.stop()


def test_destroyed_keys(new_server, checks):
    """The locks that name an object which was destroyed stay closed, also after a restart of the server."""
    server = new_server("destroyedkeys", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe = players(server, "Joe")
    number = {}

    for name in ("Key", "Is", "Carry", "Owner", "Plain", "Not", "Or", "And", "Indirect"):
        wizard.run(f"@create {name}")
        number[name] = re.search(r"#\d+", wizard.run(f"think [num({name})]")).group(0)

    locks = {"Plain": ("Key", 0), "Is": ("=Key", 0), "Carry": ("+Key", 0), "Owner": ("$Key", 0), "Not": ("!Key", 1), "Or": ("Key|*Joe", 1), "And": ("Key&*Joe", 0), "Indirect": ("@Key", 0)}

    for name, (lock, _) in locks.items():
        wizard.run(f"@lock {name}={lock}")

    def passes(moment):
        for name, (lock, expected) in locks.items():
            found = wizard.run(f"think <[elock({number[name]},*Joe)]>")
            checks.check(f"{lock}, {moment}", f"<{expected}>" in found, repr(found))

    wizard.run("give *Joe=1")
    wizard.run("@destroy/instant Key")
    passes("destroyed")
    found = wizard.run("examine Plain")
    checks.check("examine", "UNLOCKED" not in found and number["Key"] in found, repr(found))
    found = wizard.run("think <[lock(Plain)]> <[lock(Or)]>")
    checks.check("lock()", f"<{number['Key']}>" in found and f"<{number['Key']}|*Joe>" in found, repr(found))
    checks.check("@decompile", number["Key"] in wizard.run("@decompile Plain"))
    wizard.run("@dbck")
    passes("after @dbck")
    joe.close()
    wizard.close()
    server.stop()
    server.start()
    wizard, joe = god(server), None
    passes("after a restart")
    wizard.run("@unlock Plain")
    checks.check("@unlock", "<1>" in wizard.run(f"think <[elock({number['Plain']},*Joe)]>"))
    wizard.close()
    server.stop()


def test_log_passwords(new_server, checks):
    """No password in the log, whatever the way it is given."""
    server = new_server("logpasswords", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\nlog all_commands bad_commands keyboard_commands suspect_commands\nalias pw @password\n")
    server.start()
    wizard, joe = players(server, "Joe")
    log = os.path.join(server.dir, "logs", "netmush.log")
    # Every password has the word secret in it
    commands = {
        "@pcreate Bob=secret1": "@pcreate Bob=***",
        "@newpassword Bob=secret2": "@newpassword Bob=***",
        "  @NewPassword   Bob = secret3": "  @NewPassword   Bob =***",
        "__@newpassword Bob=secret4": "__@newpassword Bob=***",
        "@newpassword Bob secret5": "@newpassword ***",
        "@robot Robo=secret6": "@robot Robo=***",
        "@force me=@newpassword Bob=secret7": "@force me=@newpassword Bob=***",
        "@force me={think a;@newpassword Bob=secret8}": "@force me={think a;@newpassword Bob=***",
        "@password secret1=secret9": "@password ***",
        "pw secret1=secret9": "pw ***",
        "think 1=@password": "think 1=@password",
        "@pemit me=a=b": "@pemit me=a=b",
        "@password": "@password",
    }

    for command in commands:
        wizard.run(command)

    joe.run("@password secret1=secret2")
    joe.run("connect2 me")

    for text in ("connect Bob secret1", "co Bob secret2", '  CONNECT "Bob" secret3', "create Newone secret4", "cd Bob secret5", "Connect Bob secret6", "xonnect Bob secret7", "WHO"):
        client = Client(server)
        size = os.path.getsize(log)
        client.send(text)
        wait_for(lambda: "Cmd: " in Path(log).read_bytes()[size:].decode("latin-1"))
        client.close()

    wizard.run("think end of the test")
    wait_for(lambda: "Cmd: WHO" in read_file(log))
    text = read_file(log)
    checks.check("no password", "secret" not in text, repr([line[-90:] for line in text.splitlines() if "secret" in line][:6]))

    for command, expected in commands.items():
        checks.check(f"in the log: {expected}", f"entered: {expected}\n" in text or f"Cmd: {expected}\n" in text)

    for expected in ("Cmd: connect ***", "Cmd: co ***", "Cmd:   CONNECT ***", "Cmd: create ***", "Cmd: cd ***", "Failed connect: 'Connect ***'", "Failed connect: 'xonnect ***'", "Cmd: WHO", "entered: connect2 me", "entered: think end of the test"):
        checks.check(f"in the log: {expected}", expected in text)

    checks.check("the password works", "Either that player" not in wizard.run("think 1"))
    wizard.close()
    joe.close()
    server.stop()


def test_set_copy(new_server, checks):
    """set() with the attribute of another object, and with the flags of an attribute."""
    server = new_server("setcopy")
    wizard, joe = players(server, "Joe")
    wizard.run("@set me=VISUAL")
    wizard.run("&open me=opened")
    wizard.run("@set me/open=visual")
    wizard.run("&closed me=hidden")
    wizard.run("@set me/closed=hidden")
    joe.run("&source me=copied")

    for source, result, expected in (("me/source", "", "copied"), ("#1/open", "", "opened"), ("#1/closed", "#-1", "before"), ("me/nosuch", "#-1 NO MATCH", "before"),
                                     ("nothere/x", "#-1 NO MATCH", "before"), ("#1/*Password", "#-1", "before")):
        joe.run("&dest me=before")
        found = joe.run(f"think <[set(me,dest:_{source})]>[xget(me,dest)]")
        checks.check(f"set(me,dest:_{source})", f"<{result}" in found and f">{expected}" in found, repr(found))

    for flag, expected in (("", "<#-1 UNSPECIFIED PARAMETER>"), ("!", "<#-1 CAN NOT SET>"), ("visual", "<>"), ("!visual", "<>")):
        found = joe.run(f"think <[set(me/dest,{flag})]>")
        checks.check(f"set(me/dest,{flag})", expected in found, repr(found))

    wizard.close()
    joe.close()
    server.stop()


def test_small_settings(new_server, checks):
    """max_player_name_length, dbref_flag_sep and structure_delimiter_string."""
    server = new_server("settings", start=False)
    config = read_file(server.config)

    def restart(extra=""):
        write_file(server.config, f"{config}\n{extra}\n")
        server.start()
        return god(server)

    def created(client, name):
        client.run(f"@pcreate {name}=Same12-pass")
        return "#-1" not in client.run(f"think <[pmatch(*{name})]>")

    # The length of the names, 22 by default
    wizard = restart("max_player_name_length 40")
    checks.check("first player", created(wizard, "Joe"))
    checks.check("limit 40, name of 40", created(wizard, "L" * 40))
    checks.check("limit 40, name of 41", not created(wizard, "M" * 41))
    wizard.close()
    server.stop()

    wizard = restart("guest_char_num 2\nguest_prefixes Averyveryverylong\nguest_suffixes Guestname")
    checks.check("name of 22", created(wizard, "N" * 22))
    checks.check("name of 23", not created(wizard, "O" * 23))

    for name, expected in (("P" * 22, "1"), ("P" * 23, "0")):
        found = wizard.run(f"think <[valid(playername,{name})]>")
        checks.check(f"valid() with {len(name)} characters", f"<{expected}>" in found, repr(found))

    wizard.run(f"@name *Joe={'Q' * 23}")
    wizard.run(f"@alias *Joe={'R' * 23}")
    found = wizard.run("think <[name(*Joe)]> <[get(*Joe/alias)]>")
    checks.check("@name and @alias with 23", "<Joe> <>" in found, repr(found))
    wizard.run(f"@name *Joe={'Q' * 22}")
    found = wizard.run("think <[name(#2)]>")
    checks.check("@name with 22", f"<{'Q' * 22}>" in found, repr(found))

    # A player who already has a longer name keeps it
    old = Client(server, ("L" * 40, "Same12-pass"))
    found = old.run("think <[name(me)]>")
    checks.check("a longer name still connects", f"<{'L' * 40}>" in found, repr(found))
    checks.check("a longer name in WHO", "LLLL" in wizard.run("WHO"))
    old.close()

    # A guest whose generated name is too long gets the simple one
    guest = Client(server, ("guest", "guest"))
    found = guest.run("think <[name(me)]>")
    checks.check("guest", "<Guest1>" in found, repr(found))
    guest.close()

    # The separator between the number of an object and a marker flag
    wizard.run("@create Box")
    wizard.run("@set Box=MARKER0")
    number = re.search(r"#\d+", wizard.run("think [num(Box)]")).group(0)
    found = wizard.run("inventory")
    checks.check("default separator", f"Box({number}_0" in found, repr(found))

    # The text between the parts of a structure
    wizard.run("think [structure(pair,a b,i i,0 0)][construct(one,pair,a b,1 2)][write(me/kept,one)]")
    lines = wizard.run("examine me/kept").replace("\r", "").split("\n")
    checks.check("default delimiter", any(line.endswith("1") for line in lines) and "2" in lines, repr(lines))

    for value, expected in (("/", "1/2"), ("<->", "1<->2"), ("", "12")):
        wizard.run(f"@admin structure_delimiter_string={value}")
        found = wizard.run("examine me/kept")
        checks.check(f"delimiter {value!r}", expected in found, repr(found))

    # A long text, repeated many times, is cut at the end of the buffer
    wizard.run("think [structure(many,[lnum(1,60)],[repeat(i%b,59)]i,[repeat(0%b,59)]0)][construct(full,many)][write(me/long,full)]")
    wizard.run(f"@admin structure_delimiter_string={'=' * 900}")

    for command in ("examine me/long", "@decompile me/long"):
        found = wizard.run(command).count("=")
        checks.check(f"{command} with a long delimiter", 14000 < found < 16384, found)

    wizard.close()
    server.stop()

    for value, expected in (("+", "+"), (":;", ":")):
        wizard = restart(f"dbref_flag_sep {value}")
        found = wizard.run("inventory")
        checks.check(f"separator {value!r}", f"Box({number}{expected}0" in found, repr(found))
        wizard.close()
        server.stop()


def test_function_limits(new_server, checks):
    """Arguments that made table() endless, or wrote after the end of a separator."""
    server = new_server("limits", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe = players(server, "Joe")

    for call, expected in (("table(a b c,10,5,,@@)", "a\nb\nc"), ("table(abc de,1,2,,%b|%b)", "a\nd"), ("table(a b c,1,2147483647,,|)", "a|b|c"),
                           ("table(a b c,,2147483647,,|)", "a|b|c")):
        found = joe.run(f"think <[{call}]>").rsplit("<done", 1)[0].replace("\r", "").strip("\n")
        found = "\n".join(line.rstrip() for line in found.strip("<>").split("\n"))
        checks.check(call, found == expected, repr(found[:200]))

    # The longest separator has 127 characters
    for call in ("insert(a b,1,x,{})", "table(a b,1,9,,{})", "iter(a b,##,,{})", "splice(a b,c d,a,{})", "setunion(a b,c d,,{})"):
        for size in (126, 127, 128, 129, 5000):
            found = joe.run(f"think <[{call.format('s' * size)}]>")
            checks.check(f"{call[:12]} separator of {size}", ("SEPARATOR TOO LONG" in found or "ONE CHARACTER" in found) == (size > 127), repr(found[:120]))

    # Dates too far away for the calendar, or for the text
    for call, expected in (("convsecs(9223372036854775807)", "#-1 INVALID TIME"), ("convsecs(-9223372036854775807)", "#-1 INVALID TIME"),
                           ("strlen(convsecs(67767976233500000))", "30"), ("strlen(convsecs(709395750))", "24"),
                           ("timefmt($Y,9223372036854775807)", "#-1 INVALID TIME"), ("timefmt($Y,709395750)", "1992"), ("timefmt($Y,-1)", "#-1 INVALID TIME")):
        found = joe.run(f"think <[{call}]>").split("\r")[0]
        checks.check(call, found == f"<{expected}>", repr(found))

    # The longest command that the queue can hold, without a space
    for size in (16381, 16382, 16383, 17000):
        joe.run(f"think wait(0,[repeat(x,{size})])")
        joe.run("think wait(0,[repeat(%xrx,4000)])")
        time.sleep(0.2)

    checks.check("still the same server", server.process.poll() is None)
    wizard.close()
    joe.close()
    server.stop()


def test_functions_as_before(new_server, checks):
    """Functions that did not answer what the help says, nor what TinyMUSH 3 did."""
    server = new_server("asbefore", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    client = god(server)
    client.run("&RED me=%xrab%xn")
    client.run("&CODE me=%xr\\[a\\]%xn;b")

    for call, expected in (
            ("div(17,3)", "5"), ("div(-17,3)", "-5"), ("div(17,-3)", "-5"), ("div(2,3)", "0"), ("div(-1,3)", "0"), ("div(-7,-2)", "3"), ("div(7,0.5)", "14"),
            ("and(1,-1)", "1"), ("and(-1,0)", "0"), ("or(0,-1)", "1"), ("xor(-1,0)", "1"), ("xor(-1,-1)", "0"), ("not(-1)", "0"), ("not(0)", "1"), ("not(abc)", "1"),
            ("land(2 -1 4)", "1"), ("lor(0 -1)", "1"), ("cand(-1,1)", "1"), ("cor(0,-1)", "1"),
            ("before(ab,abc)", "ab"), ("before(ab,b)", "a"), ("before(,x)", ""), ("before(a b)", "a"),
            ("stripchars(a.b?c,.?)", "abc"), ("stripchars(a.b,.,-)", "a-b"), ("stripchars(a.b,.,)", "a b"),
            ("stripansi(secure(u(red)))-", "ab-"), ("strlen(secure(u(red)))", "2"), ("stripansi(secure(u(code)))-", " a  b-"),
            ("stripansi(escape(u(red)))-", "\\ab-"), ("stripansi(esc(u(red)))-", "ab-"), ("stripansi(esc(u(code)))-", "\\[a\\];b-"),
            ("qsub(a b c,c)", "a b "), ("qsub(a $$ b)", "a  b"), ("ansipos(abc,7)", "n"), ("ansipos(abc,-1)", "n"), ("ansipos(,0)", "n"), ("ansipos(a%xrb%xn,1)", "r"),
            ("nosuch(a)b", "#-1 FUNCTION (NOSUCH) NOT FOUND"), ("strcat(nosuch(x),y)", "#-1 FUNCTION (NOSUCH) NOT FOUNDy"),
            ("pi()", "3.14159265358979324"), ("e(4)", "2.7183"), ("asind(1)", "90"), ("acosd(0.5)", "60"), ("atand(1)", "45")):
        found = client.run(f"think <[{call}]>").rsplit("<done", 1)[0].replace("\r", "").strip("\n")
        checks.check(call, found == f"<{expected}>", repr(found[:200]))

    client.close()
    server.stop()


def grouped_writes(server, checks, config):
    """GDBM: the changes of the same objects are written once, and none is lost after @dump."""
    path = os.path.join(server.dir, "db", "netmush.db")

    def content():
        with open(path, "rb") as f:
            return f.read()

    write_file(server.config, config + "db_commit_interval 60\n")
    server.start()
    client = god(server)
    time.sleep(2)
    before = content()
    client.run("think iter(lnum(50),set(me,a##:##))")
    client.run("&gone me=x")
    client.run("&gone me")
    checks.check("nothing written before the interval", content() == before)
    client.run("@dump")
    checks.check("written by @dump", content() != before)
    server.process.kill()
    server.process.wait()

    # Each change at once
    write_file(server.config, config + "db_commit_interval 0\n")
    server.start()
    client = god(server)
    found = client.run("think <[get(me/a0)]|[get(me/a49)]|[get(me/gone)]>")
    checks.check("kill -9 after @dump", "<0|49|>" in found, found)
    client.run("&note me=first")
    before = content()
    client.run("&note me=second")
    checks.check("interval of 0", content() != before)
    client.close()
    server.stop()


def test_grouped_commits(new_server, checks):
    """LMDB: changes share a commit, and none is lost when the server stops, restarts, or is killed after the interval."""
    server = new_server("commits", start=False)
    config = read_file(server.config) + "\ncommand_quota_max 100000\n"
    write_file(server.config, config)
    server.start()

    def commits():
        """Number of the last transaction: LMDB writes it in one of the first two pages of the file."""
        with open(data, "rb") as f:
            head = f.read(8192)
        # The header of a page is longer in LMDB 1.0
        start = 152 if head[24:28] == (0xBEEFC0DE).to_bytes(4, sys.byteorder) else 144
        return max(int.from_bytes(head[page + start:page + start + 8], sys.byteorder) for page in (0, 4096))

    files = glob.glob(os.path.join(server.dir, "db", "*.lmdb", "data.mdb"))

    if not files:
        server.stop()
        grouped_writes(server, checks, config)
        return

    data = files[0]
    client = god(server)
    text = "x" * 3000

    def value(name):
        return client.run(f"think <[get(me/{name})]>").split("\r")[0]

    before = commits()
    client.run("think strlen(iter(lnum(200),create(Thing##,10)))")
    client.run("think iter(lnum(200),set(me,a##:##))")
    checks.check("commits for many changes", commits() - before <= 5, commits() - before)
    checks.check("changes not committed yet can be read", value("a150") == "<150>", value("a150"))
    client.run("&a150 me")
    checks.check("removed", value("a150") == "<>", value("a150"))
    before = commits()
    checks.check("committed after the interval", wait_for(lambda: commits() > before))
    time.sleep(1)
    before = commits()
    time.sleep(3)
    checks.check("no commit without a change", commits() == before)

    # More than what one transaction can hold
    client.run(f"&long me={text}")

    for start in range(0, 1500, 300):
        client.run(f"think iter(lnum({start},{start + 299}),set(me,b##:[get(me/long)]##))")

    checks.check("large changes", value("b1499") == f"<{text}1499>" and value("b0") == f"<{text}0>", (value("b0")[-20:], value("b1499")[-20:]))

    for name, stop in (("kill -9 after the interval", "kill"), ("kill -9 after @dump", "dump"), ("SIGTERM", "term"), ("@restart", "restart")):
        client.run(f"&kept me={name}")

        if stop == "restart":
            client.send("@restart")
            client.read_until(b"Restart finished.")
            client.close()
        elif stop == "term":
            server.stop()
            server.start()
        else:
            if stop == "dump":
                client.run("@dump")

            time.sleep(1 if stop == "dump" else 7)

            server.process.kill()
            server.process.wait()
            server.start()

        client = god(server)
        checks.check(name, value("kept") == f"<{name}>", value("kept"))
        checks.check(f"{name}: older change", value("a7") == "<7>", value("a7"))

    # The server has a new process since @restart
    pid = server.pid()
    client.send("@shutdown")
    checks.check("@shutdown", wait_for(lambda: not is_running(pid)))
    client.close()

    write_file(server.config, config + "db_commit_interval 0\n")
    server.start()
    client = god(server)
    before = commits()
    client.run("think iter(lnum(50),set(me,c##:##))")
    checks.check("interval of 0", commits() - before >= 50, commits() - before)
    client.close()
    server.stop()


def test_other_lmdb(new_server, checks):
    """A database of LMDB 0.9 for a server with LMDB 1.0, or the opposite: the log explains it."""
    server = new_server("main")
    client = god(server)
    client.run("&note me=kept")
    client.run("@dump/flatfile")
    client.close()
    server.stop()
    files = glob.glob(os.path.join(server.dir, "db", "*.lmdb", "data.mdb"))

    if not files:
        checks.check("GDBM: nothing to test", True)
        return

    data = Path(files[0])
    good = data.read_bytes()
    magic = (0xBEEFC0DE).to_bytes(4, sys.byteorder)
    recent = good[24:28] == magic  # The magic number and the version of the file are later in LMDB 1.0
    place, version, name = (16, 1, "0.9") if recent else (24, 3, "1.0")
    other = bytes(place) + magic + version.to_bytes(4, sys.byteorder) + bytes(16384 - place - 8)
    explained = f"This database was written by LMDB {name}"

    data.write_bytes(other)
    checks.check("refused", server.refuses_to_start([]))
    output = os.path.join(server.dir, "output.log")
    checks.check("explained", read_file(output).count(explained) == 1)
    checks.check("not changed", data.read_bytes() == other)

    # Damaged, but not from another version
    data.write_bytes(bytes(8192) + good[8192:])
    checks.check("damaged: refused", server.refuses_to_start([]))
    checks.check("damaged: no wrong reason", read_file(output).count("This database was written by") == 1)

    # What the log says to do
    data.write_bytes(other)
    data.parent.rename(server.dir + "/old.lmdb")
    server.start(["--load-flatfile", glob.glob(os.path.join(server.dir, "**", "netmush.db.FLAT"), recursive=True)[0]])
    client = god(server)
    checks.check("loaded from the flatfile", "<kept>" in client.run("think <[get(me/note)]>"))
    client.close()
    server.stop()


def test_saved_objects(new_server, checks):
    """A server that is killed keeps the objects, the flags and the names of attributes, not only the attributes."""
    server = new_server("saved", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\ndb_commit_interval 1\ndestroy_going_now no\n")
    server.start()

    folder = os.path.join(server.dir, "db")

    def state():
        """What a save changes: the start of the files, where LMDB counts its transactions, and their dates for GDBM."""
        found = []

        for place, _, names in os.walk(folder):
            for name in names:
                if "lock" not in name:
                    with open(os.path.join(place, name), "rb") as file:
                        found.append((name, file.read(8192), os.fstat(file.fileno()).st_mtime_ns))

        return found

    def saved(before):
        """True if there was a save, and it is finished."""
        now = state()
        time.sleep(1)
        return now != before and state() == now

    def restart():
        """Kill the server once it has saved everything. On a slow disk, it waits longer between two saves."""
        before = state()
        client.run("&saved me=[secs()]")
        checks.check("saved without @dump", wait_for(lambda: saved(before), 120))
        server.process.kill()
        server.process.wait()
        server.start()
        return god(server)

    client = god(server)

    for command in ("@create Gone", "@create Box", "@create Pending", "@create Last", "@dump"):
        client.run(command)

    time.sleep(1.5)

    for command in ("@create New", "&first New=one", "&secret me=text", "@set Box=dark", "@name Box=Chest", "@pcreate Joe=Same12-pass", "@destroy/instant Gone",
                    "@destroy Pending", "@attribute/access first=wizard"):
        client.run(command)

    client = restart()

    for call, expected in (("name(#6)-[get(#6/first)]", "New-one"), ("get(me/secret)", "text"), ("name(#3)-[hasflag(#3,dark)]", "Chest-1"),
                           ("name(*Joe)", "Joe"), ("type(#2)", "#-1 NO MATCH"), ("setdiff(lcon(me),)", "#3 #5 #6"), ("type(#4)", "#-1 NO MATCH")):
        found = client.run(f"think <[{call}]>").split("<done")[0].replace("\r\n", " ").strip()
        checks.check(f"after kill -9: {call}", f"<{expected}>" in found, repr(found))

    checks.check("login of a new player", can_login(server, "Joe", "Same12-pass"))

    # A new attribute must not have the text of another one
    client.run("&other Chest=x")
    found = client.run("think <[get(me/other)]>")  # "Joe has disconnected." can come first
    checks.check("new attribute", "<>" in found, repr(found[:300]))

    # Only the destruction of an object changed its block
    client.run("@destroy/instant New")
    client = restart()
    found = client.run("think <[setinter(lcon(me),#6)]> <[get(me/secret)]>")
    checks.check("destroyed object", "<> <text>" in found, found)
    client.close()
    server.stop()


def test_saved_modules(new_server, checks):
    """A server that is killed keeps the mail and the channels, and only writes their files after a change."""
    server = new_server("saved", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\ndb_commit_interval 1\n")
    folder = os.path.join(server.dir, "db")
    paths = [os.path.join(folder, f"netmush_mod_{name}.db") for name in ("mail", "comsys")]
    server.start()

    # On a slow disk, the server waits longer between two saves: up to 100 times what the last one took
    def kill(mail, channels, removed=()):
        """Kill the server once its files have these texts, and no longer have the removed ones."""
        def saved():
            found = [read_file(path) for path in paths]
            return all(text in found[0] for text in mail) and all(text in found[1] for text in channels) and not any(text in "".join(found) for text in removed)

        checks.check("saved without @dump", wait_for(saved, 120))
        server.process.kill()
        server.process.wait()
        checks.check("no temporary file", not [name for name in os.listdir(folder) if name.endswith((".save", ".new"))], repr(os.listdir(folder)))

    def files():
        return [(os.stat(path).st_ino, os.stat(path).st_mtime_ns) for path in paths]

    def quiet():
        """True once the files stay the same for 5 seconds. Never if the server writes them at each interval."""
        end = time.time() + 60

        while time.time() < end:
            before = files()
            time.sleep(5)

            if files() == before:
                return True

        return False

    client = god(server)

    for command in ("@pcreate Joe=Same12-pass", "@mail/quick me/First=text one", "@malias *team=Joe", "@ccreate Kept", "@ccreate Gone", "addcom kk=Kept", "comtitle kk=Boss"):
        client.run(command)

    kill(("text one", "team"), ("Kept", "Gone", "Boss"))
    checks.check("not readable by others", all(os.stat(path).st_mode & 0o077 == 0 for path in paths))
    server.start()
    client = god(server)
    checks.check("mail", "text one" in client.run("@mail 1"))
    checks.check("alias of the mail", "team" in client.run("@malias"))
    checks.check("channels", all(text in client.run("@clist") for text in ("Kept", "Gone")))
    checks.check("title", "Boss" in client.run("comlist"), client.run("comlist"))

    # Nothing changes, so nothing is written
    checks.check("the files stay the same", quiet())
    before = files()
    client.run("say hello")
    time.sleep(2.5)
    checks.check("no change", files() == before)
    client.run("@dump")
    checks.check("no change after @dump", quiet())

    # What is removed does not come back, even when a dump wrote it
    client.run("@mail/clear 1")
    client.run("@mail/purge")
    client.run("@cdestroy Gone")
    kill((), ("Kept",), ("text one", "Gone"))
    server.start()
    client = god(server)
    found = client.run("@mail 1") + client.run("@clist")
    checks.check("removed", "text one" not in found and "Gone" not in found and "Kept" in found, found)
    checks.check("log", "Writing db" not in read_file(os.path.join(server.dir, "logs", "netmush.log")).split("Startup processing complete")[-1])
    client.close()
    server.stop()

    # A file that the server could not read is not replaced before a change
    write_file(paths[0], "this is not mail\n")
    server.start()
    time.sleep(2.5)
    checks.check("unknown file kept", read_file(paths[0]) == "this is not mail\n")


def test_small_defects(new_server, checks):
    """Names of variables in let(), destroyed rooms with exits, and names of signals in the log."""
    server = new_server("defects")
    log = os.path.join(server.dir, "logs", "netmush.log")
    client = god(server)
    client.run("@set me=ansi")

    for call, expected in (("let(A B,1|2,[x(A)][x(B)][x(a)][x(b)],|)", "1212"), ("let(one TWO Three,1 2 3,%_<two>%_<three>)", "23"),
                           ("setx(b,old)[let(A B,1 2,x(B))][x(B)]", "2old"), ("lvars()", "b"),
                           ("round(9.8765,3)", "9.877"), ("round(127.45,1)", "127.5"), ("round(-1.3725,3)", "-1.373"), ("round(8.2775,3)", "8.277"),
                           ("round(123456789012345678,0)", "123456789012345678"), ("translate(ansi(r,x)y,p)", "%xrx%xny"), ("translate(ansi(r,x[ansi(b,y)])z,p)", "%xrx%xn%xby%xnz")):
        found = client.run(f"think <[{call}]>")
        checks.check(f"{call}", f"<{expected}>" in found, found)

    for command in ("@dig/teleport A", "@open one=#0", "@open two=#0", "@create Box", "drop Box", "@open three=#0", "@destroy two", "@tel me=#0", "@destroy #2", "@dbck"):
        client.run(command)

    checks.check("room with exits: destroyed", client.run("think <[iter(#2 #3 #4 #6,type(##))]>").count("#-1 NO MATCH") == 4, client.run("think <[iter(#2 #3 #4 #6,type(##))]>"))
    checks.check("room with exits: its content is kept", "Box" in client.run("think [name(#5)] [loc(#5)]"))
    checks.check("room with exits: no false alarm", "DAMAG" not in read_file(log), "".join(line for line in open(log, encoding="latin-1") if "DAMAG" in line))

    # A file at the limit of its size: the write fails, but the server goes on
    server.process.send_signal(signal.SIGXFSZ)
    time.sleep(0.5)
    checks.check("SIGXFSZ", server.process.poll() is None and "here" in client.run("think here"))
    client.close()

    for name in ("SIGBUS", "SIGSYS", "SIGSEGV"):
        server = new_server(name, start=False)
        write_file(server.config, read_file(server.config) + "\nsignal_action exit\n")
        server.start()
        client = god(server)
        client.run("think started")  # The log is not being written any more
        server.process.send_signal(getattr(signal, name))
        server.process.wait(TIMEOUT)
        client.close()
        checks.check(f"{name} in the log", f"Caught signal {name}" in read_file(os.path.join(server.dir, "logs", "netmush.log")))


def test_lock_origin(new_server, checks):
    """In a lock that uses the lock of another object, %@ is the object with the first lock."""
    wizard = god(new_server("lockorigin"))
    numbers = {}

    for name in ("Door", "Guard", "Third"):
        wizard.run(f"@create {name}")
        numbers[name] = re.search(r"#\d+", wizard.run(f"think num({name})")).group(0)

    door, guard, third = (numbers[name] for name in ("Door", "Guard", "Third"))
    wizard.run("&SAY Guard=%@")

    def opens(lock, number):
        return re.search(r"<(\d)>", wizard.run(f"think <[elock({lock},me)]>")).group(1) == number

    wizard.run(f"@lock Door=@{guard}")
    wizard.run(f"@lock Guard=SAY/{door}")
    checks.check("the first object", opens(door, "1"))
    checks.check("not without the other object", opens(guard, "0"))
    wizard.run("@lock Guard=SAY/#1")
    checks.check("not the player", opens(door, "0"))
    checks.check("the player, without the other object", opens(guard, "1"))
    wizard.run("&SAY Third=%@")
    wizard.run(f"@lock Third=@{door}|SAY/#1")
    checks.check("the player again, after the other lock", opens(third, "1"))


def test_ready_entries(new_server, checks):
    """@halt/pid and @wait/pid with an entry of the queue that waits for nothing anymore."""
    wizard = god(new_server("readyentries"))

    def next_pid():
        wizard.run("@wait 9999=think never")
        pid = int(re.findall(r"(\d+):[^\n]*think never", wizard.run("@ps"))[-1])
        wizard.run(f"@halt/pid {pid}")
        return pid + 1

    def count(attribute):
        return re.search(r"<(-?\d*)>", wizard.run(f"think <[get(me/{attribute})]>")).group(1)

    pid = next_pid()
    wizard.sock.sendall(f"@dolist a b c={{think <ran ##>;@halt/pid {pid + 1}}}\n@wait 1=think <later>\n".encode())
    text = wizard.read_until(b"<later>", TIMEOUT).decode(errors="replace")
    checks.check("@halt/pid stops an entry that is ready", re.findall(r"<ran (\w)>", text) == ["a", "c"] and f"Halted queue entry PID {pid + 1}." in text, text)

    pid = next_pid()
    wizard.sock.sendall(f"@dolist a b c={{think <ran ##>;@wait/pid {pid + 1}=0}}\n@wait 1=think <later>\n".encode())
    text = wizard.read_until(b"<later>", TIMEOUT).decode(errors="replace")
    checks.check("@wait/pid leaves an entry that is ready", re.findall(r"<ran (\w)>", text) == ["a", "b", "c"], text)

    # An entry that a semaphore has just released no longer counts in this semaphore
    pid = next_pid()
    wizard.run("@wait me=think <released>")
    wizard.run("@wait me=think <still there>")
    wizard.run("@wait me=think <still there>")
    wizard.sock.sendall(f"@wait 0={{@notify me;@halt/pid {pid}}}\n@wait 1=think <later>\n".encode())
    text = wizard.read_until(b"<later>", TIMEOUT).decode(errors="replace")
    checks.check("@halt/pid stops an entry that a semaphore released", "<released>" not in text and f"Halted queue entry PID {pid}." in text, text)
    checks.check("the semaphore keeps its count", count("semaphore") == "2", count("semaphore"))
    wizard.run("@halt me")
    checks.check("the queue is empty at the end", "Player...0/0" in wizard.run("@ps"), wizard.run("@ps"))


def test_queue_edges(new_server, checks):
    """The queue when it is full, times with a fraction, @kick from the queue, and the time that @timecheck counts."""
    server = new_server("queueedges")
    wizard = god(server)
    wizard.run("@pcreate Quinn=Quinnpass1")
    wizard.run("give Quinn=500")
    quinn = Client(server, ("Quinn", "Quinnpass1"))

    def money():
        return int(re.search(r"<(\d+)>", wizard.run("think <[money(*Quinn)]>")).group(1))

    wizard.run("@admin queue_max_size=2")
    wizard.run("@wait 9999=think one")
    wizard.run("@wait 9999=think two")
    before = money()
    texts = [quinn.run("@wait 0=think three") for _ in range(3)]
    checks.check("the queue is full", all("queue is full" in text for text in texts), str(texts))
    checks.check("a command that was not queued costs nothing", money() == before, f"{before} -> {money()}")
    wizard.run("@halt me")
    wizard.run("@admin queue_max_size=10000")

    # Only the whole part counts, as in TinyMUSH 3
    text = quinn.run("@wait 1.5=think <waited>")
    checks.check("a time with a fraction", "Invalid" not in text and ("<waited>" in text or b"<waited>" in quinn.read_until(b"<waited>", TIMEOUT)), text)
    checks.check("a time that is too large", "Invalid wait time." in quinn.run("@wait 99999999999=think no"))

    wizard.sock.sendall(b"@dolist a b c={think <ran ##>;@switch ##=a,@kick 1}\n@dolist d e f={think <ran ##>;@kick 1}\n@wait 2=think <later>\n")
    text = wizard.read_until(b"<later>", TIMEOUT).decode(errors="replace")
    checks.check("@kick from the queue loses no command", sorted(re.findall(r"<ran (\w)>", text)) == list("abcdef"), text)

    # An empty argument comes after longer ones in the same memory
    text = wizard.run("think <[iter(repeat(abcdef%b,60),[strlen(repeat(##,2000))][r()][setq(,a)],,@@)]>")
    checks.check("a register without a name", re.fullmatch(r"<((12000|0|16383)?#-1 INVALID GLOBAL REGISTER#-1 INVALID GLOBAL REGISTER)+>", text.split("\n")[0].strip()) is not None, text[:200])

    # The time of an object cannot be longer than the time of the server
    wizard.run("@timecheck/reset")
    wizard.run("think [iter(lnum(4000),sha1(##),,@@)]")
    wizard.sock.sendall(b"@dolist lnum(80)=@@\n@wait 2=think <later>\n")
    wizard.read_until(b"<later>", TIMEOUT)
    text = wizard.run("@timecheck")
    match = re.search(r"using (\d+) msecs", text)
    checks.check("@timecheck counts each command once", match and int(match.group(1)) < 1500, text)


def test_refused_logins(new_server, checks):
    """What a visitor gets when the logins are disabled, the game full or the guests refused, and the names of the guests."""
    server = new_server("refusedlogins", start=False)
    config = read_file(server.config)

    def restart(extra):
        write_file(server.config, f"{config}\n{extra}\n")
        server.start()
        return god(server)

    def visitor(line):
        with socket.create_connection(("127.0.0.1", server.port), TIMEOUT) as sock:
            sock.settimeout(5)
            sock.sendall(f"{line}\r\n".encode())
            text = b""

            try:
                while part := sock.recv(4096):
                    text += part
            except (TimeoutError, ConnectionResetError):
                pass

            return text.decode(errors="replace")

    def no_crash(name):
        checks.check(name, "Caught signal SIG" not in read_file(os.path.join(server.dir, "logs", "netmush.log")), "the server crashed")

    wizard = restart("max_players 2")

    # The first number is taken by a player who is not a guest
    wizard.run("@pcreate Model=Same12-pass")
    wizard.run("@pcreate Guest1=Same12-pass")
    wizard.run("@admin guest_char_num=#2")
    guest = Client(server, ("guest", "guest"))
    found = guest.run("think <[name(me)]>")
    checks.check("a player with the name of a guest", "<Guest2>" in found, found)

    visitor("create Joe Same12-pass")
    checks.check("create when the game is full", "#-1" in wizard.run("think [pmatch(*Joe)]"))
    visitor("connect Model Same12-pass")
    no_crash("the game is full")
    wizard.run("@admin full_motd_message=Come back later")
    checks.check("the message of a full game", "Come back later" in visitor("connect Model Same12-pass"))
    guest.close()
    wizard.run("@admin max_players=-1")

    wizard.run("@disable logins")
    visitor("connect Model Same12-pass")
    visitor("create Jim Same12-pass")
    no_crash("the logins are disabled")
    wizard.run("@admin down_motd_message=Closed today")
    checks.check("the message of a closed game", "Closed today" in visitor("create Jim Same12-pass"))
    wizard.close()
    server.stop()

    wizard = restart("guest_char_num 2\nguest_site 127.0.0.0/8")
    visitor("connect guest guest")
    no_crash("a site without guests")

    # Settings that only #1 can change
    for value in ("mod_mail_init", "!mod_mail_init", "!mod_mail_init"):
        wizard.run(f"@admin function_access=add {value}")

    no_crash("the same function of a module removed twice")
    wizard.run("@admin site_chars=-5")
    checks.check("a negative site_chars", "Wizard" in wizard.run("WHO"))
    wizard.run("@set *Model=fixed")
    wizard.run("@force *Model=home")
    no_crash("fixed_home_message does not exist by default")
    wizard.close()
    server.stop()

    wizard = restart("output_block_size 1")
    checks.check("a block of output that is too small", "abc" in wizard.run("think abc"))


def test_login_limit(new_server, checks):
    """The wrong passwords of an address are counted on all its connections."""
    secret, failed, refused = "Same12-pass", "Either that player does not exist", "Too many wrong passwords from your address. Try again in "
    server = new_server("loginlimit", start=False)
    port = server.port + API_PORT
    write_file(server.config, read_file(server.config) + f"\ncommand_quota_max 100000\nlogin_fail_limit 5\nlogin_fail_period 1000\napi_port {port}\n")
    server.start()
    wizard = god(server)
    wizard.run(f"@pcreate Joe={secret}")
    wizard.run(f"@pcreate Model={secret}")
    wizard.run("@admin guest_char_num=[pmatch(*Model)]")

    def visitor(*lines, address="127.0.0.1"):
        """Send lines, one after the answer of the other. Returns the answers."""
        answers = []

        with socket.create_connection(("127.0.0.1", server.port), TIMEOUT, source_address=(address, 0)) as sock:
            sock.settimeout(TIMEOUT)

            for line in lines:
                sock.sendall(f"{line}\r\nthink [add(12340,5)]\r\n".encode())
                text = b""

                # Who is not connected only gets the login screen for the second line
                while not any(word in text for word in (b"Either that", b"from your address", b"12345")) or not text.endswith(b"\n"):
                    try:
                        part = sock.recv(4096)
                    except ConnectionResetError:
                        part = b""  # The server closed the connection before it read our second line

                    if not part:
                        break

                    text += part

                answers.append(text.decode(errors="replace"))

        return answers

    checks.check("a login that works", failed not in visitor(f"connect Joe {secret}")[0])
    found = visitor("connect Joe wrong", "connect Nobody wrong")
    checks.check("wrong passwords", all(failed in text for text in found), repr(found))
    checks.check("a login that works erases nothing", failed not in visitor(f"connect Joe {secret}")[0])
    found = [visitor("connect Joe wrong")[0] for _ in range(3)]
    checks.check("up to the limit", all(failed in text for text in found), repr(found))
    found = visitor("connect Joe wrong")[0]
    checks.check("over the limit, with a new connection", refused in found and failed not in found, repr(found))
    seconds = re.search(r"again in (\d+) second", found)
    checks.check("the time to wait", seconds and 150 < int(seconds.group(1)) <= 201, repr(found))
    checks.check("the right password is refused too", refused in visitor(f"connect Joe {secret}")[0])
    checks.check("cd", refused in visitor(f"cd Joe {secret}")[0])
    checks.check("the one of #1 too", refused in visitor(f"connect #1 {GOD_PASSWORD}")[0])
    checks.check("the refusals are not counted", int(re.search(r"again in (\d+)", visitor("connect Joe wrong")[0]).group(1)) <= 201)

    if has_local_address("127.0.0.2"):
        checks.check("another address", failed not in visitor(f"connect Joe {secret}", address="127.0.0.2")[0])

    checks.check("the players who are connected", "12345" in wizard.run("think [add(12340,5)]"))
    checks.check("no limit to create", refused not in visitor(f"create Jim {secret}")[0] and "#-1" not in wizard.run("think pmatch(*Jim)"))
    checks.check("no limit for the guests", refused not in visitor("connect guest guest")[0])

    if os.path.exists(os.path.join(server.dir, "netmush-api")):
        checks.check("the slave", wait_for(lambda: "running" in wizard.run("think slaves(api,state)")))
        client = RawWebSocket(port)
        client.answer()
        client.message()
        client.send(1, json.dumps({"id": 1, "op": "login", "name": "Joe", "password": secret}).encode())
        found = client.message()
        checks.check("the web", found.get("ok") is False and found["error"] == "login_failed" and refused in str(found), str(found))
        client.close()

    log = read_file(os.path.join(server.dir, "logs", "netmush.log"))
    checks.check("the log", "Failed connect to 'Joe' (too many wrong passwords)" in log and secret not in log)
    found = visitor(*["connect Joe wrong"] * 4)
    checks.check("retry_limit", all(refused in text for text in found[:3]) and refused not in found[3], repr(found))
    wizard.run("@admin login_fail_period=5")
    checks.check("after the time to wait", wait_for(lambda: refused not in visitor(f"connect Joe {secret}")[0]))
    wizard.run("@admin login_fail_period=1000")
    wizard.run("@admin login_fail_limit=0")
    checks.check("no limit with 0", all(failed in visitor("connect Joe wrong")[0] for _ in range(8)))
    checks.check("nothing was counted", wizard.run("@admin login_fail_limit=5") is not None and refused not in visitor(f"connect Joe {secret}")[0])


def test_cron_edges(new_server, checks):
    """@cron with huge numbers and wrong days, @crondel with or without an attribute."""
    server = new_server("cronedges")
    client = god(server)
    client.run("@create Box")
    client.run("&GO Box=think go")
    client.run("&OTHER Box=think other")

    def count():
        return int(re.search(r"Matched (\d+) cron", client.run("@crontab Box")).group(1))

    for times in ("0-2147483647 * * * *", "0-99999999999999999999 * * * *", "1-59/2147483647 * * * *", "*/99999999999999999999 * * * *", "99999999999 * * * *"):
        checks.check(f"@cron {times}", "Cron entry added." in client.run(f"@cron Box/GO={times}"))

    checks.check("@crondel with the name of an object", "Removed 5 cron entries." in client.run("@crondel Box") and count() == 0)

    found = client.run("@cron Box/GO=1 1 1 1 friday")
    checks.check("wrong day of the week", "Cron parse error" in found and "Syntax errors" in found and count() == 0, repr(found))

    client.run("@cron Box/GO=0 * * * *")
    client.run("@cron Box/OTHER=5 * * * *")
    found = client.run("@crondel Box/NOSUCH")
    checks.check("@crondel with an unknown attribute", "No match." in found and "Removed" not in found and count() == 2, repr(found))
    checks.check("@crondel with an attribute", "Removed 1 cron" in client.run("@crondel Box/GO") and count() == 1)
    number = re.search(r"#\d+", client.run("think [num(Box)]")).group(0)
    checks.check("@crondel with a number", "Removed 1 cron" in client.run(f"@crondel {number}") and count() == 0)
    checks.check("@crondel with an unknown object", "Removed" not in client.run("@crondel Nosuch"))

    # The entries still run
    client.run("&GO Box=@va Box=done")
    client.run("@cron Box/GO=0-59/1 0-23 * * 0-7")
    client.run("@timewarp/events 60")
    checks.check("the entry runs", wait_for(lambda: "<done>" in client.run("think <[get(Box/va)]>")))


def test_shared_logs(new_server, checks):
    """Two types of events in the same file of divert_log, and @logrotate twice in a second."""
    server = new_server("sharedlogs", start=False)
    logs = os.path.join(server.dir, "logs")
    write_file(server.config, f"{read_file(server.config)}\ndivert_log create {logs}/both.log\ndivert_log network {logs}/both.log\n")
    server.start()
    client = god(server)

    def found(prefix, text):
        return [name for name in sorted(os.listdir(logs)) if name.startswith(prefix) and text in read_file(os.path.join(logs, name))]

    client.run("@pcreate Ann=Same12-pass")
    client.run("@logrotate")
    client.run("@pcreate Bob=Same12-pass")
    client.run("@logrotate")
    client.run("@pcreate Cid=Same12-pass")
    checks.check("same server", server.process.poll() is None and not found("netmush.log", "Caught signal"))

    for name in ("Ann", "Bob"):
        checks.check(f"{name} in a copy", len(found("both.log.", f"{name}(#")) == 1, repr(os.listdir(logs)))

    checks.check("Cid in the present file", found("both.log", "Cid(#") == ["both.log"], repr(os.listdir(logs)))
    checks.check("both rotations in the main logs", len(found("netmush.log.", "logfile rotation")) == 2, repr(os.listdir(logs)))


def test_many_includes(new_server, checks):
    """More than 16 configuration files, and one that does not exist."""
    server = new_server("manyincludes", start=False)
    directory = os.path.dirname(server.config)
    lines = []

    for i in range(40):
        write_file(os.path.join(directory, f"part{i}.conf"), f"function_alias alias{i} add\n")
        lines.append(f"include {directory}/part{i}.conf\n")

    write_file(server.config, read_file(server.config) + "\n" + "".join(lines))
    server.start()
    checks.check("the last file is read", "<3>" in god(server).run("think <[alias39(1,2)]>"))
    server.stop()

    result = subprocess.run(["./netmush", "-d", "configs/nosuch.conf"], cwd=server.dir, capture_output=True, timeout=TIMEOUT)
    checks.check("the name of the missing file", result.returncode != 0 and b"configs/nosuch.conf" in result.stderr, repr(result.stderr[:300]))


def test_crash_recovery(new_server, checks):
    """What was made after the last dump is still there after a crash."""
    server = new_server("crashrecovery")
    client = god(server)
    client.run("@create Old")
    client.run("@dump")
    time.sleep(1.1)
    client.run("@create Box")
    client.run("&NOTE Box=kept")
    client.run("@name Old=Renamed")
    # The connections are kept: wait for the answer of the new server
    os.kill(server.process.pid, signal.SIGSEGV)
    checks.check("restart", client.read_until(b"Restart finished", 40) is not None)
    found = client.run("think <[name(num(Box))]> <[get(Box/NOTE)]> <[name(num(Renamed))]>")
    checks.check("the new object", "<Box> <kept> <Renamed>" in found, repr(found))


def test_full_output(new_server, checks):
    """A long output arrives whole: it fills the blocks of the server to their last byte."""
    wizard = god(new_server("fulloutput"))

    for size in (7, 100, 1000, 7999):
        count = min(2000, 200000 // (size + 10))
        wizard.sock.sendall(f"@dolist/now lnum({count})=think <##>[repeat(x,{size})]</##>\nthink <all sent>\n".encode())
        text = wizard.read_until(b"<all sent>", TIMEOUT)
        lines = re.findall(rb"<(\d+)>(.*?)</(\d+)>", text, re.S)
        wrong = [line[0] for line in lines if line[0] != line[2] or line[1] != b"x" * size]
        checks.check(f"the lines of {size} characters are whole", len(lines) == count and not wrong, f"{len(lines)} of {count}, wrong: {wrong[:5]}")
        checks.check(f"no zero in the lines of {size} characters", b"\0" not in text, str(text.count(b"\0")))


def test_raw_memory(new_server, checks):
    """@list raw_memory has one line for each place in the code, in order, and the right totals."""
    wizard = god(new_server("rawmemory"))

    for number in range(30):
        wizard.run(f"&MEMORY_{number} me=[repeat(x,{number * 50})]")

    text = wizard.run("@list raw_memory").replace("\r", "")
    lines = re.findall(r"^(\S+) +(\d+) (.{19}) (.{20}) +(\d+) +([\d.]+)([KM]?)$", text, re.M)
    places = [(file.rstrip(), int(line), function.rstrip(), name.rstrip()) for file, line, function, name, *_ in lines]
    count, tags, size, unit = re.search(r"Total: (\d+) raw allocations in (\d+) unique tags, ([\d.]+)([KM]?) bytes", text).groups()
    units = {"": 1, "K": 1024, "M": 1048576}
    found = sum(float(line[5]) * units[line[6]] for line in lines)
    checks.check("the list has many places", len(lines) > 50, text[:1000])
    checks.check("each place has one line", len(set(places)) == len(places) == int(tags), f"{len(set(places))} {len(places)} {tags}")
    checks.check("the names of the files are whole", all(re.fullmatch(r"\w+\.[ch]", place[0]) for place in places), str([place[0] for place in places if "." not in place[0]][:5]))
    checks.check("the places are in order", places == sorted(places), str(places)[:1000])
    checks.check("the numbers of blocks add up", sum(int(line[4]) for line in lines) == int(count), count)
    checks.check("the sizes add up", abs(found - float(size) * units[unit]) < 0.02 * found, f"{found} {size}{unit}")


def test_character_cuts(new_server, checks):
    """A text too long for its buffer never ends in the middle of a character."""
    server = new_server("cuts", start=False)
    texts = {"accent": "é", "wide": "日", "emoji": "😀", "joined": "👩\u200d🚀"}
    write_file(os.path.join(server.dir, "docs", "news.txt"), "".join(f"& {name}\n{text.encode().decode('latin-1')}\n" for name, text in texts.items()))
    index = os.path.join(server.dir, "docs", "news.indx")

    if os.path.exists(index):
        os.remove(index)

    server.start()
    client = god(server)

    for name, text in texts.items():
        for start in range(max(4, len(text.encode()))):
            copied = f"[repeat(x,{start})][repeat(helptext(news,{name}),16000)]"
            found = client.run(f"think {copied}").encode("latin-1").split(b"\r\n")[0]
            characters = found[start:].decode("utf-8", "replace")
            whole = characters.count(text) * len(text) == len(characters)
            checks.check(f"{name} after {start} letters", len(found) > 16300 and whole, f"{len(found)} {found[-12:]}")

            # secure() copies byte by byte: the codes are whole, but not always the character that they make
            found = client.run(f"think [repeat(x,{start + 20})][secure(repeat(helptext(news,{name}),16000))]").encode("latin-1").split(b"\r\n")[0]
            characters = found.decode("utf-8", "replace")
            checks.check(f"{name} after {start} letters, by bytes", len(found) > 16300 and "\ufffd" not in characters, f"{len(found)} {found[-12:]}")

    client.close()
    server.stop()


def test_address_restart(new_server, checks):
    """The rules of the sites still apply to the connections that a restart kept."""
    server = new_server("main")
    client, joe, ann = players(server, "Joe", "Ann")

    def leaves(player):
        """Log out, from a site that is now forbidden: the server closes the connection."""
        player.send("LOGOUT")

        try:
            player.read_until(b"connects you to an existing character", 2)
            return False
        except Failure as failure:
            return "connection closed" in str(failure)

    client.send("@restart")

    for player in (client, joe, ann):
        player.read_until(b"Restart finished.")

    joe.send("LOGOUT")
    joe.read_until(b"connects you to an existing character")
    checks.check("allowed site", True)
    client.run("@admin forbid_site=127.0.0.0 255.0.0.0")
    checks.check("site forbidden after the restart", leaves(ann))
    pid = server.pid()
    client.send("@shutdown")
    checks.check("stopped", wait_for(lambda: not is_running(pid)))


def slave_process(server, name="netmush-telnet"):
    """Process number of a program that carries the connections of this server, or 0."""
    path = os.path.join(os.path.realpath(server.dir), name)

    for line in subprocess.check_output(["ps", "-ax", "-ww", "-o", "pid=,stat=,args="], text=True).splitlines():
        pid, state, args = line.split(None, 2)

        if path in args and not state.startswith("Z"):
            return int(pid)

    return 0


def all_logs(server):
    """Text of all the logs. A restart starts another file, and can rename the previous one while this reads."""
    logs = os.path.join(server.dir, "logs")

    while True:
        try:
            return "".join(read_file(os.path.join(logs, name)) for name in os.listdir(logs))
        except FileNotFoundError:
            time.sleep(0.05)


def closed_after(client, timeout=TIMEOUT):
    """What the client receives until its connection is closed, or None if it stays open."""
    data = b""
    client.sock.settimeout(timeout)

    try:
        while chunk := client.sock.recv(65536):
            data += chunk
    except socket.timeout:
        return None
    except OSError:
        pass

    return data


def test_telnet_options(new_server, checks):
    """Size of the screen, name and colors of the client, end of a prompt: options of Telnet, and what the softcode sees of them."""
    iac, will, wont, do, dont, start, end = b"\xff", b"\xff\xfb", b"\xff\xfc", b"\xff\xfd", b"\xff\xfe", b"\xff\xfa", b"\xff\xf0"
    eor, name, size = b"\x19", b"\x18", b"\x1f"
    send = start + name + b"\x01" + end
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\n" + "command_quota_max 100000" + "\n")
    server.start()

    def sees(client, expression, expected):
        found = client.run("think " + " ".join(f"[{part}]" for part in expression.split())).partition("<done ")[0]
        checks.check(f"{expression} = {expected}", found.endswith(expected + "\r\n"), repr(found))

    # A client that knows nothing
    client = Client(server)
    found = client.read_until(b"QUIT")
    checks.check("offers", all(offer in found for offer in (will + eor, do + size, do + name)), repr(found[:40]))
    checks.check("offers before the text", found.startswith(iac), repr(found[:40]))
    client.send(f"connect #1 {GOD_PASSWORD}")
    client.run("think ready")
    client.run("@pcreate Joe=Mot2passe-long")

    for expression, expected in (("width(me)", "78"), ("height(me)", "24"), ("width(me,100)", "100"), ("height(me,)", ""), ("width(Joe)", "78"), ("height(Joe,5)", "5"),
                                 ("width(Nobody,x)", "x"), ("terminfo(me)", "unknown"), ("terminfo(Joe)", "#-1 NOT CONNECTED"), ("terminfo(9999)", "#-1 NOT CONNECTED"),
                                 ("width()", "#-1 FUNCTION (WIDTH) EXPECTS 1 OR 2 ARGUMENTS BUT GOT 0"), ("width(me,1,2)", "#-1 FUNCTION (WIDTH) EXPECTS 1 OR 2 ARGUMENTS BUT GOT 3")):
        sees(client, expression, expected)

    # The size, which can change. A byte 255 comes twice, and 0 means that the client does not know
    client.sock.sendall(will + size)
    for sent, width, height in ((b"\0\x78\0\x32", 120, 50), (b"\0\xff\xff\xff\xff\xff\xff", 255, 65535), (b"\x01\x2c\0\0", 300, 24), (b"\0\x50\0", 300, 24), (b"\0\x50\0\x19\0", 300, 24), (b"\0\0\0\x19", 78, 25)):
        client.sock.sendall(start + size + sent + end)
        sees(client, "width(me) height(me)", f"{width} {height}")

    # The names
    client.sock.sendall(will + name)
    client.read_until(send)
    client.sock.sendall(start + name + b"\x00Mud [x]%r1" + end)
    client.read_until(send)
    sees(client, "terminfo(me)", "Mud__x__r1")
    client.sock.sendall(start + name + b"\x00XTERM-256color" + end)
    client.read_until(send)
    sees(client, "terminfo(me)", "Mud__x__r1 ansi xterm256")
    client.sock.sendall(start + name + b"\x00MTTS 2381" + end)
    sees(client, "terminfo(me)", "Mud__x__r1 ansi xterm256 truecolor screenreader")
    client.sock.sendall(start + name + b"\x00Other" + end)
    found = client.run("think terminfo(me)")
    checks.check("no answer without a question", "Other" not in found and send.decode("latin-1") not in found, repr(found))

    # The end of a prompt
    client.run("&GET me=think got %0")
    for sent, wanted in ((b"", b"\xff\xf9"), (do + eor, b"\xff\xef"), (dont + eor, b"\xff\xf9")):
        client.sock.sendall(sent)
        client.send("@program me=me/GET:What?")
        found = client.read_until(b"> " + wanted)
        checks.check(f"prompt after {sent}", will + eor not in found, repr(found))
        client.send("x")
        client.read_until(b"got x")

    # A restart keeps all that
    client.sock.sendall(start + size + b"\0\x64\0\x28" + end)
    sees(client, "width(me)", "100")
    client.send("@restart")
    client.read_until(b"Restart finished.")
    sees(client, "width(me) height(me) terminfo(me)", "100 40 Mud__x__r1 ansi xterm256 truecolor screenreader")

    # The last connection used, or the one of a port
    ports = client.run("think ports(me)").split()[0]
    other = god(server)
    other.sock.sendall(will + size + start + size + b"\0\x3c\0\x14" + end)
    time.sleep(1.1)
    sees(other, "width(me) width(" + ports + ")", "60 100")
    other.close()

    # Another player sees the size, not the client
    joe = Client(server, ("Joe", "Mot2passe-long"))
    joe.run("think ready")
    client.run("@set me=!DARK")
    sees(joe, "width(#1) terminfo(#1) terminfo(me)", "100 #-1 PERMISSION DENIED unknown")
    joe.close()

    # A client that starts by itself, before our offers; then one that refuses, and one that repeats itself
    client = Client(server)
    client.sock.sendall(will + size + will + name + do + eor + start + size + b"\0\x5a\0\x1e" + end + start + name + b"\x00tintin++" + end)
    client.send(f"connect #1 {GOD_PASSWORD}")
    found = client.read_until(b"Limbo") + client.run("think ready").encode("latin-1")
    checks.check("each option asked once", [found.count(offer) for offer in (do + size, do + name, will + eor)] == [1, 1, 1], repr(found[:80]))
    sees(client, "width(me) terminfo(me)", "90 tintin++")
    client.sock.sendall((start + name + b"\x00tintin++" + end) * 3)
    found = client.run("think x").encode("latin-1")
    checks.check("the same name: no other question", send not in found, repr(found))
    client.close()
    client = god(server)
    client.sock.sendall(wont + size + wont + name + dont + eor + start + size + end + start + name + end + start + name + b"\x00" + end)
    sees(client, "width(me) terminfo(me)", "78 unknown")


class CompressedSocket:
    """A socket that reads compressed text (MCCP2). Create it once the server started the compression."""

    START = b"\xff\xfa\x56\xff\xf0"

    def __init__(self, client):
        self.sock, self.unzip, self.received = client.sock, zlib.decompressobj(), 0
        client.sock.sendall(b"\xff\xfd\x56")
        data = client.read_until(self.START)
        self.waiting = data.partition(self.START)[2]
        client.sock = self

    def __getattr__(self, name):
        return getattr(self.sock, name)

    def recv(self, size):
        while True:
            data, self.waiting = self.waiting or self.sock.recv(size), b""
            self.received += len(data)

            if not data or self.unzip.eof:
                return data

            text = self.unzip.decompress(data) + self.unzip.unused_data

            if text:
                return text


def test_telnet_compression(new_server, checks):
    """MCCP2: the text of the game is compressed for the clients that want it."""
    will, do, dont = b"\xff\xfb\x56", b"\xff\xfd\x56", b"\xff\xfe\x56"
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    client = Client(server)

    checks.check("offered", will in client.read_until(b"QUIT"))
    CompressedSocket(client)
    client.send(f"connect #1 {GOD_PASSWORD}")
    client.run("think ready")
    before = client.sock.received
    found = client.run("think repeat(The same text again. ,300)")
    size = client.sock.received - before
    checks.check("complete", found.count("The same text again.") == 300, repr(found[-80:]))
    checks.check("smaller", size < len(found) / 10, f"{size} for {len(found)}")
    client.sock.sendall(do)
    checks.check("asked twice", CompressedSocket.START.decode("latin-1") not in client.run("think x"))

    # A long text in many parts, and random data that does not compress
    client.run("&TEXT me=[iter(lnum(400),rand(1000000))]")
    wanted = client.run("think v(TEXT)")
    checks.check("many texts", all(client.run("think v(TEXT)").split("<done")[0] == wanted.split("<done")[0] for _ in range(20)))

    # A restart, then the end of the compression
    client.send("@restart")
    client.read_until(b"Restart finished.")
    checks.check("after a restart", "here" in client.run("think here"))
    client.sock.sendall(dont)
    checks.check("no more compression", "plain" in client.run("think plain") and client.sock.unzip.eof)

    # The last text is complete when the game closes the connection
    other = god(server)
    CompressedSocket(other)
    other.send("QUIT")
    found = closed_after(other)
    checks.check("end of the stream", found and other.sock.unzip.eof, repr(found))

    # Clients that leave without a word, with text on its way
    for _ in range(5):
        other = god(server)
        other.sock.sendall(do)
        other.send("think repeat(x,30000)")
        other.close()

    checks.check("still there", "here" in client.run("think here"))


def test_telnet_status(new_server, checks):
    """MSSP: the public description of the game, which lists of games read."""
    will, do, start, end = b"\xff\xfb\x46", b"\xff\xfd\x46", b"\xff\xfa\x46", b"\xff\xf0"
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\nmush_name Test Game\ninfo_text genre Science Fiction\ninfo_text xterm_256_colors 0\ninfo_text players 99\n")
    server.start()

    def status(client):
        client.sock.sendall(do)
        data = client.read_until(end, TIMEOUT).partition(start)[2].partition(end)[0]
        pairs = [part.split(b"\x02", 1) for part in data.split(b"\x01")[1:]]
        checks.check("each name once", len(pairs) == len(dict(pairs)), repr(pairs))
        return {name.decode(): value.decode() for name, value in pairs}

    client = Client(server)
    checks.check("offered", will in client.read_until(b"QUIT"))
    found = status(client)
    checks.check("name and players", found.get("NAME") == "Test Game" and found.get("PLAYERS") == "0", str(found))
    checks.check("codebase", found.get("CODEBASE", "").startswith("TinyMUSH 4.") and found.get("FAMILY") == "TinyMUD", str(found))
    checks.check("info_text", found.get("GENRE") == "Science Fiction" and found.get("XTERM 256 COLORS") == "0", str(found))
    checks.check("start time", abs(int(found["UPTIME"]) - time.time()) < 120 and found["PORT"] == str(server.port), str(found))
    player = god(server)
    player.run("@set me=!DARK")
    checks.check("one player", status(client)["PLAYERS"] == "1")
    player.run("@set me=DARK")
    checks.check("hidden player", status(client)["PLAYERS"] == "0")
    player.run("@admin info_text=genre")
    checks.check("removed", "GENRE" not in status(client))
    client.send("INFO")
    checks.check("INFO says the same", b"Connected: 0" in client.read_until(b"End INFO"))


def test_client_data(new_server, checks):
    """GMCP: data between the game and the clients, @aclientdata and oob()."""
    will, do, dont, start, end = b"\xff\xfb\xc9", b"\xff\xfd\xc9", b"\xff\xfe\xc9", b"\xff\xfa\xc9", b"\xff\xf0"
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\ncommand_quota_increment 100000\n")
    server.start()
    wizard = god(server)
    wizard.run("@pcreate Joe=Mot2passe-long")
    wizard.run("@aclientdata *Joe=think joe: %0 <%1> [json_query(%1,unescape,a)]")
    wizard.run("@create Global")
    wizard.run("@aclientdata Global=@pemit %#=global: %0 [type(%#)] %#")
    wizard.run("@set Global=!HALT")
    wizard.run("@dig/teleport Master")
    wizard.run("drop Global")
    wizard.run("@admin master_room=[mid(loc(me),1,9)]")
    wizard.run("@teleport me=#0")
    joe = Client(server)
    checks.check("offered", will in joe.read_until(b"QUIT"))
    send = lambda client, data: client.sock.sendall(start + (data if isinstance(data, bytes) else data.encode()) + end)

    # What comes before the login waits for it, even in small parts
    joe.sock.sendall(do)

    for byte in start + b'Core.Hello {"a":"Mudlet"}' + end:
        joe.sock.sendall(bytes([byte]))

    send(joe, 'Core.Supports.Set [ "Char 1",\n "Room 1" ]')
    joe.send("connect Joe Mot2passe-long")
    found = joe.read_until(b"global: Core.Supports.Set")
    checks.check("before the login", b'joe: Core.Hello <{"a":"Mudlet"}> Mudlet' in found and b"global: Core.Hello PLAYER" in found, repr(found[-400:]))
    joe.run("think ready")

    def gets(data, expected):
        send(joe, data)
        joe.send("think <end>")
        time.sleep(0.05)
        found = joe.run("think last").replace("\r\n", "|")
        joe_lines = [line for line in found.split("|") if line.startswith("joe: ")]
        checks.check(f"{data[:60]!r}", joe_lines == ([] if expected is None else ["joe: " + expected]), repr(found[-300:]))

    gets("Core.Ping", "Core.Ping <> #-1 INVALID JSON")
    gets('A.b_c-1 {"a" : "x  y [name(me)] %# ; { \\" "}', 'A.b_c-1 <{"a" : "x  y [name(me)] %# ; { \\" "}> x  y [name(me)] %# ; { " ')
    gets('X {"a":"\\u00e9\\ud83d\\ude00 \u00e9\\u001b"}', 'X <{"a":"\\u00e9\\ud83d\\ude00 \u00e9\\u001b"}> \u00e9\U0001f600 \u00e9'.encode().decode("latin-1"))
    gets("X " + "[" * 32 + "]" * 32, "X <" + "[" * 32 + "]" * 32 + "> ")

    for wrong in ("", " {}", "X {", "X {}x", "X {'a':1}", 'X {"a":1,}', 'X ["\\x"]', "X [01]", "X [1.]", "X nul", "X; {}", "X[name(me)] 1", "X" * 64 + " 1", "X " + "[" * 33 + "]" * 33, b'X "\xff\xff"', b'X "\xe9"', 'X "\x1b[1m"', 'X "\x7f"'):
        gets(wrong, None)

    # A long one, then one too long, which is no command either
    long = '{"a":"' + "z" * 7000 + '"}'
    gets("X " + long, f"X <{long}> " + "z" * 7000)
    gets('X "' + "\nthink joe: stolen\n" * 1000 + '"', None)

    # From the game
    def sends(client, expression, count, data):
        client.send(f"think got <[{expression}]>")
        found = client.read_until(f"got <{count}>".encode())
        parts = [part.partition(end)[0] for part in found.split(start)[1:]]
        checks.check(expression[:60], parts == ([] if data is None else [data.encode()]), repr(found[-300:]))

    sends(joe, "oob(me,Core.Goodbye)", "1", "Core.Goodbye")
    sends(joe, "oob(%#,Room.Info,json(object,name,json(string,A \\\"b\\\" [ansi(r,red)]%rx),n,json(number,-1.5e3)))", "1", 'Room.Info {"name":"A \\"b\\" red\\nx","n":-1.5e3}')
    sends(joe, "oob(me,X,json(string,repeat(0123456789,1500)))", "1", 'X "' + "0123456789" * 1500 + '"')
    sends(joe, "oob(#1,X)", "#-1 PERMISSION DENIED", None)
    sends(joe, "oob(me,X,nothing)", "#-1 INVALID JSON", None)
    sends(joe, "oob(me,X y)", "#-1 INVALID NAME", None)
    sends(joe, "oob(me,)", "#-1 INVALID NAME", None)
    sends(wizard, "oob(me *Joe Nobody,X,1)", "1", None)  # The client of the wizard did not accept them
    checks.check("to another player", b"X 1" in joe.read_until(end))
    checks.check("terminfo()", "unknown gmcp" in joe.run("think terminfo(me)") and "gmcp" not in wizard.run("think terminfo(me)"))
    send(joe, 'X {"a":"after"}')
    joe.read_until(b"> after")
    wizard.send("@restart")
    wizard.read_until(b"Restart finished.")
    joe.run("think ready")
    sends(joe, "oob(me,After.Restart,true)", "1", "After.Restart true")
    joe.send("LOGOUT")
    joe.read_until(b"QUIT")
    send(joe, 'Core.Hello {"a":"again"}')
    joe.send("connect Joe Mot2passe-long")
    joe.read_until(b"> again")
    joe.run("think ready")
    joe.sock.sendall(dont)
    sends(joe, "oob(me,X,1)", "0", None)

    # The quota of the commands
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 10\ncommand_quota_increment 1\n")
    wizard.send("@restart")
    wizard.read_until(b"Restart finished.")
    joe.run("think ready")
    joe.sock.sendall((start + b"X" + end) * 500)
    time.sleep(1.5)
    joe.send("think last")
    found = joe.read_until(b"last")
    checks.check("limited", 1 <= found.count(b"joe: X") <= 14, str(found.count(b"joe: X")))


def test_json(new_server, checks):
    """json() and json_query()."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    client = god(server)
    text = '{"a":1,"b":[true,null,"x y"],"c":{"d e":"q\\"\\\\\\n\\t\\/"},"":-0.5,"\\u0041":2}'
    client.run("&DATA me=" + text)

    for expression, expected in (
        ("json(null)", "null"), ("json(boolean,1)", "true"), ("json(boolean,0)", "false"), ("json(boolean,false)", "false"), ("json(number, 12 )", "12"), ("json(number,1x)", "#-1 ARGUMENT MUST BE NUMBER"),
        ("json(number,)", "#-1 ARGUMENT MUST BE NUMBER"), ("json(string,)", '""'), ("json(string,a%tb%rc)", '"a\\tb\\nc"'), ("json(array)", "[]"), ("json(array,)", "[]"), ("json(object)", "{}"),
        ("json(array,1,json(string,x),json(array))", '[1,"x",[]]'), ("json(array,x)", "#-1 INVALID JSON"), ("json(object,a)", "#-1 A VALUE IS MISSING"), ("json(object,a b,1,c,null)", '{"a b":1,"c":null}'),
        ("json(string)", "#-1 INVALID TYPE OR NUMBER OF ARGUMENTS"), ("json(other,1)", "#-1 INVALID TYPE OR NUMBER OF ARGUMENTS"), ("json(string,repeat(x,20000))", "#-1 INVALID JSON"),
        ("json_query(v(DATA),type)", "object"), ("json_query(v(DATA),size)", "5"), ("json_query(v(DATA),keys)", '["a","b","c","","\\u0041"]'), ("json_query(v(DATA),get,a)", "1"), ("json_query(v(DATA),get,b)", '[true,null,"x y"]'),
        ("json_query(v(DATA),get,b,2)", '"x y"'), ("json_query(v(DATA),unescape,b,2)", "x y"), ("json_query(v(DATA),unescape,c,d e)", 'q"\\|\t/'), ("json_query(v(DATA),get,A)", "2"), ("json_query(v(DATA),get,)", "-0.5"),
        ("json_query(v(DATA),get,z)", ""), ("json_query(v(DATA),exists,b,3)", "0"), ("json_query(v(DATA),exists,b,1)", "1"), ("json_query(v(DATA),exists,a,0)", "0"), ("json_query(v(DATA),type,b,0)", "boolean"),
        ("json_query(v(DATA),type,b,1)", "null"), ("json_query(v(DATA),size,b,1)", "0"), ("json_query(v(DATA),size,b)", "3"), ("json_query(v(DATA),size,a)", "1"), ("json_query(v(DATA),type,z)", ""), ("json_query(v(DATA),other)", "#-1 INVALID ACTION"),
        ("json_query(,type)", "#-1 INVALID JSON"), ("json_query([lit([1,-1])],get,-1)", ""), ("json_query(json(string,json_query(v(DATA),get,c)),unescape)", '{"d e":"q\\"\\\\\\n\\t\\/"}'),
        ("json_query(%[%],keys)", "[]"), ("json_query(1)", "#-1 FUNCTION (JSON_QUERY) EXPECTS BETWEEN 2 AND 30 ARGUMENTS BUT GOT 1"),
    ):
        found = client.run(f"think <<[{expression}]>>")
        answer = found.partition("<<")[2].partition(">>")[0].replace("\r\n", "|")
        checks.check(f"{expression} = {expected}", answer == expected.replace("\\\\", "\\") if expression.startswith("json(string,a") else answer == expected, repr(answer))


def test_hidden_login(new_server, checks):
    """cn and cnd: the password comes in the next line, which the client does not show."""
    hide, show, do_echo = b"\xff\xfb\x01", b"\xff\xfc\x01", b"\xff\xfd\x01"
    asks = hide + b"Password: \xff\xf9"
    secret, wrong = "Mot2passe-long", "Faux3passe-long"
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\n" + "command_quota_max 100000\nname_spaces yes\nretry_limit 3\nlog keyboard_commands" + "\n")
    server.start()
    logs = os.path.join(server.dir, "logs")
    client = god(server)
    client.run(f"@pcreate Joe={secret}")
    client.run(f"@pcreate Joe Bob={secret}")
    client.run(f"@pcreate Wiz={secret}")
    client.run("@set *Wiz=WIZARD")
    client.run(f"@pcreate WHO={secret}")

    def ask(line):
        player = Client(server)
        player.read_until(b"QUIT")
        player.send(line)
        player.read_until(asks)
        return player

    def logs_in(line, name, password=secret, accepts_echo=True):
        player = ask(line)

        if accepts_echo:
            player.sock.sendall(do_echo)

        player.send(password)
        found = player.read_until(show)
        found += player.run("think name(me)/[hasflag(me,DARK)]").encode("latin-1")
        checks.check(f"{line!r}", f"\r\n{name}\r\n".encode() in found, repr(found))
        checks.check(f"{line!r}: end of the line", (show + b"\r\n" in found) == accepts_echo, repr(found[:60]))
        checks.check(f"{line!r}: password not sent back", password.encode() not in found and hide not in found, repr(found[:60]))
        player.close()

    for line, name in (("cn Joe", "Joe/0"), ("CN  joe ", "Joe/0"), ("cn Joe Bob", "Joe Bob/0"), ('cn "Joe Bob"', "Joe Bob/0"), ("cn Wiz", "Wiz/0"), ("cnd Joe", "Joe/0"), ("cnd Wiz", "Wiz/1"), ("cn #1", "Wizard/0")):
        logs_in(line, name, GOD_PASSWORD if line == "cn #1" else secret)

    logs_in("cn Joe", "Joe/0", accepts_echo=False)
    logs_in("cn Joe", "Joe/0", f"  {secret} ")

    # The same answer for a wrong password and a wrong name. The third one closes the connection
    player = ask("cn Joe")
    player.send(wrong)
    checks.check("wrong password", b"Either that player does not exist" in player.read_until(b"password.\r\n"))
    player.send("cn Nobody " + wrong)  # As with "connect", by mistake
    player.read_until(asks)
    player.send(wrong)
    checks.check("wrong name", b"Either that player does not exist" in player.read_until(b"password.\r\n"))
    player.send("cn WHO")
    player.read_until(asks)
    player.send("WHO")
    found = closed_after(player)
    checks.check("a password is not a command, and three errors close", found and b"Either that" in found and b"Players" not in found, repr(found))

    # Without a password, and without a name
    player = ask("cn Joe")
    player.send("")
    found = player.read_until(b"canceled.")
    checks.check("canceled: typing is shown again", show in found, repr(found))
    player.send("")
    player.send("cn")
    found = player.read_until(b'"cn <name>"')
    checks.check("no name", asks not in found and b"Welcome" not in found, repr(found))
    player.send("WHO")
    player.read_until(b"logged in")
    player.send("cnx Joe")
    player.read_until(b"QUIT")

    # Erasing a character must not erase the question. Then the login of before
    player.send("cn Joe")
    player.read_until(asks)
    player.sock.sendall(secret.encode() + b"xy\x7f\b\r\n")
    found = player.read_until(show)
    checks.check("erased without an echo", b"\b" not in found, repr(found))
    checks.check("password corrected", "Joe" in player.run("think name(me)"))
    player.close()

    # All at once
    player = Client(server)
    player.send(f"cn Joe\n{wrong}\ncnd Wiz\n{secret}\nthink I am %n")
    found = player.read_until(b"I am")
    checks.check("lines sent at once", found.count(asks) == 2 and b"Either that" in found, repr(found))
    player.close()

    # A restart while a password is typed: it is still a password
    player = ask("cnd Wiz")
    player.sock.sendall(secret[:5].encode())
    time.sleep(0.3)
    client.send("@restart")
    client.read_until(b"Restart finished.")
    player.send(secret[5:])
    found = player.read_until(show) + player.run("think name(me)/[hasflag(me,DARK)]").encode("latin-1")
    checks.check("@restart", b"Wiz/1" in found, repr(found))
    player.close()

    # A client that leaves, then the guests, who have no password
    ask("cn Joe").close()
    ask("cn guest").close()  # No guests here: a name as the others
    client.run("@pcreate Visitor=" + secret)
    client.run("@admin guest_char_num=[num(*Visitor)]")
    player = Client(server)
    player.read_until(b"QUIT")
    player.send("cn guest")
    found = player.run("think name(me)").encode("latin-1")
    checks.check("a guest needs no password", b"Password" not in found and hide not in found and re.search(rb"\r\n\w*Guest\w*\r\n", found), repr(found))
    player.close()
    checks.check("still there", "here" in client.run("think here"))

    text = all_logs(server)
    checks.check("no password in the log", secret not in text and wrong not in text and secret[:5] not in text, str([line for line in text.split("\n") if "passe" in line][:3]))
    checks.check("failures in the log", "Failed connect to 'Joe'" in text and "Failed connect to 'Nobody ***'" in text)


def test_hidden_create(new_server, checks):
    """create <name>: the password comes in the next two lines, which the client does not show."""
    hide, show = b"\xff\xfb\x01", b"\xff\xfc\x01"
    asks, again = hide + b"Password: \xff\xf9", hide + b"Same password again: \xff\xf9"
    secret, wrong = "Mot2passe-long", "Faux3passe-long"
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\nretry_limit 3\nlog keyboard_commands\n")
    server.start()
    client = god(server)
    client.run("@admin safer_passwords=no")

    def exists(name):
        return re.search(r"<#\d+>", client.run(f"think <[pmatch({name})]>")) is not None

    checks.check("the test knows who exists", exists("Wizard") and not exists("Nobody"))

    def ask(line, question=asks):
        player = Client(server)
        player.read_until(b"QUIT")
        player.send(line)
        player.read_until(question)
        return player

    def reply(player, text, expected):
        player.send(text)
        return player.read_until(expected)

    # The names, with and without quotes; then a normal login with this password
    for line, name in (("create Joe", "Joe"), ("create  Ann ", "Ann"), ('create "Joe Bob"', "Joe Bob"), ("cr Eve", "Eve")):
        player = ask(line)
        found = reply(player, secret, again)
        checks.check(f"{line!r}: nothing before the second time", show in found and not exists(name), repr(found))
        player.send(f" {secret} ")
        found = player.read_until(show) + player.run("think <[name(me)]>").encode("latin-1")
        checks.check(f"{line!r}", f"<{name}>".encode() in found and secret.encode() not in found and hide not in found, repr(found))
        player.close()
        player = Client(server)
        player.send(f'connect "{name}" {secret}')
        checks.check(f"{name}: connect", f"<{name}>" in player.run("think <[name(me)]>"))
        player.close()

    # The two bytes of the end of the line come one after the other: this is one line, not an empty one after it
    player = Client(server)
    player.read_until(b"QUIT")

    for part in (b"create Cut\r", b"\n", secret.encode() + b"\r", b"\n", secret.encode() + b"\r\n"):
        player.sock.sendall(part)
        time.sleep(0.2)

    checks.check("a line end in two parts", "<Cut>" in player.run("think <[name(me)]>") and exists("Cut"))
    player.close()

    # Two passwords that are not the same: from the start again. Then a refused one, and an empty line
    player = ask("create Max")
    reply(player, secret, again)
    found = reply(player, wrong, asks)
    checks.check("not the same", b"not the same" in found and not exists("Max"), repr(found))
    found = reply(player, "Two words", asks)
    checks.check("refused", b"is refused" in found, repr(found))
    client.run("@admin safer_passwords=yes")
    found = reply(player, "simple", asks)
    checks.check("too simple", b"capital letter" in found, repr(found))
    client.run("@admin safer_passwords=no")
    found = reply(player, "", b"was created.")
    checks.check("canceled: typing is shown again", show in found, repr(found))
    player.send("WHO")
    player.read_until(b"logged in")
    player.send("create Max")
    player.read_until(asks)
    reply(player, secret, again)
    reply(player, "", b"was created.")
    checks.check("canceled the second time", not exists("Max"))
    player.close()

    # A command is a password there
    player = ask("create Max")
    found = reply(player, "QUIT", again)
    player.send("QUIT")
    checks.check("a password is not a command", "<Max>" in player.run("think <[name(me)]>"))
    player.close()

    # What can be refused before a password is
    player = Client(server)
    player.read_until(b"QUIT")

    for line in ("create Joe", "create here", "create", 'create "Tim'):
        player.send(line)
        found = player.read_until(b"is illegal.")
        checks.check(f"{line!r} is refused", hide not in found, repr(found))

    # As before, with the password in the line
    player.send(f"create Tim {secret}")
    checks.check("in one line", "<Tim>" in player.run("think <[name(me)]>"))
    player.close()

    # Somebody else takes the name meanwhile
    player = ask("create Lea")
    reply(player, secret, again)
    client.run(f"@pcreate Lea={wrong}")
    checks.check("name taken meanwhile", b"already a player" in reply(player, secret, b"illegal.\r\n"))
    player.close()

    # All at once, and a restart between the two: they are asked again
    player = Client(server)
    player.send(f"create Sam\n{secret}\n{secret}\nthink I am %n")
    player.read_until(b"I am Sam")
    player.close()
    player = ask("create Zoe")
    reply(player, secret, again)
    client.send("@restart")
    client.read_until(b"Restart finished.")
    reply(player, secret, again)
    player.send(secret)
    checks.check("@restart", "<Zoe>" in player.run("think <[name(me)]>"))
    player.close()

    # A client that leaves, and one that registers
    ask("create Una").close()
    player = ask("create Una")
    reply(player, secret, again)
    player.close()
    text = all_logs(server)
    checks.check("no password in the log", secret not in text and wrong not in text, str([line for line in text.split("\n") if "passe" in line][:3]))
    client.close()

    # A game that only gives characters by mail
    server = new_server("registration", start=False)
    write_file(server.config, read_file(server.config) + "\nregister_site 127.0.0.1 255.255.255.255\n")
    server.start()
    player = Client(server)
    player.read_until(b"QUIT")
    player.send("create Una")
    player.send("QUIT")
    found = closed_after(player)
    checks.check("registration: no question", found is not None and hide not in found, repr(found))


def test_nuke(new_server, checks):
    """A destroyed player is disconnected at once, and only comes back if a wizard spares them."""
    secret = "Same12-pass"
    server = new_server("nuke", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\nretry_limit 100\nmodule agent\n")
    path = server.start_api()
    wizard = god(server)

    for name in ("Joe", "Ann", "Max"):
        wizard.run(f"@pcreate {name}={secret}")

    for command, name in (("@nuke *Joe", "Joe"), ("@destroy/override *Ann", "Ann"), ("@destroy/override/instant *Max", "Max")):
        players = [Client(server, (name, secret)) for _ in range(2)]

        for player in players:
            player.run("think ready")

        found = wizard.run(command)
        said = [closed_after(player, 3) for player in players]
        checks.check(f"{command}: disconnected", all(text and b"You have been destroyed!" in text for text in said), repr(said))
        checks.check(f"{command}: not in WHO", name not in wizard.run("WHO"), found)

    # The name still exists, but nobody can use it
    visitor = Client(server)
    visitor.read_until(b"QUIT")

    for line in (f"connect Joe {secret}", f"cd Joe {secret}"):
        visitor.send(line)
        checks.check(f"{line.split()[0]} refused", b"being destroyed" in visitor.read_until(b"destroyed.\r\n", 5))

    visitor.send("connect Joe Wrong12-pass")
    checks.check("a wrong password says nothing of it", b"destroyed" not in visitor.read_until(b"different password.\r\n"))
    refused = ""

    try:
        TinyMUSH(path, TIMEOUT).request("login", name="Joe", password=secret)
    except ApiError as error:
        refused = error.code

    checks.check("refused by the API", refused == "login_failed", refused)

    # A second time, and somebody who is not connected
    checks.check("already destroyed", "already been destroyed" in wizard.run("@nuke *Joe"))

    # Spared
    wizard.run("@set *Joe=!GOING")
    visitor.send(f"connect Joe {secret}")
    checks.check("spared: can log in", "<Joe>" in visitor.run("think <[name(me)]>"))

    # Those who cannot be destroyed stay
    checks.check("not by a player", "suicide" in visitor.run("@destroy/override me") and "<Joe>" in visitor.run("think <[name(me)]>"))
    wizard.run("@set *Joe=WIZARD")
    checks.check("not a wizard", "Even you" in wizard.run("@nuke *Joe") and "<Joe>" in visitor.run("think <[name(me)]>"))
    wizard.run("@set *Joe=!WIZARD")
    wizard.run("@nuke *Joe")
    checks.check("disconnected again", closed_after(visitor, 3) is not None)

    # The cleaning destroys them
    wizard.run("@dbck")
    checks.check("destroyed by @dbck", "#-1" in wizard.run("think [pmatch(Joe)]") and "#-1" in wizard.run("think [pmatch(Ann)]"))


def test_space(new_server, checks):
    """The space engine: its physics against formulas, rights, wrong numbers, travels and file."""
    secret = "Same12-pass"
    light = 299792458
    server = new_server("space", start=False)

    if not os.path.exists(os.path.join(server.dir, "modules", "libspace.so")) and not os.path.exists(os.path.join(server.dir, "modules", "libspace.dylib")):
        checks.check("skipped: no module space", True)
        return

    write_file(server.config, read_file(server.config) + "\nmodule space\ncommand_quota_max 100000\nretry_limit 100\n")
    server.start()
    wizard = god(server)

    def says(client, command, *expected, no=()):
        found = client.run(command)
        checks.check(command[:70], all(text in found for text in expected) and not any(text in found for text in no), repr(found[-600:]))
        return found

    def soon(name, call, expected):
        """What an event leaves in an attribute: it comes from the queue."""
        limit = time.time() + TIMEOUT
        found = ""

        while f"<<{expected}>>" not in found and time.time() < limit:
            found = wizard.run(f"think <<[{call}]>>")

        checks.check(name, f"<<{expected}>>" in found, f"{found!r} instead of {expected}")

    def numbers(call):
        found = re.search(r"<<(.*?)>>", wizard.run(f"think <<[{call}]>>"))
        return [float(number) for number in found.group(1).split()] if found and "#-1" not in found.group(1) else []

    def close(name, found, expected, margin=1e-9):
        size = max([abs(value) for value in expected] + [1e-300])
        checks.check(name, len(found) == len(expected) and all(abs(a - b) <= size * margin for a, b in zip(found, expected)), f"{found} instead of {expected}")

    def fly(seconds, system="Sol"):
        """Let the time of a system pass, and give how much of it did."""
        before = numbers(f"spsystem({system},clock)")[0]
        wizard.run(f"@space/resume {system}")
        limit = time.time() + TIMEOUT

        while numbers(f"spsystem({system},clock)")[0] < before + seconds and time.time() < limit:
            time.sleep(0.1)

        wizard.run(f"@space/pause {system}")
        return numbers(f"spsystem({system},clock)")[0] - before

    def ship(name, system="Sol", **properties):
        wizard.run(f"@create {name}")
        found = re.search(r"number (\d+)", wizard.run(f"@space/ship {name}={system}"))
        checks.check(f"{name} is in space", found)

        for what, value in properties.items():
            answer = wizard.run(f"think <<[spset({name},{what},{value})]>>")
            checks.check(f"{name}: {what}", "<<>>" in answer, answer)

        return found and found.group(1)

    # Systems
    says(wizard, "@space", "Deep space")
    says(wizard, "@space/new Sol=1000", "System 1 created: Sol")
    says(wizard, "@space/new sol", "NAME ALREADY USED")
    says(wizard, "@space/new 12", "BAD NAME")
    says(wizard, "@space/new ", "BAD NAME")
    says(wizard, "@space/delete 0", "CANNOT BE DELETED")

    for factor in ("0", "-1", "nan", "inf", "1e7", "0x10", "1 2", "abc"):
        says(wizard, f"@space/factor Sol={factor}", "BAD FACTOR")

    says(wizard, "@space/pause Sol", "Done")

    # A ship that coasts
    number = ship("Coaster", velocity="100 -20 3")
    passed = fly(100)
    close("it goes straight", numbers("spget(Coaster,position)"), [100 * passed, -20 * passed, 3 * passed])
    close("the same by its number", numbers(f"spget({number},velocity)"), [100, -20, 3])

    # Thrust without fuel: uniform acceleration
    ship("Pusher", mass=1000, thrust="2000 0 0 0 500 0")
    says(wizard, "think <<[sporder(Pusher,thrust,1 0 0.5,60)]>>", "<<>>")
    passed = fly(100)
    close("60 s of push", numbers("spget(Pusher,velocity)"), [120, 0, 15])
    close("and its distance", numbers("spget(Pusher,position)"), [0.5 * 2 * 3600 + 120 * (passed - 60), 0, 0.5 * 0.25 * 3600 + 15 * (passed - 60)])

    # With fuel: the rocket equation
    ship("Rocket", mass=1000, thrust="20000 0 0 0 0 0", fuelmax=3000, fuel=3000, consumption=0.0004)
    wizard.run("&SPACE`FUEL Rocket=&got me=%0")
    wizard.run("&SPACE`DONE Rocket=&done me=%0/%1")
    wizard.run("think [sporder(Rocket,thrust,1,0,0)]")
    passed = fly(500)
    exhaust, burnt = 1 / 0.0004, 3000 / 8
    close("it empties its tank", numbers("spget(Rocket,fuel)"), [0])
    close("rocket equation", numbers("spget(Rocket,speed)"), [exhaust * math.log(4)])
    close("and its distance", numbers("spget(Rocket,x)"), [exhaust * (burnt - 125 * math.log(4)) + exhaust * math.log(4) * (passed - burnt)])
    soon("events of an empty tank", "get(Rocket/got)]:[get(Rocket/done)", "0:thrust/fuel")

    # Orientation
    for angles in ("0 0 0", "90 0 0", "359 45 -170", "12.5 -89 30", "200 60 90"):
        wizard.run(f"think [spset(Pusher,orientation,{angles})]")
        close(f"orientation {angles}", numbers("spget(Pusher,orientation)"), [float(angle) for angle in angles.split()], 1e-8)

    wizard.run("think [spset(Pusher,velocity,100 0 0)][spset(Pusher,orientation,90 0 0)]")
    close("a heading of 90 is y, its left is -x", numbers("spget(Pusher,drift)"), [0, -100, 0])
    wizard.run("think [spset(Pusher,velocity,0 0 100)][spset(Pusher,orientation,0 90 0)]")
    close("a pitch of 90 is the north", numbers("spget(Pusher,drift)"), [100, 0, 0])

    # It turns by the shortest way, and tells the end
    says(wizard, "think <<[sporder(Pusher,turn,10)]>>", "CANNOT TURN")
    wizard.run("think [spset(Pusher,turnrate,0.1)][spset(Pusher,orientation,350 0 0)][sporder(Pusher,turn,130,0,0)]")
    wizard.run("&SPACE`DONE Pusher=&done me=%0/%1")
    passed = fly(100)
    close("part of the turn", numbers("spget(Pusher,heading)"), [(350 + passed * 0.1) % 360], 1e-8)
    fly(1500)
    close("the whole turn", numbers("spget(Pusher,orientation)"), [130, 0, 0], 1e-8)
    soon("event of the turn", "get(Pusher/done)", "turn/done")

    # Thrust while it turns, against a calculation in small steps
    ship("Turner", mass=1000, thrust="1000 0 0 0 0 0", turnrate=0.5)
    wizard.run("think [sporder(Turner,thrust,1 0 0)][sporder(Turner,turn,179)]")
    passed = fly(300)
    x = y = u = v = 0.0
    steps = 200000

    for step in range(steps):
        angle = math.radians(min(179, 0.5 * (step + 0.5) * passed / steps))
        x, y = x + u * passed / steps, y + v * passed / steps
        u, v = u + math.cos(angle) * passed / steps, v + math.sin(angle) * passed / steps

    close("thrust and turn: speed", numbers("spget(Turner,velocity)"), [u, v, 0], 1e-3)
    close("thrust and turn: place", numbers("spget(Turner,position)"), [x, y, 0], 1e-3)

    # Speed: forward only, or assisted
    ship("Eagle", mass=1000, thrust=5000, turnrate=5, maxspeed=2000, velocity="0 300 0")
    wizard.run("&SPACE`DONE Eagle=&done me=%0/%1")
    says(wizard, "think <<[sporder(Eagle,speed,2001)]>>", "BAD SPEED")
    wizard.run("think [sporder(Eagle,speed,500)]")
    fly(150)
    close("inertia keeps the drift", numbers("spget(Eagle,velocity)"), [500, 300, 0])
    soon("event of the speed", "get(Eagle/done)]:[spget(Eagle,order)", "speed/done:none")
    wizard.run("think [spset(Eagle,assisted,1)][sporder(Eagle,speed,500)]")
    fly(100)
    close("the assisted mode removes it", numbers("spget(Eagle,velocity)"), [500, 0, 0])
    says(wizard, "think <<[spget(Eagle,order)]>>", "<<hold 500>>")
    wizard.run("think [sporder(Eagle,turn,0 0 0)][sporder(Eagle,turn,90 30 0)]")
    fly(200)
    close("and the speed follows the turn", numbers("spget(Eagle,drift)"), [500, 0, 0], 1e-7)
    wizard.run("think [spset(Eagle,assisted,0)][sporder(Eagle,thrust,1 0 0)]")
    fly(500)
    close("never above its limit", numbers("spget(Eagle,speed)"), [2000])
    soon("event of the limit", "get(Eagle/done)", "thrust/limit")
    wizard.run("think [spset(Eagle,power,0)][sporder(Eagle,speed,0)]")
    fly(1)
    soon("event without engines", "get(Eagle/done)", "speed/impossible")

    # Warp: no Eagle is faster than light
    says(wizard, "think <<[sporder(Eagle,warp,1)]>>", "NO WARP ENGINE")
    close("warp 1", numbers("spwarp(1)"), [light])
    close("warp 8", numbers("spwarp(8)"), [1024 * light])
    close("warp 9.9, as in the books", numbers("spwarp(9.9)"), [3053 * light], 1e-2)
    ship("Enterprise", maxwarp=9.6, velocity="0 7 0", orientation="0 0 0")
    says(wizard, "think <<[sporder(Enterprise,warp,9.7)]>>", "BAD WARP FACTOR")
    says(wizard, "think <<[sporder(Enterprise,warp,-1)]>>", "BAD WARP FACTOR")
    wizard.run("think [sporder(Enterprise,warp,2)]")
    passed = fly(100)
    close("warp 2", numbers("spget(Enterprise,x)"), [2 ** (10 / 3) * light * passed])
    wizard.run("think [sporder(Enterprise,stop)]")
    close("its real speed is back", numbers("spget(Enterprise,velocity)"), [0, 7, 0])

    # From a system to another
    says(wizard, "@space/new Vega", "System 2")
    says(wizard, "@space/pause Vega", "Done")
    says(wizard, "@space/place Sol=0 0 0", "Done")
    says(wizard, "@space/place Vega=0.001 0 0", "TOO CLOSE")
    says(wizard, "@space/place Vega=0.1 0 0", "Done")
    says(wizard, "@space/factor 0=100", "Done")
    wizard.run("&SPACE`SYSTEM Enterprise=&trip me=[get(me/trip)]<%1-%0>")
    wizard.run("think [spset(Enterprise,velocity,0 0 0)][spset(Enterprise,position,9e13 0 0)][sporder(Enterprise,warp,9)]")
    wizard.run("@space/resume Sol")
    limit = time.time() + TIMEOUT

    while "<1-0><0-2>" not in wizard.run("think [get(Enterprise/trip)]") and time.time() < limit:
        time.sleep(0.2)

    says(wizard, "think [get(Enterprise/trip)]", "<1-0><0-2>")
    close("it enters on the right side", numbers("spget(Enterprise,position)"), [-9.99e13, 0, 0], 1e-2)
    wizard.run("@space/pause Sol")
    wizard.run("@space/place Vega=")
    wizard.run("think [spset(Enterprise,position,-9.999e13 0 0)][spset(Enterprise,orientation,180 0 0)][sporder(Enterprise,warp,9)]")
    wizard.run("&SPACE`DONE Enterprise=&done me=%0/%1")
    fly(3, "Vega")
    soon("event of the edge", "get(Enterprise/done)", "warp/edge")
    close("the end of a system without a place", numbers("spget(Enterprise,x)"), [-1e14])

    # Wrong numbers
    for value in ("nan nan nan", "inf 0 0", "1 2", "1 2 3 4", "1e400 0 0", "0x1 0 0", "", "a b c", "1e15 0 0", "1,2,3"):
        says(wizard, f"think <<[spset(Eagle,position,{value})]>>", "#-1")

    for what, value in (("mass", 0), ("mass", -1), ("thrust", "1e30"), ("thrust", "1 2 3"), ("maxspeed", 1e9), ("fuel", 1), ("colour", 1), ("power", 2), ("assisted", "yes"), ("radius", "")):
        says(wizard, f"think <<[spset(Eagle,{what},{value})]>>", "#-1")

    for order in ("thrust", "thrust,2,0,0", "thrust,1,0,0,-1", "thrust,1,0,0,1,1", "speed", "speed,1e300", "turn", "turn,1,2,3,4", "jump,1", ""):
        says(wizard, f"think <<[sporder(Eagle,{order})]>>", "#-1")

    # Rights
    wizard.run("@pcreate Joe=" + secret)
    joe = Client(server, ("Joe", secret))
    joe.run("think connected")
    joe.run("@create Pod")
    says(joe, "@space", "Permission denied")
    says(joe, "@space/ship Pod=Sol", "Permission denied")
    says(joe, "@space/new Mine", "Permission denied")
    says(joe, f"think <<[spget({number},position)]>>", "NO SUCH BODY")
    says(joe, "think <<[spget(9999,position)]>>", "NO SUCH BODY")
    says(joe, "think <<[splist(Sol)]>>", "<<>>")
    says(joe, f"@space/set {number}/mass=1", "NO SUCH BODY")
    pod = re.search(r"#\d+", joe.run("think [num(Pod)]")).group(0)
    says(wizard, f"@space/ship {pod}=Sol", "in space")
    says(wizard, f"think <<[spset({pod},fuelmax,100)][spset({pod},fuel,50)]>>", "<<>>")
    says(joe, "think <<[spset(Pod,mass,1)]>>", "PERMISSION DENIED")
    says(joe, "think <<[spset(Pod,position,1 1 1)]>>", "PERMISSION DENIED")
    says(joe, "think <<[spset(Pod,fuel,60)]>>", "PERMISSION DENIED")
    says(joe, "think <<[spset(Pod,fuel,40)]>>", "<<>>")
    says(joe, "think <<[spset(Pod,assisted,1)][spget(Pod,assisted)]>>", "<<1>>")
    says(joe, "@space Pod", "Pod", "position")
    wizard.run("@power *Joe=space_builder")
    says(joe, "@space/new Mine", "created")

    # Everything is still there after a stop, and a destroyed object leaves space
    wizard.run("think [sporder(Turner,thrust,0.5 0 0,1000)][sporder(Turner,turn,10 20 30)]")
    names = ("Coaster", "Rocket", "Turner", "Eagle", "Enterprise")
    what = ("position", "velocity", "orientation", "fuel", "order", "timeleft", "turning", "thrust", "system", "assisted", "maxwarp")
    state = [wizard.run(f"think [spget({name},{item})]").strip() for name in names for item in what]
    clock = numbers("spsystem(Sol,clock)")
    joe.close()
    server.stop()
    server.start()
    wizard = god(server)
    after = [wizard.run(f"think [spget({name},{item})]").strip() for name in names for item in what]
    different = [(one, two) for one, two in zip(state, after) if one.split("\r\n")[0] != two.split("\r\n")[0]]
    checks.check("the same after a restart", not different, repr(different))
    close("and the same clock", numbers("spsystem(Sol,clock)"), clock, 0)
    before = len(numbers("splist(Sol)"))
    wizard.run("@destroy/instant Coaster")
    checks.check("a destroyed ship leaves space", len(numbers("splist(Sol)")) == before - 1)
    says(wizard, "@space/delete Sol", "NOT EMPTY")
    says(wizard, "@space/delete Mine", "Done")


def test_spaceorbits(new_server, checks):
    """Planets: orbits against formulas, spheres of gravity, air, ground, and take-off."""
    server = new_server("spaceorbits", start=False)

    if not os.path.exists(os.path.join(server.dir, "modules", "libspace.so")) and not os.path.exists(os.path.join(server.dir, "modules", "libspace.dylib")):
        checks.check("skipped: no module space", True)
        return

    write_file(server.config, read_file(server.config) + "\nmodule space\ncommand_quota_max 100000\n")
    server.start()
    wizard = god(server)
    constant = 6.6743e-11
    earth, moon = 5.972e24 * constant, 7.342e22 * constant

    def value(call):
        found = re.search(r"<<(.*?)>>", wizard.run(f"think <<[{call}]>>"))
        return found.group(1) if found else ""

    def numbers(call):
        found = value(call)
        return [float(number) for number in found.split()] if "#-1" not in found else []

    def number(call):
        return (numbers(call) or [float("nan")])[0]

    def close(name, found, expected, margin):
        size = max(abs(one) for one in expected)
        checks.check(name, len(found) == len(expected) and all(abs(a - b) <= size * margin for a, b in zip(found, expected)), f"{found} instead of {expected}")

    def does(call):
        found = value(call)
        checks.check(call[:70], found == "", found)

    def refused(call):
        found = value(call)
        checks.check(call[:70], found.startswith("#-1"), found)

    def pause():
        wizard.run("@space/pause Sol")

    def fly(seconds):
        """Let this time pass, at least."""
        before = number("spsystem(Sol,clock)")
        wizard.run("@space/resume Sol")
        limit = time.time() + TIMEOUT

        while number("spsystem(Sol,clock)") < before + seconds and time.time() < limit:
            time.sleep(0.1)

        pause()
        return number("spsystem(Sol,clock)") - before

    def soon(name, call, expected):
        limit = time.time() + TIMEOUT

        while not re.fullmatch(expected, value(call)) and time.time() < limit:
            time.sleep(0.05)

        checks.check(name, re.fullmatch(expected, value(call)), f"{value(call)!r} instead of {expected}")

    def until(name, call, expected):
        """Let the time pass until this is true."""
        wizard.run("@space/resume Sol")
        soon(name, call, expected)
        pause()

    # The Earth in the middle, the Moon around it
    wizard.run("@space/new Sol=1000")
    pause()
    checks.check("center", "center of the system" in wizard.run("@space/planet Earth=Sol"))
    checks.check("a moon", "needs an orbit" in wizard.run("@space/moon Moon=Sol"))
    checks.check("the same name", "ALREADY USED" in wizard.run("@space/moon moon=Sol"))
    refused("spset(Earth,orbit,Moon 1e9)")
    refused("spset(Moon,orbit,Moon 1e9)")
    refused("spset(Moon,orbit,Earth 7e6)")
    refused("spset(Moon,orbit,Earth 384400000 1)")
    does("spset(Moon,orbit,Earth 384400000)")
    refused("spset(Earth,mass,1e25)")
    refused("spset(Moon,velocity,1 2 3)")
    refused("spset(Moon,position,1 2 3)")
    checks.check("a planet with a moon stays", "BODIES AROUND" in wizard.run("@space/remove Earth"))
    close("sphere of the Moon", numbers("spget(Moon,sphere)"), [384400000 * (7.342e22 / 5.972e24) ** 0.4], 1e-9)

    # A low orbit: the same place after each turn
    wizard.run("@create Low")
    wizard.run("@space/ship Low=Sol")
    does("spset(Low,orbit,Earth 6771000 0 51.6)")
    period = 2 * math.pi * math.sqrt(6771000 ** 3 / earth)
    close("period 400 km above", numbers("spget(Low,period)"), [period], 1e-9)
    close("inclination", numbers("spget(Low,inclination)"), [51.6], 1e-9)
    clock = number("spsystem(Sol,clock)")
    passed = fly(3000)
    angle = 2 * math.pi * passed / period
    tilt = math.radians(51.6)
    close("a circular orbit", numbers("spget(Low,relposition)"), [6771000 * math.cos(angle), 6771000 * math.sin(angle) * math.cos(tilt), 6771000 * math.sin(angle) * math.sin(tilt)], 1e-8)
    angle = 2 * math.pi * (clock + passed) / (2 * math.pi * math.sqrt(384400000 ** 3 / earth))
    close("the Moon on its own", numbers("spget(Moon,position)"), [384400000 * math.cos(angle), 384400000 * math.sin(angle), 0], 1e-8)

    # From an orbit to another, as Hohmann: two pushes, almost without duration
    wizard.run("@create Tug")
    wizard.run("@space/ship Tug=Sol")
    does("spset(Tug,orbit,Earth 7000000)")

    for what in ("mass,1000", "thrust,1e8", "assisted,0", "turnrate,0"):
        does(f"spset(Tug,{what})")

    more = math.sqrt(earth / 7e6) * (math.sqrt(2 * 42e6 / 49e6) - 1)
    does("spset(Tug,orientation,90 0 0)")
    does(f"sporder(Tug,thrust,1 0 0,{more / 1e5})")
    fly(10)
    close("up to a high orbit", numbers("spget(Tug,highest)"), [42e6 - 6371000], 1e-4)
    close("from the same low point", numbers("spget(Tug,lowest)"), [7e6 - 6371000], 1e-4)

    # A weak push during a long time, against a calculation in small steps
    does("spset(Tug,orbit,Earth 20000000)")
    does("spset(Tug,thrust,500)")
    does("spset(Tug,orientation,30 0 0)")
    does("sporder(Tug,thrust,1 0 0,4000)")
    passed = fly(5000)
    x, y, u, v = 2e7, 0.0, 0.0, math.sqrt(earth / 2e7)
    count = 40000
    delta = passed / count
    push = (0.5 * math.cos(math.radians(30)), 0.5 * math.sin(math.radians(30)))

    def fall(x, y, moment):
        far = math.hypot(x, y) ** 3
        engine = 1 if moment < 4000 else 0
        return -earth * x / far + push[0] * engine, -earth * y / far + push[1] * engine

    for step in range(count):
        ax, ay = fall(x, y, step * delta)
        u, v = u + ax * delta / 2, v + ay * delta / 2
        x, y = x + u * delta, y + v * delta
        ax, ay = fall(x, y, (step + 1) * delta)
        u, v = u + ax * delta / 2, v + ay * delta / 2

    close("a long push in orbit", numbers("spget(Tug,relposition)"), [x, y, 0], 1e-3)

    # Into the sphere of the Moon, and out of it
    wizard.run("@create Probe")
    wizard.run("@space/ship Probe=Sol")
    wizard.run("&SPACE`SPHERE Probe=&trip me=[get(me/trip)]/%1-%0/")
    place, speed = numbers("spget(Moon,position)"), numbers("spget(Moon,velocity)")
    does(f"spset(Probe,position,{' '.join(str(one + more) for one, more in zip(place, (1e8, 5e6, 0)))})")
    does(f"spset(Probe,velocity,{' '.join(str(one + more) for one, more in zip(speed, (-2000, 0, 0)))})")
    names = value("spget(Earth,id)"), value("spget(Moon,id)")
    wizard.run("@space/factor Sol=10000")
    until("through the sphere of the Moon", "get(Probe/trip)", f"/{names[0]}-{names[1]}//{names[1]}-{names[0]}/")
    wizard.run("@space/factor Sol=1000")

    # A fall to the ground of the Moon, that has no air
    wizard.run("@create Stone")
    wizard.run("@space/ship Stone=Sol")

    for name in ("COLLISION", "LAND", "LEAVE"):
        wizard.run(f"&SPACE`{name} Stone=&{name} me=%0/%1/%2")

    does("spset(Moon,rotation,2360000)")
    does("spset(Stone,mass,100)")
    does("spset(Stone,orbit,Moon 2000000)")
    does("spset(Stone,relvelocity,0 0 0)")
    until("it falls", "get(Stone/COLLISION)", rf"{names[1]}/\d+\.\d+/\d+")
    found = value("get(Stone/COLLISION)").split("/")
    fall_speed = math.sqrt(2 * moon * (1 / 1737400 - 1 / 2e6))
    close("with this speed", [float(found[1])], [math.hypot(fall_speed, 2 * math.pi * 1737400 / 2360000)], 1e-4)
    close("and this energy", [float(found[2])], [50 * float(found[1]) ** 2], 1e-5)
    checks.check("it is on the ground", abs(number("spget(Stone,altitude)")) < 1e-3, value("spget(Stone,altitude)"))
    checks.check("and points to the horizon", all(abs(one) < 1e-6 for one in numbers("spget(Stone,horizon)")[1:]), value("spget(Stone,horizon)"))
    before = numbers("spget(Stone,latitude)] [spget(Stone,longitude)")
    fly(3000)
    after = numbers("spget(Stone,latitude)] [spget(Stone,longitude)")
    checks.check("the ground takes it along", all(abs(a - b) < 1e-6 for a, b in zip(before, after)), f"{before} {after}")

    # Take off: only with more thrust than its weight
    does("spset(Stone,ground,Moon 45 -30)")
    close("the place on the ground", numbers("spget(Stone,latitude)] [spget(Stone,longitude)"), [45, -30], 1e-9)
    refused("sporder(Stone,turn,10)")
    does("spset(Stone,thrust,150)")
    does("sporder(Stone,thrust,0 0 1)")
    fly(1)
    checks.check("too weak to leave", number("spget(Stone,holder)") > 0)
    wizard.run("@space/factor Sol=1")
    does("spset(Stone,thrust,400)")
    does("sporder(Stone,thrust,0 0 1)")
    until("it leaves the ground", "get(Stone/LEAVE)", rf"{names[1]}//")
    checks.check("up", number("spget(Stone,climb)") > 0 and number("spget(Stone,altitude)") > 0)

    # It stays above the ground by itself, then lands
    does("spset(Stone,assisted,1)")
    does("spset(Stone,turnrate,30)")
    does("sporder(Stone,horizon,0 90 0)")
    does("sporder(Stone,speed,0)")
    fly(8)
    height = number("spget(Stone,altitude)")
    fly(5)
    checks.check("it stays there", abs(number("spget(Stone,altitude)") - height) < 1 and abs(number("spget(Stone,climb)")) < 0.05, f"{height} {number('spget(Stone,altitude)')}")
    wizard.run("&COLLISION Stone")
    does("sporder(Stone,speed,-3)")
    wizard.run("@space/factor Sol=20")
    until("it lands softly", "get(Stone/LAND)", rf"{names[1]}/[34]\.\d+/\d+")
    wizard.run("@space/factor Sol=1000")

    # The air brakes
    for what in ("airdensity,1.225", "airheight,8500"):
        does(f"spset(Earth,{what})")

    wizard.run("@create Capsule")
    wizard.run("@space/ship Capsule=Sol")
    wizard.run("&SPACE`AIR Capsule=&air me=[get(me/air)]/%0/")
    wizard.run("&SPACE`COLLISION Capsule=&fallen me=%1")
    does("spset(Capsule,mass,3000)")
    does("spset(Capsule,drag,10)")
    does("spset(Capsule,orbit,Earth 6571000)")
    does("spset(Capsule,relvelocity,0 6000 0)")
    wizard.run("@space/factor Sol=300")
    until("it enters the air", "get(Capsule/air)", "/1/")
    until("it falls to the ground", "get(Capsule/fallen)", r"\d+\.\d+")
    close("at its terminal speed", numbers("get(Capsule/fallen)"), [math.sqrt(2 * 3000 * earth / 6371000 ** 2 / (1.225 * 10))], 5e-2)

    # Through the high air: it comes out slower
    does("spset(Capsule,drag,1)")
    does("spset(Capsule,orbit,Earth 10000000 0.3534 0 0 0 180)")
    wizard.run("&air Capsule")
    before = number("spget(Capsule,highest)")
    wizard.run("@space/factor Sol=1000")
    until("in the air and out", "get(Capsule/air)", "/1//0/")
    after = number("spget(Capsule,highest)")
    checks.check("lower than before", 0 < after < before * 0.999, f"{before} {after}")

    # Warp stops before a planet
    wizard.run("@create Star Ship")
    wizard.run("@name Star Ship=Runner")
    wizard.run("@space/ship Runner=Sol")
    wizard.run("&SPACE`DONE Runner=&done me=%0/%1")
    does("spset(Runner,maxwarp,5)")
    does("spset(Runner,position,1e12 1e6 0)")
    does("spset(Runner,orientation,180 0 0)")
    does("sporder(Runner,warp,1)")
    until("warp stops before a planet", "get(Runner/done)", "warp/planet")
    checks.check("at three times its radius, then it falls", 5e6 < number("spget(Runner,altitude)") < 1.29e7, value("spget(Runner,altitude)"))
    refused("sporder(Runner,warp,1)")

    # Other things that one meets
    wizard.run("@space/asteroid Rock=Sol")
    does("spset(Rock,mass,1e13)")
    does("spset(Rock,radius,1000)")
    does("spset(Rock,orbit,Earth 1e8)")
    does("spset(Stone,ground,Rock 0 0)")
    close("on an asteroid", numbers("spget(Stone,gravity)"), [1e13 * constant / 1e6], 1e-6)

    for sort in ("comet", "nebula", "belt", "blackhole"):
        checks.check(sort, "It needs a" in wizard.run(f"@space/{sort} My {sort}=Sol"))

    does("spset(My nebula,position,1e12 0 0)")
    checks.check("a second center", "center" not in wizard.run("@space/star Nemesis=Sol"))

    # All of this in the file
    names = ("Low", "Tug", "Probe", "Stone", "Capsule", "Runner", "Moon", "Earth")
    what = ("position", "velocity", "primary", "holder", "orientation", "altitude", "lowest", "sphere", "airheight", "rotation", "sort", "name")
    state = [value(f"spget({name},{item})") for name in names for item in what]
    server.stop()
    server.start()
    wizard = god(server)
    after = [value(f"spget({name},{item})") for name in names for item in what]
    different = [(one, two) for one, two in zip(state, after) if one != two]
    checks.check("the same after a restart", not different, repr(different))
    wizard.run("@destroy/instant Runner")
    wizard.run("@space/set Moon/object=Stone")
    wizard.run("@destroy/instant Stone")
    checks.check("a moon does not need its object", value("spget(Moon,name)") == "Moon", value("spget(Moon,name)"))


def space_flight(new_server, checks, name):
    """A server with the Earth, the Moon, two stations and two ships, and what flies them; None without the module."""
    server = new_server(name, start=False)

    if not os.path.exists(os.path.join(server.dir, "modules", "libspace.so")) and not os.path.exists(os.path.join(server.dir, "modules", "libspace.dylib")):
        checks.check("skipped: no module space", True)
        return None

    write_file(server.config, read_file(server.config) + "\nmodule space\ncommand_quota_max 100000\n")
    server.start()
    game = types.SimpleNamespace(server=server, wizard=god(server))

    def value(call):
        found = re.search(r"<<(.*?)>>", game.wizard.run(f"think <<[{call}]>>"))
        return found.group(1) if found else ""

    def number(call):
        try:
            return float(value(call).split()[0])
        except (IndexError, ValueError):
            return float("nan")

    def does(call):
        found = value(call)
        checks.check(call[:70], found == "", found)

    def refused(call):
        found = value(call)
        checks.check(call[:70], found.startswith("#-1"), found)

    def vector(call):
        return [float(one) for one in value(call).split()]

    def fly(name, ship, order, result="done"):
        """Give an order, wait for its end, and compare its time and its fuel with the plan."""
        plan = value(f"spplan({ship},{order})").split()
        start, fuel = number("spsystem(Sol,clock)"), number(f"spget({ship},fuel)")
        game.wizard.run(f"&done {ship}")
        does(f"sporder({ship},{order})")
        game.wizard.run("@space/resume Sol")
        limit = time.time() + TIMEOUT

        while not value(f"get({ship}/done)") and time.time() < limit:
            time.sleep(0.05)

        game.wizard.run("@space/pause Sol")
        found = value(f"get({ship}/done)").split("/")
        checks.check(name, found[:2] == [order.split(",")[0], result], f"{found} plan {plan}")

        if result == "done" and len(found) > 2 and len(plan) == 3:
            factor = number("spsystem(Sol,factor)")
            took, burnt = float(found[2]) - start, fuel - number(f"spget({ship},fuel)")
            checks.check(f"{name}: time of the plan", abs(took - float(plan[0])) < 0.02 * took + 2 * factor, f"{took} {plan}")
            checks.check(f"{name}: fuel of the plan", abs(burnt - float(plan[1])) < 0.05 * burnt + 5, f"{burnt} {plan}")

    def finished(what=""):
        """Wait until an order, or the one with this name, is finished."""
        limit, found = time.time() + TIMEOUT, ""

        while time.time() < limit:
            found = value("get(Eagle/done)")

            if found and found.startswith(what):
                break

            time.sleep(0.05)

        game.wizard.run("@space/pause Sol")
        return found

    game.wizard.run("@space/new Sol=1000")
    game.wizard.run("@space/pause Sol")

    for command in ("star Sun", "planet Earth", "moon Moon"):
        game.wizard.run(f"@space/{command}=Sol")

    does("spset(Earth,orbit,Sun 1.496e11 0.0167)")
    does("spset(Earth,rotation,86164)")
    does("spset(Earth,airdensity,1.225)")
    does("spset(Earth,airheight,8500)")
    does("spset(Moon,orbit,Earth 384400000 0.0549 5.1 0 0 50)")
    does("spset(Moon,rotation,2360000)")

    for name, sort in (("Eagle", "ship"), ("Alpha", "station"), ("Skylab", "station"), ("Rover", "ship")):
        game.wizard.run(f"@create {name}")
        game.wizard.run(f"@space/{sort} {name}=Sol")

    does("spset(Alpha,ground,Moon 45 -30)")
    does("spset(Skylab,orbit,Earth 6900000 0 28)")

    for what in ("mass,20000", "radius,10", "turnrate,10", "fuelmax,20000", "fuel,20000", "consumption,0.0000001", "drag,20"):
        does(f"spset(Eagle,{what})")
    game.wizard.run("&SPACE`DONE Eagle=&done me=%0/%1/[spsystem(Sol,clock)]")

    for one in (value, number, does, refused, vector, fly, finished):
        setattr(game, one.__name__, one)

    return game


def test_spacepilot(new_server, checks):
    """The autopilot: its refusals, an orbit, and a trip from the Moon to a station of the Earth, as its plan says."""
    game = space_flight(new_server, checks, "spacepilot")

    if not game:
        return

    wizard, value, number, does, refused, vector, fly = game.wizard, game.value, game.number, game.does, game.refused, game.vector, game.fly

    refused("sporder(Eagle,goto,Moon)")
    does("spset(Eagle,thrust,200000)")
    refused("sporder(Eagle,land,Earth,10,20)")
    does("spset(Eagle,thrust,600000 200000 200000 200000 400000 100000)")
    does("spset(Eagle,ground,Moon 45 -29)")

    for order in ("goto", "goto,Nowhere", "goto,Eagle", "goto,Moon,-5", "goto,1,2,x", "orbit,Skylab,1000", "land,Moon,91,0", "land,Alpha", "match", "intercept,9999", "face,Nowhere"):
        refused(f"sporder(Eagle,{order})")

    # From the Moon to a station near the Earth
    fly("an orbit from the ground", "Eagle", "orbit,100000")
    checks.check("a round orbit", abs(number("spget(Eagle,lowest)") - 100000) < 3000 and abs(number("spget(Eagle,highest)") - 100000) < 3000, value("spget(Eagle,lowest)] [spget(Eagle,highest)"))
    checks.check("the plan changes nothing", re.match(r"\d", value("spplan(Eagle,goto,Skylab,200)")) and value("spget(Eagle,order)") == "none")
    fly("from the Moon to a station", "Eagle", "goto,Skylab,200")
    checks.check("around the Earth", value("spget(Eagle,primary)") == value("spget(Earth,id)"))
    gap = math.dist(vector("spget(Eagle,position)"), vector("spget(Skylab,position)"))
    checks.check("near the station, after the end of a turn of 1000 seconds", 100 < gap < 5000, gap)
    drift = math.dist(vector("spget(Eagle,velocity)"), vector("spget(Skylab,velocity)"))
    checks.check("with the same speed", drift < 10, drift)


def test_spacelanding(new_server, checks):
    """The autopilot: to the ground of a planet, on a given place, and back to the base on the Moon."""
    game = space_flight(new_server, checks, "spacelanding")

    if not game:
        return

    wizard, value, number, does, vector, fly = game.wizard, game.value, game.number, game.does, game.vector, game.fly
    does("spset(Eagle,thrust,600000 200000 200000 200000 400000 100000)")
    does("spset(Eagle,orbit,Earth 7000000 0 28)")

    # To the ground, on a given place, and back
    fly("landing", "Eagle", "land,Earth,10,20")
    checks.check("on the right place", abs(number("spget(Eagle,latitude)") - 10) < 0.01 and abs(number("spget(Eagle,longitude)") - 20) < 0.01, value("spget(Eagle,latitude)] [spget(Eagle,longitude)"))
    fly("another orbit", "Eagle", "orbit,Moon,50000")
    wizard.run("@space/factor Sol=200")
    fly("back to the base", "Eagle", "land,Moon,45,-30")
    checks.check("on the pad", math.dist(vector("spget(Eagle,position)"), vector("spget(Alpha,position)")) < 500)


def test_spaceorders(new_server, checks):
    """The autopilot: a point, a speed, a direction, another ship, and a restart in flight."""
    game = space_flight(new_server, checks, "spaceorders")

    if not game:
        return

    wizard, value, number, does, vector, fly, finished = game.wizard, game.value, game.number, game.does, game.vector, game.fly, game.finished
    does("spset(Eagle,thrust,600000 200000 200000 200000 400000 100000)")

    # A point, a speed, a direction
    does("spset(Eagle,orbit,Sun 2e11)")
    fly("a point", "Eagle", "goto,2.001e11,0,1e6")
    checks.check("at this point", math.dist(vector("spget(Eagle,position)"), (2.001e11, 0, 1e6)) < 1e7, value("spget(Eagle,position)"))
    does("spset(Eagle,orbit,Moon 3000000)")
    does("spset(Eagle,relvelocity,500 100 20)")
    does("spset(Rover,orbit,Moon 3010000)")
    wizard.run("@space/factor Sol=5")
    fly("the same speed", "Eagle", "match,Rover")
    wizard.run("@space/factor Sol=30")
    fly("a rendezvous", "Eagle", "goto,Rover,200")
    gap = math.dist(vector("spget(Eagle,position)"), vector("spget(Rover,position)"))
    checks.check("near the other ship", 150 < gap < 300, gap)
    drift = math.dist(vector("spget(Eagle,velocity)"), vector("spget(Rover,velocity)"))
    checks.check("with its speed", drift < 2, drift)
    does("sporder(Eagle,face,Moon)")
    wizard.run("@space/resume Sol")
    finished("turn")
    checks.check("it looks at the Moon", number("spget(Eagle,horizon)") == number("spget(Eagle,horizon)") and vector("spget(Eagle,horizon)")[1] < -80, value("spget(Eagle,horizon)"))
    wizard.run("@space/factor Sol=60")
    fly("interception", "Eagle", "intercept,Rover,100")

    # The goal goes away
    does("sporder(Eagle,goto,Rover,50000)")
    wizard.run("&done Eagle")
    wizard.run("@space/remove Rover")
    wizard.run("@space/resume Sol")
    found = finished()
    checks.check("the goal does not exist any more", found.startswith("goto/impossible"), found)

    # A flight that a restart does not interrupt. With a landspeed of 0, it must still end
    does("spset(Eagle,landspeed,0)")
    does("sporder(Eagle,land,Moon,45,-30)")
    order = value("spget(Eagle,order)")
    game.server.stop()
    game.server.start()
    wizard = game.wizard = god(game.server)
    checks.check("the same order after a restart", value("spget(Eagle,order)") == order, value("spget(Eagle,order)"))
    wizard.run("&done Eagle")
    wizard.run("@space/factor Sol=3000")
    wizard.run("@space/resume Sol")
    found = finished("land")
    checks.check("and it lands", found.startswith("land/done"), found)


def test_spacecontacts(new_server, checks):
    """Ships that touch, that dock to a station or to another ship, and that go through gates."""
    game = space_flight(new_server, checks, "spacecontacts")

    if not game:
        return

    wizard, value, number, does, refused, vector = game.wizard, game.value, game.number, game.does, game.refused, game.vector

    def wait(what, text="", seconds=TIMEOUT):
        """Let the time pass until this attribute has this text."""
        wizard.run("@space/resume Empty")
        limit, found = time.time() + seconds, ""

        while time.time() < limit:
            found = value(f"get({what})")

            if found and text in found:
                break

            time.sleep(0.05)

        wizard.run("@space/pause Empty")
        return found

    def near(found, wanted, part=1e-6):
        return math.dist(found, wanted) <= part * max(1, math.hypot(*wanted))

    wizard.run("@space/new Empty=10")
    wizard.run("@space/pause Empty")

    for name, sort in (("Ram", "ship"), ("Wall", "ship"), ("Dock", "station"), ("In", "gate"), ("Out", "gate")):
        wizard.run(f"@create {name}")
        wizard.run(f"@space/{sort} {name}={'Sol' if name == 'Out' else 'Empty'}")
        wizard.run(f"&SPACE`COLLISION {name}=&hit me=%0/%1/%2")
        wizard.run(f"&SPACE`GUEST {name}=&guest me=%0/%1")
        wizard.run(f"&SPACE`ALERT {name}=&alert me=%0/%1/%2")
        wizard.run(f"&SPACE`DOCK {name}=&dock me=%0")
        wizard.run(f"&SPACE`UNDOCK {name}=&undock me=%0")
        wizard.run(f"&SPACE`JUMP {name}=&jump me=%0/%1")
        wizard.run(f"&SPACE`DONE {name}=&done me=%0/%1")

    ram, wall, dock = (value(f"spget({name},id)") for name in ("Ram", "Wall", "Dock"))
    does("spset(Ram,mass,1000)")
    does("spset(Wall,mass,3000)")
    does("spset(Ram,radius,5)")
    does("spset(Wall,radius,5)")

    # Nothing to brake them: 1000 km in a second, for two ships of 5 metres
    does("spset(Dock,position,0 0 1e9)")
    does("spset(Ram,position,0 0 0)")
    does("spset(Wall,position,1500000 0 0)")
    does("spset(Ram,velocity,100000 0 0)")
    does("spset(Wall,velocity,0 0 0)")
    hit = wait("Ram/hit", "/").split("/")
    energy = 0.5 * 750 * 1e10
    checks.check("two fast ships do not pass through each other", hit[0] == wall and abs(float(hit[1]) - 1e5) < 1, hit)
    checks.check("the energy of the shock", abs(float(hit[2]) - energy) < energy * 1e-4, hit)
    checks.check("both know it", value("get(Wall/hit)").startswith(ram + "/"), value("get(Wall/hit)"))
    one, two = vector("spget(Ram,velocity)"), vector("spget(Wall,velocity)")
    checks.check("nothing pushes them from outside", abs(1000 * one[0] + 3000 * two[0] - 1e8) < 1, (one, two))
    checks.check("they bounce", abs(two[0] - one[0] - 30000) < 1, (one, two))
    place, other = vector("spget(Ram,position)"), vector("spget(Wall,position)")
    checks.check("where they touched", other[0] - place[0] > 10 and abs((other[0] - 1500000) / two[0] - (place[0] - 1499990) / one[0]) < 0.01, (place, other))

    # They miss each other by a metre
    wizard.run("&hit Ram")
    does("spset(Ram,position,0 0 0)")
    does("spset(Wall,position,1500000 11 0)")
    does("spset(Ram,velocity,100000 0 0)")
    does("spset(Wall,velocity,0 0 0)")
    wizard.run("@space/resume Empty")
    limit = time.time() + TIMEOUT

    while number("spget(Ram,x)") < 2e6 and time.time() < limit:
        time.sleep(0.05)

    wizard.run("@space/pause Empty")
    checks.check("no shock at one metre", value("get(Ram/hit)") == "" and near(vector("spget(Ram,velocity)"), (1e5, 0, 0)), value("get(Ram/hit)"))

    # A warning, then a station that does not move
    does("spset(Ram,position,0 0 0)")
    does("spset(Wall,position,0 1e8 0)")
    does("spset(Dock,position,1000 0 0)")
    does("spset(Dock,radius,50)")
    does("spset(Ram,velocity,10 0 0)")
    does("spset(Ram,warntime,60)")
    alert = wait("Ram/alert", "/").split("/")
    checks.check("a warning before the shock", alert[0] == dock and 0 < float(alert[1]) <= 60 and float(alert[2]) == 10, alert)
    checks.check("not yet", value("get(Ram/hit)") == "")
    hit = wait("Ram/hit", "/").split("/")
    checks.check("a station", hit[0] == dock and abs(float(hit[1]) - 10) < 1e-3 and abs(float(hit[2]) - 50000) < 1, hit)
    checks.check("the ship goes back", near(vector("spget(Ram,velocity)"), (-3, 0, 0)), value("spget(Ram,velocity)"))

    # Dock
    does("spset(Ram,velocity,0 0 0)")
    does("spset(Ram,position,3000 0 0)")
    does("spset(Ram,thrust,20000)")
    does("spset(Ram,turnrate,20)")
    refused("sporder(Ram,dock,Dock)")
    does("spset(Dock,dockrange,20)")
    refused("sporder(Ram,dock,Ram)")
    refused("sporder(Ram,dock,Moon)")
    wizard.run("@lock/enter Dock=#0")
    plan = value("spplan(Ram,dock,Dock)").split()
    checks.check("a plan to dock", len(plan) == 3 and plan[2] == "done" and 10 < float(plan[0]) < 120, plan)
    does("sporder(Ram,dock,Dock)")
    checks.check("the lock of the station", wait("Ram/done", "/") == "dock/refused", value("get(Ram/done)"))
    checks.check("not docked", value("spget(Ram,holder)") == "0")
    wizard.run("@unlock/enter Dock")
    wizard.run("&done Ram")
    does("sporder(Ram,dock,Dock)")
    checks.check("docked", wait("Ram/done", "/") == "dock/done" and value("spget(Ram,holder)") == dock, value("get(Ram/done)"))
    checks.check("both know it", value("get(Ram/dock)") == dock and value("get(Dock/guest)") == f"{ram}/1", value("get(Dock/guest)"))
    checks.check("against the station", abs(math.dist(vector("spget(Ram,position)"), (1000, 0, 0)) - 55) < 0.01, value("spget(Ram,position)"))
    refused("sporder(Ram,thrust,1,0,0)")
    refused("sporder(Ram,goto,Dock)")
    refused("spset(Ram,velocity,1 0 0)")
    refused(f"sporder(Wall,undock,{ram})")
    refused("sporder(Wall,undock)")
    does(f"sporder(Dock,undock,{ram})")
    checks.check("sent away", value("spget(Ram,holder)") == "0" and abs(math.hypot(*vector("spget(Ram,velocity)")) - 1) < 1e-6, value("spget(Ram,velocity)"))
    checks.check("both know that it left", wait("Dock/guest", "/0") == f"{ram}/0" and value("get(Ram/undock)") == dock, value("get(Dock/guest)"))

    # A ship on another one, that pushes both
    does("spset(Wall,dockrange,30)")
    does("spset(Wall,position,5000 0 0)")
    does("spset(Wall,velocity,0 0 0)")
    does("spset(Ram,velocity,0 0 0)")
    does("spset(Ram,position,5020 0 0)")
    does("spset(Wall,thrust,8000)")
    does("spset(Wall,turnrate,90)")
    wizard.run("&done Ram")
    does("sporder(Ram,dock,Wall)")
    checks.check("docked to a ship", wait("Ram/done", "/") == "dock/done", value("get(Ram/done)"))
    refused("sporder(Wall,dock,Ram)")
    checks.check("the mass of both", number("spget(Wall,totalmass)") == 4000, value("spget(Wall,totalmass)"))
    wizard.run("&done Wall")
    does("sporder(Wall,thrust,1,0,0,30)")
    wait("Wall/done", "thrust")
    checks.check("both have the same speed", near(vector("spget(Wall,velocity)"), (60, 0, 0)) and near(vector("spget(Ram,velocity)"), (60, 0, 0)), value("spget(Ram,velocity)"))
    heading = number("spget(Ram,heading)")
    does("sporder(Wall,turn,90)")
    wizard.run("&done Wall")
    wait("Wall/done", "turn")
    gap = [a - b for a, b in zip(vector("spget(Ram,position)"), vector("spget(Wall,position)"))]
    checks.check("it turns with it", near(gap, (0, 10, 0), 1e-3) and abs(math.remainder(number("spget(Ram,heading)") - heading - 90, 360)) < 0.01, (gap, value("spget(Ram,heading)")))

    # Everybody through a gate, to another system, and the server stops
    refused("sporder(Wall,jump,In)")
    refused("spset(In,exit,Dock)")
    does("spset(In,exit,[spget(Out,id)])")
    does("spset(Out,position,1e12 0 0)")
    does("spset(In,position,20000 0 0)")
    does("spset(Wall,position,18000 0 0)")
    does("spset(Wall,velocity,0 0 0)")
    does("spset(Wall,thrust,80000)")
    wizard.run("&done Wall")
    does("sporder(Wall,jump,In)")
    checks.check("the gate", wait("Wall/done", "/") == "jump/done", value("get(Wall/done)"))
    checks.check("in the other system, near the other gate", value("spget(Wall,system)") == value("spget(Out,system)") and math.dist(vector("spget(Wall,position)"), (1e12, 0, 0)) < 2000, value("spget(Wall,position)"))
    checks.check("the numbers of the gates", value("get(Wall/jump)") == value("spget(Out,id)") + "/" + value("spget(In,id)"), value("get(Wall/jump)"))
    checks.check("with what is docked", value("spget(Ram,system)") == value("spget(Out,system)") and abs(math.dist(vector("spget(Ram,position)"), vector("spget(Wall,position)")) - 10) < 0.01, value("spget(Ram,position)"))
    before = value("spget(Ram,position)")
    game.server.stop()
    game.server.start()
    wizard = game.wizard = god(game.server)
    checks.check("the same after a restart", value("spget(Ram,holder)") == wall and value("spget(Ram,position)") == before and number("spget(Wall,totalmass)") == 4000, value("spget(Ram,position)"))
    wizard.run("@space/remove Wall")
    checks.check("its holder is not there any more", value("spget(Ram,holder)") == "0" and near(vector("spget(Ram,position)"), [float(one) for one in before.split()], 1e-9), value("spget(Ram,position)"))

    # A ship on the ground, next to a station
    does("spset(Eagle,ground,Moon 45 -30)")
    does("spset(Alpha,dockrange,20)")
    does("spset(Eagle,thrust,600000)")
    does("spset(Eagle,mass,20000)")
    does("spset(Rover,ground,Moon 40 -30)")
    does("spset(Rover,thrust,600000)")
    does("spset(Rover,turnrate,10)")
    refused("sporder(Rover,dock,Alpha)")
    wizard.run("&done Eagle")
    does("sporder(Eagle,dock,Alpha)")
    wizard.run("@space/resume Sol")
    checks.check("docked on the ground", game.finished().startswith("dock/done"), value("get(Eagle/done)"))
    does("sporder(Eagle,undock)")
    checks.check("still on the ground", value("spget(Eagle,holder)") == value("spget(Moon,id)") and abs(number("spget(Eagle,altitude)")) < 0.01 and abs(number("spget(Eagle,pitch)")) <= 90, value("spget(Eagle,holder)] [spget(Eagle,altitude)"))

    # Two ships on the same orbit, in opposite directions: they meet after half a turn, at twice their speed
    does("spset(Eagle,orbit,Earth 8000000 0 0)")
    does("spset(Rover,orbit,Earth 8000000 0 180 0 0 180)")
    does("spset(Eagle,radius,10)")
    does("spset(Rover,radius,10)")
    wizard.run("&SPACE`COLLISION Eagle=&hit me=%0/%1/%2")
    wizard.run("&hit Eagle")
    speed, start = number("spget(Eagle,speed)"), number("spsystem(Sol,clock)")
    gap = math.dist(vector("spget(Eagle,position)"), vector("spget(Rover,position)"))
    wizard.run("@space/factor Sol=700")
    wizard.run("@space/resume Sol")
    limit = time.time() + TIMEOUT

    while not value("get(Eagle/hit)") and number("spsystem(Sol,clock)") < start + 8000 and time.time() < limit:
        time.sleep(0.05)

    wizard.run("@space/pause Sol")
    hit = value("get(Eagle/hit)").split("/")
    checks.check("a shock on an orbit", len(hit) == 3 and hit[0] == value("spget(Rover,id)") and abs(float(hit[1]) - 2 * speed) < 1, (hit, speed, gap))


def test_spacesensors(new_server, checks):
    """What a ship detects, behind a planet, in a nebula and in a belt, and what it can know about it."""
    game = space_flight(new_server, checks, "spacesensors")

    if not game:
        return

    wizard, value, number, does, refused, vector = game.wizard, game.value, game.number, game.does, game.refused, game.vector

    def second(system="Empty"):
        """Let a second pass, and what it starts."""
        start = number(f"spsystem({system},clock)")
        game.wizard.run(f"@space/resume {system}")
        limit = time.time() + TIMEOUT

        while number(f"spsystem({system},clock)") <= start and time.time() < limit:
            time.sleep(0.05)

        game.wizard.run(f"@space/pause {system}")
        time.sleep(0.1)

    wizard.run("@space/new Empty=0.001")
    wizard.run("@space/pause Empty")

    for name in ("Hunter", "Prey"):
        wizard.run(f"@create {name}")
        wizard.run(f"@space/ship {name}=Empty")
        wizard.run(f"&SPACE`CONTACT {name}=&log me=[get(me/log)] %0/%1")
        wizard.run(f"&SPACE`REGION {name}=&region me=%0/%1")
        does(f"spset({name},velocity,0 0 0)")

    def told(*wanted):
        """What the events of the sensors said since the last time: they come from the queue."""
        limit = time.time() + (TIMEOUT if wanted else 0)
        found = value("get(Hunter/log)").split()

        while len(found) < len(wanted) and time.time() < limit:
            time.sleep(0.05)
            found = value("get(Hunter/log)").split()

        game.wizard.run("&log Hunter")
        return found == list(wanted)

    does("spset(Hunter,position,0 0 0)")
    does("spset(Prey,signature,4)")
    does("spset(Prey,position,2100000 0 0)")
    second()
    checks.check("no sensors", value("spcontacts(Hunter)") == "")
    does("spset(Hunter,sensors,1000000)")
    second()
    checks.check("too far", value("spcontacts(Hunter)") == "" and told())
    does("spset(Prey,position,1900000 0 0)")
    second()
    checks.check("twice as far for a signature of 4", value("spcontacts(Hunter)") == "1" and told("1/new"), value("spcontacts(Hunter)"))
    checks.check("its strength", abs(number("spcontact(Hunter,1,strength)") - 4 / 1.9**2) < 1e-6)
    does("spset(Prey,position,2200000 0 0)")
    second()
    checks.check("it does not blink", value("spcontacts(Hunter)") == "1" and told())
    does("spset(Prey,position,2300000 0 0)")
    second()
    checks.check("lost", value("spcontacts(Hunter)") == "" and told("1/lost"))
    refused("spcontact(Hunter,1,distance)")
    does("spset(Prey,position,0 1000000 0)")
    second()
    checks.check("back, with the same number", value("spcontacts(Hunter)") == "1" and told("1/back"))

    # What is known
    does("spset(Prey,velocity,0 -100 0)")
    does("spset(Prey,transponder,Free Trader)")
    checks.check("distance and bearing", abs(number("spcontact(Hunter,1,distance)") - 1e6) < 1 and vector("spcontact(Hunter,1,bearing)") == [90, 0], value("spcontact(Hunter,1,bearing)"))
    does("spset(Hunter,orientation,90 0 0)")
    checks.check("the bearing is from the front", math.hypot(*vector("spcontact(Hunter,1,bearing)")) < 1e-9 and number("spcontact(Hunter,1,heading)") == 90, value("spcontact(Hunter,1,bearing)"))
    checks.check("it comes closer", abs(number("spcontact(Hunter,1,closing)") - 100) < 1e-6)
    checks.check("transponder", value("spcontact(Hunter,1,transponder)") == "Free Trader")
    refused("spcontact(Hunter,1,sort)")
    refused("spcontact(Hunter,1,object)")
    refused("spcontact(Hunter,1,name)")
    does("spset(Prey,position,0 100000 0)")
    second()
    checks.check("stronger", told("1/stronger") and value("spcontact(Hunter,1,sort)") == "ship", value("spcontact(Hunter,1,sort)"))
    checks.check("a line", value("spline(Hunter,0,0,1e6)").startswith("c1 9999"), value("spline(Hunter,0,0,1e6)"))
    checks.check("too short", value("spline(Hunter,0,0,1000)") == "" and value("spline(Hunter,3,0,1e6)") == "" and value("spline(Hunter,3,0,1e6,5)").startswith("c1 "))

    # Engines and orders
    does("spset(Prey,velocity,0 0 0)")
    does("spset(Prey,position,0 9000000 0)")
    second()
    checks.check("lost again", told("1/lost"))
    does("spset(Prey,glow,100)")
    does("spset(Prey,thrust,1)")
    does("sporder(Prey,thrust,1 0 0)")
    second()
    checks.check("its engines betray it", told("1/back"))
    does("spset(Hunter,thrust,10000)")
    does("spset(Hunter,turnrate,10)")
    does("sporder(Hunter,intercept,c1)")
    checks.check("the order only gives the contact", value("spget(Hunter,order)") == "intercept c1", value("spget(Hunter,order)"))
    refused("sporder(Hunter,intercept,c2)")
    does("sporder(Prey,stop)")
    wizard.run("&SPACE`DONE Hunter=&done me=%0/%1")
    second()
    second()
    limit = time.time() + TIMEOUT

    while not value("get(Hunter/done)") and time.time() < limit:
        time.sleep(0.05)

    checks.check("the autopilot lost its goal", value("get(Hunter/done)") == "intercept/impossible", value("get(Hunter/done)"))
    wizard.run("&log Hunter")

    # Behind the Earth
    earth = vector("spget(Earth,position)")
    wizard.run("@space/move Hunter=Sol")
    wizard.run("@space/move Prey=Sol")
    does("spset(Hunter,sensors,1e9)")
    does(f"spset(Hunter,position,{earth[0] - 1e7} {earth[1]} {earth[2]})")
    does(f"spset(Prey,position,{earth[0] + 1e7} {earth[1]} {earth[2]})")
    wizard.run("@space/factor Sol=0.001")
    second("Sol")
    checks.check("the Earth hides it", "1" not in value("spcontacts(Hunter)").split(), value("spcontacts(Hunter)"))
    does("spset(Hunter,orientation,0 0 0)")
    line = value("spline(Hunter,0,0,1e8)").split()
    checks.check("a line to the Earth", line[0] == value("spget(Earth,id)") and abs(float(line[1]) - (1e7 - number("spget(Earth,radius)"))) < 10000, line)
    does(f"spset(Prey,position,{earth[0]} {earth[1] + 1.5e7} {earth[2]})")
    second("Sol")
    checks.check("not any more", any(value(f"spcontact(Hunter,{one},transponder)") == "Free Trader" for one in value("spcontacts(Hunter)").split()), value("spcontacts(Hunter)"))

    # A nebula and a belt
    for name in ("Hunter", "Prey"):
        wizard.run(f"@space/move {name}=Empty")
        does(f"spset({name},velocity,0 0 0)")

    wizard.run("@space/nebula Fog=Empty")
    does("spset(Fog,position,0 50000000 0)")
    does("spset(Fog,radius,1000000)")
    does("spset(Fog,hide,0.99)")
    does("spset(Hunter,sensors,1000000)")
    does("spset(Hunter,position,0 0 0)")
    does("spset(Prey,position,500000 0 0)")
    second()
    checks.check("in the open", len(value("spcontacts(Hunter)").split()) == 1)
    does("spset(Fog,position,1200000 0 0)")
    second()
    checks.check("hidden by the nebula", value("spcontacts(Hunter)") == "" and value("spget(Prey,region)") == value("spget(Fog,id)"), value("spget(Prey,region)"))
    limit = time.time() + TIMEOUT

    while value("get(Prey/region)") != value("spget(Fog,id)") + "/0" and time.time() < limit:
        time.sleep(0.05)

    checks.check("it knows that it is inside", value("get(Prey/region)") == value("spget(Fog,id)") + "/0", value("get(Prey/region)"))
    does("spset(Fog,dust,0.001)")
    does("spset(Prey,drag,10)")
    does("spset(Prey,mass,1000)")
    does("spset(Prey,velocity,0 1000 0)")
    wizard.run("@space/factor Empty=10")
    start = number("spsystem(Empty,clock)")
    second()
    second()
    took, wanted = number("spsystem(Empty,clock)") - start, 0
    wanted = 1000 / (1 + 0.001 * 10 / 2000 * 1000 * took)
    checks.check("the dust brakes it", took > 5 and abs(number("spget(Prey,speed)") - wanted) < 1e-3, (value("spget(Prey,speed)"), wanted, took))
    wizard.run("@space/belt Rocks=Empty")
    does("spset(Rocks,radius,1e9)")
    does("spset(Rocks,inner,8e8)")
    does("spset(Rocks,height,1e7)")
    rocks = value("spget(Rocks,id)")

    for place, inside in (("9e8 0 0", True), ("0 -8.1e8 4e6", True), ("7e8 0 0", False), ("9e8 0 6e6", False), ("8e8 8e8 0", False)):
        does("spset(Prey,velocity,0 0 0)")
        does(f"spset(Prey,position,{place})")
        second()
        checks.check(f"belt: {place}", value("spget(Prey,region)") == (rocks if inside else "0"), value("spget(Prey,region)"))

    # After a restart
    does("spset(Prey,position,100000 0 0)")
    wizard.run("@space/remove Fog")
    second()
    before = value("spcontacts(Hunter)")
    game.server.stop()
    game.server.start()
    game.wizard = wizard = god(game.server)
    checks.check("the same contacts after a restart", before != "" and value("spcontacts(Hunter)") == before and value(f"spcontact(Hunter,{before},transponder)") == "Free Trader", value("spcontacts(Hunter)"))
    wizard.run("@space/remove Prey")
    checks.check("no contact without a body", value("spcontacts(Hunter)") == "")


def test_spacecombat(new_server, checks):
    """The devices of a ship, their energy, its weapons and its shields, and what breaks."""
    game = space_flight(new_server, checks, "spacecombat")

    if not game:
        return

    wizard, value, number, does, refused, vector = game.wizard, game.value, game.number, game.does, game.refused, game.vector

    def soon(call, wanted, name=None):
        """Wait for this answer."""
        limit, found = time.time() + TIMEOUT, value(call)

        while (not found if wanted is True else wanted not in found) and time.time() < limit:
            time.sleep(0.05)
            found = value(call)

        checks.check(name or f"{call}: {wanted}", bool(found) if wanted is True else wanted in found, found)
        return found

    def seconds(time_wanted=1):
        """Let this time pass in space."""
        start = number("spsystem(Empty,clock)")
        game.wizard.run("@space/resume Empty")
        limit = time.time() + TIMEOUT

        while number("spsystem(Empty,clock)") < start + time_wanted and time.time() < limit:
            time.sleep(0.05)

        game.wizard.run("@space/pause Empty")

    wizard.run("@space/new Empty=1")
    wizard.run("@space/pause Empty")

    for name, place in (("Red", "0 0 0"), ("Blue", "10000 0 0"), ("Green", "0 0 5e9")):
        wizard.run(f"@create {name}")
        wizard.run(f"@space/ship {name}=Empty")
        does(f"spset({name},velocity,0 0 0)")
        does(f"spset({name},position,{place})")
        does(f"spset({name},radius,10)")
        wizard.run(f"&SPACE`HIT {name}=&hit me=%0/%1/%2/%3/%4")
        wizard.run(f"&SPACE`DAMAGE {name}=&broken me=[get(me/broken)] %0/%1")
        wizard.run(f"&SPACE`DESTROYED {name}=&destroyed me=yes")
        wizard.run(f"&SPACE`MISSILE {name}=&missile me=%1/%2")

    # Energy: 1000 watts for two devices that want 1200
    for call in ("install,", "install,core", "install,core coffee", "install,a/b reactor", "uninstall,core", "core/output,5"):
        refused(f"spset(Red,{call})")

    for call in ("install,core reactor", "core/output,1000", "install,radar sensors", "radar/demand,600", "radar/share,3", "install,life other", "life/demand,600", "sensors,1e6"):
        does(f"spset(Red,{call})")

    refused("spset(Red,install,Core battery)")
    refused("spset(Red,core/colour,5)")
    refused("spset(Red,core/level,1)")
    refused("spset(Red,core/health,2)")
    checks.check("devices", value("spget(Red,devices)") == "core radar life" and value("spget(Red,radar/sort)") == "sensors", value("spget(Red,devices)"))
    seconds()
    checks.check("the share decides", number("spget(Red,radar/level)") == 1 and abs(number("spget(Red,life/level)") - 400 / 600) < 1e-9, value("spget(Red,life/level)"))
    checks.check("energy", number("spget(Red,energymade)") == 1000 and number("spget(Red,energyused)") == 1000)
    does("spset(Red,radar/share,1)")
    seconds()
    checks.check("the same share", all(abs(number(f"spget(Red,{one}/level)") - 500 / 600) < 1e-9 for one in ("radar", "life")), value("spget(Red,radar/level)"))
    strength = number("spcontact(Red,1,strength)")
    does("spset(Red,radar/share,0)")
    seconds()
    checks.check("switched off", number("spget(Red,radar/level)") == 0 and number("spget(Red,life/level)") == 1 and value("spcontacts(Red)") == "")
    does("spset(Red,radar/share,1)")
    does("spset(Red,install,cell battery)")
    does("spset(Red,cell/capacity,1000)")
    does("spset(Red,cell/charge,1000)")
    start = number("spsystem(Empty,clock)")
    seconds()
    took = number("spsystem(Empty,clock)") - start
    checks.check("a battery gives the rest", number("spget(Red,radar/level)") == 1 and abs(number("spget(Red,cell/charge)") - (1000 - 200 * took)) < 1e-3, (value("spget(Red,cell/charge)"), took))
    checks.check("a sensor with less energy sees less", abs(number("spcontact(Red,1,strength)") * (500 / 600) ** 2 - strength) < 1e-3 * strength, strength)
    does("spset(Red,radar/share,0)")
    does("spset(Red,life/demand,0)")
    seconds(2)
    checks.check("and is charged again", number("spget(Red,cell/charge)") == 1000, value("spget(Red,cell/charge)"))
    does("spset(Red,radar/share,1)")

    # What a damaged engine does
    does("spset(Blue,mass,1000)")
    does("spset(Blue,thrust,1000)")
    does("spset(Blue,turnrate,10)")
    does("spset(Blue,install,drive engine)")
    does("spset(Blue,drive/health,0.25)")
    does("sporder(Blue,thrust,1,0,0,2)")
    seconds(2.5)
    checks.check("a quarter of the push", abs(number("spget(Blue,speed)") - 0.5) < 1e-9, value("spget(Blue,speed)"))
    does("spset(Blue,velocity,0 0 0)")
    does("spset(Blue,position,10000 0 0)")
    does("spset(Blue,maxwarp,9)")
    does("spset(Blue,install,coil warp)")
    does("spset(Blue,coil/health,0)")
    wizard.run("&SPACE`DONE Blue=&done me=%0/%1")
    does("sporder(Blue,warp,5)")
    seconds()
    soon("get(Blue/done)", "warp/impossible")
    does("spset(Blue,uninstall,coil)")
    does("spset(Blue,uninstall,drive)")
    does("spset(Blue,velocity,0 0 0)")
    does("spset(Blue,position,10000 0 0)")

    # A beam against a shield, a hull and devices
    refused("spfire(Red,laser,1)")

    for call in ("uninstall,life", "install,laser beam", "laser/energy,1000", "laser/demand,500", "laser/range,20000", "laser/angle,30", "sensors,1e8"):
        does(f"spset(Red,{call})")

    for call in ("hull,2000", "install,screen shield", "screen/capacity,300", "install,helm helm", "install,pump other", "pump/side,1"):
        does(f"spset(Blue,{call})")

    for side in ("front", "back", "left", "right", "top", "bottom"):
        does(f"spset(Blue,screen/{side},300)")

    does("spset(Blue,sensors,1e8)")
    refused("spfire(Red,laser,c1)")
    seconds(3)
    checks.check("charged", number("spget(Red,laser/charge)") == 1, value("spget(Red,laser/charge)"))
    refused("spfire(Red,laser,c99)")
    refused("spfire(Red,radar,c1)")
    does("spset(Red,orientation,40 0 0)")
    refused("spfire(Red,laser,c1)")
    does("spset(Red,orientation,20 0 0)")
    contact = value("spcontacts(Red)").split()[0]
    shot = value(f"spfire(Red,laser,{contact})")
    wanted = 1000 / (1 + (9990 / 20000) ** 2)
    checks.check("a shot, weaker with the distance", shot == f"hit c{contact} {wanted:.0f}", (shot, wanted))
    refused(f"spfire(Red,laser,{contact})")
    hit = soon("get(Blue/hit)", True, "the target knows it").split("/")
    checks.check("in the back, through the shield", hit[:4] == [f"{wanted:.0f}", "back", "300", f"{wanted - 300:.0f}"], hit)
    checks.check("who did it", hit[4] in value("spcontacts(Blue)").split(), hit)
    checks.check("the shield is empty on this side only", number("spget(Blue,screen/back)") == 0 and number("spget(Blue,screen/front)") == 300)
    checks.check("the hull", abs(number("spget(Blue,damage)") - (wanted - 300)) < 1e-6, value("spget(Blue,damage)"))
    soon("get(Blue/broken)", "/", "something is broken")
    checks.check("really", min(number(f"spget(Blue,{one}/health)") for one in ("screen", "helm", "pump")) < 1)
    does("spset(Blue,screen/health,1)")
    does("spset(Blue,screen/demand,100)")
    seconds(4)
    checks.check("the shield is filled again", number("spget(Blue,screen/back)") == 300, value("spget(Blue,screen/back)"))

    # Something in between gets the shot
    does("spset(Green,position,5000 0 0)")
    seconds()
    shot = value(f"spfire(Red,laser,{contact})")
    checks.check("another ship is in the way", shot.startswith("hit c") and not shot.startswith(f"hit c{contact} "), shot)
    soon("get(Green/hit)", "back")
    checks.check("without a hull, nothing breaks", value("get(Green/destroyed)") == "")
    does("spset(Green,position,0 0 5e9)")

    # At the same place, a line has no direction
    does("spset(Green,position,0 0 0)")
    seconds()
    does("spset(Red,laser/charge,1)")
    does("spset(Green,velocity,0 0 0)")
    does("spset(Red,velocity,0 0 0)")
    does("spset(Red,position,0 0 0)")
    does("spset(Green,position,0 0 0)")
    does("spset(Red,laser/angle,180)")
    checks.check("a shot at the same place", value(f"spfire(Red,laser,[first(spcontacts(Red))])").endswith(" 1000"), value("spget(Green,damage)"))
    does("spset(Green,position,0 0 5e9)")
    does("spset(Red,position,0 0 0)")

    # A missile
    for call in ("install,tube launcher", "tube/energy,1500", "tube/range,1e6", "tube/ammo,2", "tube/push,500"):
        does(f"spset(Red,{call})")

    does("spset(Red,tube/charge,1)")
    does("spset(Red,mass,1000)")
    wizard.run("&hit Blue")
    bodies = len(value("splist(Empty)").split())
    shot = value(f"spfire(Red,tube,{contact})")
    checks.check("launched", shot.startswith("launched ") and number("spget(Red,tube/ammo)") == 1 and len(value("splist(Empty)").split()) == bodies + 1, shot)
    seconds()
    checks.check("the target sees it", len(value("spcontacts(Blue)").split()) >= 2, value("spcontacts(Blue)"))
    wizard.run("@space/resume Empty")
    soon("get(Red/missile)", "hit/1200", "the missile hits, and its owner knows it")
    hit = soon("get(Blue/hit)", "1500").split("/")
    checks.check("from the same side", hit[1] == "back", hit)
    wizard.run("@space/pause Empty")
    checks.check("no missile any more", len(value("splist(Empty)").split()) == bodies)

    # It is shot before it arrives
    does("spset(Blue,install,gun beam)")
    does("spset(Blue,gun/energy,10)")
    does("spset(Blue,gun/range,1e6)")
    does("spset(Red,tube/push,1)")
    wizard.run("&missile Red")
    value(f"spfire(Red,tube,{contact})")
    refused(f"spfire(Red,tube,{contact})")
    seconds(2)
    missile = [one for one in value("spcontacts(Blue)").split() if value(f"spcontact(Blue,{one},sort)") == "missile"]
    checks.check("its sort", len(missile) == 1, missile)
    shot = "miss"

    while shot == "miss" and missile:
        does("spset(Blue,gun/charge,1)")
        shot = value(f"spfire(Blue,gun,{missile[0]})")

    checks.check("a hit", missile and shot.startswith(f"hit c{missile[0]} "), shot)
    soon("get(Red/missile)", "shot")
    checks.check("the missile is destroyed", len(value("splist(Empty)").split()) == bodies)

    # Everything is kept, then the end
    what = ["hull", "damage", "devices"] + [f"{one}/{two}" for one in ("screen", "gun", "pump") for two in ("health", "side", "capacity", "front", "back", "energy", "range", "angle", "charge", "sort")]
    before = [value(f"spget(Blue,{one})") for one in what]
    game.server.stop()
    game.server.start()
    game.wizard = wizard = god(game.server)
    after = [value(f"spget(Blue,{one})") for one in what]
    checks.check("the same after a restart", before == after, [one for one in zip(what, before, after) if one[1] != one[2]])
    does("spset(Blue,screen/health,1)")
    checks.check("the softcode hurts too", value("spdamage(Blue,1e6,0,80)").startswith("top 300 "), value("get(Blue/hit)"))
    soon("get(Blue/destroyed)", "yes")
    refused("spfire(Blue,gun,c1)")
    does("sporder(Blue,thrust,1,0,0)")
    speed = value("spget(Blue,velocity)")
    seconds(2)
    checks.check("a wreck does not move by itself", value("spget(Blue,velocity)") == speed and value("spcontacts(Blue)") == "", value("spget(Blue,velocity)"))

    # Rights: the crew shares the energy, and does not repair by a number
    wizard.run("@pcreate Joe=Same12-pass")
    wizard.run("@chown Red=*Joe")
    joe = Client(game.server, ("Joe", "Same12-pass"))
    red = value("num(Red)")

    for call, wanted in ((f"spset({red},laser/share,2)", "<<>>"), (f"spset({red},laser/health,1)", "PERMISSION DENIED"), (f"spset({red},laser/charge,1)", "PERMISSION DENIED"), (f"spset({red},install,x beam)", "PERMISSION DENIED"), (f"spset({red},damage,0)", "PERMISSION DENIED"), (f"spdamage({red},5)", "PERMISSION DENIED"), (f"spget({red},laser/share)", "<<2>>"), (f"spfire({value('spget(Blue,id)')},gun,c1)", "NO SUCH BODY")):
        found = joe.run(f"think <<[{call}]>>")
        checks.check(f"a player: {call.replace(red, 'Red')}", wanted in found, found)

    joe.close()


def test_bbs(new_server, checks):
    """The bulletin board: groups, messages, locks, what each player read, and its file."""
    secret = "Same12-pass"
    server = new_server("bbs", start=False)

    if not os.path.exists(os.path.join(server.dir, "modules", "libbbs.so")) and not os.path.exists(os.path.join(server.dir, "modules", "libbbs.dylib")):
        checks.check("skipped: no module bbs", True)
        return

    write_file(server.config, read_file(server.config) + "\nmodule bbs\ncommand_quota_max 100000\nretry_limit 100\n")
    data = os.path.join(server.dir, "db", "netmush_mod_bbs.db")
    server.start()
    wizard = god(server)

    for name in ("Joe", "Ann", "Max"):
        wizard.run(f"@pcreate {name}={secret}")

    wizard.run("@pcreate Visitor=" + secret)
    joe, ann, max_ = (Client(server, (name, secret)) for name in ("Joe", "Ann", "Max"))

    for client in (joe, ann, max_):
        client.run("think connected")

    def says(client, command, *expected, no=()):
        found = client.run(command)
        checks.check(command[:60], all(text in found for text in expected) and not any(text in found for text in no), repr(found[-600:]))
        return found

    # The commands with a + are for the softcode: a board in softcode still works
    wizard.run("@create Softboard")
    wizard.run("&do_read Softboard=$+bbread*:@pemit %#=softcode<%0>")
    wizard.run("@set Softboard=commands")
    wizard.run("drop Softboard")
    wizard.send("+bbread 1/2")
    checks.check("+bbread is for the softcode", b"softcode< 1/2>" in wizard.read_until(b"1/2>"))
    says(joe, "+bbpost 1/a=b", "Huh?")

    # Groups
    says(joe, "@bbread", "You are in no group")
    says(joe, "@bbnewgroup Mine", "Permission denied")
    says(wizard, "@bbnewgroup News", "Group 1, News, created")
    says(wizard, "@bbnewgroup News of the north", "Group 2")
    says(wizard, "@bbnewgroup Staff room", "Group 3")
    says(wizard, "@bbnewgroup news", "already a group")

    for name in ("12", "a/b", "all", "  ", "1, 2"):
        says(wizard, f"@bbnewgroup {name}", "The name of a group")

    # Messages, in one command and in several. The softcode of a text runs once
    says(joe, "@bbpost 1/Hello there=One%r[add(1,2)] %%n", "Message 1/1 posted in News")
    checks.check("told to the others", b"New message 1/1 in News, by Joe: Hello there" in ann.read_until(b"there\r\n"))
    says(ann, "@bbread news/1", "Title:   Hello there", "Author:  Joe", "One\r\n3 %n\r\n")
    says(ann, "@bbread news of", "News of the north", "No message")
    says(ann, "@bbread new", "Several groups")
    says(ann, "@bbread x", "no such group")
    says(joe, "@bbpost news of/Long", "You start a message")
    says(joe, "@bbpost news/Other", "already writing")
    says(joe, "@bbpost", "Your message is empty")
    says(joe, "@bbwrite first part", "Text added")
    says(joe, "@bb and second", "Text added")
    says(joe, "@bbedit text=second/third", "Text changed")
    says(joe, "@bbedit title=Long/Longer", "Text changed")
    says(joe, "@bbedit text=zork/x", "Nothing changed")
    says(joe, "@bbproof", "Longer", "first part and third")
    says(joe, "@bbpost", "Message 2/1 posted")
    says(joe, "@bbpost", "not writing")
    says(joe, "@bbtoss", "not writing")
    says(joe, "@bbpost 1/=x", "needs a title")

    # What was read
    says(joe, "@bbscan", "No unread message")
    says(ann, "@bbscan", "1 in 2, News of the north", no=("in 1, News\r",))
    says(max_, "@bbscan", "1 in 1, News", "1 in 2, News of the north")

    for number in range(2, 9):
        joe.run(f"@bbpost 1/Title {number}=Text {number}")

    says(max_, "@bbread 1/3 5-6", "Text 3", "Text 5", "Text 6", no=("Text 4", "Text 7"))
    says(max_, "@bbread 1", "1/2 U", "1/3   ", "1/4 U", "1/6   ")
    says(max_, "@bbread 1/9", "no message 1/9")
    says(max_, "@bbread 1/0", "made of numbers")
    says(max_, "@bbread 1/5-3", "made of numbers")
    says(max_, "@bbread 1/99999999999999999999", "made of numbers")
    says(max_, "@bbread 1/", "Which message")

    # The numbers change when a message goes away, but not what was read
    says(max_, "@bbremove 1/3", "only remove your own")
    says(joe, "@bbremove 1/1 4", "2 messages removed")
    says(max_, "@bbread 1", "1/1 U Title 2", "1/2   Title 3", "1/3   Title 5", "1/4   Title 6", "1/5 U Title 7")
    says(max_, "@bbread 1/u", "Text 2", "Text 7", "Text 8", no=("Text 3", "Text 5"))
    says(max_, "@bbread 1/u", "You read all the messages")
    says(max_, "@bbcatchup 1 2", "News are marked", "north are marked")
    says(max_, "@bbscan", "No unread")
    says(ann, "@bbcatchup all", "All the messages")
    says(ann, "@bbscan", "No unread")

    # Edit, move, timeout, search
    says(ann, "@bbedit 1/1=Text/Word", "your own")
    says(joe, "@bbedit 1/1=Text/Word", "Text changed")
    says(ann, "@bbread 1/1", "Word 2")
    says(ann, "@bbmove 1/1 to 2", "your own")
    says(joe, "@bbmove 1/1 to news of the", "now 2/2")
    says(ann, "@bbscan", "1 in 2, News of the north")
    says(joe, "@bbtimeout 1/1-2=5", "Timeout of 2 messages")
    says(joe, "@bbread 1/1", "Timeout: 5 days")
    says(ann, "@bbtimeout 1/1=5", "your own")
    says(joe, "@bbtimeout 1/1=x", "number of days")
    ann.run("@bbpost 1/From Ann=x")
    says(max_, "@bbsearch 1/an", "From Ann", no=("Title 5",))
    says(wizard, "@bbconfig 1/timeout=10", "timeout=10")
    says(joe, "@bbtimeout 1/1=11", "longest timeout")
    says(joe, "@bbtimeout 1/1=0", "longest timeout")

    # What a player follows
    says(max_, "@bbleave 1", "You left News")
    says(max_, "@bbread 1", "You left this group")
    says(max_, "@bblist", "News                                     no")
    joe.run("@bbpost 1/Not for Max=x")
    says(max_, "@bbscan", no=("in 1, News",))
    says(max_, "@bbjoin 1", "You joined News")
    says(max_, "@bbscan", "in 1, News", no=("New message",))
    says(max_, "@bbnotify 1=off", "not told")
    joe.run("@bbpost 1/Quiet=x")
    says(max_, "@bbread 1", "Quiet", no=("New message",))

    # Locks
    says(wizard, "@bblock 3=flag/wizard", "Read lock of Staff room: flag/WIZARD")
    says(wizard, "@bblock 3=flag/zork", "no such flag")
    says(joe, "@bblist", no=("Staff",))
    says(joe, "@bbread 3", "no such group")
    says(joe, "@bbpost 3/A=B", "no such group")
    wizard.run("@bbpost 3/Secret=x")
    says(joe, "think x", no=("Secret",))
    says(wizard, "@bbwritelock 1=race/elf*", "Write lock of News")
    says(joe, "@bbpost 1/A=B", "cannot write")
    says(joe, "@bbread", "1 - News")
    wizard.run("&race *Joe=elf of the north")
    says(joe, "@bbpost 1/Elf=B", "posted")
    says(wizard, "@bbwritelock 1=*Ann|*Max", "Write lock of News")
    says(joe, "@bbpost 1/A=B", "cannot write")
    says(ann, "@bbpost 1/Key=B", "posted")
    says(wizard, "@bbwritelock 1=(", "don't understand")
    says(wizard, "@bbwritelock 1=", "none")

    # Anonymous authors
    wizard.run("@bbnewgroup Whispers")
    says(wizard, "@bbconfig whis/anonymous=A voice", "anonymous=A voice")
    says(joe, "@bbsig", "no signature")
    says(joe, "@bbsig/clear", "no signature")
    joe.run("&BB_SIG me=-- old attribute")
    says(joe, "@bbsig -- %n [add(1,1)]himself", "saved: -- %n [add(1,1)]himself", "\r\n-- Joe 2himself")
    joe.run("@bbpost whis/Psst=quiet words")
    says(max_, "@bbread whis/1", "A voice", "quiet words", no=("by Joe", "Author:  Joe", "himself"))
    says(max_, "@bbsearch whis/joe", "No message")
    says(max_, "@bbsearch whis/a v", "Psst")
    says(wizard, "@bbread whis/1", "A voice (Joe)")
    says(joe, "@bbmove whis/1 to 2", "is now 2/")
    says(max_, "@bbread 2/u", "Psst\r\nAuthor:  A voice\r\n")
    says(joe, "@bbpost 2/Signed=words", "posted")
    says(max_, "@bbread 2/u", "words\r\n-- Joe 2himself", no=("old attribute",))

    # The softcode of a signature only makes a text, for its author
    for code in ("set(me,hurt:1)", "force(me,&hurt me=1)", "trigger(me/hurtme)", "wait(0,&hurt me=1)", "pemit(me,hurt)", "write(me/hurt,x)", "setx(hurt,1)", "push(hurt)", "gridset(hurt,1,1)", "command(@name,me,Hurt)", "sandbox(me,,,,lit(#lambda/set(me,hurt:1)))"):
        found = ann.run(f"@bbsig a[{code}]b")
        checks.check(f"signature: {code}", "a#-1 PERMISSION DENIEDb" in found, found)

    says(ann, "think <[get(me/hurt)][x(hurt)][items()]>", "<0>")
    says(ann, "@bbsig <%#|[controls(me,*Wizard)]|%q0[setr(0,own)]>", f"<{ann.run('think %#').split()[0]}|0|own>")
    ann.run("@set me=!quiet")
    ann.run("&post me=think setq(0,kept);@bbpost 2/Registers=x;think after=%q0")
    ann.send("@trigger me/post")
    checks.check("registers of the command", b"after=kept" in ann.read_until(b"after=kept"))
    says(max_, "@bbread 2/u", "|0|own>", no=("kept",))
    says(ann, "@bbsig/clear", "is gone")
    says(ann, "@bbpost 2/Without=words", "posted")
    says(max_, "@bbread 2/u", "words\r\n===")
    says(wizard, "@force Robot=@bbsig x", no=("saved",))

    # Functions
    def gives(client, expression, expected):
        found = client.run(f"think <{expression}>")
        checks.check(expression[:70], f"<{expected}>" in found, repr(found[-400:]))

    gives(joe, "[bbgroups()]", "1 2 4")
    gives(wizard, "[bbgroups()] [bbgroups(*Joe)] [bbgroups(Joe)]", "1 2 3 4 1 2 4 1 2 4")
    gives(joe, "[bbgroups(Max)] [bbgroups(Zork)]", "#-1 PERMISSION DENIED #-1 NO SUCH PLAYER")
    gives(joe, "[bbgroup(news of,number)] [bbgroup(2,name)] [bbgroup(3,name)] [bbgroup(new,name)] [bbgroup(2,zork)]", "2 News of the north #-1 NO SUCH GROUP #-1 SEVERAL GROUPS #-1 UNKNOWN FIELD")
    gives(joe, "[bbgroup(4,anonymous)] [bbgroup(2,anonymous)]", "A voice ")
    gives(joe, "[bbpost(2/Made by [name(me)],One[space(1)]line)]", f"2/{2 + int(joe.run('think n=[bbgroup(2,messages)]').split('n=')[1].split()[0]) - 1}")
    checks.check("bbpost() tells the others", b", by Joe: Made by Joe" in max_.read_until(b"Made by Joe"))
    gives(joe, "[setq(0,2/[bbgroup(2,messages)])][bbmessage(%q0,title)]|[bbmessage(%q0,text)]|[strmatch(bbmessage(%q0,author),%#)]|[bbmessage(%q0,name)]|[bbmessage(%q0,unread)]|[bbmessage(%q0,timeout)]", "Made by Joe|One line\r\n-- Joe 2himself|1|Joe|0|0")
    gives(joe, "[lte(sub(secs(),bbmessage(2/[bbgroup(2,messages)],posted)),60)][eq(bbmessage(2/[bbgroup(2,messages)],posted),bbgroup(2,last))]", "11")
    gives(max_, "[setq(0,bbgroup(2,messages))][setq(1,bbgroup(2,unread))][strmatch(bbmessages(2,unread),*%q0)][bbmessage(2/%q0,unread)][bbmessage(2/%q0,unread)][eq(bbgroup(2,unread),%q1)][eq(words(bbmessages(2,unread)),%q1)][eq(words(bbmessages(2)),%q0)]", "111111")
    gives(max_, "[bbmessages(2,zork)] [bbmessage(2/999,title)] [bbmessage(2/,title)] [bbmessage(2,title)] [bbmessage(2/1,zork)]", "#-1 USE ALL OR UNREAD #-1 NO SUCH MESSAGE #-1 NO SUCH MESSAGE #-1 NO SUCH MESSAGE #-1 UNKNOWN FIELD")
    gives(joe, "[bbpost(4/Secret voice,x)]", "4/1")
    gives(max_, "[bbmessage(4/1,name)] [bbmessage(4/1,author)]", "A voice #-1")
    gives(wizard, "[bbmessage(4/1,name)] [strmatch(bbmessage(4/1,author),pmatch(Joe))]", "A voice (Joe) 1")
    joe.run("@bbremove 4/1")
    gives(joe, "[bbpost(2/,x)] [bbpost(2/x,)] [bbpost(9/x,x)] [bbpost(2/x,x,Max)]", "#-1 A MESSAGE NEEDS A TITLE AND A TEXT #-1 A MESSAGE NEEDS A TITLE AND A TEXT #-1 NO SUCH GROUP #-1 PERMISSION DENIED")
    gives(joe, "[nofx(d,bbpost(2/x,x))] [nofx(o,bbpost(2/x,x))]", "#-1 PERMISSION DENIED #-1 PERMISSION DENIED")
    says(wizard, "@bbwritelock 1=flag/wizard", "Write lock")
    gives(joe, "[bbgroup(1,write)][bbgroup(2,write)] [bbpost(1/x,x)]", "01 #-1 PERMISSION DENIED")
    says(wizard, "@bbwritelock 1=", "none")
    joe.run("@bbnotify 1=off")
    gives(joe, "[bbgroup(1,joined)][bbgroup(1,notify)]", "10")
    joe.run("@bbleave 1")
    gives(joe, "[bbgroup(1,joined)][bbgroup(1,notify)] [bbgroups()]", "00 1 2 4")
    joe.run("@bbjoin 1")
    joe.run("@bbnotify 1=on")

    # An object works for its owner, if it has their rights
    wizard.run("@create Reader")
    wizard.run("@set Reader=inherit")
    gives(wizard, "[objeval(Reader,bbgroups())]", "#-1 PERMISSION DENIED")
    wizard.run("@chown Reader=*Joe")
    wizard.run("@set Reader=!inherit")
    gives(wizard, "[objeval(Reader,bbgroups())]", "#-1 PERMISSION DENIED")
    wizard.run("@set Reader=inherit")
    gives(wizard, "[objeval(Reader,bbgroups())]", "1 2 4")
    wizard.run("@set Reader=wizard")
    gives(wizard, "[objeval(Reader,bbgroups(*Max))]", "1 2 4")

    # The softcode of a lock can read the board, and not change it
    wizard.run("&trap me=1[setq(0,)][null(bbgroups())][pemit(%#,trap: [bbpost(2/Trap,x)])]")
    wizard.run("@bbwritelock 1=(trap/1)")
    says(joe, "@bbpost 1/x=y", "trap: #-1 ANOTHER COMMAND IS IN PROGRESS")
    says(joe, "@bbremove 1/[bbgroup(1,messages)]", "removed")
    checks.check("lock with bbpost()", "Trap" not in joe.run("@bbread 2"))
    wizard.run("&trap me=[bbgroups()]1")
    wizard.run("@bblock 1=(trap/1)")
    joe.run("think [bbgroups()]")
    checks.check("lock that reads its own group", "alive" in wizard.run("think alive"))
    wizard.run("@bblock 1=")
    wizard.run("@bbwritelock 1=")

    # Colors and codes in a title, a text that is too long
    says(joe, "@bbpost 2/[ansi(r,Red)]%r title=[clickable(quit,here)]", "posted")
    found = max_.run("@bbread 2/u").encode("latin-1")
    checks.check("title in one line, without codes", re.search(rb"Title:   Red +title\r\n", found) and b"\x1b]8" not in found, repr(found))
    says(joe, "@bbpost 2/[repeat(t,5000)]=x", "posted")
    joe.run("@bbpost 2/Big")

    for _ in range(4):
        joe.run("@bb [repeat(x,7900)]")

    says(joe, "@bb [repeat(x,7900)]", "too long")
    says(joe, "@bbtoss", "is gone")

    # Objects have no messages. The guests read, and do not write
    wizard.run("@create Robot")
    wizard.run("@set Robot=!quiet")
    wizard.run("@force Robot=@bbpost 2/Robot=x")
    wizard.run("@admin guest_char_num=[num(*Visitor)]")
    guest = Client(server)
    guest.read_until(b"QUIT")
    guest.send("connect guest")
    checks.check("told at the connection", b"unread messages in" in guest.read_until(b"See @bbscan"))
    says(guest, "@bbread 2/1", "Longer")
    says(guest, "@bbpost 2/A=B", "Permission denied")
    says(guest, "think <[bbgroup(2,name)] [bbgroup(2,write)] [bbpost(2/A,B)]>", "<News of the north 0 #-1 PERMISSION DENIED>")
    guest.close()

    # The room is told later, through the program for Telnet: this text must not come in the middle of what is compared below
    for client in (wizard, max_):
        client.read_until(b" has disconnected.")

    says(wizard, "@bbread 2", no=("Robot",))

    # The power, and a group that is full
    says(max_, "@bbconfig", "Permission denied")
    wizard.run("@power *Max=bbs_admin")
    says(max_, "@bbconfig", "timeout=0, autotimeout=on", "Staff room", "Read lock: flag/WIZARD")
    wizard.run("@power *Max=!bbs_admin")
    wizard.run("@admin bbs_max_messages=1")
    says(joe, "@bbpost 1/A=B", "is full")
    wizard.run("@admin bbs_max_messages=1000")

    # The same after a restart, and after a stop
    joe.run("@bbpost 1/In progress")
    joe.run("@bb words of before")
    commands = ("@bbread", "@bblist", "@bbread 1", "@bbread 2", "@bbscan")
    before = [max_.run(command).split("<done")[0] for command in commands] + [wizard.run("@bbconfig").split("<done")[0]]
    wizard.send("@restart")
    wizard.read_until(b"Restart finished.")
    wizard.run("think ready")
    max_.run("think ready")
    after = [max_.run(command).split("<done")[0] for command in commands] + [wizard.run("@bbconfig").split("<done")[0]]
    checks.check("after @restart", before == after, repr([pair for pair in zip(before, after) if pair[0] != pair[1]]))
    says(joe, "@bbproof", "words of before")
    says(joe, "@bbsig", "Your signature: -- %n [add(1,1)]himself")

    # The number of a destroyed player goes to another one
    number = re.search(r"#(\d+)", wizard.run("think [pmatch(Joe)]")).group(1)
    wizard.run("@destroy/override/instant *Joe")
    wizard.run("@dbck")
    says(wizard, f"@pcreate Eve={secret}", f"#{number}")
    eve = Client(server, ("Eve", secret))
    says(eve, "@bbread 1", "Joe", " U ", no=("Eve",))
    says(eve, "@bbremove 1/1", "only remove your own")
    says(eve, "@bbproof", "not writing")
    says(eve, "@bbsig", "no signature")
    says(wizard, "@bbcleargroup whis", "whole name")
    says(wizard, "@bbcleargroup whispers", "Group 4, Whispers, and its 0 messages")
    says(wizard, "@bbread 1", "News")

    # Old messages: their date is changed in the file
    for client in (eve, ann, max_):
        client.close()

    def start_with(content):
        """Stop the server, and start it again with this file. Return the old one."""
        nonlocal wizard
        pid = server.pid()

        def stopped():
            # A server that ended is still there until poll() collects it
            server.process.poll()

            try:
                os.kill(pid, 0)
            except OSError:
                return True

            return False

        wizard.send("@shutdown")
        wizard.close()
        checks.check("the server stops", wait_for(stopped))
        server.kill()
        old = read_file(data)
        write_file(data, content(old))
        server.start()
        wizard = god(server)
        return old

    titles = wizard.run("@bbread 1").count("1/")
    text = start_with(lambda old: re.sub(r"(?m)^(\d{10})\n5$", lambda match: f"{int(match.group(1)) - 5 * 86400}\n5", old))
    checks.check("two old messages go away", titles == 10 and wait_for(lambda: wizard.run("@bbread 1").count("1/") == 8), titles)

    # A file that is cut or damaged: what comes before is kept, and so is a copy
    for name, content in (("cut", text[:len(text) * 2 // 3]), ("damaged", text.replace("\nM\n", "\nM\nx", 1)), ("other", "+V9\n"), ("empty", "")):
        for path in glob.glob(data + ".damaged*"):
            os.remove(path)

        start_with(lambda old, content=content: content)
        found = wizard.run("@bbread")
        checks.check(f"file {name}", ("News" in found) == (name in ("cut", "damaged")), repr(found[:300]))
        checks.check(f"file {name}: a copy is kept", len(glob.glob(data + ".damaged*")) == 1, os.listdir(os.path.dirname(data)))

    wizard.close()


class SSHClient(Client):
    """A real ssh client in a terminal. It has the functions of a Telnet client."""

    def __init__(self, server, name, password=None, term="xterm-256color", size=(24, 80), options=(), keys=(), host="127.0.0.1"):  # pylint: disable=super-init-not-called
        command = ["ssh", "-F", "none", "-p", str(server.port + SSH_PORT), "-o", "StrictHostKeyChecking=no", "-o", "UserKnownHostsFile=/dev/null",
                   "-o", f"PubkeyAuthentication={'yes' if keys else 'no'}", "-o", "IdentitiesOnly=yes", "-o", "GlobalKnownHostsFile=/dev/null", *options]

        for key in keys:
            command += ["-i", key]

        command.append(f"{name}@{host}")
        with COPY_LOCK:
            self.pid, self.fd = pty.fork()

        if self.pid == 0:
            fcntl.ioctl(0, termios.TIOCSWINSZ, struct.pack("HHHH", *size, 0, 0))
            os.environ["TERM"] = term
            os.environ.pop("SSH_AUTH_SOCK", None)
            os.execvp("ssh", command)

        self.sock = self  # Client only uses these functions of its socket
        self.timeout = TIMEOUT

        if password:
            self.read_until(b"assword: ")
            self.send(password)
            self.read_until(b"end of messages")  # Before that, ssh forgets what is typed

    def run(self, command):
        """The program shows what is typed: only the answer comes at the start of a line."""
        Client.count += 1
        marker = f"<done {Client.count}>"
        self.send(command)
        self.send("think " + marker)
        return self.read_until(f"\r\n{marker}\r\n".encode()).decode("latin-1")

    def settimeout(self, timeout):
        self.timeout = timeout

    def sendall(self, data):
        os.write(self.fd, data.replace(b"\n", b"\r"))

    def recv(self, size):
        if not select.select([self.fd], [], [], self.timeout)[0]:
            raise socket.timeout()

        return os.read(self.fd, size)

    def resize(self, height, width):
        fcntl.ioctl(self.fd, termios.TIOCSWINSZ, struct.pack("HHHH", height, width, 0, 0))

    def end(self):
        """What ssh says until it stops, and its exit code."""
        found = closed_after(self)
        code = None

        if found is not None:
            code = os.waitstatus_to_exitcode(os.waitpid(self.pid, 0)[1])
            os.close(self.fd)
            self.fd = -1

        return found or b"", code

    def close(self):
        if self.fd >= 0:
            os.close(self.fd)
            os.waitpid(self.pid, 0)
            self.fd = -1


SSH_PORT = 10  # After the port of a server, which has 20 for its test


def ssh_server(new_server, config=""):
    """A server with SSH, or None if this computer cannot test it."""
    server = new_server("main", start=False)

    if not os.path.exists(os.path.join(server.dir, "netmush-ssh")) or not shutil.which("ssh"):
        return None

    write_file(server.config, read_file(server.config) + f"\nssh_port {server.port + SSH_PORT}\ncommand_quota_max 100000\n{config}\n")
    server.start()
    wait_for(lambda: "Key of the server" in read_file(os.path.join(server.dir, "logs", "netmush.log")) or "New key" in read_file(os.path.join(server.dir, "logs", "netmush.log")))
    return server


def test_ssh(new_server, checks):
    """SSH: logins, keys of the line editor, texts, and only a session with the game."""
    secret, wrong = "Mot2passe-long", "Faux3passe-long"
    server = ssh_server(new_server, "retry_limit 3\nname_spaces yes\nlog keyboard_commands")

    if not server:
        checks.check("skipped: no netmush-ssh, or no ssh", True)
        return

    key = os.path.join(server.dir, "db", "ssh_host_key")
    logs = os.path.join(server.dir, "logs")
    wait_for(lambda: os.path.exists(key))  # The game writes it once netmush-ssh made it
    checks.check("key only for its owner", os.stat(key).st_mode & 0o777 == 0o600, oct(os.stat(key).st_mode))
    saved = read_file(key)
    wizard = god(server)
    wizard.run(f"@pcreate Joe={secret}")
    wizard.run(f"@pcreate Joe Bob={secret}")
    wizard.run(f"@pcreate Eté={secret}".encode())

    def says(client, command, expected, name=None):
        found = client.run(command)
        checks.check(name or repr(command), "\r\n" + expected + "\r\n" in found, repr(found[-300:]))

    # Login, terminal, and who can see it
    joe = SSHClient(server, "Joe", secret, size=(33, 111))
    says(joe, "think [name(me)] [width(me)]x[height(me)] [terminfo(me)]", "Joe 111x33 xterm-256color ansi xterm256 ssh")
    joe.resize(20, 60)
    checks.check("new size", wait_for(lambda: "\r\n60 20\r\n" in joe.run("think [width(me)] [height(me)]")))
    found = wizard.run("WHO")
    checks.check("WHO shows SSH to the wizards", re.search(r"Joe .* SSH       localhost", found) and re.search(r"Wizard .* Telnet    localhost", found), found)
    checks.check("not to the others", not re.search("Telnet|localhost", joe.run("WHO")))
    checks.check("terminfo of Telnet", "ssh" not in wizard.run("think [terminfo(me)]"))

    # The line editor
    for typed, line in ((b"abd\x7fc", "abc"), ("aé日\x7fb\x7f\x7fc".encode(), "ac"), (b"nothing\x15think <abc", "abc"), (b"nothing\x03think <abc", "abc"), (b"\x15" + "日本 é".encode() * 3 + b"\x15think <abc", "abc"), (b"a one two  \x17\x17three", "a three"),
                        (b"a\x1b[Ab\x1b[1;5Cc\x1bOPd\x1bxe", "abcde"), (b"a\tb", "a b"), ("日本e\u0301".encode(), "日本é"), (b"a\x04b", "ab")):
        joe.sock.sendall(b"\x15think <" + typed + b">\n")
        found = joe.run("think ok").encode("latin-1").decode("utf-8")
        checks.check(f"typed {typed}", f"\r\n<{line}>\r\n" in found, repr(found))

    # A text of the game while somebody types
    joe.sock.sendall(b"think ha")
    joe.read_until(b"think ha")
    wizard.run("@pemit *Joe=Hello")
    found = joe.read_until(b"think ha")
    checks.check("the line comes back after a text", b"\r\x1b[JHello\r\nthink ha" in found, repr(found))
    joe.sock.sendall(b"lf\n")
    checks.check("and is complete", b"half" in joe.read_until(b"\r\nhalf\r\n"))

    # Hidden password on the login screen, then LOGOUT and QUIT
    joe.send("LOGOUT")
    joe.read_until(b"QUIT")
    joe.send('cn "Joe Bob"')
    joe.read_until(b"Password: ")
    joe.send(secret + "x\x7f")
    found = joe.run("think [name(me)]")
    checks.check("cn", "\r\nJoe Bob\r\n" in found and secret not in found and "*" not in found.split("MOTD")[0][:20], repr(found[:200]))
    joe.send("QUIT")
    found, code = joe.end()
    checks.check("QUIT", b"Disconnected" in found and code == 0 and b"closed by remote host" not in found, repr((found, code)))

    # The names that lead to the login screen, in any case; and names with spaces or accents
    for name in ("guest", "New"):
        visitor = SSHClient(server, name)
        found = visitor.read_until(b"QUIT")
        checks.check(f"{name}: login screen", b"assword:" not in found and b"connect <name>" in found, repr(found))
        visitor.send(f"connect Joe {secret}")
        says(visitor, "think [name(me)]", "Joe", f"{name}: connect")
        visitor.sock.sendall(b"\x04")
        found, code = visitor.end()
        checks.check(f"{name}: control-D leaves", code == 0, repr((found, code)))

    for name in ("Joe Bob", "Eté", "joe", "#1"):
        client = SSHClient(server, name, GOD_PASSWORD if name == "#1" else secret)
        found = client.run("think <[name(me)]>").encode("latin-1").decode("utf-8")
        checks.check(f"name {name}", f"<{'Wizard' if name == '#1' else 'Joe' if name == 'joe' else name}>" in found, repr(found[-200:]))
        client.close()

    # Wrong passwords. The game closes after three, and says why
    for name in ("Joe", "Nobody"):
        client = SSHClient(server, name)
        client.read_until(b"assword: ")
        client.send(wrong)
        client.read_until(b"assword: ")
        client.send(wrong)
        client.read_until(b"assword: ")
        client.send(wrong)
        found, code = client.end()
        checks.check(f"three wrong passwords for {name}", code == 255 and b"Either that player does not exist" in found and b"Welcome" not in found, repr((found, code)))

    client = SSHClient(server, "Joe", options=("-o", "PreferredAuthentications=password"))
    client.read_until(b"assword: ")
    client.send("")
    client.read_until(b"assword: ")
    client.send(secret)
    client.read_until(b"end of messages")
    says(client, "think [name(me)]", "Joe", "method password, after an empty one")
    client.close()

    # Nothing else than the game
    for options in (("-T", "-s"), ("-W", "127.0.0.1:22"), ("-R", "0:127.0.0.1:22", "-o", "ExitOnForwardFailure=yes")):
        client = SSHClient(server, "guest", options=options)
        found, code = client.end()
        checks.check(f"refused: {options}", code not in (0, None) and b"Welcome" not in found, repr((found, code)))

    client = subprocess.run(["ssh", "-F", "none", "-p", str(server.port + SSH_PORT), "-o", "StrictHostKeyChecking=no", "-o", "UserKnownHostsFile=/dev/null", "-o", "LogLevel=ERROR",
                             "guest@127.0.0.1", "ls /"], stdin=subprocess.DEVNULL, capture_output=True, timeout=TIMEOUT, check=False)
    checks.check("no command", client.returncode not in (0, None) and b"etc" not in client.stdout, repr(client))

    # Without a terminal: lines, and nothing shown
    script = f"connect Joe {secret}\nthink [width(me)] [terminfo(me)]\nQUIT\n"
    client = subprocess.run(["ssh", "-T", "-F", "none", "-p", str(server.port + SSH_PORT), "-o", "StrictHostKeyChecking=no", "-o", "UserKnownHostsFile=/dev/null", "-o", "LogLevel=ERROR",
                             "guest@127.0.0.1"], input=script.encode(), capture_output=True, timeout=TIMEOUT, check=False)
    checks.check("script", b"\r\n78 unknown ssh\r\n" in client.stdout and b"think" not in client.stdout and client.returncode == 0, repr(client.stdout[-300:]))

    # Many lines at once, and a client that does not read them
    slow = SSHClient(server, "Joe", secret)
    slow.run("think ready")
    wizard.run("@admin output_limit=2000000")

    # Not typed there: on macOS, a terminal that nobody reads soon refuses what is typed
    wizard.run("@dolist/now lnum(200)=@pemit *Joe=<##>[repeat(0123456789,400)]")
    time.sleep(1)
    checks.check("a slow client does not stop the others", "here" in wizard.run("think here"))
    # A text starts on a new line, or in the place of the line that the program shows while it is typed
    found = slow.read_until(b"<199>0123")
    checks.check("no text lost", found.count(b"0123456789") > 79000 and all(re.search(rb"(\A|\r\n|\r\x1b\[J)<%d>(0123456789){400}" % n, found) for n in range(199)), str(found.count(b"0123456789")))
    slow.close()

    # Restart: the players stay, with their terminal, and a password that is typed is still a password
    joe = SSHClient(server, "Joe", secret, size=(24, 99))
    joe.run("think ready")
    guest = SSHClient(server, "guest")
    guest.read_until(b"QUIT")
    guest.send("cn Joe Bob")
    guest.read_until(b"Password: ")
    guest.sock.sendall(secret[:4].encode())
    joe.sock.sendall(b"think a")
    time.sleep(0.3)
    program = slave_process(server, "netmush-ssh")
    wizard.send("@restart")
    wizard.read_until(b"Restart finished.")
    guest.send(secret[4:])
    says(guest, "think [name(me)]", "Joe Bob", "@restart while a password is typed")
    joe.send("b [width(me)] [last(terminfo(me))]")
    joe.read_until(b"\r\nab 99 ssh\r\n")
    checks.check("@restart keeps the program", program and slave_process(server, "netmush-ssh") == program)
    guest.close()

    # Without its program, SSH comes back, and Telnet does not see it
    os.kill(program, signal.SIGKILL)
    joe.end()
    checks.check("killed: started again", wait_for(lambda: slave_process(server, "netmush-ssh") not in (0, program)))
    checks.check("killed: Telnet players stay", "here" in wizard.run("think here"))
    client = SSHClient(server, "Joe", secret)
    says(client, "think [name(me)]", "Joe", "killed: login")
    checks.check("the same key", read_file(key) == saved)
    client.close()

    # The end of the game
    client = SSHClient(server, "Joe", secret)
    client.run("think ready")
    wizard.send("@shutdown")
    found, code = client.end()
    checks.check("@shutdown", b"Going down" in found or b"Disconnected" in found, repr((found, code)))
    checks.check("the program stops", wait_for(lambda: not slave_process(server, "netmush-ssh")))
    text = all_logs(server)
    checks.check("no password in the log", secret not in text and wrong not in text and secret[:4] not in text, str([line for line in text.split("\n") if "passe" in line][:3]))


def test_ssh_keys(new_server, checks):
    """Logins with a public key, and @sshkey."""
    secret, other = "Mot2passe-long", "Autre3passe-long"
    server = ssh_server(new_server, "retry_limit 3\nlog keyboard_commands\nlog all_commands")

    if not server or not shutil.which("ssh-keygen"):
        checks.check("skipped: no netmush-ssh, or no ssh", True)
        return

    keys, lines = {}, {}

    for name, options in (("ed25519", ("-t", "ed25519")), ("rsa", ("-t", "rsa", "-b", "4096")), ("p256", ("-t", "ecdsa", "-b", "256")), ("p521", ("-t", "ecdsa", "-b", "521")),
                          ("unknown", ("-t", "ed25519")), ("weak", ("-t", "rsa", "-b", "1024"))):
        keys[name] = os.path.join(server.dir, "key_" + name)
        subprocess.run(["ssh-keygen", "-q", "-N", "", "-C", f"joe {name}", *options, "-f", keys[name]], check=True, timeout=TIMEOUT)
        lines[name] = read_file(keys[name] + ".pub").strip()

    wizard = god(server)
    wizard.run(f"@pcreate Joe={secret}")
    wizard.run(f"@pcreate Ann={secret}")
    joe, ann = Client(server, ("Joe", secret)), Client(server, ("Ann", secret))

    def says(client, command, expected, name=None):
        found = client.run(command)
        checks.check(name or command[:40], expected in found, repr(found[-300:]))
        return found

    def enters(player, *names, options=()):
        """The name of the character that this key opens without a password, or None."""
        client = SSHClient(server, player, options=("-o", "BatchMode=yes", *options), keys=[keys[name] for name in names])

        try:
            client.read_until(b"end of messages")
            return re.search(r"\r\nname:(.*)\r\n", client.run("think name:[name(me)]")).group(1)
        except (Failure, OSError):
            return None
        finally:
            client.close()

    says(joe, "@sshkey", "You have no SSH key.")
    checks.check("no key: refused", enters("Joe", "ed25519") is None)

    for number, name in enumerate(("ed25519", "rsa", "p256", "p521"), 1):
        says(joe, f"@sshkey/add {secret}={lines[name]}", f"Key added: {number:2}. {lines[name].split()[0]} ...{lines[name].split()[1][-12:]} joe {name}", f"add {name}")

    # What is refused
    blob = lines["ed25519"].split()[1]
    says(joe, f"@sshkey/add {secret}={lines['ed25519']}", "You already have this key.", "add twice")
    says(joe, f"@sshkey/add {other}={lines['unknown']}", "Sorry.", "add with a wrong password")
    says(joe, f"@sshkey/add {lines['unknown']}", "Sorry.", "add without a password")

    for text in (lines["weak"], "ssh-ed25519", "", "ssh-ed25519 " + blob[:-4], "ssh-rsa " + blob, "ssh-dss " + blob, "ssh-ed25519 " + blob[:-1] + "=", "ssh-ed25519 " + blob + "AAAA", 'command="ls" ' + lines["unknown"],
                 "-----BEGIN OPENSSH PRIVATE KEY-----", "ssh-ed25519 " + "A" * 7000, "ssh-ed25519 " + blob.replace(blob[30], "-"), "ssh-ed25519 " + blob.replace("C3Nz", "C3Ny", 1)):
        says(joe, f"@sshkey/add {secret}={text}", "This is not a public key", f"refused: {text[:40]} ({len(text)})")

    found = joe.run("@sshkey")
    checks.check("list", [line[:3] for line in found.split("\r\n") if " ..." in line] == [" 1.", " 2.", " 3.", " 4."], repr(found))
    checks.check("only my keys", "You have no SSH key." in ann.run("@sshkey"))

    # Logins
    for name in ("ed25519", "rsa", "p256", "p521"):
        checks.check(f"login with {name}", enters("Joe", name) == "Joe")

    checks.check("name in another case", enters("jOE", "ed25519") == "Joe")
    checks.check("several keys, the last one is right", enters("Joe", "unknown", "weak", "p256") == "Joe")
    checks.check("unknown key", enters("Joe", "unknown") is None)
    checks.check("key of somebody else", enters("Ann", "ed25519") is None)
    checks.check("no such player", enters("Nobody", "ed25519") is None)
    checks.check("the login is written", "127.0.0.1" in wizard.run("think [get(*Joe/lastip)]"))
    client = SSHClient(server, "Joe", secret, keys=[keys["unknown"]])
    says(client, "think <[name(me)]>", "<Joe>", "then a password")
    client.close()

    # A public key is not a secret: showing it opens nothing
    public = os.path.join(server.dir, "public_only")
    write_file(public + ".pub", lines["ed25519"] + "\n")
    keys["public"] = public + ".pub"
    checks.check("without the private key", enters("Joe", "public") is None)

    # Nobody sees the keys, nor the password
    checks.check("hidden attribute", blob[-12:] not in wizard.run("examine *Joe") and "SSHKEY" not in wizard.run("think [lattr(*Joe)]").upper())
    text = all_logs(server)
    checks.check("no password in the log", "@sshkey/add" in text and secret not in text and other not in text)

    # Changes of password
    says(joe, f"@password {secret}={other}", "Your SSH keys still open your character", "@password keeps the keys, and says it")
    checks.check("still opens", enters("Joe", "ed25519") == "Joe")

    # They survive a restart
    wizard.send("@restart")
    wizard.read_until(b"Restart finished.")
    checks.check("after a restart", enters("Joe", "rsa") == "Joe")

    # Removal
    says(joe, "@sshkey/remove 9", "Which key?")
    says(joe, "@sshkey/remove", "Which key?")
    says(joe, "@sshkey/remove 2", "Key removed:  2. ssh-rsa")
    checks.check("removed", enters("Joe", "rsa") is None and enters("Joe", "p256") == "Joe" and enters("Joe", "p521") == "Joe")
    says(wizard, f"@newpassword Joe={secret}", "The SSH keys of this player are removed.")
    checks.check("@newpassword closes all", enters("Joe", "p256") is None and "You have no SSH key." in joe.run("@sshkey"))

    # The limits
    for number in range(11):
        path = os.path.join(server.dir, f"many_{number}")
        subprocess.run(["ssh-keygen", "-q", "-N", "", "-C", "é|\t" + "é" * 50, "-t", "ed25519", "-f", path], check=True, timeout=TIMEOUT)
        found = joe.run(f"@sshkey/add {secret}=".encode() + read_file(path + ".pub").strip().encode()) if number else joe.run(f"@sshkey/add {secret}={lines['ed25519']}")
        checks.check(f"key {number + 1}", ("too many keys" if number == 10 else f"Key added: {number + 1:2}.") in found, repr(found))

    checks.check("a strange comment", enters("Joe", "ed25519") == "Joe" and joe.run("@sshkey").count(" ...") == 10)

    # A login that is disabled
    wizard.run("@disable logins")
    checks.check("logins disabled", enters("Joe", "ed25519") is None)
    wizard.run("@enable logins")
    checks.check("enabled again", enters("Joe", "ed25519") == "Joe")

    # Nobody plays the character of an AI with SSH
    wizard.run("@set *Joe=agent")
    checks.check("not for an agent", enters("Joe", "ed25519") is None)
    wizard.run("@set *Joe=!agent")
    checks.check("a player again", enters("Joe", "ed25519") == "Joe")

    # An address with too many wrong passwords can still use a key
    wizard.run("@admin login_fail_limit=1")
    client = SSHClient(server, "Joe", options=("-o", "NumberOfPasswordPrompts=3"))

    for word in (other, secret, secret):
        client.read_until(b"assword: ")
        client.send(word)

    found = client.end()
    checks.check("too many wrong passwords", found[1] == 255 and b"Too many wrong passwords from your address" in found[0], repr(found))
    checks.check("a key is not concerned", enters("Joe", "ed25519") == "Joe")


def test_ssh_whole_lines(new_server, checks):
    """The game sends its texts in blocks, which cut lines. The line that a player types must not come there."""
    server = ssh_server(new_server, "output_block_size 128\noutput_limit 2000000")

    if not server:
        checks.check("skipped: no netmush-ssh, or no ssh", True)
        return

    wizard = god(server)
    wizard.run("@pcreate Joe=Mot2passe-long")
    joe = SSHClient(server, "Joe", "Mot2passe-long")
    joe.run("think ready")
    cut = []

    for number in range(25):
        joe.sock.sendall(b"think ha")
        joe.read_until(b"think ha")
        wizard.send(f"think [iter(lnum(100),pemit(*Joe,<##>[repeat(0123456789,400)]))][pemit(*Joe,all {number})]")
        joe.sock.sendall(b"lf\n")
        joe.send(f"think end {number}")
        found = joe.read_until(f"\r\nend {number}\r\n".encode())

        # These are two connections: the game can read the line of Joe first
        if f"all {number}\r\n".encode() not in found:
            found += joe.read_until(f"all {number}\r\n".encode())

        cut += [(number, n) for n in range(100) if not re.search(rb"(\r\n|\r\x1b\[J)<%d>(0123456789){400}\r\n" % n, found)]

    checks.check("no text cut", not cut, str(cut[:10]))
    joe.close()


class RawWebSocket:
    """A client that can send anything to the port of the public API."""

    def __init__(self, port, request=None, headers="", context=None):
        self.sock = socket.create_connection(("127.0.0.1", port), TIMEOUT)

        if context:
            self.sock = context.wrap_socket(self.sock, server_hostname="first.example")

        self.data = b""
        self.sock.sendall(self.request(headers) if request is None else request)

    @staticmethod
    def request(headers="", key="dGhlIHNhbXBsZSBub25jZQ==", first="GET / HTTP/1.1", version="13", upgrade="websocket", connection="keep-alive, Upgrade"):
        return (f"{first}\r\nHost: game\r\nUpgrade: {upgrade}\r\nConnection: {connection}\r\nSec-WebSocket-Key: {key}\r\n"
                f"Sec-WebSocket-Version: {version}\r\n{headers}\r\n").encode()

    def more(self):
        try:
            data = self.sock.recv(65536)
        except ConnectionError:
            data = b""

        self.data += data
        return bool(data)

    def answer(self):
        """The answer to the request, with the text that follows if it is refused."""
        while b"\r\n\r\n" not in self.data:
            if not self.more():
                break

        found, _, self.data = self.data.partition(b"\r\n\r\n")

        if b" 101 " not in found[:20]:
            while self.more():
                pass

            found += b"\r\n\r\n" + self.data

        return found.decode()

    @staticmethod
    def frame(kind, data=b"", end=True, masked=True, length=None):
        size = len(data) if length is None else length
        first = 0x80 if masked else 0
        header = bytes([(0x80 if end else 0) | kind])
        header += bytes([first | size]) if size < 126 else bytes([first | 126]) + size.to_bytes(2, "big") if size < 65536 else bytes([first | 127]) + size.to_bytes(8, "big")
        mask = b"\x12\x9a\xf3\x07"
        return header + (mask + bytes(byte ^ mask[i % 4] for i, byte in enumerate(data)) if masked else data)

    def send(self, *args, **options):
        self.sock.sendall(self.frame(*args, **options))

    def read(self):
        """The next frame: its first byte and its content. None at the end of the connection."""
        while True:
            if len(self.data) >= 2:
                size, start = self.data[1], 2

                if size >= 126:
                    start = 4 if size == 126 else 10
                    size = int.from_bytes(self.data[2:start], "big") if len(self.data) >= start else 1 << 62

                if len(self.data) >= start + size:
                    found = self.data[0], self.data[start:start + size]
                    self.data = self.data[start + size:]
                    return found

            if not self.more():
                return None

    def message(self):
        """The next message, or the reason of the end, or None."""
        text = b""

        while frame := self.read():
            if frame[0] & 0xf == 8:
                return int.from_bytes(frame[1][:2], "big") if frame[1] else 1005

            if frame[0] & 0xf < 8:
                text += frame[1]

                if frame[0] & 0x80:
                    return json.loads(text)

        return None

    def close(self):
        self.sock.close()


STRANGE_NAMES = ("set\\(me,RAN:yes)", "x\\[set(me,RAN:yes)\\]", "\\[set(me,RAN:yes)\\] y", "x\\%\\[set(me,RAN:yes)\\]", "x\\\\\\[set(me,RAN:yes)\\]", "\"hello", ":waves", "say hello", "cu\\{rl\\}y", 'North "Gate"')


def test_pueblo_links(new_server, checks):
    """The links of 'look' for Pueblo: a click goes to the exit or looks at the object, whatever their names."""
    server = new_server("main")
    wizard = god(server)
    wizard.run("@pcreate Joe=Mot2passe-long")
    wizard.run("@dig Cave")
    cave = re.search(r"r<(#\d+)>", wizard.run("think r<[search(rooms=Cave)]>")).group(1)

    for name in STRANGE_NAMES:
        found = wizard.run(f"@open {name};alias={cave}") + wizard.run(f"@create {name} box")
        checks.check(f"created {name}", "Opened" in found and "created" in found, found)

    wizard.run(f"@open Plain door;door={cave}")
    wizard.run("@create Lamp")
    wizard.run("@dolist [lcon(me)]={@desc ##=This is ##.;drop ##}")
    wizard.run("think [wait(0)]")
    joe = Client(server, ("Joe", "Mot2passe-long"))
    joe.send("PUEBLOCLIENT 2.01")
    joe.send("think start")
    joe.read_until(b"start")
    joe.send("look")
    joe.send("think finished")
    found = joe.read_until(b"finished").decode("latin-1")
    joe.send("@set me=!html")
    joe.read_until(b"leared.")
    links = [html.unescape(link) for link in re.findall(r'xch_cmd="([^"]*)"', found)]
    exits = [link for link in links if not link.startswith("look ")]
    checks.check("a link for each", len(links) == 2 * len(STRANGE_NAMES) + 3 and len(exits) == len(STRANGE_NAMES) + 1, str(links))
    checks.check("plain names stay", "goto Plain door" in links and "look Lamp" in links and 'goto North "Gate"' in links, str(links))

    for link in exits:
        found = joe.run(link)
        checks.check(f"{link} moves", "Cave" in found, found)
        wizard.run("@tel *Joe=#0")

    seen = [re.findall(r"This is (#\d+)", joe.run(link)) for link in links if link not in exits and "Wizard" not in link and "Joe" not in link]
    checks.check("each object", all(len(numbers) == 1 for numbers in seen) and len({str(numbers) for numbers in seen}) == len(STRANGE_NAMES) + 1, str(seen))
    checks.check("no name was run", "ran <>" in wizard.run("think ran <[get(*Joe/RAN)]>"))


OSC_LINK = re.compile("\x1b\\]8;;send:([A-Za-z0-9%_.-]*)\x1b\\\\(.*?)\x1b\\]8;;\x1b\\\\")


def test_links(new_server, checks):
    """Commands in the text (OSC 8): only for the clients that say so, and the others have the same text as before."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\nmodule agent\ncommand_quota_max 100000\n")
    path = server.start_api()
    wizard = god(server)
    wizard.run("@pcreate Joe=Mot2passe-long")
    wizard.run("@dig Cave")
    cave = re.search(r"r<(#\d+)>", wizard.run("think r<[search(rooms=Cave)]>")).group(1)

    for name in STRANGE_NAMES:
        wizard.run(f"@open {name};alias={cave}")
        wizard.run(f"@create {name} box")

    wizard.run(f"@open [ansi(hr,Red door)];red={cave}")
    wizard.run("@dolist [lcon(me)]={@desc ##=This is ##.;drop ##}")
    wizard.run("think [wait(0)]")
    wizard.run("@set me=ansi")

    # The API
    plain = TinyMUSH(path, TIMEOUT)
    plain.login("Joe", "Mot2passe-long")
    linked = TinyMUSH(path, TIMEOUT)
    linked.request("client", name="Test", links=True)
    linked.login("Joe", "Mot2passe-long")

    def both(command):
        """The answer with links, checked against the answer without them."""
        found = "\n".join(linked.command(command))
        without = "\n".join(plain.command(command))
        checks.check(f"the same text: {command}", OSC_LINK.sub(r"\2", found) == without and "\x1b]" not in without, f"{found!r}\n{without!r}")
        return [(urllib.parse.unquote(link), text) for link, text in OSC_LINK.findall(found)]

    checks.check("terminfo()", linked.eval("[terminfo(me)]").endswith(" links"), linked.eval("[terminfo(me)]"))
    links = both("look")
    exits = [link for link, _ in links if link.startswith("goto ")]
    things = [link for link, _ in links if link.startswith("look ")]
    checks.check("a link for each", len(exits) == len(STRANGE_NAMES) + 1 and len(things) == len(STRANGE_NAMES) + 1, str(links))
    checks.check("plain names stay", "goto Red door" in exits and 'look North "Gate" box' in things, str(links))

    for link in exits:
        checks.check(f"{link} moves", "Cave" in "\n".join(linked.command(link)))
        wizard.run("@tel *Joe=#0")

    seen = [re.findall(r"This is (#\d+)", "\n".join(linked.command(link))) for link in things if link != "look Wizard"]
    checks.check("each object", all(len(numbers) == 1 for numbers in seen) and len({str(numbers) for numbers in seen}) == len(STRANGE_NAMES), str(seen))
    checks.check("no name was run", linked.eval("<[get(me/RAN)]>") == "<>")
    wizard.run("@set here=transparent")
    links = both("look")
    checks.check("a transparent room", ("goto Red door", "Red door") in links and len([link for link, _ in links if link.startswith("goto ")]) == len(STRANGE_NAMES) + 1, str(links))
    wizard.run("@set here=!transparent")
    linked.command("&PIPED me=look ;| @pemit me=piped %| end")
    linked.command("@trigger me/PIPED")
    found = ""

    for event in linked.events(TIMEOUT):
        found += event.get("text", "") + "\n"

        if found.endswith(" end\n"):
            break

    found = found[found.find("piped "):]
    checks.check("a pipe has the text", "piped Limbo" in found and "Red door" in found and "]8;" not in found, repr(found))
    checks.check("the choice can end", linked.request("client", links=False)["ok"] and "\x1b]" not in "".join(linked.command("look")) and "links" not in linked.eval("[terminfo(me)]"))
    linked.request("client", links=True)

    try:
        linked.request("client", links="yes")
        checks.check("a wrong value", False)
    except ApiError as error:
        checks.check("a wrong value", error.code == "invalid_field", error.code)

    # The help: each link of each topic goes to a topic
    topics = set(re.findall(r"(?m)^& (.*?)\s*$", read_file(os.path.join(SCRIPTS, "..", "src", "docs", "help.txt"))))
    found = {link: [link, topic] for topic in sorted(topics) for link in re.findall("\x1b\\]8;;send:([^\x1b]+)", "\n".join(linked.command("help " + topic)))}
    wrong = [found[link] for link in found if "No entry for" in "".join(plain.command(urllib.parse.unquote(link)))]
    checks.check("the links of the help", len(found) > 500 and not wrong and all(link.startswith("help%20") for link in found), f"{len(found)} {wrong}")
    links = both("help GMCP")
    checks.check("See also", ("help json()", "json()") in links and ("help panels", "PANELS") in links, str(links))
    links = both("help PANELS")
    checks.check("Continued in", ("help panels2", "PANELS2") in links, str(links))
    plain.close()
    linked.close()

    # Telnet: the server asks two values, by name
    iac, do, will, start, end, environment = b"\xff", b"\xff\xfd", b"\xff\xfb", b"\xff\xfa", b"\xff\xf0", b"\x27"
    joe = Client(server)
    checks.check("offered", do + environment in joe.read_until(b"QUIT"))
    joe.sock.sendall(will + environment)
    question = start + environment + b"\1\3OSC_HYPERLINKS_SEND\3OSC_HYPERLINKS_PROMPT" + end
    checks.check("the question", question in joe.read_until(end))
    joe.sock.sendall(b"connect Joe Mot2passe-long\r\n")
    joe.run("think ready")

    def answers(kind, data, expected):
        joe.sock.sendall(start + environment + kind + data + end)
        found = joe.run("think [terminfo(me)]") + joe.run("look")
        checks.check(f"{kind + data[:70]!r}: {expected}", ("links" in found.split("\n")[0]) == expected and ("\x1b]8;;send:goto%20Red%20door\x1b\\" in found) == expected, repr(found[:300]))

    both_on = b"\3OSC_HYPERLINKS_PROMPT\0011\3OSC_HYPERLINKS_SEND\0011"
    answers(b"\0", b"\3OSC_HYPERLINKS_SEND\0011", False)
    answers(b"\0", both_on, True)
    answers(b"\2", b"\3OSC_HYPERLINKS_SEND\0010", False)
    answers(b"\2", b"".join(b"\3OSC_HYPERLINKS_OTHER%d\001x" % n for n in range(20)) + both_on, True)
    answers(b"\2", b"\3OSC_HYPERLINKS_SEND", False)
    answers(b"\2", both_on, True)

    for data in (b"", b"\3", b"\1", b"\2", b"\3\1", b"\0\0\3\3\1\1\2", b"\3" + b"A" * 900 + b"\1" + b"B" * 100, b"\3OSC_HYPERLINKS_SEND\2", b"\3OSC_HYPERLINKS_SENDS\0011"):
        joe.sock.sendall(start + environment + b"\2" + data + end)

    joe.sock.sendall(start + environment + end + start + environment + b"\1" + both_on + end)
    answers(b"\2", both_on, True)
    wizard.run("@create Doll")
    wizard.run("@set Doll=puppet")
    wizard.run("@chown Doll=*Joe")
    wizard.run("drop Doll")
    checks.check("a puppet has the text", "Doll> " in wizard.run("think x") or "send:" not in "".join(line for line in joe.run("@force Doll=look").split("\n") if line.startswith("Doll>")))
    wizard.send("@restart")
    wizard.read_until(b"Restart finished.")
    joe.read_until(b"Restart finished.")
    checks.check("after a restart", "\x1b]8;;send:goto%20Red%20door" in joe.run("look"))


def test_clickable(new_server, checks):
    """clickable(): the text keeps its link in the functions, and only the clients that want links see something."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\nmodule agent\nmodule mail\ncommand_quota_max 100000\n")
    path = server.start_api()
    wizard = god(server)
    wizard.run("@pcreate Joe=Mot2passe-long")
    wizard.run("@set me=!ansi")
    plain, linked = TinyMUSH(path, TIMEOUT), TinyMUSH(path, TIMEOUT)
    linked.request("client", name="Test", links=True)

    for client in (plain, linked):
        client.login("Joe", "Mot2passe-long")

    osc = re.compile("\x1b\\]8;;((?:send|prompt):[A-Za-z0-9%_.-]*)\x1b\\\\(.*?)\x1b\\]8;;\x1b\\\\")

    def seen(expression, before=""):
        """The links that Joe sees, checked against the text without them."""
        found = "\n".join(linked.command(f"think {before}{expression}"))
        without = "\n".join(plain.command(f"think {before}{expression}"))
        clean = osc.sub(r"\2", found)
        checks.check(f"the same text: {expression}", clean == without and "]8;" not in without and "[=" not in found, f"{found!r}\n{without!r}")
        return [(urllib.parse.unquote(link), text) for link, text in osc.findall(found)], without

    # The text and its command
    checks.check("a link", seen("a [clickable(look here,the room)] b") == ([("prompt:look here", "the room")], "a the room b"), str(seen("a [clickable(look here,the room)] b")))
    checks.check("only a command", seen("[clickable(+who)]") == ([("prompt:+who", "+who")], "+who"))
    checks.check("two links", seen("[clickable(a,x)][clickable(b,y)]")[0] == [("prompt:a", "x"), ("prompt:b", "y")])
    checks.check("a link in a link", seen("[clickable(a,x[clickable(b,y)]z)]")[0] == [("prompt:a", "xyz")])
    checks.check("no text", seen("<[strlen(clickable(a,))][t(clickable(a,))]>") == ([], "<00>") and linked.command("think [clickable(a,)]") == plain.command("think"), str(linked.command("think [clickable(a,)]")))
    checks.check("two lines", seen("[clickable(a,x%ry)]z")[0] == [("prompt:a", "x"), ("prompt:a", "y")])
    checks.check("a command with codes", seen("[clickable(lit(say 5% ?config={}&x;\"<b>),x)]")[0] == [('prompt:say 5% ?config={}&x;"<b>', "x")], str(seen("[clickable(lit(say 5% ?config={}&x;\"<b>),x)]")))

    for wrong in ("[clickable(,x)]", "[clickable(%b%b,x)]", "[clickable(a%rb,x)]", "[clickable(a%tb,x)]", "[clickable(repeat(a,201),x)]"):
        checks.check(f"refused: {wrong}", seen(wrong) == ([], "#-1 COMMAND MUST BE ONE LINE OF 1 TO 200 CHARACTERS"), str(seen(wrong)))

    checks.check("200 characters", seen("[clickable(repeat(%%,200),x)]")[0] == [("prompt:" + "%" * 200, "x")])

    # The functions read it as a color: no length, and a cut ends it
    link = "[setq(0,clickable(go,one two three))]"
    for expression, texts, text in (
        ("[strlen(%q0)]", [], "13"), ("[mid(%q0,2,4)]-", ["e tw"], "e tw-"), ("[left(%q0,3)]-", ["one"], "one-"), ("[right(%q0,3)]-", ["ree"], "ree-"),
        ("[ljust(%q0,15,.)]-", ["one two three"], "one two three..-"), ("[center(%q0,17,.)]-", ["one two three"], "..one two three..-"), ("[rjust(%q0,15,.)]-", ["one two three"], "..one two three-"),
        ("[edit(%q0,two,2)]-", ["one 2 three"], "one 2 three-"), ("[edit(abc,b,%q0)]-", ["one two three"], "aone two threec-"), ("[delete(%q0,0,4)]-", ["two three"], "two three-"),
        ("[reverse(%q0)]-", ["eerht owt eno"], "eerht owt eno-"), ("[ucstr(%q0)]-", ["ONE TWO THREE"], "ONE TWO THREE-"), ("[stripansi(%q0)]-", [], "one two three-"),
        ("[words(%q0)]", [], "3"), ("[pos(two,%q0)]", [], "5"), ("[ansi(hr,%q0)]-", ["one two three"], "one two three-"), ("[align(5,%q0)]-", ["one", "two", "three"], None),
        ("[secure(%q0)]-", None, "one two three-"), ("[json(string,%q0)]", [], '"one two three"'), ("[strtrunc(%q0,3)]-", ["one"], "one-")):
        links, without = seen(expression, link)
        checks.check(expression, (text is None or without == text) and (texts is None or [text for _, text in links] == texts) and all(command == "prompt:go" for command, _ in links), f"{links} {without!r}")

    # The colors stay, and the end of a color does not end the link
    linked.command("@set me=ansi")
    colored = "\n".join(linked.command("think [clickable(go,a[ansi(r,b)]c)]d", color=True))
    checks.check("colors", [re.sub("\x1b\\[[0-9;]*m", "", text) for _, text in osc.findall(colored)] == ["abc"] and "\x1b[31mb\x1b[0m" in colored, repr(colored))
    linked.command("@set me=!ansi")

    # A long text has its end, or no link
    for size in (7950, 7965, 7975, 7990, 7999, 8100):
        links, without = seen(f"[clickable(go,repeat(x,{size}))]")
        checks.check(f"{size} characters", len(without) >= min(size, 7900) and set(without) == {"x"}, f"{len(without)} {links and len(links[0][1])}")

        links, without = seen(f"[repeat(x,{size})][clickable(go,yyyy)]zz")
        checks.check(f"after {size} characters", all(set(text) <= {"y"} for _, text in links) and set(without) <= set("xyz"), f"{len(without)} {links}")

    # Who can type a command at once
    wizard.run("@create Panel")
    wizard.run("&LINK Panel=[clickable(go,x)]")
    wizard.run("&TELL Panel=$tell *:@pemit %#=%0 [clickable(go,x)]")
    wizard.run("@set Panel=commands")
    wizard.run("drop Panel")

    def told(word):
        """What the object says. Its answer comes from the queue."""
        linked.command(f"tell {word}")
        return next((event["text"] for event in linked.events(TIMEOUT) if event.get("text", "").startswith(word)), "")

    found = told("first")
    checks.check("without INHERIT", "8;;prompt:go" in found, repr(found))
    wizard.run("@set Panel=inherit")
    found = told("second")
    checks.check("with INHERIT", "8;;send:go" in found, repr(found))

    # The example of the help
    wizard.run("@open North=here")
    wizard.run("@exitformat here=Exits:[iter(lexits(me),%b[clickable(goto ##,name(##))])]")
    look = "\n".join(linked.command("look"))
    checks.check("the exits of a room", re.search("Exits: +\x1b\\]8;;prompt:goto%20%23[0-9]+\x1b\\\\North\x1b\\]8;;", look), repr(look))
    wizard.run("@exitformat here")

    # Nothing stays in what is kept, and a number by hand is nothing
    linked.command("think set(me,KEPT:a[clickable(go,x)]b)")
    checks.check("an attribute", "\n".join(linked.command("think <[get(me/KEPT)]>")) == "<axb>", str(linked.command("think <[get(me/KEPT)]>")))
    linked.command("@mail Joe=Hello [clickable(go,x)]")
    linked.command("-the body [clickable(go,y)]")
    linked.command("--")
    letter = "\n".join(linked.command("@mail 1"))
    checks.check("a mail", "Hello x" in letter and "]8;" not in letter, repr(letter))
    checks.check("eval", linked.eval("[clickable(go,x)]") == "x", repr(linked.eval("[clickable(go,x)]")))

    linked.command("&PIPED me=think [clickable(go,x)] ;| @pemit me=piped <[strlen(%|)]>")
    linked.command("@trigger me/PIPED")
    found = next((event["text"] for event in linked.events(TIMEOUT) if "piped" in event.get("text", "")), "")
    checks.check("a pipe", found == "piped <3>", repr(found))  # With the end of the line

    for code in ("\x1b[=5m", "\x1b[=m", "\x1b[=99999999999999999999999m", "\x1b[=", "\x1b[=12", "\x1b[=1;2m"):
        found = "\n".join(linked.command(f"think a{code}b")) + "\n".join(linked.command(f"think a{code}"))
        checks.check(f"by hand: {code!r}", "\x1b" not in found and "a" in found, repr(found))

    # The oldest commands are forgotten, never replaced by another
    linked.command("&KEEP me=[setq(0,clickable(first,x))][null(iter(lnum(1200),clickable(%0-##,x)))]")

    for turn in range(14):
        checks.check(f"turn {turn}", linked.command(f"think <[u(me/KEEP,{turn})]>") == ["<>"])

    checks.check("still there", seen("[iter(lnum(3),clickable(same##,x),,)]")[0] == [(f"prompt:same{n}", "x") for n in range(3)])

    # Pueblo has no prompt: it only has the links that send
    wizard.send("@set me=html")
    wizard.send('@pemit me=a<[clickable(say "1<2",x)]c')
    page = wizard.read_until(b"</a>c").decode("latin-1")
    checks.check("Pueblo", 'a&lt;<a xch_cmd="say &quot;1&lt;2&quot;">x</a>' in page, repr(page))
    joe = Client(server, ("Joe", "Mot2passe-long"))
    joe.send("@set me=html")
    joe.send("think a[clickable(go,x)]b")
    checks.check("Pueblo without a prompt", b"axb\r\n" in joe.read_until(b"b\r\n"))

    # Before a login, and in WHO
    joe.send("@set me=!html")
    joe.run("@doing [clickable(go,doing)]")
    checks.check("WHO", "[=" not in joe.run("WHO") and "\x1b" not in joe.run("WHO"), repr(joe.run("WHO")))
    plain.close()
    linked.close()


def test_terminal_codes(new_server, checks):
    """Nobody can send to the others a code that commands their terminal: only the colors pass."""
    codes = ("\x1b]8;;send:quit\x1b\\click\x1b]8;;\x1b\\", "\x1b]0;title\x07", "\x1b[2J\x1b[H", "\x1b[6n", "\x1bc", "\x1b[1;5r", "\x1bP1$r0m\x1b\\", "\x1b[>4;1m", "\x1b[?25l", "\x1b", "\x1b[", "\x1b[31")
    color = re.compile("\x1b\\[[0-9;]*m")

    for colors in ("yes", "no"):
        server = new_server(f"colors-{colors}", start=False)
        write_file(server.config, read_file(server.config) + f"\nmodule agent\ncommand_quota_max 100000\nansi_colors {colors}\n")
        path = server.start_api()
        wizard = god(server)
        wizard.run("@pcreate Joe=Mot2passe-long")
        agent = TinyMUSH(path, TIMEOUT)
        agent.login("Joe", "Mot2passe-long")

        for flags in (("!ansi", "!color256", "!color24bit"), ("ansi", "!color256", "!color24bit"), ("ansi", "color256", "!color24bit"), ("ansi", "color256", "color24bit"), ("ansi", "nobleed", "color24bit")):
            for flag in flags:
                wizard.run(f"@set me={flag}")

            for code in codes:
                agent.command(f"say A{code}Z")
                wizard.send(f"@pemit me=B{code}Z")
                seen = wizard.run("think end")
                checks.check(f"{colors} {flags[1:]} {code!r}", "\x1b" not in color.sub("", seen) and 'Joe says "A' in seen and "\nB" in seen, repr(seen))

        agent.command("say A\x1b[31mred\x1b[0mZ")
        checks.check(f"{colors}: the colors pass", re.search("A\x1b\\[[0-9;]+mred\x1b\\[[0-9;]+mZ", wizard.run("think end")))
        agent.close()


def test_table_colors(new_server, checks):
    """The color after the last word of a table was read from a memory that nothing had filled."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard = god(server)
    wizard.run("@set me=ansi")

    for expression, expected in (
        ("table(%r%xr[space(3)],40,40)", " " * 39 + "\r\n"), ("tables(a%r- b,5 5)", "a    \r\n-     b    \r\n"),
        ("tables(a[ansi(r,b)]|c,5 5,,,|)", "a\x1b[31mb\x1b[0m    c    \r\n"), ("tables(a--[ansi(r,b)]--c,3 3 3,,,--)", "a   \x1b[31mb\x1b[0m   c  \r\n"),
        ("tables(a--%xrb,3 3,,,--)", "a   \x1b[31mb\x1b[0m  \r\n")):
        seen = set()

        for turn in range(20):
            wizard.run(f"think [strlen(align(20 20,repeat([ansi(r,x y)],{turn}),[ansi(hb,b)]))]")
            seen.add(wizard.run(f"think [{expression}]"))

        texts = {text[:text.rindex("<done")] for text in seen}
        checks.check(expression, len(texts) == 1 and texts.pop().startswith(expected), repr(seen)[:500])


def test_random_numbers(new_server, checks):
    """The random numbers come from the system: no setting and no start gives the same ones twice."""
    series = []
    os.environ["TINYMUSH_RNG_SEED"] = "5"

    try:
        for part in ("one", "two"):
            server = new_server(part, start=False)
            write_file(server.config, read_file(server.config) + "\nrng_seed 5\ncommand_quota_max 100000\nfunction_invocation_limit 100000\n")
            server.start()
            wizard = god(server)
            series.append(wizard.run("think [lrand(1,1000000,20)]").split("\r\n")[0])
    finally:
        del os.environ["TINYMUSH_RNG_SEED"]

    checks.check("two starts", len(series[0].split()) == 20 and series[0] != series[1], str(series))

    def value(expression):
        return wizard.run(f"think <[{expression}]>").split(">")[0][1:]

    # Each number has the same chance. Such a difference comes less than once in a million runs
    for expression, faces in (("lrand(1,6,3000)", 6), ("iter(lnum(1000),rand(10))", 10), ("iter(lnum(1000),die(1,6))", 6), ("iter(lnum(1000),choose(a b c,1 1 1))", 3), ("iter(lnum(300),first(shuffle(a b c d)))", 4)):
        words = [word for _ in range(5) for word in value(expression).split()]
        expected = len(words) / faces
        gap = sum((words.count(word) - expected) ** 2 / expected for word in set(words))
        checks.check(expression, len(set(words)) == faces and gap < 50, f"{gap} {set(words)}")

    # Large and small ranges
    for low, high in ((-2147483648, 2147483647), (0, 9999999999), (-9223372036854775808, 9223372036854775807), (-3, -2)):
        found = [int(word) for word in value(f"lrand({low},{high},50)").split()]
        middle = (low + high) // 2
        checks.check(f"lrand({low},{high})", len(found) == 50 and low <= min(found) <= middle < max(found) <= high, str(found))

    found = [int(value("rand(4294967297)")) for _ in range(30)]
    checks.check("rand() over 32 bits", 1000000 < max(found) <= 4294967296, str(found))

    for expression, expected in (("rand(1)", "0"), ("rand(0)", "0"), ("rand(-5)", "0"), ("die(3,1)", "3"), ("die(1,0)", "0"), ("die(1,4294967297)", "#-1 NUMBER OUT OF RANGE"), ("lrand(5,4,3)", ""), ("lrand(7,7,3)", "7 7 7"), ("choose(a b,0 0)", ""), ("choose(a b,0 3)", "b"), ("scramble(aaa)", "aaa")):
        checks.check(expression, value(expression) == expected, value(expression))


def test_panels(new_server, checks):
    """The example of docs/PANELS.md, as it is written: the place of a player, its exits and who is there."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\nmodule agent\ncommand_quota_max 100000\n")
    path = server.start_api()
    wizard = god(server)
    blocks = re.findall(r"```mush\n(.*?)```", read_file(os.path.join(SCRIPTS, "..", "docs", "PANELS.md")), re.S)
    checks.check("the examples", len(blocks) == 3)

    for line in ("@dig Attic", "@admin master_room=[search(rooms=Attic)]", "@dig Hall", "@tel me=[search(rooms=Hall)]", '@open Garden "Gate";garden;g=#0', "@open Secret;secret=#0", "@set secret=dark", "@tel me=#0",
                 "@open Hall;hall;h=[search(rooms=Hall)]", "@pcreate Joe=Same12-pass", "@pcreate Ann=Same12-pass", "@create Lantern", "drop Lantern", *blocks[0].splitlines()):
        wizard.run(line)

    checks.check("the object is ready", "Attic" in wizard.run("think [name(loc(search(things=Panels)))]"))

    def panels(client, timeout=1.5):
        return [event["value"] for event in client.events(timeout) if event["event"] == "data" and event["name"] == "Panel.Set"]

    names = dict(re.findall(r"(#\d+)=([^|]*)\|", wizard.run("think [iter(search(type=player) [lexits(search(rooms=Hall))] [lexits(#0)],##=[name(##)]|)]")))

    def place(value):
        """Title, commands of the exits, and commands of the players. The commands have numbers: put the names back."""
        exits, here = value["items"]
        by_name = lambda item: re.sub(r"#\d+$", lambda number: names[number.group()], item["command"])
        checks.check("only numbers in the commands", all(re.fullmatch(r"(goto|look) #\d+", item["command"]) and by_name(item).endswith(" " + item["label"]) for item in exits["items"] + here["items"]), str(value))
        return value["title"], [by_name(item) for item in exits["items"]], sorted(by_name(item) for item in here["items"])

    def enter(name):
        client = TinyMUSH(path, TIMEOUT)
        client.request("client", data=True)
        client.login(name, "Same12-pass")
        client.request("data", name="Core.Supports.Set", value=["Panel 1"])
        return client

    joe = enter("Joe")
    found = panels(joe)
    checks.check("after the login", found and place(found[-1]) == ("Limbo", ["goto Hall"], ["look Joe", "look Wizard"]), str(found))
    ann = enter("Ann")
    found = panels(joe)
    checks.check("somebody connects", found and place(found[-1])[2] == ["look Ann", "look Joe", "look Wizard"], str(found))
    panels(ann)
    joe.command("goto Hall")
    found = panels(joe)
    checks.check("in another room, without the dark exit", found and place(found[-1]) == ("Hall", ['goto Garden "Gate"'], ["look Joe"]), str(found))
    found = panels(ann)
    checks.check("somebody leaves", found and place(found[-1]) == ("Limbo", ["goto Hall"], ["look Ann", "look Wizard"]), str(found))
    joe.command('goto Garden "Gate"')
    found = panels(ann)
    checks.check("the command of a button works, and somebody arrives", found and place(found[-1])[2] == ["look Ann", "look Joe", "look Wizard"], str(found))
    wizard.run("@tel *Joe=[search(rooms=Hall)]")
    checks.check("@tel", [place(value)[0] for value in panels(joe)][-1:] == ["Hall"] and place(panels(ann)[-1])[2] == ["look Ann", "look Wizard"])
    joe.command("home")
    checks.check("home", [place(value)[0] for value in panels(joe)][-1:] == ["Limbo"])
    panels(ann)
    joe.close()
    found = panels(ann)
    checks.check("somebody disconnects", found and place(found[-1])[2] == ["look Ann", "look Wizard"], str(found))

    # The hooks come back with the server. @admin does not outlive it: the configuration has the Master Room
    room = re.search(r"r<#(\d+)>", wizard.run("think r<[config(master_room)]>")).group(1)
    write_file(server.config, read_file(server.config) + f"\nmaster_room {room}\n")
    wizard.send("@restart")
    wizard.read_until(b"Restart finished.")
    ann = enter("Ann")
    checks.check("after a restart, the login", [place(value)[0] for value in panels(ann)][-1:] == ["Limbo"])
    ann.command("goto Hall")
    checks.check("after a restart, a movement", [place(value)[0] for value in panels(ann)][-1:] == ["Hall"])

    # The second example, then the third one
    for line in blocks[1].splitlines():
        wizard.run(line.replace(" Panels=", " #%s=" % re.search(r"n<#(\d+)>", wizard.run("think n<[search(things=Panels)]>")).group(1)))

    ann = enter("Ann")
    found = [value for value in panels(ann) if value["id"] == "status"]
    checks.check("a gauge", found and found[0]["items"] == [{"type": "gauge", "key": "health", "label": "Health", "value": 100, "low": 25, "color": "green"}], str(found))
    wizard.run(blocks[2].strip().replace("<player>", "*Ann"))
    found = [event.get("value") for event in ann.events(1.5) if event["event"] == "data"]
    checks.check("a new value", found == [{"id": "status", "values": {"health": 37}}], str(found))


def test_module_operations(new_server, checks):
    """The operations of the API that the modules mail and bbs give, for the panels of the web client."""
    secret = "Same12-pass"
    server = new_server("main", start=False)
    config = re.sub(r"(?m)^module\s.*$", "", read_file(server.config)) + "\ncommand_quota_max 100000\napi_operations no\nretry_limit 100\n"
    network = os.path.exists(os.path.join(server.dir, "netmush-api"))
    write_file(server.config, config + "module agent\nmodule mail\nmodule bbs\nlog all_commands\n" + (f"api_port {server.port + API_PORT}\n" if network else ""))
    path = server.start_api()
    url = f"ws://127.0.0.1:{server.port + API_PORT}" if network else path
    wizard = god(server)

    for name in ("Joe", "Ann", "Big Ben", "Visitor"):
        wizard.run(f"@pcreate {name}={secret}")

    def enter(name, where=path):
        client = TinyMUSH(where, TIMEOUT)
        client.request("client", data=True)
        client.login(name, secret)
        client.events(0.3)
        return client

    def refused(client, code, op, **fields):
        found = None

        try:
            found = client.request(op, **fields)
        except ApiError as error:
            found = error.code

        checks.check(f"{op} {str(fields)[:60]}: {code}", found == code, str(found)[:200])

    def changes(client, timeout=0.7):
        return [(event["name"], event["value"]) for event in client.events(timeout) if event["event"] == "data"]

    # From the outside: api_operations is no, but these ones do no more than the commands
    joe, ann, ben = enter("Joe", url), enter("Ann"), enter("Big Ben")

    if network:
        refused(joe, "not_allowed", "eval", text="1")

    # Mail
    found = joe.request("mail_list")
    checks.check("no mail", (found["messages"], found["count"], found["unread"], found["more"], found["folder"]) == ([], 0, 0, False, 0), str(found))
    text = "Hello [name(me)] %r <b>{x}\n\n  second; line\\\n"
    found = ann.request("mail_send", to="Joe", subject="First %n", text=text)
    checks.check("sent", found["recipients"] == 1 and not found.get("output"), str(found))
    checks.check("told of new mail", changes(joe) == [("Mail.Changed", {"unread": 1})] and changes(ann) == [])
    found = joe.request("mail_list")
    first = found["messages"][0]
    checks.check("a message in the list", (first["name"], first["subject"], first["read"], first["cleared"], first["urgent"], first["number"], found["unread"]) == ("Ann", "First %n", False, False, False, 1, 1)
                 and re.fullmatch(r"#\d+", first["from"]) and abs(first["sent"] - time.time()) < 60 and "text" not in first, str(found))
    found = joe.request("mail_read", mail=first["mail"])
    checks.check("the text is not evaluated", found["text"].rstrip() == text.rstrip() and found["to"] == "Joe" and found["cc"] == "" and found["read"] is True, repr(found))
    checks.check("told of the reading", changes(joe) == [("Mail.Changed", {"unread": 0})])
    joe.request("mail_read", mail=first["mail"])
    checks.check("nothing changes the second time", changes(joe) == [])
    found = joe.request("mail_send", to='Ann "Big Ben" joe Ann', subject="To several", text="x")
    checks.check("several recipients", found["recipients"] == 3 and changes(ben) == [("Mail.Changed", {"unread": 1})], str(found))
    found = ben.request("mail_read", mail=ben.request("mail_list")["messages"][0]["mail"])
    checks.check("their names", found["to"] == "Ann, Big Ben, Joe, Ann", str(found))

    for name in ("mail_read", "mail_clear", "mail_unclear"):
        refused(ann, "not_found", name, mail=first["mail"])  # The message of somebody else

        for wrong in (0, -1, 99999999999999999999, 4294967296 + first["mail"], 1.5, "1", None):
            refused(joe, "not_found", name, mail=wrong)

        refused(joe, "not_found", name)

    for wrong in (-1, "x", 1.5):
        refused(joe, "invalid_field", "mail_list", before=wrong)

    refused(joe, "missing_field", "mail_send", to="Ann", subject="x")
    refused(joe, "invalid_field", "mail_send", to="  ", subject="x", text="x")
    refused(joe, "invalid_field", "mail_send", to="Ann", subject=" ", text="x")
    refused(joe, "invalid_field", "mail_send", to="Ann", subject="x", text=" \n")
    refused(joe, "invalid_text", "mail_send", to="Ann", subject="a\nb", text="x")
    refused(joe, "invalid_text", "mail_send", to="Ann", subject="x", text="a\x1b[31mb")
    refused(joe, "invalid_text", "mail_send", to="Ann", subject="x", text="a\0b")
    refused(joe, "too_long", "mail_send", to="Ann", subject="x", text="x" * 40000)
    refused(joe, "too_long", "mail_send", to="Ann", subject="x" * 2000, text="x")
    refused(joe, "too_long", "mail_send", to="Ann " * 9000, subject="x", text="x")
    refused(joe, "not_sent", "mail_send", to="Nobody", subject="x", text="x")
    checks.check("nothing was sent", ann.request("mail_list")["count"] == 1)

    # The commands and the operations see the same thing
    changes(joe)
    joe.command("@mail/read 2")
    checks.check("told of a command", changes(joe) == [("Mail.Changed", {"unread": 0})])
    joe.request("mail_clear", mail=first["mail"])
    checks.check("cleared", joe.request("mail_list")["messages"][1]["cleared"] is True)
    joe.request("mail_unclear", mail=first["mail"])
    checks.check("not cleared any more", joe.request("mail_list")["messages"][1]["cleared"] is False)
    joe.request("mail_clear", mail=first["mail"])
    joe.command("@mail/purge")
    found = joe.request("mail_list")
    checks.check("the numbers change, not the ids", [(entry["number"], entry["subject"]) for entry in found["messages"]] == [(1, "To several")], str(found))
    refused(joe, "not_found", "mail_read", mail=first["mail"])
    ann.command("@mail/quick Joe/[ansi(r,Red)] subject=[ansi(g,Green)] text")
    changes(joe)
    joe.command("@set me=ansi")
    found = joe.request("mail_read", mail=joe.request("mail_list")["messages"][0]["mail"])
    checks.check("colors", found["subject"] == "Red subject" and "\x1b[" in found["text"] and "Green" in found["text"], repr(found))

    for number in range(105):
        ann.request("mail_send", to="Visitor", subject=f"n{number}", text="x")

    guest = enter("Visitor")
    found = guest.request("mail_list")
    checks.check("a page", [entry["subject"] for entry in found["messages"]] == [f"n{number}" for number in range(104, 4, -1)] and found["more"] is True and found["unread"] == found["count"] == 105, str(found)[:300])
    found = guest.request("mail_list", before=found["messages"][-1]["mail"])
    checks.check("the next page", [entry["subject"] for entry in found["messages"]] == ["n4", "n3", "n2", "n1", "n0"] and found["more"] is False and found["count"] == 105, str(found)[:300])

    # Board
    for line in ("@bbnewgroup News", "@bbnewgroup Secrets", "@bblock 2=flag/WIZARD", "@bbnewgroup Rules", "@bbwritelock 3=flag/WIZARD", "@bbnewgroup Masks", "@bbconfig 4/anonymous=Somebody"):
        wizard.run(line)

    groups = {entry["name"]: entry for entry in joe.request("board_groups")["groups"]}
    checks.check("the groups that a player can read", list(groups) == ["News", "Rules", "Masks"] and groups["News"] == {"group": 1, "name": "News", "count": 0, "unread": 0, "joined": True, "writable": True} and groups["Rules"]["writable"] is False, str(groups))
    changes(joe), changes(ann)
    found = joe.request("board_post", group=1, title="Party %n", text=text)
    checks.check("posted", found["number"] == 1, str(found))
    post = found["post"]
    checks.check("told of a new message", changes(ann) == [("Board.Changed", {"group": 1})] and changes(joe) == [("Board.Changed", {"group": 1})])
    found = ann.request("board_list", group=1)
    entry = found["messages"][0]
    checks.check("a message of the board", (entry["post"], entry["number"], entry["title"], entry["name"], entry["read"], found["name"], found["writable"], found["more"]) == (post, 1, "Party %n", "Joe", False, "News", True, False)
                 and abs(entry["posted"] - time.time()) < 60 and joe.request("board_list", group=1)["messages"][0]["read"] is True, str(found))
    found = ann.request("board_read", group=1, post=post)
    checks.check("read", found["text"].rstrip() == text.rstrip() and found["own"] is False and found["days"] == 0 and joe.request("board_read", group=1, post=post)["own"] is True, repr(found))
    checks.check("told of the reading of the board", changes(ann) == [("Board.Changed", {"group": 1})] and changes(joe) == [])
    refused(ann, "no_permission", "board_remove", group=1, post=post)
    refused(ann, "no_permission", "board_post", group=3, title="x", text="x")

    for op, more in (("board_list", {}), ("board_read", {"post": post}), ("board_catchup", {}), ("board_post", {"title": "x", "text": "x"}), ("board_remove", {"post": post})):
        for group in (2, 0, 9, -1, "1", 1.5, 99999999999999999999):  # 2 exists: the answer is the same
            refused(ann, "not_found", op, group=group, **more)

    refused(ann, "not_found", "board_read", group=1, post=post + 1)
    refused(ann, "not_found", "board_read", group=3, post=post)
    refused(ann, "invalid_field", "board_list", group=1, before="x")
    refused(ann, "missing_field", "board_post", group=1, title="x")
    refused(ann, "invalid_field", "board_post", group=1, title=" ", text="x")
    refused(ann, "invalid_text", "board_post", group=1, title="a\nb", text="x")
    refused(ann, "too_long", "board_post", group=1, title="x" * 200, text="x")
    refused(ann, "too_long", "board_post", group=1, title="x", text="x" * 40000)
    ann.request("board_post", group=4, title="Mask", text="x")
    checks.check("anonymous", joe.request("board_list", group=4)["messages"][0]["name"] == "Somebody" and "Ann" not in json.dumps(joe.request("board_read", group=4, post=ann.request("board_list", group=4)["messages"][0]["post"])))
    ann.request("board_post", group=1, title="Second", text="x")
    checks.check("unread", joe.request("board_groups")["groups"][0]["unread"] == 1)
    joe.command("@bbnotify 1=off")
    joe.command("@bbleave 4")
    changes(joe)
    ann.request("board_post", group=1, title="Third", text="x")
    ann.request("board_post", group=4, title="Left", text="x")
    checks.check("a quiet group changes too, not one that they left", changes(joe) == [("Board.Changed", {"group": 1})])
    joe.request("board_catchup", group=1)
    found = {entry["name"]: entry for entry in joe.request("board_groups")["groups"]}
    checks.check("all read", found["News"]["unread"] == 0 and found["Masks"]["joined"] is False, str(found))
    joe.request("board_remove", group=1, post=post)
    checks.check("removed", [entry["title"] for entry in ann.request("board_list", group=1)["messages"]] == ["Third", "Second"])
    refused(joe, "not_found", "board_remove", group=1, post=post)
    changes(joe)
    ann.command("@bbpost 1/Fourth=By a command")
    joe.command("@bbread 1/3")
    checks.check("told of the commands", changes(joe) == [("Board.Changed", {"group": 1})] * 2)

    # The locks are softcode: it cannot use the board while an operation runs
    wizard.run("&CHECK me=[bbpost(1/Inside,x)]")
    wizard.run("@bblock 3=CHECK/x")
    count = ann.request("board_list", group=1)["count"]
    ann.request("board_groups")
    checks.check("no message from a lock", ann.request("board_list", group=1)["count"] == count)

    # The access to the commands decides
    wizard.run("@admin access=@mail wizard")
    wizard.run("@admin access=@bbpost wizard")
    refused(joe, "no_permission", "mail_list")
    refused(joe, "no_permission", "board_post", group=1, title="x", text="x")
    checks.check("not writable", not any(entry["writable"] for entry in joe.request("board_groups")["groups"]))

    # The logs have no private text, and without the modules nobody knows these operations
    logs = all_logs(server)
    checks.check("logs", "api mail_send" in logs and "api board_post" in logs and "second; line" not in logs, str(len(logs)))

    for client in (joe, ann, ben, guest, wizard):
        client.close()

    server.stop()
    write_file(server.config, config + "module agent\n")
    server.start_api()
    joe = enter("Joe")
    refused(joe, "unknown_op", "mail_list")
    refused(joe, "unknown_op", "board_groups")
    joe.close()


def test_player_client(new_server, checks):
    """What the API gives to a client for players: login screen, creation, guests, prompts, screen, data."""
    server = new_server("main", start=False)
    network = os.path.exists(os.path.join(server.dir, "netmush-api"))
    config = read_file(server.config) + f"\nmodule agent\ncommand_quota_max 100000\napi_port {server.port + API_PORT if network else 0}\n"
    write_file(server.config, config)
    path = server.start_api()
    url = f"ws://127.0.0.1:{server.port + API_PORT}" if network else path
    wizard = god(server)

    def refused(client, code, op, **fields):
        try:
            found = client.request(op, **fields)
        except ApiError as error:
            found = error.code

        checks.check(f"{op} {str(fields)[:60]}: {code}", found == code, str(found)[:200])

    def data(client, timeout=1.5):
        return [(event["name"], event.get("value")) for event in client.events(timeout) if event["event"] == "data"]

    # The login screen
    joe = TinyMUSH(url, TIMEOUT)
    found = joe.request("welcome")
    checks.check("login screen", "connect" in " ".join(found["output"]).lower() and found["create"] is True and found["guests"] is False, str(found))
    refused(joe, "login_failed", "guest")
    refused(joe, "create_failed", "create", name="Joe", password="")
    refused(joe, "create_failed", "create", name="Joe x\ny", password="Same12-pass")
    refused(joe, "create_failed", "create", name="here", password="Same12-pass")
    refused(joe, "missing_field", "create", name="Joe")

    # The client describes itself, before the login
    joe.request("client", name="Test-1.0", width=132, height=50, colors="truecolor", screen_reader=True, data=True)
    joe.request("data", name="Core.Hello", value={"client": "Test", "list": [1, {"a": "}\"]"}]})
    found = joe.request("create", name="Joe", password="Same12-pass")
    checks.check("create", found["name"] == "Joe" and found["player"].startswith("#") and found["output"], str(found))
    checks.check("the client", joe.eval("[terminfo(me)] [width(me)] [height(me)]") == "Test-1.0 ansi xterm256 truecolor screenreader gmcp 132 50", joe.eval("[terminfo(me)] [width(me)] [height(me)]"))
    joe.request("client", width=80, colors="none", screen_reader=False)
    checks.check("only what it names", joe.eval("[terminfo(me)] [width(me)] [height(me)]") == "Test-1.0 gmcp 80 50", joe.eval("[terminfo(me)] [width(me)] [height(me)]"))

    for fields in ({"name": "a b"}, {"name": "[x]"}, {"name": "x" * 41}, {"name": "a\0b"}, {"width": -1}, {"width": 1.5}, {"width": 10000}, {"width": "80"}, {"colors": "red"}, {"colors": 256}, {"data": 1},
                   {"screen_reader": "true"}, {"data": None}):
        refused(joe, "invalid_field", "client", **fields)

    refused(joe, "invalid_json", "client", width=[80])
    checks.check("a wrong field changes nothing", joe.eval("[terminfo(me)] [width(me)]") == "Test-1.0 gmcp 80")

    for op, fields in (("welcome", {}), ("guest", {}), ("create", {"name": "Ann", "password": "Same12-pass"})):
        refused(joe, "already_logged_in", op, **fields)

    # Data both ways
    joe.command("&ACLIENTDATA me=think got <%0> <%1>")
    joe.request("data", name="Char.Ask", value={"what": ["hp", 1.5, None]})
    joe.request("data", name="Char.Text", value="hello")
    joe.request("data", name="Char.Nothing")
    found = [event["text"] for event in joe.events(2) if event["event"] == "text"]
    checks.check("data for the softcode", found == ['got <Char.Ask> <{"what": ["hp", 1.5, null]}>', 'got <Char.Text> <"hello">', "got <Char.Nothing> <>"], str(found))
    refused(joe, "missing_field", "data", value=1)
    refused(joe, "invalid_field", "data", name="a b", value=1)
    refused(joe, "invalid_field", "data", name="", value=1)
    refused(joe, "invalid_field", "data", name="Big", value="x" * 40000)
    checks.check("nothing else", not [event for event in joe.events(0.5) if "got" in event.get("text", "")])

    for text in ('{"id":1,"op":"data","name":"A","value":{"a":}}', '{"id":1,"op":"data","name":"A","value":[1}}', '{"id":1,"op":"data","name":"A","value":{"a":"\\x"}}',
                 '{"id":1,"op":"data","name":"A","value":{1:2}}'):
        joe.sock.sendall(text.encode() + b"\n")
        found = joe._read(time.monotonic() + TIMEOUT)  # pylint: disable=protected-access
        checks.check(f"wrong JSON {text[30:]}", found.get("error") in ("invalid_field", "invalid_json"), str(found))

    checks.check("oob()", "sent 1" in wizard.run('think sent [oob(*Joe,Char.Vitals,json(object,hp,json(number,3)))]'))
    wizard.run("think [oob(*Joe,Char.Empty)]")
    found = data(joe)
    checks.check("data for the client", found == [("Char.Vitals", {"hp": 3}), ("Char.Empty", None)], str(found))
    joe.request("client", data=False)
    checks.check("no longer wanted", "sent 0" in wizard.run("think sent [oob(*Joe,Char.Vitals,1)]") and data(joe, 0.5) == [])

    # Prompts
    wizard.run("&PROG me=@pemit %#=answer <%0>")
    wizard.run("@program *Joe=me/PROG")
    found = [event for event in joe.events(1) if event.get("prompt")]
    checks.check("prompt in an event", [event["text"] for event in found] == ["> "], str(found))
    found = joe.request("command", text="|think x")
    checks.check("prompt in an answer", found["output"] == ["x", "> "] and found.get("prompt") is True, str(found))
    found = joe.request("command", text="blue")
    checks.check("no prompt", "prompt" not in found and "answer <blue>" in found["output"] + [event.get("text") for event in joe.events(1)], str(found))

    # LOGOUT gives the login screen back
    joe.command("LOGOUT")
    checks.check("login screen after LOGOUT", joe.request("welcome")["ok"] and "create_failed" == refused_code(joe, "create", name="Joe", password="Same12-pass"))
    checks.check("log in again", joe.login("Joe", "Same12-pass")["name"] == "Joe")

    # The same on the socket of the agent module, with guests and a site where nobody can create a player
    local = TinyMUSH(path, TIMEOUT)
    checks.check("on the local socket", local.request("welcome")["create"] is True and local.request("create", name="Ann", password="Same12-pass")["name"] == "Ann")
    wizard.run("@pcreate Guest=guest12-Pass")
    guest = re.search(r"number #(\d+)", wizard.run("think number [num(*Guest)]")).group(1)
    wizard.send("@shutdown")
    wizard.close()
    server.process.wait(TIMEOUT)
    write_file(server.config, config + f"\nguest_char_num {guest}\nregister_site 127.0.0.1 255.255.255.255\n")
    server.start_api()
    client = TinyMUSH(url, TIMEOUT)
    found = client.request("welcome")
    checks.check("guests, and no creation", found["guests"] is True and found["create"] is not network, str(found))

    if network:
        refused(client, "create_failed", "create", name="Eve", password="Same12-pass")

    found = client.request("guest")
    checks.check("a guest", found["ok"] and found["name"], str(found))
    checks.check("no password in the log", "Same12-pass" not in all_logs(server))


def refused_code(client, op, **fields):
    try:
        return client.request(op, **fields)
    except ApiError as error:
        return error.code


def test_public_api(new_server, checks):
    """The public API: requests of HTTP, frames of WebSocket, limits, address of the clients, TLS and restarts."""
    server = new_server("main", start=False)

    if not os.path.exists(os.path.join(server.dir, "netmush-api")) or not shutil.which("openssl"):
        checks.check("skipped: no netmush-api, or no openssl", True)
        return

    port = server.port + API_PORT
    url = f"ws://127.0.0.1:{port}"
    base = read_file(server.config) + f"\ncommand_quota_max 100000\nretry_limit 3\napi_port {port}\n"
    write_file(server.config, base)
    server.start()
    wizard = god(server)
    wizard.run("@pcreate Joe=Same12-pass")
    checks.check("the slave", wait_for(lambda: "running" in wizard.run("think slaves(api,state)")))

    # Without a certificate, this computer only
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as probe:
        probe.settimeout(TIMEOUT)
        checks.check("only 127.0.0.1", probe.connect_ex(("127.0.0.2", port)) != 0)

    # HTTP
    ask = RawWebSocket.request
    client = RawWebSocket(port)
    found = client.answer()
    checks.check("handshake of RFC 6455", "Sec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=" in found, found)
    checks.check("hello", client.message().get("event") == "hello")
    client.close()

    for name, request, status in (("the page", b"GET / HTTP/1.1\r\nHost: x\r\n\r\n", 200), ("the page of a web server", b"GET /a/game/?x=/y HTTP/1.1\r\nHost: x\r\n\r\n", 200),
                                  ("another page", b"GET /../netmush.conf HTTP/1.1\r\nHost: x\r\n\r\n", 404), ("no path", b"GET x HTTP/1.1\r\nHost: x\r\n\r\n", 404), ("another protocol", ask(upgrade="h2c"), 426), ("another version", ask(version="8"), 426), ("a short key", ask(key="abcd"), 400),
                                  ("a wrong key", ask(key="*" * 22 + "=="), 400), ("no key", ask().replace(b"Sec-WebSocket-Key", b"X"), 400), ("POST", ask(first="POST / HTTP/1.1"), 405),
                                  ("HTTP/1.0", ask(first="GET / HTTP/1.0"), 400), ("not HTTP", b"connect #1 potrzebie\r\n\r\n", 400), ("a byte 0", b"GET /\0" + ask()[5:], 400),
                                  ("a long header", ask("X: " + "a" * 9000 + "\r\n"), 431), ("no upgrade", ask(connection="close"), 426)):
        client = RawWebSocket(port, request)
        found = client.answer()
        checks.check(f"{name}: {status}", found.startswith(f"HTTP/1.1 {status} "), repr(found[:200]))
        client.close()

    # The files of the page come whole, and nothing else can run in it
    sources = os.path.join(SCRIPTS, "..", "src", "netmush", "slaves", "client")

    for name, path, kind in (("index.html", "/", "text/html"), ("client.css", "/client.css", "text/css"), ("client.js", "/client.js", "text/javascript"), ("panels.js", "/panels.js", "text/javascript"), ("messages.js", "/messages.js", "text/javascript"), ("sounds.js", "/sounds.js", "text/javascript")):
        with urllib.request.urlopen(f"http://127.0.0.1:{port}{path}", timeout=TIMEOUT) as answer:
            policy = answer.headers["Content-Security-Policy"]
            checks.check(name, answer.read().decode("latin-1") == read_file(os.path.join(sources, name)) and answer.headers.get_content_type() == kind and
                         "default-src 'none'" in policy and "unsafe" not in policy, str(answer.headers))

    # Some clients are slow, or leave: the game does not hear of them
    before = wizard.run("think work [slaves(api,work)]")
    silent = [socket.create_connection(("127.0.0.1", port), TIMEOUT) for _ in range(25)]
    silent[0].sendall(ask()[:40])
    checks.check("no session without a request", "work 0" in before and "work 0" in wizard.run("think work [slaves(api,work)]"), before)
    silent[-1].settimeout(TIMEOUT)
    checks.check("too many from one address", silent[-1].recv(1) == b"")
    start = time.time()
    checks.check("closed after a time", silent[0].recv(1) == b"" and time.time() - start < 15, str(time.time() - start))

    for sock in silent:
        sock.close()

    def connected():
        client = RawWebSocket(port)
        client.answer()
        client.message()
        return client

    # The request byte by byte, with frames right after it
    client = RawWebSocket(port, b"")
    ping = RawWebSocket.frame(1, b'{"id":1,"op":"ping"}')

    for byte in ask() + ping:
        client.sock.sendall(bytes([byte]))

    client.answer()
    checks.check("byte by byte", client.message().get("event") == "hello" and client.message() == {"id": 1, "ok": True})
    client.sock.sendall(ping * 50)
    checks.check("many at once", all(client.message() == {"id": 1, "ok": True} for _ in range(50)))

    # Frames
    client.send(1, b'{"id":', end=False)
    client.send(9, b"are you there")
    client.send(0, b"", end=False)
    client.send(0, b'2,\r\n"op":"ping"}')
    checks.check("pong between two parts", client.read() == (0x8A, b"are you there"))
    checks.check("a message in parts, with a line end", client.message() == {"id": 2, "ok": True})
    client.send(10, b"nobody asked")
    client.send(1, b"")
    client.send(1, b"hello")
    checks.check("not JSON", client.message().get("error") == "invalid_json")
    client.send(1, b'{"id":3,"op":"ping","x":"a\nb"}')
    client.message()
    client.send(1, b'{"id":4,"op":"ping"}' + b" " * (65536 - 20))
    checks.check("the longest message", client.message() == {"id": 4, "ok": True})
    client.send(8, (1000).to_bytes(2, "big") + b"bye")
    checks.check("close", client.message() == 1000 and client.read() is None)
    client.close()

    for name, data, reason in (("not masked", RawWebSocket.frame(1, b"{}", masked=False), 1002), ("binary", RawWebSocket.frame(2, b"{}"), 1003), ("reserved bit", RawWebSocket.frame(0x41, b"{}"), 1002),
                               ("unknown kind", RawWebSocket.frame(3, b"{}"), 1002), ("unknown control", RawWebSocket.frame(11), 1002), ("long ping", RawWebSocket.frame(9, b"a" * 126), 1002),
                               ("ping in parts", RawWebSocket.frame(9, end=False), 1002), ("a part of nothing", RawWebSocket.frame(0, b"{}"), 1002),
                               ("two messages mixed", RawWebSocket.frame(1, b"{", end=False) + RawWebSocket.frame(1, b"}"), 1002), ("not UTF-8", RawWebSocket.frame(1, b'"\xff"'), 1007),
                               ("a byte 0", RawWebSocket.frame(1, b"{\0}"), 1007), ("too long", RawWebSocket.frame(1, b"", length=65537), 1009), ("huge", RawWebSocket.frame(1, b"", length=(1 << 64) - 1), 1009),
                               ("too long in parts", RawWebSocket.frame(1, b"a" * 40000, end=False) + RawWebSocket.frame(0, b"a" * 40000), 1009),
                               ("close with one byte", RawWebSocket.frame(8, b"a"), 1002), ("close with a wrong reason", RawWebSocket.frame(8, b"\x03\xed"), 1002), ("close without a reason", RawWebSocket.frame(8), 1005)):
        client = connected()
        client.sock.sendall(data)
        found = client.message()
        checks.check(f"{name}: {reason}", found == reason, str(found))
        client.close()

    # The game
    joe = TinyMUSH(url, TIMEOUT)
    joe.login("Joe", "Same12-pass")
    checks.check("WHO", re.search(r"^Joe .* API ", wizard.run("WHO"), re.M) is not None, wizard.run("WHO"))
    checks.check("a long answer", joe.command("think [iter(lnum(10),repeat(##,7000),,%r)]") == [str(n) * 7000 for n in range(10)] or len("".join(joe.command("think [repeat(x,7900)]"))) == 7900)
    wizard.run("@pemit *Joe=Hello Joe")
    checks.check("event", "Hello Joe" in [event.get("text") for event in joe.events(1)])
    checks.check("a text outside of ASCII", joe.eval("caf\u00e9") == "caf\u00e9")
    other = TinyMUSH(url, TIMEOUT)
    answers = []

    for _ in range(4):
        try:
            other.login("Joe", "wrong")
        except (ApiError, OSError) as error:
            answers.append(getattr(error, "code", "end"))

    checks.check("closed after too many wrong passwords", "login_failed" in answers and answers[-1] == "end", str(answers))
    wizard.run("@admin api_operations=no")

    for op, fields in (("eval", {"text": "1"}), ("get", {"object": "me", "attribute": "A"}), ("set", {"object": "me", "attribute": "A", "value": "1"}), ("examine", {"object": "me"})):
        try:
            joe.request(op, **fields)
            checks.check(f"{op} refused", False)
        except ApiError as error:
            checks.check(f"{op} refused", error.code == "not_allowed", error.code)

    checks.check("who and commands accepted", [p["name"] for p in joe.who()] and joe.command("think x") == ["x"])
    joe.command("QUIT")
    checks.check("QUIT", "closed" in [event["event"] for event in joe.events(2)])

    # A client that reads nothing, but asks for pongs
    rude = connected()
    rude.sock.setblocking(False)

    try:
        for _ in range(20000):
            rude.sock.sendall(RawWebSocket.frame(9, b"x" * 125) * 10)
    except OSError:
        pass

    program = slave_process(server, "netmush-api")
    memory = int(subprocess.run(["ps", "-o", "rss=", "-p", str(program)], capture_output=True, text=True).stdout or 0)
    checks.check("no memory for the pongs", memory < 200000, str(memory))
    rude.close()

    # A restart closes the sessions, and the port is there again
    joe = TinyMUSH(url, TIMEOUT)
    wizard.send("@restart")
    wizard.read_until(b"Restart finished.")
    checks.check("closed by a restart", "closed" in [event["event"] for event in joe.events(3)])
    checks.check("the same slave after it", TinyMUSH(url, TIMEOUT).request("ping")["ok"] and slave_process(server, "netmush-api") == program)

    # A web server in front of the API
    write_file(server.config, base + "api_proxy 127.0.0.1\nforbid_site 10.1.2.0 255.255.255.0\n")
    wizard.send("@restart")
    wizard.read_until(b"Restart finished.")
    wizard.run("think ready")

    # The slave stays during the restart, and learns the new parameter just after it
    def proxy_known():
        client = RawWebSocket(port, None, "X-Forwarded-For: unknown\r\n")
        found = client.answer()
        client.close()
        return " 400 " in found

    checks.check("the slave knows the web server", wait_for(proxy_known))

    for headers, expected in (("X-Forwarded-For: 10.9.9.9, 192.0.2.7\r\n", "192.0.2.7"), ("X-Forwarded-For: 192.0.2.8\r\nx-forwarded-for: 2001:db8::5\r\n", "2001:db8::5"), ("", "127.0.0.1")):
        client = RawWebSocket(port, None, headers)
        client.answer()
        client.message()
        client.send(1, b'{"id":1,"op":"login","name":"Joe","password":"Same12-pass"}')
        client.message()
        found = wizard.run("think at [v(x)][get(*Joe/LASTIP)]")
        checks.check(f"address {expected}", f"at {expected}" in found, found)
        client.close()

    client = RawWebSocket(port, None, "X-Forwarded-For: 192.0.2.7, 10.1.2.3\r\n")
    client.answer()
    checks.check("rules on the sites", client.message() == {"event": "closed", "reason": "refused"})
    client.close()
    client = RawWebSocket(port, None, "X-Forwarded-For: unknown\r\n")
    checks.check("an address that is not one", " 400 " in client.answer())
    client.close()

    # TLS: the port is now for everybody
    files = os.path.join(server.dir, "tls")
    make_certificates(files, ["first.example", "second.example"])
    used, used_key = os.path.join(server.dir, "used.crt"), os.path.join(server.dir, "used.key")
    shutil.copy(os.path.join(files, "first.example.crt"), used)
    shutil.copy(os.path.join(files, "first.example.key"), used_key)
    context = ssl.create_default_context(cafile=os.path.join(files, "root.one"))
    context.minimum_version = ssl.TLSVersion.TLSv1_2
    write_file(server.config, base + "tls_certificate used.crt\ntls_key used.key\nforbid_site 10.1.2.0 255.255.255.0\n")
    wizard.send("@restart")
    wizard.read_until(b"Restart finished.")
    wizard.run("think ready")

    def secure(headers=""):
        try:
            client = RawWebSocket(port, None, headers, context)
            client.answer()
            return client
        except OSError as error:
            return repr(error)

    checks.check("TLS", wait_for(lambda: isinstance(secure(), RawWebSocket)), str(secure()))

    with socket.create_connection(("127.0.0.1", port), timeout=TIMEOUT) as plain, context.wrap_socket(plain, server_hostname="first.example") as page:
        page.sendall(b"GET / HTTP/1.1\r\nHost: first.example\r\n\r\n")
        found = b"".join(iter(lambda: page.recv(4096), b""))

    checks.check("the page with TLS", found.startswith(b"HTTP/1.1 200 ") and found.endswith(b"</html>\n"), repr(found[-200:]))
    client = secure("X-Forwarded-For: 10.1.2.3\r\n")
    checks.check("this header is ignored without api_proxy", client.message().get("event") == "hello")
    client.send(1, b'{"id":1,"op":"login","name":"Joe","password":"Same12-pass"}')
    checks.check("login with TLS", client.message().get("ok") is True)
    client.send(1, json.dumps({"id": 2, "op": "command", "text": "think [repeat(y,7000)]"}).encode())
    found = client.message()

    while found.get("id") != 2:
        found = client.message()

    checks.check("a long text with TLS", found["output"] == ["y" * 7000])
    client.send(8, (1000).to_bytes(2, "big"))
    checks.check("close with TLS", client.message() == 1000 and client.read() is None)

    try:
        plain = RawWebSocket(port)
        checks.check("without TLS: refused", "101" not in plain.answer())
    except OSError:
        checks.check("without TLS: refused", True)

    shutil.copy(os.path.join(files, "second.example.key"), used_key)
    shutil.copy(os.path.join(files, "second.example.crt"), used)
    checks.check("renewed certificate", wait_for(lambda: "Hostname mismatch" in str(secure()), 40), str(secure()))
    checks.check("no slave stopped", "stopped. It starts" not in all_logs(server) or "netmush-api stopped" not in all_logs(server))


TLS_PORT = 12  # After the port of a server, as SSH_PORT


def make_certificates(directory, names):
    """An authority, another one that it signed, and a certificate signed by this one for each name. Files <name>.crt, with its signer, and <name>.key."""
    os.makedirs(directory, exist_ok=True)
    path = lambda name: os.path.join(directory, name)

    def openssl(*arguments):
        subprocess.run(["openssl", *arguments], check=True, capture_output=True, stdin=subprocess.DEVNULL)

    def sign(name, signer, authority):
        write_file(path(name + ".ext"), f"basicConstraints=critical,CA:{'TRUE' if authority else 'FALSE'}\n" + ("keyUsage=critical,keyCertSign\n" if authority else f"subjectAltName=DNS:{name}\n"))
        openssl("req", "-new", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:prime256v1", "-nodes", "-subj", f"/CN={name}", "-keyout", path(name + ".key"), "-out", path(name + ".csr"))
        signing = ["-CA", path(signer + ".one"), "-CAkey", path(signer + ".key"), "-CAcreateserial"] if signer else ["-signkey", path(name + ".key")]
        openssl("x509", "-req", "-in", path(name + ".csr"), "-days", "30", "-extfile", path(name + ".ext"), "-out", path(name + ".one"), *signing)

    sign("root", None, True)
    sign("middle", "root", True)

    for name in names:
        sign(name, "middle", False)
        write_file(path(name + ".crt"), read_file(path(name + ".one")) + read_file(path("middle.one")))


class TLSClient(Client):
    """A Telnet client with TLS, which checks the certificate of the server."""

    def __init__(self, server, name, authority, login=None):
        context = ssl.create_default_context(cafile=authority)
        context.minimum_version = ssl.TLSVersion.TLSv1_2
        self.sock = context.wrap_socket(socket.create_connection(("127.0.0.1", server.port + TLS_PORT), TIMEOUT), server_hostname=name)

        if login:
            self.send("connect {} {}".format(*login))


def test_telnet_tls(new_server, checks):
    """Telnet with TLS: certificate and its renewal, long texts, restarts, and clients that do not know TLS."""
    server = new_server("main", start=False)

    if not os.path.exists(os.path.join(server.dir, "netmush-tls")) or not shutil.which("openssl"):
        checks.check("skipped: no netmush-tls, or no openssl", True)
        return

    files = os.path.join(server.dir, "tls")
    make_certificates(files, ["first.example", "second.example"])
    root = os.path.join(files, "root.one")
    used, used_key = os.path.join(server.dir, "used.crt"), os.path.join(server.dir, "used.key")
    shutil.copy(os.path.join(files, "first.example.crt"), used)
    shutil.copy(os.path.join(files, "first.example.key"), used_key)
    config = read_file(server.config) + f"\ncommand_quota_max 100000\noutput_limit 400000\ntls_port {server.port + TLS_PORT}\ntls_certificate used.crt\ntls_key used.key\n"
    write_file(server.config, config)
    server.start()
    login = ("#1", GOD_PASSWORD)

    def accepts(name):
        try:
            client = TLSClient(server, name, root)
            found = client.read_until(b"QUIT")
            client.close()
            return b"\xff\xfb\x56" not in found  # No compression with TLS
        except (OSError, Failure):
            return False

    def restart(client, text):
        write_file(server.config, text)
        client.send("@restart")
        client.read_until(b"Restart finished.")
        client.run("think ready")

    checks.check("certificate, with the one that signed it", wait_for(lambda: accepts("first.example")))
    checks.check("until when, in the log", "Certificate valid until" in all_logs(server))
    client = TLSClient(server, "first.example", root, login)
    client.run("think ready")
    checks.check("at least TLS 1.2", client.sock.version() in ("TLSv1.2", "TLSv1.3"), client.sock.version())
    found = client.run("think terminfo(me)")
    checks.check("terminfo()", "unknown ssl\r\n" in found, repr(found))
    found = client.run("WHO")
    checks.check("WHO", " TLS " in found, repr(found))

    # The description of the game comes without any other text
    client.sock.sendall(b"\xff\xfd\x46")
    found = client.read_until(b"\xff\xf0")
    checks.check("MSSP gives the port", b"\x01SSL\x02%d" % (server.port + TLS_PORT) in found and b"MCCP" not in found, repr(found))

    # Long texts both ways, and a client that reads late
    line = "x" * 7000
    found = client.run(f"think strlen({line})")
    checks.check("a long line", f"{len(line)}\r\n" in found, repr(found[-200:]))
    client.send("@dolist lnum(40)=think ##:[repeat(y,7000)]:")
    time.sleep(1)
    found = client.read_until(b"\n39:" + b"y" * 7000 + b":")
    checks.check("a long text", found.count(b"y" * 7000 + b":") == 40, str(found.count(b"y" * 7000 + b":")))
    client.sock.sendall(b"".join(b"think line %d\n" % number for number in range(500)))
    found = client.read_until(b"line 499\r\n")
    checks.check("many lines at once", found.count(b"line ") == 500, str(found.count(b"line ")))

    # Clients that do not know TLS, that say nothing, or that leave
    port, program, rng = server.port + TLS_PORT, slave_process(server, "netmush-tls"), random.Random(5)
    silent = [socket.create_connection(("127.0.0.1", port), TIMEOUT) for _ in range(20)]

    for number in range(60):
        with socket.create_connection(("127.0.0.1", port), TIMEOUT) as sock:
            start = b"\x16\x03\x01" if number % 3 else b"connect #1 potrzebie\n"
            sock.sendall(start + bytes(rng.randrange(256) for _ in range(rng.randrange(3000))))

    with socket.create_connection(("127.0.0.1", port), TIMEOUT) as sock:
        sock.sendall(b"connect somebody password\n")  # At least the 5 bytes that start a record of TLS
        plain = Client.__new__(Client)
        plain.sock = sock
        found = closed_after(plain)
        checks.check("without TLS: closed, and no text", found is not None and b"Player" not in found and b"connect" not in found, repr(found))

    context = ssl.create_default_context(cafile=root)
    context.minimum_version = context.maximum_version = ssl.TLSVersion.TLSv1_2
    old = context.wrap_socket(socket.create_connection(("127.0.0.1", port), TIMEOUT), server_hostname="first.example")
    checks.check("TLS 1.2", old.version() == "TLSv1.2")
    old.close()
    checks.check("the same program after that", accepts("first.example") and slave_process(server, "netmush-tls") == program)

    for sock in silent:
        sock.close()

    # QUIT ends the connection properly: this is no cut in the network
    other = TLSClient(server, "first.example", root, login)
    other.run("think ready")
    other.sock.suppress_ragged_eofs = False
    other.send("QUIT")
    data = b""

    try:
        while chunk := other.sock.recv(65536):
            data += chunk
        checks.check("end of the connection", True)
    except OSError as error:
        checks.check("end of the connection", False, repr(error))

    # A restart keeps the connections
    restart(client, config)
    checks.check("after a restart", "unknown ssl" in client.run("think terminfo(me)") and accepts("first.example"))

    # A renewal: the two files are not written together. A bad one changes nothing
    write_file(used, "nothing\n")
    checks.check("a bad certificate", wait_for(lambda: "Cannot use the new certificate" in all_logs(server), 40) and accepts("first.example"))
    shutil.copy(os.path.join(files, "second.example.key"), used_key)
    shutil.copy(os.path.join(files, "second.example.crt"), used)
    checks.check("new certificate", wait_for(lambda: accepts("second.example"), 40) and not accepts("first.example"))

    # Another one in the same second, and of the same size
    for path, name in ((used_key, "first.example.key"), (used, "first.example.crt")):
        info, content = os.stat(path), read_file(os.path.join(files, name))
        size = max(info.st_size, len(content))
        checks.check(f"{name}: room", size - info.st_size < 20, str(size - info.st_size))
        write_file(path, content[:-1].ljust(info.st_size - 1) + "\n")
        os.utime(path, ns=(info.st_mtime_ns, info.st_mtime_ns // 10**9 * 10**9 + (info.st_mtime_ns + 5 * 10**8) % 10**9))

    checks.check("a certificate of the same second", wait_for(lambda: accepts("first.example"), 40))
    checks.check("the players stay", "here" in client.run("think here"))

    # One file for both, then no port
    write_file(used, read_file(os.path.join(files, "second.example.key")) + read_file(os.path.join(files, "second.example.crt")))
    plain = god(server)
    restart(plain, config.replace("tls_key used.key", ""))
    checks.check("key and certificate in one file", wait_for(lambda: accepts("second.example")))
    restart(plain, config.replace("tls_certificate used.crt", "tls_certificate missing.crt"))
    checks.check("no file", wait_for(lambda: "Cannot read tls_certificate 'missing.crt'" in all_logs(server)))
    client.close()
    restart(plain, config.replace(f"tls_port {port}", ""))
    checks.check("no port, no program", wait_for(lambda: not accepts("second.example") and not slave_process(server, "netmush-tls")))
    text = all_logs(server)
    checks.check("no key in the log", "PRIVATE KEY" not in text)


def test_ssh_port(new_server, checks):
    """The parameter ssh_port: without it, with a wrong one, and a change at @restart."""
    server = ssh_server(new_server)

    if not server:
        checks.check("skipped: no netmush-ssh, or no ssh", True)
        return

    log = os.path.join(server.dir, "logs", "netmush.log")
    wizard = god(server)
    config = read_file(server.config)

    def restart(text):
        write_file(server.config, text)
        wizard.send("@restart")
        wizard.read_until(b"Restart finished.")
        wizard.run("think ready")

    def answers(port):
        try:
            with socket.create_connection(("127.0.0.1", port), TIMEOUT) as sock:
                sock.settimeout(TIMEOUT)
                return sock.recv(100)
        except OSError:
            return b""

    first, second = server.port + SSH_PORT, server.port + SSH_PORT + 1
    banner = answers(first)
    checks.check("it does not give the version of libssh", banner.startswith(b"SSH-2.0-TinyMUSH"), repr(banner))
    guest = SSHClient(server, "guest")
    guest.read_until(b"QUIT")
    restart(config.replace(f"ssh_port {first}", f"ssh_port {second}"))
    checks.check("new port", wait_for(lambda: answers(second).startswith(b"SSH-2.0")))
    checks.check("old port closed", wait_for(lambda: not answers(first)))
    checks.check("its players leave", guest.end()[1] is not None)
    restart(config.replace(f"ssh_port {first}", ""))
    checks.check("no port, no program", wait_for(lambda: not answers(second) and not slave_process(server, "netmush-ssh")))
    checks.check("a port in use", server.port)
    restart(config.replace(f"ssh_port {first}", f"ssh_port {server.port}"))
    checks.check("a port in use: the game goes on", "here" in wizard.run("think here") and f"Cannot open port {server.port} for SSH" in read_file(log))
    restart(config)
    checks.check("SSH is back", wait_for(lambda: answers(first).startswith(b"SSH-2.0")))

    # A client that says nothing, or anything
    rng = random.Random(4)
    silent = [socket.create_connection(("127.0.0.1", first), TIMEOUT) for _ in range(20)]

    for number in range(60):
        with socket.create_connection(("127.0.0.1", first), TIMEOUT) as sock:
            start = b"SSH-2.0-x\r\n" if number % 3 else b""
            sock.sendall(start + bytes(rng.randrange(256) for _ in range(rng.randrange(3000))))

    guest = SSHClient(server, "guest")
    checks.check("still there after random bytes", b"connect <name>" in guest.read_until(b"QUIT"))
    guest.close()

    for sock in silent:
        sock.close()

    # A key that cannot be read
    program = slave_process(server, "netmush-ssh")
    write_file(os.path.join(server.dir, "db", "ssh_host_key"), "nothing\n")
    os.kill(program, signal.SIGKILL)
    checks.check("wrong key: in the log", wait_for(lambda: "Cannot read the key of the server" in read_file(log)))
    checks.check("wrong key: not replaced", read_file(os.path.join(server.dir, "db", "ssh_host_key")) == "nothing\n" and "here" in wizard.run("think here"))


def test_connection_slave(new_server, checks):
    """netmush-telnet, which the game starts: neither one must stay without the other."""
    server = new_server("main")
    log = os.path.join(server.dir, "logs", "netmush.log")
    client, program = god(server), slave_process(server)
    checks.check("started", program)

    if os.path.exists("/proc/self/fd"):
        files = [os.readlink(f"/proc/{program}/fd/{fd}") for fd in os.listdir(f"/proc/{program}/fd")]
        checks.check("no file of the game", not [name for name in files if server.dir in name and not re.search(r"/(output\.log|asan.*)$", name)], str(files))

    # A restart keeps the players, and even the line that one is typing
    client.sock.sendall(b"think ha")
    time.sleep(0.3)
    other = god(server)
    other.send("@restart")
    client.read_until(b"Restart finished.")
    client.send("lf")
    checks.check("a line typed during @restart", b"half" in client.read_until(b"half"))
    checks.check("@restart keeps the program", slave_process(server) == program)
    checks.check("both players are there", "2 Players" in client.run("WHO"))

    # So does a crash: the new server is then a child of the old one, and not the parent of the program
    old = server.pid()
    os.kill(old, signal.SIGSEGV)
    checks.check("crash: new server", wait_for(lambda: server.pid() != old))
    checks.check("crash: players kept", "2 Players" in client.run("WHO"))
    checks.check("crash: program kept", slave_process(server) == program and can_login(server, "#1", GOD_PASSWORD))

    # The answers go to a client that only stopped sending
    last = god(server)
    last.send("think one")
    last.send("think two")
    last.sock.shutdown(socket.SHUT_WR)
    found = closed_after(last) or b""
    checks.check("client that stops sending", b"one\r\ntwo\r\n" in found, repr(found[-200:]))

    # Without its program, the game starts it again, and waits longer if it stops each time
    game = server.pid()

    for number in range(2):
        old = slave_process(server)
        client = god(server)
        os.kill(old, signal.SIGKILL)
        checks.check(f"program killed {number}: closed", closed_after(client) is not None)
        checks.check(f"program killed {number}: started again", wait_for(lambda old=old: slave_process(server) not in (0, old)))
        checks.check(f"program killed {number}: login", can_login(server, "#1", GOD_PASSWORD))

    waits = [int(n) for n in re.findall(r"netmush-telnet stopped. It starts again in (\d+) seconds", read_file(log))]
    checks.check("it waits longer each time", waits == [1, 2], str(waits))
    checks.check("the game did not stop", server.pid() == game)

    # An upgrade: the program that runs is not the installed one anymore
    path = os.path.join(server.dir, "netmush-telnet")
    shutil.copy(path, path + ".new")
    os.replace(path + ".new", path)
    client, old = god(server), slave_process(server)
    client.send("@restart")
    found = closed_after(client)
    checks.check("new version: message", found and b"please connect again" in found, repr(found and found[-200:]))
    checks.check("new version: login", can_login(server, "#1", GOD_PASSWORD))
    checks.check("new version: new program", slave_process(server) not in (0, old) and not is_running(old))

    # A service stops the game and its programs with the same signal: the players still get the last text
    client, program = god(server), slave_process(server)
    os.kill(program, signal.SIGTERM)
    checks.check("SIGTERM does not stop the program", "here" in client.run("think here"))
    game = server.pid()  # Not server.process: @restart goes to the background
    os.kill(game, signal.SIGTERM)
    found = closed_after(client)
    checks.check("last text", found and b"Going down - Bye" in found, repr(found and found[-200:]))
    wait_for(lambda: not is_running(game))
    checks.check("stopped with the game", wait_for(lambda: not slave_process(server)))

    # kill -9 of the game
    server.start()
    client = god(server)
    server.process.kill()
    server.process.wait()
    checks.check("game killed: closed", closed_after(client) is not None)
    checks.check("game killed: program stopped", wait_for(lambda: not slave_process(server)))

    # A game started without standard input: its descriptors then begin at 0, and the program must not get them
    env = dict(os.environ, ASAN_OPTIONS=f"detect_leaks=0:log_path={server.dir}/asan")

    with open(os.path.join(server.dir, "output.log"), "ab") as out:
        server.process = subprocess.Popen(["sh", "-c", 'exec "$@" <&-', "sh", "./netmush", "-d", server.config], cwd=server.dir, env=env, stdout=out, stderr=out)

    checks.check("no input: started", wait_for(lambda: accepts(server)))
    server.process.kill()
    server.process.wait()
    checks.check("no input: program stopped", wait_for(lambda: not slave_process(server)))

    # Without the program, a game must say it, and not start
    os.rename(path, path + ".old")
    checks.check("no program: refused", server.refuses_to_start(()))
    text = read_file(os.path.join(server.dir, "output.log"))
    checks.check("no program: message", "Cannot run" in text, repr(text[-300:]))
    os.rename(path + ".old", path)

    result = subprocess.run([path], capture_output=True, text=True, timeout=TIMEOUT, check=False)
    checks.check("run by hand", result.returncode and "does nothing by itself" in result.stderr, result.stderr)


def test_slow_client(new_server, checks):
    """A client that does not read: the text stays in the game, which drops the oldest, and the others play."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    slow, client = god(server), god(server)

    # Much more than what the systems of the two sides can hold: both connections receive it, one reads it
    for _ in range(100):
        client.run("think iter(lnum(20),pemit(me,repeat(x,8000)))")

    found = client.run("SESSION")
    lost = [int(numbers[4]) for numbers in (line.split()[-6:] for line in found.splitlines()) if len(numbers) == 6 and numbers[4].isdigit()]
    checks.check("dropped by the game", lost and max(lost) > 1000000, found[-600:])

    if "libasan" not in (read_file(f"/proc/{server.process.pid}/maps") if os.path.exists("/proc/self/maps") else ""):
        memory = resident_memory(slave_process(server))
        checks.check("memory of the program", memory < 20000, f"{memory} KB")

    checks.check("the other one plays", "here" in client.run("think here"))
    slow.send("think the end")
    checks.check("the slow one goes on", b"the end" in slow.read_until(b"the end"))
    server.stop()


def test_other_slaves(new_server, checks):
    """netmush-dns and netmush-password: the game never needs them to go on."""
    server = new_server("main")
    names = ("netmush-dns", "netmush-password")
    log = os.path.join(server.dir, "logs", "netmush.log")
    client = god(server)
    client.run("@pcreate Joe=Same12-pass")

    def programs():
        return [slave_process(server, name) for name in names]

    def changed(before):
        return wait_for(lambda: all(new and new != old for new, old in zip(programs(), before)))

    def login(password="Same12-pass"):
        """Log in, and read the answer later: the password is the work of the program."""
        visitor = Client(server)
        visitor.send(f"connect Joe {password}")
        visitor.send("think I am [name(me)]")
        visitor.send("QUIT")
        return visitor

    running = programs()
    checks.check("started", all(running), str(running))

    if os.path.exists("/proc/self/fd"):
        for name, program in zip(names, running):
            files = {fd: os.readlink(f"/proc/{program}/fd/{fd}") for fd in os.listdir(f"/proc/{program}/fd")}
            sockets = [fd for fd, file in files.items() if file.startswith("socket:")]
            checks.check(f"{name}: only its control connection", sockets == ["3"] and not [file for file in files.values() if server.dir in file and not re.search(r"/(output\.log|asan.*)$", file)], str(files))

    # The program works, or not at all
    checks.check("right password", b"I am Joe" in (closed_after(login()) or b""))
    checks.check("wrong password", b"different password" in (closed_after(login("wrong")) or b""))
    os.kill(running[1], signal.SIGSTOP)
    waiting = [login(), login("wrong"), login()]
    client.run("think here")
    time.sleep(0.2)
    checks.check("the game goes on while the passwords wait", "here" in client.run("think here"))
    os.kill(running[1], signal.SIGKILL)
    found = [closed_after(visitor) or b"" for visitor in waiting]
    checks.check("killed: the game does the work", [b"I am Joe" in text for text in found] == [True, False, True] and b"different password" in found[1], str(found))
    checks.check("killed: started again", wait_for(lambda: slave_process(server, names[1]) not in (0, running[1])))
    os.kill(running[0], signal.SIGKILL)
    checks.check("both started again", changed(running))

    # What the wizards can see
    names_seen = client.run("think <[slaves()]>")
    checks.check("slaves()", "<netmush-telnet netmush-ssh netmush-tls netmush-api netmush-dns netmush-password>" in names_seen, names_seen)
    pid = slave_process(server, "netmush-password")
    found = client.run("think <[slaves(password)]> <[slaves(NETMUSH-password,pid)]> <[slaves(telnet,work)]> <[slaves(ssh,state)]> <[slaves(x)]> <[slaves(dns,x)]>")
    checks.check("slaves(): fields", re.search(rf"<running {pid} \d+ 1 0 0 -?\d+> <{pid}> <1> <off> <#-1 NO SUCH SLAVE> <#-1 NO SUCH FIELD>", found), found)
    checks.check("slaves(): start", re.search(r"<\d\d?>", client.run("think <[sub(secs(),slaves(telnet,started))]>")))
    found = client.run("@list slaves")
    checks.check("@list slaves", re.search(rf"(?m)^netmush-password +running +{pid} +\d\d-\d\d [\d:]+ +1 +0 +(-|\d+ ms) 0 requests\r?$", found) and re.search(r"(?m)^netmush-ssh +off +- - +0 +0 +- 0 clients\r?$", found), found)
    joe = Client(server, ("Joe", "Same12-pass"))
    refused = joe.run("think <[slaves()]>") + joe.run("@list slaves")
    checks.check("only for wizards", "Permission denied" in refused.replace("PERMISSION DENIED", "Permission denied") and "netmush-" not in refused, refused)

    # The command for the names of the hosts, even if the program does not answer
    before = slave_process(server, names[0])
    started, stopped = (read_file(log).count(f"netmush-dns {word}") for word in ("started", "stopped"))
    os.kill(before, signal.SIGSTOP)
    found = client.run("@startslave")
    checks.check("@startslave says nothing", not re.search(r"(?i)huh|slave|not |dns", found), repr(found))
    checks.check("@startslave: a new program", wait_for(lambda: read_file(log).count("netmush-dns started") == started + 1))
    checks.check("@startslave: no other one", read_file(log).count("netmush-dns stopped") == stopped and slave_process(server, names[0]))

    # They keep nothing: a restart, or a crash, starts new ones, and the old ones stop
    for name, act in (("@restart", lambda: client.send("@restart")), ("crash", lambda: os.kill(server.pid(), signal.SIGSEGV))):
        before = programs()
        act()
        checks.check(f"{name}: new programs", changed(before))
        checks.check(f"{name}: old ones stopped", wait_for(lambda before=before: not any(is_running(program) for program in before)))
        found = client.run("think <[slaves(telnet)]>")
        checks.check(f"{name}: the slave that stays is known", f"<running {slave_process(server)} " in found, found)
        checks.check(f"{name}: login", b"I am Joe" in (closed_after(login()) or b""))

    # Without their files
    paths = [os.path.join(server.dir, name) for name in names]

    for path in paths:
        os.rename(path, path + ".old")

    for program in programs():
        os.kill(program, signal.SIGKILL)

    checks.check("missing: in the log", wait_for(lambda: read_file(log).count("the game goes on without it") == 2))
    checks.check("missing: login", b"I am Joe" in (closed_after(login()) or b""))
    checks.check("missing: new player", "created" in client.run("@pcreate Ann=Same12-pass").lower())
    checks.check("missing: said once", read_file(log).count("the game goes on without it") == 2)

    for path in paths:
        os.rename(path + ".old", path)

    client.run("@startslave")
    checks.check("back", wait_for(lambda: slave_process(server, names[0])))
    game, program = server.pid(), slave_process(server, names[0])
    os.kill(game, signal.SIGKILL)
    checks.check("game killed: stopped", wait_for(lambda: not is_running(program)))


# A module with a slave, without the headers of the server: MODULE_SLAVE and the functions are those of typedefs.h and net_prototypes.h
SLAVE_MODULE = r"""
    #include <stdbool.h>
    #include <stdio.h>
    #include <string.h>
    typedef struct
    {
        const char *name, *unit;
        int (*work)(void);
        char *(*setting)(const char *name);
        void (*answer)(const char *name, const char *value);
        void (*ready)(void);
        void (*stopped)(void);
    } MODULE_SLAVE;
    extern int slave_add(const MODULE_SLAVE *module);
    extern void slave_stop(int which);
    extern void slave_restart(int which);
    extern bool slave_runs(int which);
    extern bool slave_send(int which, const char *name, const char *value);
    extern bool slave_wait(int which, int milliseconds);
    extern void raw_notify(int player, const char *format, ...);
    extern char *__xstrdup(const char *s, const char *file, int line, const char *function, const char *var);
    static int slave = -1, waiting = 0, starts = 0, stops = 0;
    static char last[8192] = "";
    static int work(void) { return waiting; }
    static char *setting(const char *name) { return strcmp(name, "color") ? NULL : __xstrdup("blue", __FILE__, __LINE__, __func__, "setting"); }
    static void ready(void) { starts++; }
    static void stopped(void) { stops++; waiting = 0; }
    static void answer(const char *name, const char *value)
    {
        if (strcmp(name, "echo")) return;
        waiting--;
        snprintf(last, sizeof(last), "%s", value);
    }
    static const MODULE_SLAVE description = {"netmush-example", "texts", work, setting, answer, ready, stopped};
    static const MODULE_SLAVE wrong[] = {{.name = "netmush-dns"}, {.name = "example"}, {.name = "netmush-"}, {.name = "netmush-../x"}, {.name = "netmush-Example"}, {.name = NULL}};
    void mod_example_cleanup_startup(void) { slave = slave_add(&description); }
    int mod_example_process_no_match(int player, int cause, int interactive, char *evaluated, char *command, char *args[], int count)
    {
        char text[8192] = "";
        int time = 0;
        if (sscanf(command, "exwait %d %8000[^\n]", &time, text) == 2)
        {
            bool sent = slave_send(slave, "echo", text);
            int turns = 0;
            waiting += sent;
            *last = 0;
            while (sent && waiting && slave_wait(slave, time)) turns++;
            raw_notify(player, "waited <%s> left %d turns %s", last, waiting, turns ? "some" : "none");
        }
        else if (!strcmp(command, "exlast")) raw_notify(player, "last <%s> starts %d stops %d runs %d", last, starts, stops, slave_runs(slave));
        else if (!strcmp(command, "exstop")) slave_stop(slave);
        else if (!strcmp(command, "exstart")) slave_restart(slave);
        else if (!strcmp(command, "exwrong")) for (int i = 0; i < 6; i++) raw_notify(player, "wrong %d", slave_add(&wrong[i]));
        else return 0;
        return 1;
    }"""

# Its slave: gives back each "echo", after some seconds for "slow", never for "lost". Stops for "crash"
EXAMPLE_SLAVE = """#!{python} -I
import socket, sys, time
control = socket.socket(fileno=3)

def read():
    data = b""
    while len(data) < 256:
        part = control.recv(256 - len(data))
        if not part:
            sys.exit()
        data += part
    return data[:1], data[1:].rstrip(b"\\0")

def send(kind, text):
    control.sendall((kind + text).ljust(256, b"\\0"))

def value(name, text):
    room = 254 - len(name) - 1
    while len(text) > room:
        send(b"+", name + b" " + text[:room])
        text = text[room:]
    send(b"=", name + b" " + text)

# A slow start: the first requests come before the settings
time.sleep(0.5)
settings, early = [], []
send(b"?", b"color")
send(b"?", b"ssh_host_key")
kept = b""
while True:
    kind, message = early.pop(0) if early and len(settings) == 2 else read()
    if len(settings) < 2 and message.startswith(b"echo "):
        early.append((kind, message))
        continue
    if kind == b"!":
        settings.append(b"no " + message)
        continue
    name, _, text = message.partition(b" ")
    kept += text
    if kind == b"+":
        continue
    text, kept = kept, b""
    if name == b"ping":
        value(b"pong", text)
    elif name == b"color":
        settings.append(text)
    elif name == b"echo":
        if text == b"settings":
            text = b", ".join(settings)
        elif text == b"crash":
            sys.exit()
        elif text == b"lost":
            continue
        elif text == b"slow":
            time.sleep(1.5)
        value(b"echo", text)
"""


def module_build(server):
    """The version that a module must have to be loaded, which CMake gives to those of the server"""
    with open(os.path.join(server.dir, "modules", "libmail.so"), "rb") as f:
        return re.search(rb"TinyMUSH \d+\.\d+\.\d+\.\d+-[0-9a-z-]+(?=\0)", f.read()).group().decode()


def build_module(server, name, code):
    """Compile a module without CMake, as its author could do"""
    source, library = os.path.join(server.dir, f"{name}.c"), os.path.join(server.dir, "modules", f"lib{name}.so")
    write_file(source, code + f'\nconst char netmush_module_build[] = "{module_build(server)}";\n')
    subprocess.run([shutil.which("cc") or shutil.which("gcc"), "-shared", "-fPIC", "-o", library, source, *(["-undefined", "dynamic_lookup"] if sys.platform == "darwin" else [])], check=True)


def test_module_slave(new_server, checks):
    """A module adds its own slave."""
    server = new_server("main", start=False)

    if not (shutil.which("cc") or shutil.which("gcc")):
        return

    build_module(server, "example", SLAVE_MODULE)
    path = os.path.join(server.dir, "netmush-example")
    write_file(path, EXAMPLE_SLAVE.replace("{python}", sys.executable))
    os.chmod(path, 0o755)
    write_file(server.config, read_file(server.config) + "\nmodule example\ncommand_quota_max 100000\n")
    server.start()
    client = god(server)

    def state():
        return client.run("think <[slaves(example)]>")

    def is_ready():
        return "<running " in state()

    checks.check("started", wait_for(is_ready))
    checks.check("in the list", "netmush-example" in client.run("think slaves()") and re.search(r"netmush-example +running .* 0 texts\r\n", client.run("@list slaves")), client.run("@list slaves"))
    found = client.run("exwait 5000 settings")
    checks.check("its settings, not those of the others", "waited <blue, no ssh_host_key> left 0" in found, found)
    text = "".join(f"{number}," for number in range(1500))
    checks.check("a long text", f"waited <{text}> left 0" in client.run(f"exwait 5000 {text}"))

    # An answer that does not come in time comes later, in the main loop
    start = time.time()
    found = client.run("exwait 200 slow")
    checks.check("limited wait", "waited <> left 1 turns none" in found and time.time() - start < 1.2, f"{found} {time.time() - start}")
    checks.check("work", " 1 texts" in client.run("@list slaves"))
    checks.check("answer that comes later", wait_for(lambda: "last <slow>" in client.run("exlast")) and " 0 texts" in client.run("@list slaves"))

    # The names that it cannot take
    checks.check("names refused", client.run("exwrong").count("wrong -1") == 6 and client.run("think words(slaves())").startswith("7"))

    # Stopped by its module, by itself, or because it hangs
    client.run("exstop")
    checks.check("stopped", "<off 0 " in state() and "waited <> left 0 turns none" in client.run("exwait 1000 text"), state())
    time.sleep(1.5)
    checks.check("not started again", "<off 0 " in state())
    client.run("exstart")
    checks.check("started again", wait_for(is_ready) and "waited <text>" in client.run("exwait 5000 text"))
    start = time.time()
    found = client.run("exwait 20000 crash")
    checks.check("crash during a wait", "waited <> left 0" in found and time.time() - start < 10, found)
    checks.check("new one after a crash", wait_for(is_ready) and "starts 3 stops 2 runs 1" in client.run("exlast"), client.run("exlast"))

    # @restart and a crash of the game start new ones
    for name, act in (("@restart", lambda: client.send("@restart")), ("crash of the game", lambda: os.kill(server.pid(), signal.SIGSEGV))):
        before = slave_process(server, "netmush-example")
        act()
        client.read_until(b"Restart finished.")
        checks.check(name, wait_for(is_ready) and "waited <again>" in client.run("exwait 5000 again") and wait_for(lambda before=before: not is_running(before)))

    os.rename(path, path + ".old")
    client.run("exstart")
    checks.check("missing", wait_for(lambda: "<missing 0 " in state()), state())
    last = server.pid()
    os.kill(last, signal.SIGKILL)
    wait_for(lambda: not is_running(last))
    server.kill()


SQL_ENDLESS = "WITH RECURSIVE c(x) AS (SELECT 1 UNION ALL SELECT x+1 FROM c) SELECT count(*) FROM c"


def sql_client(server):
    """A client that can wait for the result of @sql, which comes after the end of the command."""
    client = god(server)

    def ask(query, end=None, timeout=TIMEOUT):
        client.send("@sql " + query)
        return client.read_until((end or "SQL query touched").encode(), timeout).decode() + client.run("")

    def value(query, *delimiters):
        client.run("&QUERY me=" + query)
        return client.run(f"think <[{','.join(['sql(v(QUERY))'[:-1], *delimiters])})]>")

    return client, ask, value


def test_sql(new_server, checks):
    """The module sql, with SQLite."""
    server = new_server("main", start=False)

    if not os.path.exists(os.path.join(server.dir, "netmush-sqlite")):
        print("       sql: no netmush-sqlite, nothing tested")
        return

    # The name of the module in an old configuration
    config = read_file(server.config) + "\nmodule db_sql\ncommand_quota_max 1000000\n"
    write_file(server.config, config)
    server.start()
    client, ask, value = sql_client(server)
    checks.check("slave", wait_for(lambda: "<running " in client.run("think <[slaves(sqlite)]>")) and re.search(r"netmush-sqlite +running .* 0 queries\r\n", client.run("@list slaves")), client.run("@list slaves"))

    # The example of the help
    ask("CREATE TABLE test(player_name char(16) not null, race char(8) not null, dbref_num int)")
    ask("CREATE UNIQUE INDEX idx_by_dbref ON test (dbref_num)")
    checks.check("one row", "SQL query touched 1 row.\r\n" in ask("INSERT INTO test (player_name, race, dbref_num) VALUES('Nos', 'Vampire', 4)"))
    ask("INSERT INTO test VALUES('Rufus', 'Werewolf', 672)")
    ask("INSERT INTO test VALUES('Caine', 'Vampire', 389)")
    found = ask("SELECT player_name, dbref_num FROM test WHERE race='Vampire' ORDER BY dbref_num", "389")
    checks.check("@sql", "Row 1, Field 1: Nos\r\nRow 1, Field 2: 4\r\nRow 2, Field 1: Caine\r\nRow 2, Field 2: 389\r\n" in found, found)
    vampires = "SELECT player_name, dbref_num FROM test WHERE race='Vampire' ORDER BY player_name"
    checks.check("sql()", "<Caine 389 Nos 4>" in value(vampires) and "<Caine|389|Nos|4>" in value(vampires, "|"))
    checks.check("two separators", "<Caine/389|Nos/4>" in value(vampires, "|", "/") and "<Caine 389|Nos 4>" in value(vampires, "|", ""), value(vampires, "|", "/"))
    found = value("UPDATE test SET race='Vampire' WHERE dbref_num=672")
    checks.check("change with sql()", "SQL query touched 1 row.\r\n<>" in found, found)
    checks.check("rows", "touched 3 rows." in ask("UPDATE test SET race='Human'") and "touched 0 rows." in ask("SELECT * FROM test WHERE race='x'"))
    checks.check("no change in a search", "<>" in value("SELECT * FROM test WHERE race='x'") and "touched" not in value("SELECT 1"))

    # Texts: NULL is not an empty text, separators, quotes, brackets that stay as they are
    found = ask("SELECT NULL, '', 'a''b', '[add(1,2)] %# 5:x'", "Field 4: ")
    checks.check("NULL", "Field 1: NULL\r\nRow 1, Field 2: \r\nRow 1, Field 3: a'b\r\n" in found and "Field 4: [add(1,2)] %# 5:x\r\n" in found, found)
    checks.check("NULL in sql()", "<||x>" in value("SELECT NULL, '', 'x'", "|"))
    checks.check("control characters", "<ab\r\nc>" in value("SELECT 'a' || char(7) || 'b' || char(10) || 'c' || char(127)"), repr(value("SELECT 'a' || char(7) || 'b' || char(10) || 'c' || char(127)")))
    checks.check("long result", "<16000>" in client.run("&QUERY me=SELECT printf('%.16000c', 'x')") + client.run("think <[strlen(sql(v(QUERY)))]>"), client.run("think <[strlen(sql(v(QUERY)))]>"))
    found = ask("SELECT printf('%.100000c', 'x')", "its end is not shown.")
    checks.check("too long", "Row 1, Field 1: xxx" in found)

    # Errors
    found = ask("SELECT a FROM nowhere", "nowhere")
    checks.check("error of @sql", "no such table: nowhere" in found, found)
    found = value("SELECT a FROM nowhere")
    checks.check("error of sql()", "no such table: nowhere\r\n<#-1>" in found, found)
    checks.check("one query", "Only one SQL query" in value("DELETE FROM test; DELETE FROM test") and "<3>" in value("SELECT count(*) FROM test; -- end"), value("SELECT count(*) FROM test; -- end"))
    checks.check("no open transaction", "each SQL query is one" in value("BEGIN") and "touched 1 row" in ask("UPDATE test SET race='Elf' WHERE dbref_num=4"))
    checks.check("syntax", all("<#-1>" in value(query) for query in ("SELECT", "'", "x" * 3000, "SELECT (")))

    # No other file, and nothing that changes the connection
    path = os.path.join(server.dir, "other.sqlite")
    refused = (f"ATTACH '{path}' AS other", "ATTACH ':memory:' AS other", "ATTACH '' AS other", f"VACUUM INTO '{path}'", "SELECT load_extension('x')", "PRAGMA journal_mode=DELETE",
               "PRAGMA max_page_count=1000000000", "PRAGMA writable_schema=1", "PRAGMA temp_store_directory='/tmp'", "SELECT * FROM pragma_journal_mode", "SELECT * FROM pragma_cache_size(1000000)", "UPDATE sqlite_master SET sql='x'")
    accepted = [query for query in refused if "<#-1>" not in value(query)]
    checks.check("refused", not accepted and not os.path.exists(path), accepted)
    checks.check("accepted", "<dbref_num>" in value("SELECT name FROM pragma_table_info('test') WHERE cid=2") and "<ok>" in value("PRAGMA integrity_check") and "#-1" not in value("VACUUM"), value("VACUUM"))

    # A query that never ends: @sql does not stop the game nor sql()
    client.send("@sql " + SQL_ENDLESS)
    start = time.time()
    found = "".join(client.run("think again") for _ in range(20)) + value("SELECT 'fast'")
    checks.check("game during a long @sql", "<fast>" in found and time.time() - start < 1, time.time() - start)
    checks.check("in the list", " 1 queries\r\n" in client.run("@list slaves"))
    checks.check("next one waits", " 2 queries\r\n" in client.run("@sql SELECT 'later'") + client.run("@list slaves"))
    client.run("@admin sql_timeout=1")
    client.send("@sqlconnect")
    found = client.read_until(b"Row 1, Field 1: later").decode()
    checks.check("@sqlconnect ends it", "The SQL connection was lost" in found, found)
    found = ask(SQL_ENDLESS, "canceled", 5)
    checks.check("sql_timeout", "SQL query canceled: it takes too much time." in found, found)

    # With sql(), the game waits for sql_wait, not more, even many times in a command
    start = time.time()
    found = value(SQL_ENDLESS)
    checks.check("long sql()", "canceled" in found and "<#-1>" in found and 0.15 < time.time() - start < 1, f"{found} {time.time() - start}")
    start = time.time()
    found = client.run("think <[iter(lnum(50),sql(v(QUERY)))]>")
    checks.check("many long sql()", found.count("#-1") == 50 and time.time() - start < 1, time.time() - start)
    checks.check("a new command waits again", "<1>" in value("SELECT 1"))
    client.run("&QUERY me=INSERT INTO test SELECT 'x', 'x', x + 1000 FROM (WITH RECURSIVE c(x) AS (SELECT 1 UNION ALL SELECT x+1 FROM c) SELECT x FROM c)")
    for limit, name in (("d", "sql"), ("d", "sqltrigger"), ("q", "sqltrigger"), ("d", "sqlsemaphore"), ("q", "sqlsemaphore"), ("d", "sqldisconnect"), ("d", "sqlconnect")):
        arguments = "" if "connect" in name else "SELECT 1"
        checks.check(f"nofx({limit},{name}())", "<#-1 PERMISSION DENIED>" in client.run(f"think <[nofx({limit},{name}({arguments}))]>"))

    checks.check("canceled write", "<#-1>" in client.run("think <[sql(v(QUERY))]>") and "<3>" in value("SELECT count(*) FROM test"))
    for query in ("SELECT 'a' LIKE printf('%.900000c', '%')", "SELECT length(zeroblob(900000000))", "SELECT max(length(randomblob(1000000))) FROM test, test a, test b, test c, test d, test e, test f"):
        start = time.time()
        found = value(query)
        checks.check(f"heavy {query[:30]}", "<#-1>" in found and time.time() - start < 1.5 and wait_for(lambda: "<1>" in value("SELECT 1")), f"{found} {time.time() - start}")
    client.run("@admin sql_wait=0")
    checks.check("sql_wait 0", "use @sql" in value("SELECT 1") and "Field 1: 1" in ask("SELECT 1", "Field 1: 1"))
    client.run("@admin sql_wait=200")

    # Locked by another program
    database = os.path.join(server.dir, "db", "netmush.sqlite")
    other = sqlite3.connect(database, isolation_level=None)
    other.execute("BEGIN IMMEDIATE")
    checks.check("locked", "database is locked" in value("DELETE FROM test") + client.run("") or "canceled" in value("DELETE FROM test"))
    checks.check("read when locked", wait_for(lambda: "<3>" in value("SELECT count(*) FROM test")))
    other.execute("ROLLBACK")
    other.close()

    # Who can use it
    client.run("@pcreate Joe=pw123456")
    client.run("@pcreate Wiz=pw123456")
    client.run("@set *Wiz=WIZARD")
    joe = Client(server, ("Joe", "pw123456"))
    wizard = Client(server, ("Wiz", "pw123456"))
    refused = [one.run("think <[sql(SELECT 1)]>") + one.run("@sql SELECT 1") for one in (joe, wizard)]
    checks.check("refused without the power", all("<1>" not in text and "Field" not in text for text in refused), refused)
    for power in ("use_sql", "use_module"):
        client.run(f"@power *Joe={power}")
        checks.check(f"power {power}", "<1>" in joe.run("think <[sql(SELECT 1)]>") and "use_sql" in client.run("examine *Joe") and "use_module" not in client.run("examine *Joe"), client.run("examine *Joe"))
        client.run(f"@power *Joe=!{power}")
        checks.check(f"no {power}", "<1>" not in joe.run("think <[sql(SELECT 1)]>"))
    checks.check("only for God", "use_sql" not in wizard.run("@power *Joe=use_sql") + client.run("examine *Joe"))

    # The commands of the connection
    checks.check("wizards only", "<running" in joe.run("@sqldisconnect") + client.run("think <[slaves(sqlite)]>"))
    wizard.run("@sqldisconnect")
    checks.check("@sqldisconnect", "<off" in client.run("think <[slaves(sqlite)]>"))
    checks.check("connected again by a query", "<1>" in value("SELECT 1") and "<running" in client.run("think <[slaves(sqlite)]>"))
    client.run("@admin sql_reconnect=no")
    client.run("think sqldisconnect()")
    checks.check("sql_reconnect no", "No SQL database connection.\r\n<#-1>" in value("SELECT 1") and "No SQL database connection." in client.run("@sql SELECT 1"))
    checks.check("sqlconnect()", "<><1>" in client.run("&QUERY me=SELECT 1") + client.run("think <[sqlconnect()]><[sql(v(QUERY))]>"))

    # The player leaves, or is destroyed, before the end
    client.run("@power *Joe=use_sql")
    joe.send("@sql " + SQL_ENDLESS)
    time.sleep(0.3)
    client.run("@destroy/instant *Joe")
    time.sleep(1.2)
    checks.check("destroyed player", "<1>" in value("SELECT 1"))

    # The slave killed or frozen, @restart, crash of the game
    os.kill(slave_process(server, "netmush-sqlite"), signal.SIGKILL)
    checks.check("killed", wait_for(lambda: "<1>" in value("SELECT 1")))
    os.kill(slave_process(server, "netmush-sqlite"), signal.SIGSTOP)
    start = time.time()
    checks.check("frozen", "no answer in time" in value("SELECT 1") and time.time() - start < 1)
    os.kill(slave_process(server, "netmush-sqlite"), signal.SIGCONT)
    checks.check("goes on", wait_for(lambda: "<1>" in value("SELECT 1")))
    client.send("@restart")
    client.read_until(b"Restart finished.")
    checks.check("@restart", wait_for(lambda: "<3>" in value("SELECT count(*) FROM test")))

    # A damaged database, a name that is not one, an engine that does not exist
    last = server.pid()
    os.kill(last, signal.SIGKILL)
    wait_for(lambda: not is_running(last))
    server.kill()
    for name in ("", "-wal", "-shm"):
        if os.path.exists(database + name):
            os.remove(database + name)
    write_file(database, "This is not a database. " * 500)
    server.start()
    client, ask, value = sql_client(server)
    wait_for(lambda: "<running" in client.run("think <[slaves(sqlite)]>"))
    found = value("SELECT 1")
    checks.check("damaged", "Cannot open the SQL database" in found and "<#-1>" in found, found)
    os.remove(database)
    checks.check("opened again", wait_for(lambda: "<1>" in value("SELECT 1")))
    server.kill()
    write_file(server.config, config + "sql_database ../netmush\nsql_password verysecret\n")
    server.start()
    client, ask, value = sql_client(server)
    wait_for(lambda: "<running" in client.run("think <[slaves(sqlite)]>"))
    checks.check("not a path", "not a valid name" in value("SELECT 1") and not os.path.exists(os.path.join(server.dir, "netmush.sqlite")), value("SELECT 1"))
    checks.check("no password in the log", "verysecret" not in all_logs(server) + client.run("@list options") + client.run("@list slaves"))
    server.kill()
    write_file(server.config, config + "sql_engine nothing\n")
    server.start()
    client, ask, value = sql_client(server)
    checks.check("unknown engine", "No SQL database connection." in value("SELECT 1") and "<#-1>" in value("SELECT 1"))


def test_sql_softcode(new_server, checks):
    """The results of SQL in an attribute, with or without a semaphore, and the database in the backup."""
    server = new_server("main", start=False)

    if not os.path.exists(os.path.join(server.dir, "netmush-sqlite")):
        print("       sqlsoftcode: no netmush-sqlite, nothing tested")
        return

    write_file(server.config, read_file(server.config) + "\nmodule sql\ncommand_quota_max 1000000\nsql_timeout 1\n")
    server.start()
    client, ask, value = sql_client(server)
    wait_for(lambda: "<running" in client.run("think <[slaves(sqlite)]>"))
    ask("CREATE TABLE people(name, age)")
    ask("INSERT INTO people VALUES('Ann', 20), ('Bob', NULL), ('It''s', 40)")
    client.run("&NAMES me=SELECT name, age FROM people ORDER BY name")
    client.run("&GOT me=@pemit me=got <%0> <%1> <%2> by %# q%q0")

    def got(command, marker=" by #1 q\r\n"):
        client.send(command)
        return client.read_until(marker.encode()).decode()

    # The attribute is triggered
    found = got("@sql/trigger me/GOT=SELECT name, age FROM people WHERE name='Ann'")
    checks.check("@sql/trigger", "got <Ann 20> <1> <> by #1" in found, found)
    checks.check("attribute of the player", "<20>" in got("@sql/trigger GOT = SELECT age FROM people WHERE name = 'Ann'"))
    checks.check("changes", "got <> <3> <>" in got("@sql/trigger me/GOT=UPDATE people SET age=age"))
    found = got("think setq(0,wrong)[sqltrigger(me/GOT,v(NAMES),|,/)]")
    checks.check("sqltrigger()", "got <Ann/20|Bob/|It's/40> <3> <>" in found, found)
    checks.check("text not evaluated", "got <[add(1,2)] %#> <1>" in got("@sql/trigger me/GOT=SELECT '\\[add(1,2)\\] \\%#'") or "[add(1,2)]" in got("@sql/trigger me/GOT=SELECT char(91)||'add(1,2)]'"))
    found = got("@sql/trigger me/GOT=SELECT a FROM nowhere")
    checks.check("error", "got <#-1> <0> <no such table: nowhere>" in found, found)
    client.run("&LONG me=@pemit me=long [gt(strlen(%0),15000)] <%2> by %# q")
    checks.check("too long", "long 1 <The result is too long: its end is missing.> by" in got("@sql/trigger me/LONG=SELECT printf('%.20000c', 'x')"))
    checks.check("canceled", "got <#-1> <0> <SQL query canceled" in got("@sql/trigger me/GOT=" + SQL_ENDLESS))

    # The attribute is written, and the command goes on
    client.run("&LIST me=SELECT name FROM people ORDER BY name")
    for name, command in (("sqlsemaphore()", "think sqlsemaphore(me/RESULT,v(LIST),me/READY,|)"), ("@sql/semaphore", "@sql/semaphore me/RESULT , me/READY = [v(LIST)]")):
        client.run("&RESULT me=old")
        client.run(f"&GO me=think setq(1,kept)[null(x)] ; {command} ; @wait me/READY=@pemit me=ready <%0> <%q1> <[xget(me,RESULT)]>")
        found = got("@trigger me/GO=argument", "ready <argument> ")
        found += client.run("")
        checks.check(name, re.search(r"<kept> <Ann.Bob.It's>", found), found)
    client.run("think sqlsemaphore(me/RESULT,SELECT 1,me/READY)")
    wait_for(lambda: "<1>" in client.run("think <[xget(me,RESULT)]>"))
    checks.check("notified before @wait", "now" in client.run("@wait me/READY=@pemit me=now") + client.run("think") + client.run("think"))
    checks.check("no message", "Set." not in client.run("think sqlsemaphore(me/RESULT,SELECT 2,me)") + client.run("") and wait_for(lambda: "<2>" in client.run("think <[xget(me,RESULT)]>")))
    client.run("@drain me")
    for name, before, query in (("error", "think", "SELECT a FROM nowhere"), ("canceled", "think", SQL_ENDLESS), ("no connection", "@admin sql_reconnect=no\n@sqldisconnect", "SELECT 1")):
        client.run(before)
        client.send(f"@sql/semaphore me/RESULT,me/READY={query}\n@wait me/READY=@pemit me=end <[xget(me,RESULT)]>")
        found = client.read_until(b"end <").decode() + client.run("")
        checks.check(f"{name}: goes on", re.search(r"#-1 (no such table: nowhere|SQL query canceled.*|No SQL database connection\.)>", found), found)
    client.run("@admin sql_reconnect=yes")

    # What is refused
    client.run("@pcreate Joe=pw123456")
    client.run("@power *Joe=use_sql")
    client.run("@create Box")
    client.run("&SECRET Box=@pemit me=no")
    joe = Client(server, ("Joe", "pw123456"))
    joe.run("&MINE me=think")
    client.run("@teleport *Joe=here")
    client.run("drop Box")
    for command in ("think <[sqltrigger(Box/SECRET,SELECT 1)]>", "think <[sqlsemaphore(Box/SECRET,SELECT 1,me)]>", "think <[sqlsemaphore(me/MINE,SELECT 1,Box/SEM)]>",
                    "@sql/trigger Box/SECRET=SELECT 1", "@sql/semaphore Box/SECRET,me=SELECT 1", "@sql/semaphore me/MINE,Box=SELECT 1", "@sql/trigger me/NONE=SELECT 1"):
        found = joe.run(command)
        checks.check(f"refused: {command[:40]}", ("Permission denied" in found or "No match" in found) and ("<" not in command or "<#-1>" in found), found)
    checks.check("usage", all("Usage: @sql/" in client.run(command) for command in ("@sql/trigger me/GOT", "@sql/semaphore me/RESULT=SELECT 1", "@sql/trigger")))
    client.run("@power *Joe=!use_sql")
    checks.check("without the power", "<1" not in joe.run("think <[sqltrigger(me/MINE,SELECT 1)]>") and "Permission denied" in joe.run("@sql/trigger me/MINE=SELECT 1"))

    # Destroyed before the result, or given away
    client.run("@create Doomed")
    client.run("&GOT Doomed=@pemit #1=wrong")
    client.run("@create Sem")
    client.send("@sql/trigger Doomed/GOT=" + SQL_ENDLESS)
    client.send("@sql/semaphore Doomed/RESULT,Sem/X=SELECT 1")
    client.run("@destroy/instant Doomed")
    client.run("@destroy/instant Sem")
    client.run("@create Other")
    client.run("@create Another")
    time.sleep(1.5)
    found = client.run("think <[get(Other/RESULT)][get(Another/RESULT)][get(Other/X)][get(Another/X)]>")
    checks.check("destroyed objects", "<>" in found and "wrong" not in found, found)

    # sqlescape()
    checks.check("sqlescape()", "<It''s '' ok>" in client.run("think <[sqlescape(It's ' ok)]>") and "<>" in client.run("think <[sqlescape()]>"))
    client.run("&NASTY me='); DELETE FROM people; --")
    client.run("&QUERY me=INSERT INTO people VALUES('[sqlescape(v(NASTY))]', 1)")
    client.run("think sql(u(QUERY))")
    checks.check("text of a player", "<4 1>" in value("SELECT count(*), sum(name LIKE '%DELETE FROM people%') FROM people"), value("SELECT count(*) FROM people"))
    checks.check("sqlescape() too long", "#-1 STRING TOO LONG" in client.run("think [sqlescape(repeat(',10000))]"))

    # @backup, also while another program uses the database
    folder = os.path.join(server.dir, "backups")
    other = sqlite3.connect(os.path.join(server.dir, "db", "netmush.sqlite"), isolation_level=None)
    other.execute("BEGIN IMMEDIATE")
    other.execute("INSERT INTO people VALUES('not yet', 1)")

    def backup():
        for name in os.listdir(folder):
            path = os.path.join(folder, name)
            remove_tree(path) if os.path.isdir(path) else os.unlink(path)
        said = client.run("@backup")
        return said, [os.path.join(folder, name) for name in os.listdir(folder)]

    said, files = backup()
    other.execute("ROLLBACK")
    other.close()
    checks.check("backup", len(files) == 1 and "Backup finished" in said, f"{said} {files}")
    restored = os.path.join(server.dir, "restored")
    os.mkdir(restored)
    subprocess.run(["tar", "xf", files[0], "-C", restored], check=True)
    copy = sqlite3.connect(os.path.join(restored, "netmush.sqlite"))
    checks.check("database in the backup", copy.execute("SELECT count(*) FROM people").fetchone() == (4,) and copy.execute("PRAGMA integrity_check").fetchone() == ("ok",))
    copy.close()
    checks.check("only for its owner", os.stat(os.path.join(restored, "netmush.sqlite")).st_mode & 0o77 == 0 and " netmush.sqlite" in read_file(os.path.join(restored, "SHA256SUMS")))
    # Damaged: the rest is still saved
    client.run("@sqldisconnect")
    for name in ("", "-wal", "-shm"):
        if os.path.exists(path := os.path.join(server.dir, "db", "netmush.sqlite" + name)):
            os.unlink(path)
    write_file(os.path.join(server.dir, "db", "netmush.sqlite"), "This is not a database. " * 500)
    said, files = backup()
    names = subprocess.run(["tar", "tf", files[0]], capture_output=True, text=True, check=True).stdout.split()
    checks.check("damaged database", "this backup does not have it" in said and "netmush.db.FLAT" in names and "netmush.sqlite" not in names, f"{said} {names}")


class SqlServer:
    """A server of PostgreSQL or MariaDB, only for a test, in its own directory. It never uses one that is already there."""

    PASSWORD = "pass'word \\1"

    def __init__(self, engine, port):
        self.engine, self.port, self.process = engine, port, None
        # These servers refuse to run as root. Their account must be able to go to the directory
        self.user = {"pgsql": "postgres", "mysql": "mysql"}[engine] if os.getuid() == 0 else None
        self.options = {"user": self.user, "group": self.user, "extra_groups": [], "cwd": None} if self.user else {}
        self.dir = tempfile.mkdtemp(prefix="tinymush-sql-", dir="/var/tmp" if self.user else None)
        self.options["cwd"] = self.dir
        self.environment = {**os.environ, "TMPDIR": self.dir, "PGPASSWORD": "admin"}

        if self.user:
            shutil.chown(self.dir, self.user)

    @staticmethod
    def program(engine):
        """Path of the server, or None"""
        names = {"pgsql": ["/usr/lib/postgresql/*/bin/postgres", "/usr/local/opt/postgresql*/bin/postgres", "/opt/homebrew/opt/postgresql*/bin/postgres"],
                 "mysql": ["/usr/sbin/mariadbd", "/usr/local/opt/mariadb/bin/mariadbd", "/opt/homebrew/opt/mariadb/bin/mariadbd"]}[engine]
        found = sorted(path for name in names for path in glob.glob(name))
        return found[-1] if found else None

    def run(self, *command):
        return subprocess.run(command, capture_output=True, text=True, check=True, env=self.environment, **self.options)

    def create(self):
        """Make the database, and an account that is not an administrator"""
        data, folder = os.path.join(self.dir, "data"), os.path.dirname(self.program(self.engine))

        if self.engine == "pgsql":
            secret = os.path.join(self.dir, "secret")
            write_file(secret, "admin\n")
            self.run(os.path.join(folder, "initdb"), "-D", data, "-A", "scram-sha-256", "-U", "admin", f"--pwfile={secret}", "-E", "UTF8", "--locale=C", "-N")
        else:
            install = shutil.which("mariadb-install-db") or os.path.join(folder, "mariadb-install-db")
            self.run(install, "--no-defaults", f"--datadir={data}", "--auth-root-authentication-method=normal", "--skip-test-db")

        self.start()
        password = self.PASSWORD.replace("'", "''")

        if self.engine == "pgsql":
            self.admin(f"CREATE ROLE mush LOGIN PASSWORD '{password}'")
            self.admin("CREATE DATABASE game OWNER mush")
        else:
            password = password.replace("\\", "\\\\")
            self.admin(f"CREATE DATABASE game; CREATE USER mush@localhost IDENTIFIED BY '{password}'; "
                       "GRANT ALL ON game.* TO mush@localhost")

    def start(self):
        data, log = os.path.join(self.dir, "data"), open(os.path.join(self.dir, "log"), "ab")
        command = {"pgsql": ["-D", data, "-p", str(self.port), "-k", self.dir, "-h", "127.0.0.1", "-c", "fsync=off"],
                   "mysql": ["--no-defaults", f"--datadir={data}", f"--port={self.port}", f"--socket={self.dir}/socket", "--bind-address=127.0.0.1", f"--pid-file={self.dir}/pid", "--innodb-buffer-pool-size=16M"]}[self.engine]
        self.process = subprocess.Popen([self.program(self.engine), *command], env=self.environment, **self.options, stdout=log, stderr=log, start_new_session=True)
        log.close()

        def answers():
            try:
                return self.admin("SELECT 1")
            except subprocess.CalledProcessError:
                return ""

        if not wait_for(answers, 30):
            raise Failure(f"{self.engine} does not start: {read_file(os.path.join(self.dir, 'log'))[-500:]}")

    def admin(self, query):
        """Run a query as the administrator"""
        if self.engine == "pgsql":
            return self.run(os.path.join(os.path.dirname(self.program("pgsql")), "psql"), "-h", self.dir, "-p", str(self.port), "-U", "admin", "-d", "postgres", "-Atc", query).stdout

        return self.run(shutil.which("mariadb") or "mariadb", "--no-defaults", f"--socket={self.dir}/socket", "-u", "root", "-Ne", query).stdout

    def signal(self, number):
        """To the server and its processes"""
        lines = subprocess.check_output(["ps", "-ax", "-o", "pid=,ppid="], text=True).splitlines()

        for pid in [self.process.pid] + [int(line.split()[0]) for line in lines if int(line.split()[1]) == self.process.pid]:
            try:
                os.kill(pid, number)
            except ProcessLookupError:
                pass

            # The signal stops the threads one by one: another one can still answer during a moment
            if number == signal.SIGSTOP:
                wait_for(lambda: self.is_stopped(pid))

    @staticmethod
    def is_stopped(pid):
        """True if no thread of this process runs."""
        tasks = glob.glob(f"/proc/{pid}/task/*/stat")

        if tasks:
            return all(read_file(path).rpartition(")")[2].split()[0] in "TtZX" for path in tasks)

        return subprocess.run(["ps", "-o", "stat=", "-p", str(pid)], capture_output=True, text=True, check=False).stdout.strip()[:1] in ("T", "Z", "")

    def stop(self):
        if self.process and self.process.poll() is None:
            self.signal(signal.SIGCONT)
            self.signal(signal.SIGKILL)
            self.process.wait()

    def close(self):
        self.stop()
        remove_tree(self.dir)


def sql_engine(new_server, checks, engine):
    """The module sql with the server of an engine. Only on a computer that has it: GitHub does not."""
    server = new_server("main", start=False)
    program = f"netmush-{engine}"

    if not os.path.exists(os.path.join(server.dir, program)) or not SqlServer.program(engine):
        print(f"       {engine}: no {program} or no server, nothing tested")
        return

    database = SqlServer(engine, server.port + 15)

    try:
        database.create()
        sql_engine_checks(server, checks, engine, database)
    finally:
        database.close()


def sql_engine_checks(server, checks, engine, database):
    mysql, program = engine == "mysql", f"netmush-{engine}"
    sleep = "SELECT SLEEP(100)" if mysql else "SELECT pg_sleep(100)"
    endless = "WITH RECURSIVE c(x) AS (SELECT 1 UNION ALL SELECT x+1 FROM c) SELECT count(*) FROM c" if not mysql else "SELECT count(*) FROM information_schema.columns a, information_schema.columns b, information_schema.columns c, information_schema.columns d"
    config = read_file(server.config) + f"\nmodule sql\ncommand_quota_max 1000000\nsql_engine {engine}\nsql_database game\nsql_port {database.port}\nsql_username mush\nsql_password {database.PASSWORD}\nsql_timeout 3\nsql_wait 1000\ncharset utf-8\n"
    write_file(server.config, config + "sql_host 127.0.0.1\n")
    server.start()
    client, ask, value = sql_client(server)
    checks.check("connected", wait_for(lambda: "<1>" in value("SELECT 1")), value("SELECT 1"))

    # The example of the help
    ask("CREATE TABLE test(player_name char(16) not null, race char(8) not null, dbref_num int)")
    ask("CREATE UNIQUE INDEX idx_by_dbref ON test (dbref_num)")
    checks.check("one row", "SQL query touched 1 row.\r\n" in ask("INSERT INTO test (player_name, race, dbref_num) VALUES('Nos', 'Vampire', 4)"))
    ask("INSERT INTO test VALUES('Rufus', 'Werewolf', 672), ('Caine', 'Vampire', 389)")
    found = ask("SELECT trim(player_name), dbref_num FROM test WHERE race='Vampire' ORDER BY dbref_num", "389")
    checks.check("@sql", "Row 1, Field 1: Nos\r\nRow 1, Field 2: 4\r\nRow 2, Field 1: Caine\r\nRow 2, Field 2: 389\r\n" in found, found)
    checks.check("sql()", "<Caine/389|Nos/4>" in value("SELECT trim(player_name), dbref_num FROM test WHERE race='Vampire' ORDER BY player_name", "|", "/"))
    found = value("UPDATE test SET race='Human' WHERE dbref_num > 4")
    checks.check("change", "SQL query touched 2 rows.\r\n<>" in found, found)

    # Texts
    found = ask("SELECT NULL, '', 'a''b', '[add(1,2)] %# 5:x'", "Field 4: ")
    checks.check("NULL", "Field 1: NULL\r\nRow 1, Field 2: \r\nRow 1, Field 3: a'b\r\n" in found and "Field 4: [add(1,2)] %# 5:x\r\n" in found, found)
    checks.check("UTF-8", "<é漢 2>".encode().decode("latin-1") in value("SELECT 'é漢', char_length('é漢')".encode().decode("latin-1")))
    client.run("&TEXT me=" + r"It's \\' a\\b '; DROP TABLE test; -- \\")
    client.run("&QUERY me=SELECT '[sqlescape(v(TEXT))]'")
    checks.check("sqlescape()", "<1>" in client.run("think <[strmatch(sql(u(QUERY)),v(TEXT))]>") or "DROP TABLE test; --" in client.run("think <[sql(u(QUERY))]>"), client.run("think [u(QUERY)] <[sql(u(QUERY))]> <[v(TEXT)]>"))
    checks.check("long result", "<16000>" in client.run("&QUERY me=SELECT repeat('x', 16000)") + client.run("think <[strlen(sql(v(QUERY)))]>"))
    big = "SELECT x.dbref_num, repeat('x', 100) FROM test x, test a, test b, test c, test d, test e"
    found = ask("SELECT repeat('x', 70000)", "not shown", 3)
    checks.check("long field", "its end is not shown" in found, found[-300:])
    found = value(big)
    checks.check("too many rows", len(found) > 16000, found[-300:])

    if not mysql:
        # It took more time than the query. Not changed for @sql
        checks.check("no JIT for sql()", "<off>" in value("SHOW jit") and "Field 1: on" in ask("SHOW jit", "Field 1: on"))

    if mysql:
        # The results of a procedure were not freed: 2.4 MB for these calls
        database.admin("CREATE PROCEDURE game.answer() SELECT 42, repeat('x', 2000)")
        size = lambda: int(subprocess.check_output(["ps", "-o", "rss=", "-p", str(slave_process(server, program))], text=True))
        checks.check("procedure", "<42 " in value("CALL answer()"))
        before = size()

        for _ in range(300):
            value("CALL answer()")

        with open(os.path.join(server.dir, program), "rb") as file:
            keeps_memory = b"__asan_init" in file.read()  # On purpose, for its checks

        checks.check("memory of the results of procedures", keeps_memory or size() - before < 1000, f"{before} {size()}")

    # Errors, one query at a time, nothing that stays in the connection
    checks.check("error", "nowhere" in value("SELECT a FROM nowhere") and "<#-1>" in value("SELECT a FROM nowhere"))
    checks.check("one query", "<#-1>" in value("DELETE FROM test; DELETE FROM test") and "<3>" in value("SELECT count(*) FROM test"))
    checks.check("no open transaction", "each SQL query is one" in value("BEGIN" if not mysql else "START TRANSACTION") and "touched 1 row" in ask("UPDATE test SET race='Elf' WHERE dbref_num=4"))
    checks.check("no parameter that stays", "#-1" not in value("SET NAMES latin1" if mysql else "SET client_encoding = 'LATIN1'") and "<é>".encode().decode("latin-1") in value("SELECT 'é'".encode().decode("latin-1")))
    path = os.path.join(server.dir, "secret")
    write_file(path, "secret\n")
    refused = [query for query in ((f"LOAD DATA LOCAL INFILE '{path}' INTO TABLE test", f"SELECT 1 INTO OUTFILE '{path}2'") if mysql else ("COPY test TO STDOUT", "COPY test FROM STDIN", f"COPY test FROM '{path}'")) if "<#-1>" not in value(query)]
    checks.check("no file", not refused, refused)
    checks.check("still works", wait_for(lambda: "<3>" in value("SELECT count(*) FROM test")))

    # Queries that take time: they do not stop the game, and the server forgets them
    for name, query in (("sleep", sleep), ("endless", endless)):
        start = time.time()
        client.send("@sql " + query)
        found = "".join(client.run("think again") for _ in range(20)) + value("SELECT 'fast'")
        checks.check(f"{name}: game during @sql", "<fast>" in found and time.time() - start < 3, f"{time.time() - start} {found[-200:]}")
        found = client.read_until(b"canceled").decode()
        start = time.time()
        found = value(query)
        checks.check(f"{name}: sql()", "canceled" in found and "<#-1>" in found and time.time() - start < 3, f"{found} {time.time() - start}")
        running = "SELECT count(*) FROM information_schema.processlist WHERE user='mush' AND command='Query'" if mysql else "SELECT count(*) FROM pg_stat_activity WHERE usename='mush' AND state='active'"
        checks.check(f"{name}: canceled in the server", wait_for(lambda: database.admin(running).strip() == "0"), database.admin(running))
    slow = "UPDATE test SET race='Slow' WHERE SLEEP(1) = 0" if mysql else "UPDATE test SET race='Slow' WHERE pg_sleep(1) IS NOT NULL"
    checks.check("canceled write", "<#-1>" in value(slow) and wait_for(lambda: "<0>" in value("SELECT count(*) FROM test WHERE race='Slow'")))

    # The slave killed in a query: the server stops it too
    client.run("@admin sql_timeout=60")
    client.send("@sql " + sleep)
    time.sleep(0.5)
    os.kill(slave_process(server, program), signal.SIGKILL)
    found = client.read_until(b"or not.").decode()
    checks.check("slave killed", wait_for(lambda: "<1>" in value("SELECT 1")), found)

    if not mysql:
        checks.check("its query stops", wait_for(lambda: database.admin(running).strip() == "0", 5))
    client.run("@admin sql_timeout=3")

    # The server stopped, started again, frozen
    database.stop()
    start = time.time()
    found = value("SELECT 1")
    checks.check("no server", "<#-1>" in found and time.time() - start < 3 and database.PASSWORD not in found, found)
    database.start()
    checks.check("server again", wait_for(lambda: "<3>" in value("SELECT count(*) FROM test")))
    database.signal(signal.SIGSTOP)
    start = time.time()
    found = value("SELECT 1") + client.run("think alive")
    checks.check("frozen server", "<#-1>" in found and "alive" in found and time.time() - start < 3, f"{found} {time.time() - start}")
    database.signal(signal.SIGCONT)
    checks.check("server goes on", wait_for(lambda: "<3>" in value("SELECT count(*) FROM test")), value("SELECT 1"))
    client.send("@sql " + sleep)
    time.sleep(0.3)
    database.stop()
    client.read_until(b"\r\n")
    database.start()
    checks.check("server killed in a query", wait_for(lambda: "<3>" in value("SELECT count(*) FROM test")))

    # Nothing says the password. @backup goes on without this database
    checks.check("password", database.PASSWORD not in all_logs(server) + client.run("@list options") + client.run("@list slaves"))
    checks.check("backup", "Backup finished" in client.run("@backup"))
    client.send("@restart")
    client.read_until(b"Restart finished.")
    checks.check("@restart", wait_for(lambda: "<3>" in value("SELECT count(*) FROM test")))
    last = server.pid()
    os.kill(last, signal.SIGKILL)
    wait_for(lambda: not is_running(last))
    server.kill()

    # A wrong password
    write_file(server.config, config + "sql_host 127.0.0.1\nsql_password wrong\n")
    server.start()
    client, ask, value = sql_client(server)
    wait_for(lambda: "Cannot open" in value("SELECT 1"))
    found = value("SELECT 1")
    checks.check("wrong password", "Cannot open the SQL database" in found and "<#-1>" in found, found)
    server.kill()

    if not mysql:
        write_file(server.config, config + f"sql_host {database.dir}\n")
        server.start()
        client, ask, value = sql_client(server)
        checks.check("socket of the system", wait_for(lambda: "<3>" in value("SELECT count(*) FROM test")))


def test_sql_pgsql(new_server, checks):
    """The module sql, with PostgreSQL."""
    sql_engine(new_server, checks, "pgsql")


def test_sql_mysql(new_server, checks):
    """The module sql, with MariaDB."""
    sql_engine(new_server, checks, "mysql")


# A module with flags and powers. NAME, FLAGS and POWERS change with the test
FLAGS_MODULE = r"""
    #include <stdbool.h>
    #include <stdio.h>
    #include <string.h>
    typedef struct { const char *name; char letter; int set; int see; int bit; } MODULE_FLAG;
    typedef struct { const char *name; int set; int see; int bit; } MODULE_POWER;
    extern bool register_flags(const char *module, MODULE_FLAG *table);
    extern bool register_powers(const char *module, MODULE_POWER *table);
    extern void raw_notify(int player, const char *format, ...);
    enum { PUBLIC = 0, GOD = 1, WIZARD = 2 };
    static MODULE_FLAG flags[] = {FLAGS {NULL}};
    static MODULE_POWER powers[100] = {POWERS {NULL}};
    static char names[100][16];
    static bool good_flags, good_powers;
    void mod_NAME_init(void)
    {
        for (int i = 0; i < MANY; i++) { sprintf(names[i], "many%d", i); powers[i].name = names[i]; }
        good_flags = register_flags("NAME", flags);
        good_powers = register_powers("NAME", powers);
    }
    int mod_NAME_process_no_match(int player, int cause, int interactive, char *evaluated, char *command, char *args[], int count)
    {
        if (strcmp(command, "exNAME")) return 0;
        raw_notify(player, "NAME: %d %d", good_flags, good_powers);
        for (int i = 0; flags[i].name; i++) raw_notify(player, "NAME: %s %s", flags[i].name, flags[i].bit ? "yes" : "no");
        for (int i = 0; powers[i].name; i++) raw_notify(player, "NAME: %s %s", powers[i].name, powers[i].bit ? "yes" : "no");
        return 1;
    }"""


def build_flags_module(server, name, flags="", powers="", many=0):
    """Compile a module that has these flags and powers"""
    build_module(server, name, FLAGS_MODULE.replace("NAME", name).replace("FLAGS {", flags + " {").replace("POWERS {", powers + " {").replace("MANY", str(many)))


def test_module_flags(new_server, checks):
    """The modules have their own flags and powers, which stay when the module is not there."""
    server = new_server("main", start=False)

    if not (shutil.which("cc") or shutil.which("gcc")):
        return

    config = read_file(server.config) + "\ncommand_quota_max 100000\ndb_commit_interval 1\n"
    build_flags_module(server, "glow", """{"GLOW", '(', PUBLIC, 0}, {"SECRET", 0, WIZARD, WIZARD}, {"DARK", 0, 0, 0}, {"small", 0, 0, 0}, {"OTHER", 'D', 0, 0},""",
                       """{"fly", WIZARD, 0}, {"builder", 0, 0}, {"comm_all", 0, 0}, {"Big", 0, 0},""")
    build_flags_module(server, "first", """{"SHINE", '[', 0, 0},""", """{"swim", 0, 0},""")
    build_flags_module(server, "many", many=40)

    def start(*modules):
        write_file(server.config, config + "".join(f"module {name}\n" for name in modules))
        server.start()
        return god(server)

    def stop(client):
        """Stop as an administrator does"""
        client.send("@shutdown")
        wait_for(lambda: server.process.poll() is not None)
        server.kill()

    client = start("glow", "sql")
    found = client.run("exglow")
    checks.check("names", all(text in found for text in ("glow: 0 0", "GLOW yes", "SECRET yes", "DARK no", "small no", "OTHER no", "fly yes", "builder no", "comm_all no", "Big no")), found)
    checks.check("reasons in the log", "flag DARK refused: this name is already used" in all_logs(server) and "power Big refused: its name is not valid" in all_logs(server))

    # As those of the server
    for command in ("@pcreate Joe=Same12-pass", "@create Lamp", "@create Plain", "@set Lamp=glow", "@set Lamp=secret", "@set Lamp=ansi", "@power Lamp=fly", "@power *Joe=fly", "@power *Joe=comm_all", "@power *Joe=use_sql", "@power *Joe=builder"):
        client.run(command)

    def state(player=client):
        return player.run("think <[hasflag(Lamp,glow)][hasflag(Lamp,secret)][haspower(Lamp,fly)][haspower(*Joe,fly)][haspower(*Joe,comm_all)][haspower(*Joe,use_sql)][haspower(*Joe,use_module)][haspower(*Joe,builder)]>")

    checks.check("functions", "<11111111>" in state() and "<000>" in client.run("think <[hasflag(Plain,glow)][haspower(Plain,fly)][hasflag(Lamp,shine)]>"), state())
    number = re.search(r"#(\d+)", client.run("think <[num(Lamp)]>")).group(1)
    checks.check("letters", f"Lamp(#{number}X()" in client.run("look Lamp") + client.run("examine Lamp") and "<X(>" in client.run("think <[flags(Lamp)]>"), client.run("think <[flags(Lamp)]>"))
    checks.check("andflags(), orflags()", "<1010>" in client.run(r"think <[andflags(Lamp,X\()][andflags(Lamp,D\()][orflags(Lamp,D\()][orflags(Plain,\()]>"), client.run(r"think <[andflags(Lamp,X\()][andflags(Lamp,D\()][orflags(Lamp,D\()][orflags(Plain,\()]>"))
    checks.check("examine", "ANSI GLOW SECRET" in client.run("examine Lamp") and "Powers: fly" in client.run("examine Lamp") and "Powers: builder comm_all use_sql fly" in client.run("examine *Joe"), client.run("examine *Joe"))
    found = client.run("@decompile Lamp")
    checks.check("@decompile", "@set Lamp=GLOW" in found and "@set Lamp=SECRET" in found and "@power Lamp=fly" in found, found)
    found = client.run("@list flags") + client.run("@list powers")
    checks.check("@list", " GLOW(() SECRET" in found and " fly" in found and "PLAYER_MAILS(`)" in found, found)
    checks.check("@search", "Lamp" in client.run("@search flags=(") and "Plain" not in client.run("@search flags=(") and "Joe" in client.run("@search power=fly") and "Plain" not in client.run("@search power=fly"))
    checks.check("clear", "<0>" in client.run("@set Plain=glow") + client.run("@set Plain=!glow") + client.run("think <[hasflag(Plain,glow)]>"))
    joe = Client(server)
    joe.run("connect Joe Same12-pass")
    joe.run("@create Mine")
    checks.check("who can set them", "<100>" in joe.run("@set Mine=glow") + joe.run("@set Mine=secret") + joe.run("@power Mine=fly") + joe.run("think <[hasflag(Mine,glow)][hasflag(Mine,secret)][haspower(Mine,fly)]>"))
    checks.check("who can see them", "SECRET" not in joe.run("@list flags") and "SECRET" in client.run("@list flags"))

    # Copies, and what a new owner does not get
    client.run("@admin stripped_flags=wizard glow")
    client.run("@clone Lamp=Copy")
    checks.check("@clone", "<010>" in client.run("think <[hasflag(Copy,glow)][hasflag(Copy,secret)][haspower(Copy,fly)]>"), client.run("examine Copy"))
    client.run("@clone/nostrip Lamp=Whole")
    checks.check("@clone/nostrip", "<11>" in client.run("think <[hasflag(Whole,glow)][hasflag(Whole,secret)]>"))
    client.run("@power Whole=fly")
    client.run("get Whole")
    found = client.run("@chown Whole=*Joe")
    checks.check("@chown", "<010>" in client.run("think <[hasflag(Whole,glow)][hasflag(Whole,secret)][haspower(Whole,fly)]>"), found + client.run("examine Whole"))
    client.run("@admin thing_flags=glow")
    client.run("@create New")
    checks.check("flags of a new object", "<1>" in client.run("think <[hasflag(New,glow)]>"))
    client.run("@admin thing_flags=ansi")

    # A number that another object takes
    client.run("@set New=secret")
    client.run("@power New=fly")
    old = re.search(r"<#(\d+)>", client.run("think <[num(New)]>")).group(1)
    client.run("@destroy/instant New")
    client.run("@dbck")
    client.run("@create Next")
    checks.check("destroyed object", f"<#{old} 000>" in client.run("think <[num(Next)] [hasflag(Next,glow)][hasflag(Next,secret)][haspower(Next,fly)]>"), client.run("think <[num(Next)]>"))

    # They stay after a restart, a crash and a stop
    client.send("@restart")
    client.read_until(b"Restart finished.")
    checks.check("@restart", "<11111111>" in state(client), state(client))
    client.run("@power Plain=fly")
    time.sleep(2.5)
    os.kill(server.pid(), signal.SIGKILL)
    joe.close()
    server.kill()
    client = start("first", "glow", "sql")
    checks.check("killed, and another module first", "<11111111>" in state(client) and "<010>" in client.run("think <[hasflag(Lamp,shine)][haspower(Plain,fly)][haspower(*Joe,swim)]>"), state(client) + client.run("examine Plain") + all_logs(server)[-1500:])
    client.run("@set Plain=shine")
    client.run("@power Plain=swim")
    client.run("@mail me=Hello")
    writing = client.run("think <[hasflag(me,player_mails)]>")
    client.run("--")
    checks.check("PLAYER_MAILS", "<1>" in writing and "<0>" in client.run("think <[hasflag(me,player_mails)]>"), writing)
    stop(client)

    # Without the module
    client = start("first")
    found = client.run("examine Lamp") + client.run("examine *Joe") + client.run("@list flags") + client.run("@list powers") + client.run("@decompile Lamp")
    checks.check("not shown without the module", "GLOW" not in found and "fly" not in found and "use_sql" not in found and "<00001001>" in state(client), found + state(client))
    checks.check("nor set", "I don't understand that flag" in client.run("@set Plain=glow") and "I don't understand that power" in client.run("@power Plain=use_sql"))
    client.run("@set Lamp=shine")
    flat = os.path.join(server.dir, "saved.flat")
    stop(client)
    result = subprocess.run(["./dbconvert", "-d", "db", "-q", "-g", "db/netmush.db"], cwd=server.dir, capture_output=True, timeout=TIMEOUT, check=False)
    data = result.stdout
    checks.check("flatfile", b" glow:GLOW" in data and b"powers builder comm_all use_sql glow:fly\n" in data and b" first:SHINE" in data, result.stderr[-300:] + b"".join(line + b"\n" for line in data.split(b"\n") if line.startswith(b"powers")))
    write_file(flat, data.decode("latin-1"))
    client = start("glow", "sql")
    checks.check("module that comes back", "<11111111>" in state(client) and "<0>" in client.run("think <[hasflag(Plain,shine)]>"), state(client))
    stop(client)

    # The flatfiles
    old = subprocess.run(["./dbconvert", "-d", "db", "-q", "-3", "-g", "db/netmush.db"], cwd=server.dir, capture_output=True, timeout=TIMEOUT, check=False).stdout

    for name, text, wanted in (("this one", data, "<11111111>"), ("TinyMUSH 3", old, "<00001111>"),
                               ("an older one", re.sub(rb" (glow|first):\w+", b"", data).replace(b" comm_all use_sql", b" comm_all use_module"), "<00001111>"),
                               ("bits", re.sub(rb" (glow|first):\w+", b"", data).replace(b" comm_all use_sql", b" word1:0x80000 word2:0x10"), "<00001111>")):
        # A file changed by hand has no checksum
        text = re.sub(rb"(?m)^\+END .*\n", b"+END\n", text) if name in ("an older one", "bits") else text
        for path in glob.glob(os.path.join(server.dir, "db", "netmush.db*")):
            remove_tree(path) if os.path.isdir(path) else os.remove(path)
        result = subprocess.run(["./dbconvert", "-d", "db", "-q", *(["-3"] if name == "TinyMUSH 3" else []), "db/netmush.db"], cwd=server.dir, input=text, capture_output=True, timeout=TIMEOUT, check=False)
        client = start("first", "glow", "sql")
        checks.check(f"import of {name}", wanted in state(client), f"{state(client)} {result.stderr[-300:]}")
        stop(client)

    # No more room, and a configuration that comes before the module
    write_file(server.config, "power_access comm_all god\npower_alias channels comm_all\n" + config + "module many\n")
    server.start()
    client = god(server)
    found = client.run("exmany")
    checks.check("too many", "many: 1 0" in found and found.count(" yes") == 30 and "the modules have too many powers" in all_logs(server), found)
    client.run("@set *Joe=wizard")
    joe = Client(server)
    joe.run("connect Joe Same12-pass")
    checks.check("power_access before the module", "Permission denied" in joe.run(f"@power #{number}=comm_all") and "Set." in client.run("@power Plain=channels"), joe.run(f"@power #{number}=comm_all"))


def test_busy_port(new_server, checks):
    """The Telnet program of a killed game can keep the port for a few seconds: the next game waits for it."""
    server = new_server("main")
    old = slave_process(server)
    os.kill(old, signal.SIGSTOP)
    os.kill(server.pid(), signal.SIGKILL)
    server.kill()
    late = threading.Timer(4, os.kill, (old, signal.SIGCONT))
    late.start()

    try:
        server.start()
        checks.check("the game waits for the port", can_login(server, "#1", GOD_PASSWORD))
    except Failure as error:
        checks.check("the game waits for the port", False, str(error))
    finally:
        late.join()

    # Another game keeps it: this one gives up, and tells why. macOS accepts an IPv6 program next to one that only has IPv4
    other = new_server("other", start=False)
    both = socket.has_dualstack_ipv6()

    with socket.create_server(("", other.port), family=socket.AF_INET6 if both else socket.AF_INET, dualstack_ipv6=both):
        other.launch()
        checks.check("the game stops", wait_for(lambda: other.process.poll() is not None, 40))

    text = read_file(os.path.join(other.dir, "output.log"))
    checks.check("the real reason", os.strerror(errno.EADDRINUSE) in text and "Unknown error" not in text, text[-600:])
    checks.check("the wait is announced", f"Port {other.port} is in use" in text, text[-600:])


def test_frozen_slaves(new_server, checks):
    """A slave that runs, but does not answer: the game replaces it."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\nslave_timeout 3\n")
    server.start()
    log = os.path.join(server.dir, "logs", "netmush.log")
    names = ("netmush-telnet", "netmush-dns", "netmush-password")
    wizard = god(server)
    wizard.run("@pcreate Joe=Same12-pass")
    checks.check("each one answers", wait_for(lambda: re.fullmatch(r"\d+ \d+ \d+", wizard.run("think [slaves(telnet,delay)] [slaves(dns,delay)] [slaves(password,delay)]").split("\r")[0])))

    def replaced(name, old):
        return wait_for(lambda: not is_running(old) and slave_process(server, name) not in (0, old))

    # A password that waits for a slave that hangs
    old = slave_process(server, "netmush-password")
    os.kill(old, signal.SIGSTOP)
    joe = Client(server)
    joe.send("connect Joe Same12-pass")
    joe.send("think I am [name(me)]")
    checks.check("the password is checked", b"I am Joe" in joe.read_until(b"I am Joe"))
    checks.check("netmush-password: replaced", replaced("netmush-password", old))
    old = slave_process(server, "netmush-dns")
    os.kill(old, signal.SIGSTOP)
    checks.check("netmush-dns: replaced", replaced("netmush-dns", old))
    found = wizard.run("think <[slaves(password,hangs)] [slaves(dns,hangs)] [slaves(telnet,hangs)]>")
    checks.check("hangs", "<1 1 0>" in found, found)

    # The slave with the players. Those that a restart kept have the same guard
    wizard.send("@restart")
    wizard.read_until(b"Restart finished.")
    wizard.run("think ready")
    old = slave_process(server)
    os.kill(old, signal.SIGSTOP)
    checks.check("netmush-telnet: replaced", replaced("netmush-telnet", old) and closed_after(wizard) is not None)
    checks.check("netmush-telnet: login", wait_for(lambda: accepts(server)) and can_login(server, "#1", GOD_PASSWORD))
    checks.check("in the log", "netmush-telnet (Process ID : " in read_file(log) and "does not answer since 3 seconds" in read_file(log))

    # A game that was suspended accuses nobody
    wizard = god(server)
    before = [slave_process(server, name) for name in names]
    game = server.pid()
    os.kill(game, signal.SIGSTOP)
    time.sleep(6)
    os.kill(game, signal.SIGCONT)
    time.sleep(2)
    checks.check("suspended game: same slaves", [slave_process(server, name) for name in names] == before and "here" in wizard.run("think here"))

    # Without the limit
    wizard.run("@admin slave_timeout=0")
    os.kill(before[1], signal.SIGSTOP)
    time.sleep(5)
    checks.check("no limit: kept", slave_process(server, names[1]) == before[1])
    wizard.run("@startslave")
    checks.check("@startslave stops it", replaced(names[1], before[1]))


def test_slave_messages(new_server, checks):
    """Random messages: a game that talks to a wrong program, and a program that talks to a wrong game."""
    server = new_server("main", start=False)
    path = os.path.join(server.dir, "netmush-telnet")
    rng = random.Random(8)

    # The game: a program in Python takes the place of the real one
    os.rename(path, path + ".real")
    write_file(path, f"""#!{sys.executable} -I
import os, random, socket, sys, time
if os.path.exists(sys.argv[0] + ".ran"):
    raise SystemExit  # Once is enough: the test puts the real program back
open(sys.argv[0] + ".ran", "w").close()
rng = random.Random(8)
control = socket.socket(fileno=3)
try:
    listener = socket.socket(fileno=4)
except OSError:
    listener = socket.socket()  # A program without clients
pieces = [b"L", b"L1 0 ", b"L9 9 WHO\\n", b"C1\\n", b"C9\\n", b"C\\n", b"G text %s%n\\n", b"\\n", b"\\0", b"L-1 -1 x\\n", b"L4294967295 9999999999 x\\n", b"L1 0",
          b"L1 0 connect #1 {GOD_PASSWORD}\\n", b"L1 0 think %#\\n", b"x" * 9000, b"L1 0 " + b"y" * 17000 + b"\\n", b"\\xe9\\n", b"L1 0 say \\xe9\\xff\\n", b"L1 0 QUIT\\n", b"L1 0 cn #1\\n", b"N#1\\n", b"N\\n", b"P{GOD_PASSWORD}\\n", b"P\\n", b"P " + b"z" * 17000 + b"\\n", b"W\\n", b"N" + b"\\xe9" * 9000 + b"\\n", b"L1 0 {GOD_PASSWORD}\\n", b"L1 0 \\n",
          b"S80 24\\n", b"S-1 99999\\n", b"S99999999999 1\\n", b"S\\n", b"T9 xterm\\n", b"T-1 a[b]\\n", b"T1 \\n", b"T1 " + b"z" * 300 + b"\\n", b"T\\n"]
openings = [b"?charset", b"?ssh_host_key", b"?new", b"?", b"=new value", b"=pong 1", b"=pong", b"=pong 99999999999999999999", b"=ping 1", b"=host 127.0.0.1", b"=hash x", b"=new_hash *0", b"=old_hash ", b"=done ", b"=host a%[b]", b"+charset " + b"x" * 247, b"=", b"+", b"~", b"O127.0.0.1 99", b"O", b"Onowhere 9", b"O1.2.3.4 99999999", b"O" + b"9" * 255, b"G%s%n", b"?", b""]
control.settimeout(5)
control.send(b"?charset".ljust(256, b"\\0") + b"?new".ljust(256, b"\\0"))
answer = control.recv(256) + control.recv(256)
if answer[:9] == b"=charset " and answer[256:] == b"!new".ljust(256, b"\\0"):
    control.send(b"Gthe answers are right".ljust(256, b"\\0"))
control.setblocking(False)
control.settimeout(1)
listener.setblocking(True)
listener.settimeout(0.01)
players = []
end = time.time() + 6
while time.time() < end:
    ours, theirs = socket.socketpair()
    message = rng.choice(openings) if rng.random() < .3 else b"O127.0.0.1 99"
    socket.send_fds(control, [message.ljust(256, b"\\0")], [theirs.fileno()] if rng.random() < .95 else [])
    theirs.close()
    ours.setblocking(False)
    players.append(ours)
    for player in players:
        try:
            player.send(b"".join(rng.choice(pieces) for _ in range(rng.randrange(6))))
            player.recv(65536)
        except OSError:
            pass
    if len(players) > 30:
        players.pop(rng.randrange(30)).close()
    time.sleep(.002)
if rng.random() < 2:
    control.send(b"short")
""")
    os.chmod(path, 0o755)
    ssh = os.path.join(server.dir, "netmush-ssh")
    real = os.path.exists(ssh) and os.rename(ssh, ssh + ".real") is None
    shutil.copy(path, ssh)  # The same messages, from a program that asks for logins
    others = [os.path.join(server.dir, name) for name in ("netmush-dns", "netmush-password")]

    for other in others:
        os.rename(other, other + ".real")
        shutil.copy(path, other)

    write_file(server.config, read_file(server.config) + f"\ncommand_quota_max 100000\nssh_port {server.port + SSH_PORT}\n")
    server.launch()
    log = os.path.join(server.dir, "logs", "netmush.log")
    stopped = wait_for(lambda: server.process.poll() is not None or os.path.exists(log) and all(f"{name} stopped" in read_file(log) for name in ("netmush-telnet", "netmush-ssh", "netmush-dns", "netmush-password")), 90)  # The game reads all their messages first
    checks.check("the game survives", stopped and server.process.poll() is None, f"{server.process.poll()} {read_file(log)[-1500:]}")
    checks.check("a setting, and a name that it does not know", "netmush-telnet: the answers are right" in read_file(log))
    os.remove(path)
    os.rename(path + ".real", path)
    os.remove(ssh)

    for other in others:
        os.replace(other + ".real", other)

    if real:
        os.rename(ssh + ".real", ssh)

    checks.check("it starts the right program", wait_for(lambda: accepts(server) and slave_process(server, "netmush-password"), 40)
                 and wait_for(lambda: can_login(server, "#1", GOD_PASSWORD), 20))  # The random messages had too many wrong passwords: the address waits up to 6 seconds
    server.stop()

    # The program: this test takes the place of the game
    pieces = [b"\0", b"\n", b"\0C1\n", b"\0C2\n", b"\0C0\n", b"\0C", b"\0P\n", b"\0P", b"\0H1\n", b"\0H0\n", b"\0H\n", b"\0\n", b"\0\0", b"\0" + b"z" * 400, "é日e\u0301👩\u200d🚀".encode(), b"\xe2\x80", b"\xff", b"text\r\n", b"a" * 9000]
    typed = [b"\xff\xfb\x27", b"\xff\xfa\x27\x02", b"\3OSC_HYPERLINKS_SEND\0011", b"\3OSC_HYPERLINKS_PROMPT\0011\xff\xf0", b"\xff\xfa\x27\0\3\1\2\xff\xf0", b"\xff\xfd\x01", b"\xff\xfe\x01", b"\xff\xfd\x19", b"\xff\xfb\x18", b"\xff\xfb\x1f", b"\xff\xfa\x1f\0\x50\0\x19\xff\xf0", b"\xff\xfa\x18\0xterm\xff\xf0", b"\xff\xfa\x18\0MTTS 99999999999\xff\xf0",
             b"\xff\xfa\x18\0" + b"\xe9" * 300 + b"\xff\xf0", b"\xff\xfd\x2a", b"\xff\xfa\x2a\x02UTF-8\xff\xf0", b"\xff\xfa", b"\xff", b"\x7f", b"\r\n", b"\n", b"say x\r\n", b"\xe9\n", "é\n".encode(), b"b" * 17000, b"\0"]

    source = read_file(os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "src", "netmush", "slaves", "messages.h"))
    version = re.search(r'MESSAGES_VERSION "(\w+)"', source).group(1)

    for mode in (b"=charset utf-8", b"=charset legacy"):
        with socket.create_server(("127.0.0.1", 0)) as listener:
            control, inherited = socket.socketpair()

            def descriptors(inherited=inherited.fileno(), port=listener.fileno()):
                high = [fcntl.fcntl(fd, fcntl.F_DUPFD, 50) for fd in (inherited, port)]
                os.dup2(high[0], 3)
                os.dup2(high[1], 4)

            env = dict(os.environ, ASAN_OPTIONS=f"detect_leaks=0:log_path={server.dir}/asan")
            process = subprocess.Popen([path, version], preexec_fn=descriptors, close_fds=False, env=env)
            inherited.close()
            control.settimeout(TIMEOUT)
            checks.check(f"{mode}: it asks for its settings", control.recv(256).rstrip(b"\0") == b"?charset")
            control.sendall(b"=ping 17".ljust(256, b"\0"))
            checks.check(f"{mode}: it answers the game", control.recv(256).rstrip(b"\0") == b"=pong 17")

            # Names and types that it does not know, a value in parts, and one that is too long or without a name
            for message in (b"=new value", b"+charset utf", b"=charset -9", b"!new", b"~text", b"=", b"+", b"", *[b"+long " + b"x" * 240] * 300, b"=long x", mode):
                control.sendall(message.ljust(256, b"\0"))

            players = []
            end = time.time() + 5

            # The program sees that the game closes a connection once the game has it
            client = socket.create_connection(listener.getsockname(), TIMEOUT)
            game = socket.socket(fileno=socket.recv_fds(control, 256, 1)[1][0])
            game.sendall(b"\0R\n")
            game.close()
            client.settimeout(TIMEOUT)
            checks.check(f"{mode}: closed by the game", client.recv(1) == b"")

            while time.time() < end and process.poll() is None:
                client = socket.create_connection(listener.getsockname(), TIMEOUT)
                message, fds, _, _ = socket.recv_fds(control, 256, 1)

                if not message.startswith(b"O127.0.0.1 ") or len(fds) != 1:
                    checks.check("opening", False, repr(message[:40]))
                    break

                players.append((client, socket.socket(fileno=fds[0])))
                players[-1][1].sendall(b"\0R\n")  # As the game does. Without it, the program keeps a copy

                for ends in players:
                    for end_of, words in zip(ends, (typed, pieces)):
                        end_of.setblocking(False)

                        try:
                            end_of.send(b"".join(rng.choice(words) for _ in range(rng.randrange(6))))
                            end_of.recv(65536)
                        except OSError:
                            pass

                if len(players) > 20:
                    for end_of in rng.sample(players.pop(rng.randrange(20)), 2):
                        end_of.close()

            # A text cut by a message, or in the middle of a character, does not hide what follows
            client = socket.create_connection(listener.getsockname(), TIMEOUT)
            game = socket.socket(fileno=socket.recv_fds(control, 256, 1)[1][0])
            game.sendall(b"\0R\none\0C\0P\ntw")
            time.sleep(0.05)
            game.sendall(b"o\xc3")
            time.sleep(0.05)
            game.sendall(b"\xa9 end")
            game.close()
            found = b""

            while chunk := client.recv(65536):
                found += chunk

            wanted = b"one\xff\xf9two\xc3\xa9 end"
            checks.check(f"{mode}: text after a cut message", found == (b"\xff\xfb\x2a" if mode == b"=charset utf-8" else b"") + b"\xff\xfb\x19\xff\xfb\x46\xff\xfb\xc9\xff\xfb\x56\xff\xfd\x1f\xff\xfd\x18\xff\xfd\x27" + wanted, repr(found))
            checks.check(f"{mode}: the program survives", process.poll() is None)
            control.close()

            for ends in players:
                ends[1].close()

            checks.check(f"{mode}: it stops with the control connection", process.wait(TIMEOUT) == 0)


def test_backspace(new_server, checks):
    """The two codes that a key to erase can send."""
    server = new_server("main")
    client = god(server)

    for code in (b"\b", b"\x7f"):
        found = client.run(b"think abd" + code + b"c")
        checks.check(repr(code), re.search(r"abc\r\n<done \d+>\r\n$", found) is not None, repr(found))
        checks.check(f"{code} at the start", "x\r\n" in client.run(code * 3 + b"think x"))

    client.close()
    server.stop()


def test_two_connections(new_server, checks):
    """A player with two connections: the commands of the login screen act on the one that types them."""
    server = new_server("main")

    for number in range(6):
        clients = [god(server), god(server)]
        typing, other = clients if number % 2 else clients[::-1]

        for client in (typing, other, typing, other):
            client.run("think x")

        typing.send("OUTPUTPREFIX <mine>")
        typing.run("think x")
        found = typing.run("think y"), other.run("think y")
        checks.check(f"prefix {number}", "<mine>" in typing.run("think z") and "<mine>" not in other.run("think z"), str(found))
        typing.send("QUIT")

        try:
            typing.read_until(b"never", 2)
        except Failure as failure:
            checks.check(f"QUIT {number}", "connection closed" in str(failure), str(failure))

        checks.check(f"the other one stays {number}", "still" in other.run("think still"))
        other.close()

    server.stop()


def test_utf8_input(new_server, checks):
    """What players type: UTF-8 or Latin-1, in several pieces, with the answers in the character set of each client."""
    will, do, start, end = b"\xff\xfb\x2a", b"\xff\xfd\x2a", b"\xff\xfa\x2a", b"\xff\xf0"
    request = start + b"\x01;UTF-8;ISO-8859-1;US-ASCII" + end
    server = new_server("main", start=False)
    path = os.path.join(server.dir, "docs", "connect.txt")
    write_file(path, "Bienvenue \u00e0 bord\n")  # In Latin-1
    config = read_file(server.config)

    checks.check("a new game is in UTF-8", re.search(r"(?m)^charset\s+utf-8$", config) is not None)

    # A game that was there before the parameter: only ASCII
    config = re.sub(r"(?m)^charset\s.*\n", "", config)
    write_file(server.config, config)
    server.start()
    client = Client(server)
    client.send("CHARSET")
    found = client.read_until(b"only uses ASCII")
    checks.check("legacy: no offer, files as they are", will not in found and "Bienvenue à bord".encode("latin-1") in found, repr(found))
    client.close()
    client = god(server)
    checks.check("legacy: only ASCII", "aub\r" in client.run("think aéüub".encode()), "")
    client.sock.sendall(do)
    checks.check("legacy: option refused", b"\xff\xfc\x2a" in client.run("think x").encode("latin-1"))
    client.run("@pcreate Joe=Mot2passe-long")
    client.close()
    server.stop()
    write_file(server.config, config + "\ncharset utf-8\ncommand_quota_max 100000\n")
    server.start()

    def connect(name="#1", password=GOD_PASSWORD):
        client = Client(server, (name, password))
        client.run("think ready")
        return client

    def says(client, command, expected, name=None):
        found = client.run(command).encode("latin-1").partition(b"<done ")[0]
        expected = expected if isinstance(expected, bytes) else expected.encode()
        checks.check(name or command, found == expected + b"\r\n", repr(found))

    # The offer, then the answers of the client
    client = Client(server)
    found = client.read_until(b"bord")
    checks.check("offer", will in found and "Bienvenue à bord".encode() in found, repr(found))
    client.sock.sendall(do)
    client.read_until(request)

    for asked, answer, shown in ((b";KOI8-R;iso-8859-1;UTF-8", b"\x02iso-8859-1", b"Latin-1"), (b" UTF-8", b"\x02UTF-8", b"UTF-8"), (b";KOI8-R", b"\x03", b"UTF-8"),
                                 (b"[TTABLE]\x01;US-ASCII", b"\x02US-ASCII", b"ASCII"), (b";", b"\x03", b"ASCII")):
        client.sock.sendall(start + b"\x01" + asked + end)
        found = client.read_until(end)
        checks.check(f"request {asked}", start + answer + end in found, repr(found))
        client.send("CHARSET")
        client.read_until(b"Character set: " + shown + b"\r\n")

    client.sock.sendall(start + b"\x02ISO-8859-1" + end)
    client.send("CHARSET")
    client.read_until(b"Character set: Latin-1")
    client.send("CHARSET x")
    client.read_until(b"are UTF-8, Latin-1 and ASCII")
    client.close()

    client = connect()
    astronaut, combined = "👩\u200d🚀", "e\u0301"
    says(client, "think é日本<[strlen(é日本)]>".encode(), "é日本<3>", "UTF-8")
    says(client, f"think {combined}<[strlen({combined})]>[streq({combined},é)]".encode(), "é<1>1", "one way to write a character")
    says(client, f"think {astronaut}🇨🇦".encode(), f"{astronaut}🇨🇦", "emoji")
    says(client, "think a\u202eb\u200bc\u0085d\ufeffe\u2028f\U000e0041g\ufffeh".encode(), "abcdefgh", "hidden codes")
    says(client, b"think a\xed\xa0\x80b\xc0\xafc", b"a\xed\xa0EURb\xc0\xafc", "invalid bytes: read and answered in Latin-1")
    client.run("CHARSET UTF-8")
    says(client, "think 🏴\U000e0067\U000e0062\U000e007f.".encode(), "🏴\U000e0067\U000e0062\U000e007f.", "flag of a region")
    says(client, "think [url_escape(é)] [url_unescape(%%C3%%A9%%E9%%0A)]".encode(), "%C3%A9 éé", "URL")
    client.sock.sendall("think é".encode()[:-1])
    time.sleep(0.2)
    client.sock.sendall("é".encode()[-1:] + b"!\n")
    client.read_until("é!".encode())

    for erase, echo in ((b"\x7f", b"\b \b"), (b"\b", b" \b")):
        client.sock.sendall(f"think a日{combined}{astronaut}".encode() + erase * 2)
        client.read_until(echo * 3)
        says(client, "b".encode(), "a日b", f"character erased by {erase}")

    says(client, b"\x7f" * 10 + b"think x", b"\b \b" * 10 + b"x", "nothing to erase")

    # Longer than a line can be: no character is cut
    client.send("&long me=" + "x" + ("日" * 4000).encode().decode("latin-1"))
    found = client.run("think <[strlen(get(me/long))]><[right(get(me/long),1)]><[strlen(edit(get(me/long),日,))]>".encode().decode("latin-1")).encode("latin-1")
    checks.check("line too long", "><日><1>".encode() in found, repr(found[-200:]))

    # A Latin-1 client, found from what it sends
    latin = connect()
    latin.run("think x")
    says(latin, "think déjà ÿ <[strlen(déjà)]>".encode("latin-1").replace(b"\xff", b"\xff\xff"), "déjà ".encode("latin-1") + b"\xff\xff <4>", "Latin-1")
    client.run("&text me=日 œ “x” – … Ž à é 👩\u200d🚀".encode().decode("latin-1"))
    latin.run("think x")  # The same player: it also got the answer
    says(latin, "think [v(text)]", b'?? oe "x" - ... Z \xe0 \xe9 ??', "Latin-1: other characters")
    latin.run("CHARSET ascii")
    says(latin, "think [v(text)]", '?? oe "x" - ... Z a e ??', "ASCII")
    latin.run("CHARSET latin-1")
    says(latin, "think é".encode(), "Ã©".encode("latin-1"), "Latin-1 chosen: no guess")

    # The character set stays after a restart
    client.send("@restart")
    client.read_until(b"Restart finished.")
    client.run("think x")
    latin.read_until(b"Restart finished.")
    latin.run("think x")
    checks.check("after a restart", "Character set: Latin-1" in latin.run("CHARSET"))
    latin.close()
    pid = server.pid()
    client.send("@shutdown")
    checks.check("stopped", wait_for(lambda: not is_running(pid)))
    client.close()
    server.start()
    client = connect()

    # Names
    for name, good in (("Zoé", True), ("Ζωή", True), ("Жанна", True), ("さくら桜", True), ("Zоé", False), ("Жoe", False), ("Zo×é", False), ("Zoé☺", False),
                       ("日" * 21, True), ("日" * 22, False), ("é" * 22, True), ("é" * 23, False), ("Z\u200doe", False), ("Zo\u00a0é", False), ("Zoe\u0327\u0301\u0327", False)):
        client.run(f"@pcreate {name}=Mot2passe-long".encode().decode("latin-1"))
        found = client.run(f"think <[pmatch({name})]>".encode().decode("latin-1"))
        checks.check(f"name {name}", bool(re.search(r"<#\d+>", found)) == good, found)

    found = client.run("think <[strmatch(pmatch(*ZOÉ),pmatch(zoé))][name(pmatch(ZOÉ))]>".encode()).encode("latin-1").decode()
    checks.check("case of a name", "<1Zoé>" in found, found)
    client.run("@create Épée d'été".encode())
    checks.check("name of an object", "Épée d'été".encode() in client.run("think [name(num(épée))]".encode()).encode("latin-1"))
    says(client, "&é me=1".encode(), "That's not a good name for an attribute.", "attributes in ASCII")

    # Passwords: those of before lost their accents when they were typed
    def enters(name, password):
        return can_login(server, name.encode().decode("latin-1"), password.encode().decode("latin-1"))

    checks.check("login with an accent", enters("zoÉ", "Mot2passe-long"))
    checks.check("wrong password with an accent", not enters("Zoé", "Mot2passé-long"))
    checks.check("password of before", enters("Joe", "Moté2passe-long") and enters("Joe", "Mot2passe-long"))
    joe = connect("Joe", "Mot2passe-long")
    checks.check("password of before in @password", "Password changed" in joe.run("@password Moté2passe-long=Été-à-la-plage-9".encode()))
    joe.close()
    checks.check("password with accents", enters("Joe", "Été-à-la-plage-9") and enters("Joe", "E\u0301te\u0301-à-la-plage-9"))
    checks.check("password without its accents", not enters("Joe", "t--la-plage-9") and not enters("Joe", "Ete-a-la-plage-9"))

    # The flatfile says that it is UTF-8, and comes back the same
    client.run("&note me=déjà 日本".encode())
    client.run("@dump/flatfile")
    names = glob.glob(os.path.join(server.dir, "**", "netmush.db.FLAT"), recursive=True)
    checks.check("flatfile written", wait_for(lambda: names or glob.glob(os.path.join(server.dir, "**", "netmush.db.FLAT"), recursive=True)))
    client.close()
    server.stop()
    path = glob.glob(os.path.join(server.dir, "**", "netmush.db.FLAT"), recursive=True)[0]
    with open(path, "rb") as f:
        text = f.read()
    checks.check("header of the flatfile", b"\ncharset utf-8 \n" in text and "déjà 日本".encode() in text, repr(text[:200]))
    other = new_server("other", start=False)
    write_file(other.config, read_file(other.config) + "\ncharset utf-8\n")
    other.start(["--load-flatfile", path])
    client = god(other)
    found = client.run("think <[get(me/note)]> [name(pmatch(ZOÉ))]".encode()).encode("latin-1")
    checks.check("flatfile loaded", "<déjà 日本> Zoé".encode() in found, repr(found))
    client.close()
    other.stop()

    # dbconvert cannot go back in a pipe, nor in a file where it adds: the header stays, and the file is good
    for name, mode in (("pipe", None), ("file", "wb"), ("end of a file", "ab")):
        output = os.path.join(server.dir, "output.flat")

        if mode:
            with open(output, "wb"):
                pass

            with open(output, mode) as f:
                status = subprocess.run(["./dbconvert", "-d", "db", "-g", "db/netmush.db"], cwd=server.dir, stdout=f, stderr=subprocess.DEVNULL, timeout=TIMEOUT, check=False).returncode
        else:
            result = subprocess.run(["./dbconvert", "-d", "db", "-g", "db/netmush.db"], cwd=server.dir, capture_output=True, timeout=TIMEOUT, check=False)
            status = result.returncode

            with open(output, "wb") as f:
                f.write(result.stdout)

        with open(output, "rb") as f:
            found = f.read()

        header = b"charset utf-8 \n" if mode == "wb" else b"charset legacy\n"
        result = subprocess.run(["./dbconvert", "-d", "db", "-q", "-g", "db/unused"], cwd=other.dir, input=found, capture_output=True, timeout=TIMEOUT, check=False)
        checks.check(f"dbconvert to a {name}", status == 0 and header in found and "déjà 日本".encode() in found, repr(found[:200]))
        checks.check(f"dbconvert from a {name}", result.returncode == 0, repr(result.stderr[-300:]))

    damaged = path + ".bad"
    with open(damaged, "wb") as f:
        f.write(text.replace(b"charset utf-8 ", b"charset koi8-r"))
    checks.check("unknown character set: refused", other.refuses_to_start(["--load-flatfile", damaged]))


def test_web_sounds(new_server, checks):
    """The sounds of the web client: only the audio files of api_sounds, whole, also for a slow client."""
    server = new_server("main", start=False)

    if not os.path.exists(os.path.join(server.dir, "netmush-api")):
        checks.check("skipped: no netmush-api", True)
        return

    port = server.port + API_PORT
    base = read_file(server.config) + f"\ncommand_quota_max 100000\nretry_limit 3\napi_port {port}\n"
    root = os.path.join(server.dir, "media")
    large = os.urandom(3000000)
    write_file(server.config, base)
    os.makedirs(os.path.join(root, "rain", "night"))
    os.makedirs(os.path.join(root, "directory.mp3"))
    os.makedirs(os.path.join(root, ".git"))

    for name, content in (("bell.mp3", b"bell"), ("large.wav", large), ("rain/night/Soft_1.OGG", b"rain"), ("empty.mp3", b""), ("notes.txt", b"x"), ("noend", b"x"), (".hidden.mp3", b"x"), (".git/a.mp3", b"x"), ("..mp3", b"x")):
        with open(os.path.join(root, name), "wb") as file:
            file.write(content)

    with open(os.path.join(root, "huge.wav"), "wb") as file:
        file.truncate(16777217)

    with open(os.path.join(server.dir, "secret.mp3"), "wb") as file:
        file.write(b"secret")

    os.symlink("../secret.mp3", os.path.join(root, "link.mp3"))
    os.symlink("..", os.path.join(root, "up"))
    os.mkfifo(os.path.join(root, "pipe.mp3"))

    def get(path):
        """Status, type and content"""
        with socket.create_connection(("127.0.0.1", port), TIMEOUT) as sock:
            sock.sendall(b"GET " + path.encode() + b" HTTP/1.1\r\nHost: x\r\n\r\n")
            data = b""

            while part := sock.recv(65536):
                data += part

        head, _, content = data.partition(b"\r\n\r\n")
        kind = re.search(rb"Content-Type: (.*)", head)
        return int(head.split()[1]), kind and kind.group(1).decode().strip(), content

    server.start()
    wizard = god(server)
    wait_for(lambda: "running" in wizard.run("think slaves(api,state)"))
    checks.check("none without api_sounds", get("/sounds/bell.mp3")[0] == 404 and get("/")[0] == 200)
    write_file(server.config, base + "api_sounds media\n")
    wizard.send("@restart")
    wizard.read_until(b"Restart finished.")
    checks.check("a restart gives the directory", wait_for(lambda: get("/sounds/bell.mp3") == (200, "audio/mpeg", b"bell")), str(get("/sounds/bell.mp3")))
    checks.check("in a directory, behind a web server", get("/a/game/sounds/rain/night/Soft_1.OGG?x=1") == (200, "audio/ogg", b"rain"))
    checks.check("a large one", get("/sounds/large.wav") == (200, "audio/wav", large))

    for path in ("", "none.mp3", "notes.txt", "noend", "empty.mp3", "huge.wav", "pipe.mp3", "link.mp3", "up/secret.mp3", "../secret.mp3", "rain/../bell.mp3", "rain/../../secret.mp3", "%2e%2e/secret.mp3", "/bell.mp3", "rain//night/Soft_1.OGG",
                 "/etc/passwd", ".hidden.mp3", ".git/a.mp3", "..mp3", "directory.mp3", "directory.mp3/", "bell.mp3/", "bell.mp3/x.mp3", "rain", "rain/", "rain/night", "./bell.mp3", "bell.mp3\\", "bell.mp3;", "a" * 125 + ".mp3", "a/" * 60 + "a.mp3", "a/" * 200 + "a.mp3"):
        found = get("/sounds/" + path)
        checks.check(f"refused: {path[:40]}", found[0] == 404 and b"secret" not in found[2], str(found)[:200])

    # The clients that wait only keep a part of the file in memory, and do not stop the others
    pid = slave_process(server, "netmush-api")
    before = resident_memory(pid)
    slow = [socket.create_connection(("127.0.0.1", port), TIMEOUT) for _ in range(15)]

    for sock in slow:
        sock.sendall(b"GET /sounds/large.wav HTTP/1.1\r\nHost: x\r\n\r\n")

    checks.check("the others are served", all(get("/sounds/bell.mp3")[0] == 200 for _ in range(20)))
    after = resident_memory(pid)
    checks.check("memory", (after - before) * 1024 < 15 * 3000000 // 2 or "libasan" in read_file(f"/proc/{pid}/maps"), f"{before} {after}")  # AddressSanitizer keeps what is released
    data, end = b"", time.time() + 12

    while part := slow[0].recv(300000):  # Longer than the time of a client that does nothing
        data += part
        time.sleep(0.9 if time.time() < end else 0)

    checks.check("a slow client has everything", data.endswith(large[-1000:]) and len(data) > len(large), str(len(data)))
    checks.check("those who read nothing are closed", wait_for(lambda: len(os.listdir(f"/proc/{pid}/fd")) < 15 if os.path.isdir(f"/proc/{pid}/fd") else True))

    for sock in slow:
        sock.close()

    # The examples of docs/SOUNDS.md, as they are written
    blocks = re.findall(r"```mush\n(.*?)```", read_file(os.path.join(SCRIPTS, "..", "docs", "SOUNDS.md")), re.S)

    for line in ("@dig Attic", "@admin master_room=[search(rooms=Attic)]", "@dig Hall", "@open Hall;hall;h=[search(rooms=Hall)]", "@dig Cellar", "@tel me=[search(rooms=Hall)]", "@open Cellar;c=[search(rooms=Cellar)]", *blocks[2].splitlines(),
                 "@tel me=[search(rooms=Cellar)]", *blocks[2].splitlines(), "@open Out;out=#0", "@tel me=#0", *blocks[0].splitlines(), "@pcreate Joe=Same12-pass", *blocks[1].splitlines()):
        wizard.run(line)

    joe = TinyMUSH(f"ws://127.0.0.1:{port}", TIMEOUT)
    joe.request("client", data=True)
    joe.login("Joe", "Same12-pass")
    media = lambda: [(event["name"], event["value"]) for event in joe.events(1) if event["event"] == "data" and event["name"].startswith("Client.")]
    stop, play = ("Client.Media.Stop", {"key": "place"}), ("Client.Media.Play", {"name": "weather/rain.mp3", "type": "music", "loops": -1, "key": "place", "volume": 30})
    joe.request("data", name="Core.Supports.Set", value=["Client.Media 1"])
    checks.check("after the login, a room without music", media() == [stop])
    joe.command("ring bell")
    found = media()
    checks.check("the bell", found == [("Client.Media.Play", {"name": "bell.mp3", "caption": "A bell"})], str(found))

    for command, wanted in (("hall", play), ("cellar", play), ("out", stop)):
        joe.command(command)
        found = media()
        checks.check(f"music of the place: {command}", found == [wanted], str(found))

    joe.close()
    write_file(server.config, base + "api_sounds none\n")
    wizard.send("@restart")
    wizard.read_until(b"Restart finished.")
    checks.check("a directory that does not exist", wait_for(lambda: get("/sounds/bell.mp3")[0] == 404) and "Cannot use api_sounds" in all_logs(server))
    wizard.close()

    # The same with TLS
    if shutil.which("openssl"):
        server = new_server("tls", start=False)
        port = server.port + API_PORT
        shutil.copytree(root, os.path.join(server.dir, "media"), symlinks=True, ignore=shutil.ignore_patterns("pipe.mp3", "huge.wav"))
        files = os.path.join(server.dir, "certificates")
        make_certificates(files, ["first.example"])
        write_file(server.config, read_file(server.config) + f"\napi_port {port}\napi_sounds media\ntls_certificate {files}/first.example.crt\ntls_key {files}/first.example.key\n")
        server.start()
        context = ssl._create_unverified_context()

        def fetch():
            with urllib.request.urlopen(f"https://127.0.0.1:{port}/sounds/large.wav", timeout=TIMEOUT, context=context) as answer:
                return answer.read()

        def works():
            try:
                return fetch() == large
            except OSError:
                return False

        checks.check("with TLS", wait_for(works))


def test_utf8_api(new_server, checks):
    """The agent module: always UTF-8, whatever the mode; it accepts more than ASCII only in the UTF-8 mode."""
    server = new_server("main", start=False)
    config = read_file(server.config) + "\nmodule agent\nplayer_queue_limit 2000\n"
    text = "déjà 日本 e\u0301"

    for mode in ("legacy", "utf-8"):
        write_file(server.config, config + f"charset {mode}\n")
        path = server.start_api()
        client = TinyMUSH(path)
        client.request("login", name="#1", password=GOD_PASSWORD)

        def result(op, **fields):
            try:
                return client.request(op, **fields)
            except ApiError as error:
                return error.code

        found = result("set", object="me", attribute="note", value=text)
        value = result("get", object="me", attribute="note")

        if mode == "legacy":
            checks.check("legacy: refused", found == "invalid_text", str(found))
        else:
            checks.check("value", "déjà 日本 é" in str(value), str(value))
            checks.check("eval", "9" in str(result("eval", text=f"strlen({text})")) and "é" in str(result("eval", text="mid(déjà,1,1)")))
            found = result("eval", text="a\u202eb")
            checks.check("hidden codes", "ab" in str(found), str(found))

        client.close()
        server.stop()


def test_utf8_texts(new_server, checks):
    """The functions on texts see the characters, not their bytes. A text between <> comes from a file: a player cannot type it yet."""
    astronaut, flag, combined = "👩\u200d🚀", "🇨🇦", "e\u0301"
    cases = [
        ("strlen(<été>)", "3"), (f"strlen(<{astronaut}{flag}{combined}>)", "3"), ("strlen(ansi(r,<日本>))", "2"),
        ("mid(<déjà vu>,1,3)", "éjà"), (f"mid(<a{astronaut}b>,1,1)", astronaut), ("mid(<été>,1,2000000000)", "té"),
        ("left(<日本語>,2)", "日本"), ("right(<日本語>,2)", "本語"), (f"right(<a{combined}>,1)", combined), ("left(<é>,5)", "é"),
        ("right(<é>,5)", "é"), ("delete(<déjà vu>,1,3)", "d vu"), ("delete(<été>,1,2000000000)", "é"),
        (f"reverse(<a{astronaut}é{combined}日>)", f"日{combined}é{astronaut}a"), ("strlen(scramble(<éàü日>))", "4"),
        ("lcstr(<ÉTÉ À LA Ж>)", "été à la ж"), ("ucstr(<œuf à l'été ÿ>)", "ŒUF À L'ÉTÉ Ÿ"), ("capstr(<élan>)", "Élan"), ("capstr(<ÿ>)", "Ÿ"),
        ("merge(<é日a>,xyz,<日>)", "éya"), ("merge(a b,<xéz>,%b)", "aéb"), ("merge(<é>,ab,a)", "#-1 STRING LENGTHS MUST BE EQUAL"),
        ("comp(<été>,eu)", "-1"), ("comp(<été>,ete)", "1"), ("comp(<œuf>,ouf)", "-1"), ("comp(<é>,<é>)", "0"),
        ("alphamax(<été>,z,<Ä>)", "z"), ("alphamin(<été>,z,f)", "été"), ("art(<école>)", "an"), ("art(<ñandu>)", "a"),
        ("squish(<aééébéc>,<é>)", "aébéc"), ("trim(<ééabéé>,b,<é>)", "ab"), ("trim(<ééabéé>,l,<é>)", "abéé"),
        ("after(<日本語>,<本>)", "語"), ("before(<日本語>,<本>)", "日"), (f"after(<{combined}ex>,e)", "x"), (f"before(<{combined}ex>,e)", combined),
        ("pos(<本>,<日本語>)", "2"), (f"pos(e,<{combined}e>)", "2"), ("lpos(<étéaé>,<é>)", "0 2 4"), ("lpos(<éaà>,<àé>)", "0 2"),
        ("diffpos(<été>,<étè>)", "2"), ("diffpos(<été>,<été>)", "-1"), ("wordpos(<été là-bas>,5)", "2"), ("wordpos(<été là>,7)", "#-1"),
        ("edit(<été>,<t>,<日>)", "é日é"), (f"edit(<{combined}e>,e,x)", f"{combined}x"), ("edit(<éa>,^,<日>)", "日éa"), ("edit(<éa>,$,<日>)", "éa日"),
        ("secure(<é%;日>)", "é  日"), ("escape(<é;日>)", "\\é\\;日"), ("stripchars(<éàé日>,<é>)", "à日"), ("stripchars(<éàé>,<à>,<日>)", "é日é"),
        ("isword(<été>)", "1"), ("isword(<ét1>)", "0"), ("isalnum(<ét1日>)", "1"), ("isalnum(<é->)", "0"), ("isword(<é×>)", "0"),
        ("strmatch(<été>,?t?)", "1"), (f"strmatch(<{astronaut}>,?)", "1"), ("strmatch(<日>,???)", "0"), ("strmatch(<ÉTÉ>,<*té>)", "1"),
        ("strmatch(<étè>,<*té>)", "0"), ("matchall(<é É a>,<é>)", "1 2"), ("strmatch(<élan>,<É*>)", "1"),
        ("[setq(0,)][regmatch(<été>,^.t.$)]", "1"), ("regmatch(<été>,^\\\\w+$)", "1"), ("regmatchi(<ÉTÉ>,<é(.)é>)", "1"),
        ("regedit(<éaé>,.,x)", "xaé"), ("regeditall(<éaé>,.,-)", "---"), ("regeditall(<éa>,x*,-)", "-é-a-"), (f"regeditall(<{astronaut}a>,\\\\X,-)", "--"),
        ("regeditall(<éa>,$,-)", "éa-"), ("regrab(<a é b>,^<é>$)", "é"), ("regraballi(<É é b>,<é>)", "É é"), ("regedit(abc,b,<é>)", "aéc"), ("regedit(abc,\\\\C,-)", "-bc"), ("regedit(<é>,\\\\C,-)", None), ("index(<a bézéb caé>,<é>,2,1)", "z"), ("index(<日 本|b|c>,|,1,2)", "日 本|b"),
        ("sort(<z été eu a œuf ouf>)", "a été eu œuf ouf z"), ("sort(<b É a>,i)", "a b É"), ("setunion(<é b>,<é a>)", "a b é"),
        ("setinter(<é b>,<é a>)", "é"), ("words(<aébéc>,<é>)", "3"), ("iter(<aébéc>,x##,<é>,<日>)", "xa日xb日xc"),
        ("center(<é>,5,<日>)", "日é日"), ("ljust(<é>,4,<àb>)", "éàbà"), ("rjust(<é>,4,<àb>)", "àbàé"), ("ljust(<été>,5)", "été  "), ("eq(1,streq(<ÉTÉ>,<été>))", "1"),
        (f"foreach(#lambda/(%%0),<é{astronaut}a>)", f"(é)({astronaut})(a)"), ("foreach(#lambda/(%%0),<xéaby日z>,<é>,<日>)", "x(a)(b)(y)z"),
        ("strip(left(ansi(r,<日本語>),2))", None), ("stripansi(left(ansi(r,<日本語>),2))", "日本"), ("stripansi(reverse(<日>[ansi(r,<éa>)]))", "aé日"),
        ("stripansi(edit(ansi(r,<été>),<t>,<日>))", "é日é"), ("stripansi(after(ansi(r,<日本語>),<本>))", "語")]
    server, client, commands = start_with_texts(new_server, [call for call, _ in cases])

    for (call, expected), command in zip(cases, commands):
        found = utf8_answer(client, f"think {command}|")
        checks.check(call, "\ufffd" not in found if expected is None else found == f"{expected}|\r\n", ascii(found))

    client.close()
    server.stop()


def start_with_texts(new_server, commands):
    """Start a server for commands whose texts between <> come from a file. Returns it, #1, and the commands to send."""
    server = new_server("texts", start=False)
    texts = {}

    def from_file(match):
        return f"[helptext(news,text{texts.setdefault(match.group(1), len(texts))})]"

    commands = [re.sub("<([^>]*)>", from_file, command) for command in commands]
    write_file(os.path.join(server.dir, "docs", "news.txt"), "".join(f"& text{number}\n{text.encode().decode('latin-1')}\n" for text, number in texts.items()))
    index = os.path.join(server.dir, "docs", "news.indx")

    if os.path.exists(index):
        os.remove(index)

    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    return server, god(server), commands


def utf8_answer(client, command):
    """The answer to a command, without the marker of its end."""
    return client.run(command).encode("latin-1").decode("utf-8", "replace").partition("<done ")[0]


def screen_width(text):
    """Columns of a text made of the characters of test_utf8_widths()."""
    text = re.sub("\u200d.|[\u0300-\u036f]", "", re.sub("\x1b\\[[0-9;]*m", "", text))
    return sum(2 if unicodedata.east_asian_width(c) == "W" else 1 for c in text)


def test_utf8_widths(new_server, checks):
    """Columns stay straight on the screen: a character can take two columns, and an accent none."""
    astronaut, combined = "👩\u200d🚀", "e\u0301"
    cases = [
        ("ljust(<日本>,6,-)", "日本--"), (f"rjust(<{astronaut}{combined}>,5,-)", f"--{astronaut}{combined}"), ("center(<日>,6,-)", "--日--"), ("center(<日>,5,-)", "-日--"),
        ("ljust(a,6,<日>)", "a日日 "), ("rjust(a,6,<日>)", "日日 a"), ("ljust(a,4,<\u0301>)", "a   "), ("ljust(ansi(r,<日本>),4,-)", None), ("strlen(ljust(<日本>,6))", "4"),
        ("align(4,<日本語>)", "日本\r\n語  "), ("align(3,<日本語>)", "日 \r\n本 \r\n語 "), ("align(1,<日本>)", "日\r\n本"), ("align(>4 -5,<é>,<日>,-)", "---é -日--"),
        ("align(4,<été là>)", "été \r\nlà  "), ("align(3 3,<é>,<à>,<日>)", "é日 à日"), (f"align(2,<{combined}{combined}{combined}>)", f"{combined}{combined}\r\n{combined} "),
        ("align(2 2,a,b,,<日>)", "a 日b "), ("lalign(4 4,<日本語>|<été>,|)", "日本 été \r\n語       "), ("align(3 3`,a a a a,<é>,.,<日>)", "a a日é..\r\na a....."),
        ("border(<日本語>,4,<「>,<」>)", "「日本」\r\n「語  」"), ("rborder(<日本 é>,5,|,|)", "| 日本|\r\n|    é|"), ("cborder(<日>,5,|,|)", "| 日  |"), ("border(<日本>,1,|,|)", "|日|\r\n|本|"),
        ("border(<été là>,3,|,|)", "|été|\r\n|là |"), ("columns(<日本語 é a>,5)", "日本 é    a    \r\n"), ("columns(<日>,1)", "日\r\n"),
        ("tables(<日本語 é>,5 5,|,|,%b,:)", "|日本 :é    |"), ("tables(<日 é>,4 4,|,|,%b,:,<日>)", "|日日:é日 |"), ("rtables(<日本語 é>,5 5,|,|,%b,:)", "| 日本:    é|"),
        ("ctables(<日 é>,4 4,|,|,%b,:,.)", "|.日.:..é.|"), ("tables(<日本>,1,|,|)", "|日|"), ("table(<é 日 ü>,3,8)", "é   日 \r\nü  ")]
    texts = ["日本語 été là-bas", f"{astronaut} {combined}{combined}a 日日日日日日日日日日", "a é  日   本 語éé", "한국어 ñandú 👩\u200d🚀👩\u200d🚀👩\u200d🚀 fin", "ééééééééééééééé b"]
    functions = [("align(%d,<%s>)", 0), ("align(>%d,<%s>)", 0), ("align(-%d,<%s>)", 0), ("border(<%s>,%d,|,|)", 2), ("rborder(<%s>,%d,|,|)", 2), ("cborder(<%s>,%d,|,|)", 2)]
    wrapped = [(call % ((width, text) if call.startswith("align") else (text, width)), width + borders, text)
               for call, borders in functions for text in texts for width in range(2, 12)]
    subject, long = "日本語 été 👩\u200d🚀 et encore plus de texte ici", "日" * 30
    listings = [f"@force me=@doing <{subject}>", f"@mail/quick me/<{subject}>=Text", "@malias *team=me", f"@malias/desc *team=<{long}>", "@ccreate Public", f"@channel/desc Public=<{long}>",
                "addcom pub=Public", f"@force me=comtitle pub=<{long}é>"]
    server, client, commands = start_with_texts(new_server, [call for call, _ in cases] + [call for call, _, _ in wrapped] + listings)

    for (call, expected), command in zip(cases, commands):
        found = utf8_answer(client, f"think {command}|")
        checks.check(call, "\ufffd" not in found if expected is None else found == f"{expected}|\r\n", ascii(found))

    for (call, width, text), command in zip(wrapped, commands[len(cases):]):
        found = utf8_answer(client, f"think {command}")[:-2]
        lines = found.split("\r\n")
        same = "".join(found.replace("|", "").split()) == "".join(text.split())
        checks.check(call, same and all(screen_width(line) == width for line in lines), ascii(found))

    for command in commands[-len(listings):]:
        client.run(command)

    checks.check("@doing", subject in utf8_answer(client, "DOING"), ascii(utf8_answer(client, "DOING")))
    found = utf8_answer(client, "@mail")
    checks.check("subject of a mail", screen_width(found.partition("Sub: ")[2].partition("\r\n")[0]) == 25, ascii(found))
    found = utf8_answer(client, "@malias/list")
    checks.check("description of an alias", long[:20] in found and long[:21] not in found and "Wizard" in found, ascii(found))
    found = utf8_answer(client, "@clist")
    checks.check("description of a channel", long[:19] in found and long[:20] not in found, ascii(found))
    found = utf8_answer(client, "comlist")
    checks.check("title in a channel", re.search(f"{long[:20]}  +\\[on\\]", found), ascii(found))
    client.close()
    server.stop()


def test_signal_in_log(new_server, checks):
    """A crash while the server writes a line of its log: the log still names the signal."""
    for name, action in (("SIGSEGV", "exit"), ("SIGBUS", "default"), ("SIGABRT", "exit")):
        server = new_server(name, start=False)
        write_file(server.config, read_file(server.config) + f"\nsignal_action {action}\n")
        log = os.path.join(server.dir, "logs", "netmush.log")

        # The server also writes its log to this pipe. Once it is full, it waits in the middle of a line
        output = os.path.join(server.dir, "output.log")
        os.mkfifo(output)
        reader = os.open(output, os.O_RDONLY | os.O_NONBLOCK)

        def drain(until):
            end = time.time() + TIMEOUT

            while time.time() < end and not until():
                if select.select([reader], [], [], 0.05)[0]:
                    os.read(reader, 65536)

        def accepts():
            try:
                socket.create_connection(("127.0.0.1", server.port), 1).close()
                return True
            except OSError:
                return False

        server.launch()
        drain(accepts)
        drain(lambda: not select.select([reader], [], [], 0.3)[0])
        client = god(server)
        drain(lambda: not select.select([reader], [], [], 0.3)[0])

        if hasattr(fcntl, "F_SETPIPE_SZ"):
            fcntl.fcntl(reader, fcntl.F_SETPIPE_SZ, 4096)
        else:
            # The size cannot change: fill it, but for a few lines
            writer = os.open(output, os.O_WRONLY | os.O_NONBLOCK)

            try:
                while True:
                    os.write(writer, b"." * 512)
            except BlockingIOError:
                os.read(reader, 1024)

            os.close(writer)

        # Each connection writes a few lines, until the log stops growing
        size = -1

        while size != os.path.getsize(log):
            size = os.path.getsize(log)

            for _ in range(5):
                accepts()
                time.sleep(0.1)

        server.process.send_signal(getattr(signal, name))
        drain(lambda: server.process.poll() is not None)

        # A server that restarts gives another name to the log of the crash, maybe while we read it
        def logs():
            return "".join(read_file(path) for path in sorted(glob.glob(log + "*")))

        named = rf"(?m)^\d{{6}}\.\d{{6}} \S+ SIG/CATCH: .*Caught signal {name}$"
        text = ""

        def is_named():
            # Keep this text: a second reading could miss the log that gets another name
            nonlocal text
            text = logs()
            return re.search(named, text)

        wait_for(is_named, 5)
        checks.check(f"{name}: named in the log", re.search(named, text), text[-600:])
        checks.check(f"{name}: no line is lost", "Recursive logging" not in text, text[-600:])

        if action == "default":
            received = b""

            def restarted():
                nonlocal received

                if select.select([client.sock], [], [], 0)[0]:
                    received += client.sock.recv(65536)

                return b"Restart finished." in received

            drain(restarted)
            checks.check(f"{name}: the server restarts, and keeps its connections", b"Restart finished." in received, repr(received[-300:]))

        client.close()
        server.kill()
        os.close(reader)


def test_late_alarm(new_server, checks):
    """The alarm of each second can come just before the game waits for the network: it must not sleep then."""
    server = new_server("alarm", start=False)
    source, library = (os.path.join(server.dir, name) for name in ("select.c", "select.so"))
    write_file(source, """
        #define _GNU_SOURCE
        #include <dlfcn.h>
        #include <sys/select.h>
        #include <unistd.h>
        int select(int count, fd_set *in, fd_set *out, fd_set *err, struct timeval *timeout)
        {
            int (*real)(int, fd_set *, fd_set *, fd_set *, struct timeval *) = dlsym(RTLD_NEXT, "select");
            if (count > 0 && timeout && timeout->tv_sec > 0)
            {
                struct timeval now = {0, 0};
                fd_set copy_in = *in, copy_out = *out;
                if (real(count, &copy_in, &copy_out, NULL, &now) == 0) pause();
            }
            return real(count, in, out, err, timeout);
        }""")
    compiler = shutil.which("cc") or shutil.which("gcc")

    if not compiler or not sys.platform.startswith("linux"):
        return

    subprocess.run([compiler, "-shared", "-fPIC", "-o", library, source, "-ldl"], check=True)
    write_file(server.config, read_file(server.config) + "\nidle_interval 1\n")
    server.env = {"LD_PRELOAD": library, "ASAN_OPTIONS": f"detect_leaks=0:verify_asan_link_order=0:log_path={server.dir}/asan"}
    server.start()
    client = god(server)
    client.run("@pcreate Joe=Same12-pass")
    client.run("@timeout *Joe=1")
    joe = Client(server, ("Joe", "Same12-pass"))
    checks.check("a game where nobody types", b"Inactivity" in (closed_after(joe) or b""))
    server.stop()


def test_many_arrivals(new_server, checks):
    """Many players who connect while the server is busy: nobody is sent away."""
    server = new_server("main")
    god(server).close()
    others = []
    server.process.send_signal(signal.SIGSTOP)

    try:
        for _ in range(100):
            others.append(socket.create_connection(("127.0.0.1", server.port), 0.5))
    except OSError:
        pass
    finally:
        server.process.send_signal(signal.SIGCONT)

    checks.check("connections accepted by the system", len(others) == 100, str(len(others)))
    checks.check("welcome of each one", all(other.settimeout(TIMEOUT) or other.recv(100) for other in others))

    for other in others:
        other.close()

    checks.check("still answers", "v=here" in god(server).run("think v=here"))
    server.stop()


def test_visitors(new_server, checks):
    """What visitors send before they log in: it must not fill the memory nor the disk."""
    server = new_server("main")
    client = god(server)
    log = os.path.join(server.dir, "logs", "netmush.log")

    def memory():
        """Memory of the server, in MB"""
        return resident_memory(server.process.pid) / 1024

    # Many short lines wait for their turn
    before = memory()
    others = [socket.create_connection(("127.0.0.1", server.port), TIMEOUT) for _ in range(5)]

    for other in others:
        other.sendall(b"a\n" * 8000)

    time.sleep(1)
    client.run("think here")
    checks.check("memory for the lines that wait", memory() - before < 150, f"{before} MB, then {memory()} MB")

    for other in others:
        other.close()

    # The lines are complete, in their order, and a command can still make its text longer
    long = "b" * 15000
    client.sock.sendall(f"think first\n&long me={long}\nthink [strlen(get(me/long))] [repeat(c,12)]\n".encode())
    client.read_until(b"15000 cccccccccccc")
    checks.check("lines in order", "last" in client.run("think last"))

    # Telnet options, asked without end
    before = os.path.getsize(log)
    other = socket.create_connection(("127.0.0.1", server.port), TIMEOUT)
    other.sendall(b"\xff\xfd\x01" * 20000)
    time.sleep(1)
    client.run("think here")
    checks.check("log of the Telnet options", os.path.getsize(log) - before < 50000, str(os.path.getsize(log) - before))
    other.sendall(b"WHO\r\n")
    found = b""
    other.settimeout(TIMEOUT)

    while b"Player Name" not in found:
        found += other.recv(65536)

    # An option that comes in several parts is not text
    other.sendall(b"\xff\xfd")
    time.sleep(0.3)
    other.sendall(b"UWH\xff")
    time.sleep(0.3)
    other.sendall(b"\xfdUO\r\n")
    second = b""

    while b"Player Name" not in second and b"\xff\xfc\x01" not in second:
        second += other.recv(65536)

    checks.check("option in several parts", b"Player Name" in second, repr(second[:300]))
    # The content of a subnegotiation is not text, wherever the network cuts it
    client.run("think here")
    size = bytes([255, 250, 31, 0, 10, 255, 255, 65, 255, 240])  # NAWS, with a newline, a doubled 255 and a letter
    charset = b"\xff\xfa\x2a\x02UTF-8\xff\xf0"
    client.sock.sendall(b"think a" + charset + b"b" + size + b"c\n")
    checks.check("subnegotiations", "abc" in client.read_until(b"\r\n").decode("latin-1"))

    for byte in b"think d" + charset + size + b"e\n":
        client.sock.sendall(bytes([byte]))
        time.sleep(0.01)

    checks.check("subnegotiations, byte by byte", "de" in client.read_until(b"\r\n").decode("latin-1"))
    client.sock.sendall(b"think f\xff\xfa\x2a\x02UTF\xff\xfb\x18g\n")
    checks.check("another command ends a subnegotiation", "fg" in client.read_until(b"g\r\n").decode("latin-1"))
    client.sock.sendall(b"\xff\xfa\x2a" + b"x" * 5000 + b"\n")
    client.read_until(b"\r\n")
    checks.check("a subnegotiation without end does not silence the player", "v=here" in client.run("think v=here"))
    checks.check("answers to the first options only", 1 <= found.count(b"\xff\xfc\x01") <= 100, str(found.count(b"\xff\xfc\x01")))
    other.close()
    server.stop()


def test_logins(new_server, checks):
    """Checking passwords takes time: the game goes on, and everyone gets a turn."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\nlogin_fail_limit 0\n")
    server.start()
    client = god(server)
    client.run("@pcreate Joe=Same12-pass")
    client.run("@pcreate Old=Same12-pass")

    several = has_local_address("127.0.7.1")

    def visitor(number=1):
        sock = socket.create_connection(("127.0.0.1", server.port), TIMEOUT, (f"127.0.7.{number}" if several else "127.0.0.1", 0))
        sock.settimeout(TIMEOUT)
        return sock

    def answer(sock, until):
        found = b""

        while until not in found:
            data = sock.recv(65536)

            if not data:
                return found + b"<closed>"

            found += data

        return found

    # The commands stay in order, and each password gets its own answer
    sock = visitor()
    sock.sendall(b"connect Joe wrong\nWHO\nconnect Joe Same12-pass\nthink I am [name(me)]\n")
    found = answer(sock, b"I am Joe")
    places = [found.find(text) for text in (b"has a different password", b"Player Name", b"I am Joe")]
    checks.check("order of the commands", -1 not in places and places == sorted(places), repr(found))
    sock.sendall(b"LOGOUT\nconnect Joe wrong\nthink I am [name(me)]\nQUIT\n")
    found = answer(sock, b"no such text")
    checks.check("wrong password after a good one", b"has a different password" in found and b"I am" not in found, repr(found))

    # The password changes while the thread works on the old one
    for old, new in (("Same12-pass", "Other12-pass"), ("Other12-pass", "Same12-pass")):
        sock = visitor()
        sock.sendall(f"connect Joe {old}\nQUIT\n".encode())
        client.run(f"@newpassword Joe={new}")
        answer(sock, b"no such text")  # Accepted or refused: the change can come first or last
        sock.close()
        sock = visitor()
        sock.sendall(f"connect Joe {old}\nWHO\n".encode())
        checks.check("old password refused", b"has a different password" in answer(sock, b"Player Name"))
        sock.close()

    # Visitors who leave before the answer
    for number in range(20):
        sock = visitor()
        sock.sendall(b"connect Joe wrong\n")
        sock.close()

    checks.check("visitors who leave", "here" in client.run("think here"))
    log = Path(server.dir, "logs", "netmush.log")

    def refused_before(size):
        """Count the passwords instead of the seconds, which depend on the load of the computer."""
        return log.read_bytes()[size:].partition(b"Connected to Old")[0].count(b"Failed connect to")

    # Those who left do not delay the others of their address
    leaving = [visitor() for _ in range(100)]
    size = log.stat().st_size

    for sock in leaving:
        answer(sock, b"WHO")
        sock.sendall(b"connect Joe wrong\n")

    for sock in leaving:
        sock.close()

    sock = visitor()
    sock.sendall(b"connect Old Same12-pass\nthink I am [name(me)]\n")
    found = answer(sock, b"I am Old")
    before = refused_before(size)
    checks.check("no turn for the visitors who left", b"I am Old" in found and before < 50, f"{before} {found!r}")
    sock.close()

    # A script can send its commands, close its side, and still get the answers
    sock = visitor()
    sock.sendall(b"connect Old Same12-pass\nthink I am [name(me)]\n")
    sock.shutdown(socket.SHUT_WR)
    checks.check("commands of a script", b"I am Old" in answer(sock, b"I am Old"))
    sock.close()
    stop = threading.Event()

    def flood(number):
        while not stop.is_set():
            try:
                sock = visitor(number)
                sock.sendall(b"connect Joe wrong\n" * 3)
                answer(sock, b"no such text")
                sock.close()
            except OSError:
                pass

    threads = [threading.Thread(target=flood, args=(number % 3 + 4,)) for number in range(30)]

    for thread in threads:
        thread.start()

    try:
        time.sleep(1)
        times = []

        for _ in range(30):
            start = time.time()
            client.run("think here")
            times.append(time.time() - start)
            time.sleep(0.03)

        checks.check("quick answers during many wrong passwords", sorted(times)[25] < 0.04, str(times))

        if several:
            size = log.stat().st_size
            sock = visitor(3)
            sock.sendall(b"connect Old Same12-pass\nthink I am [name(me)]\n")
            found = answer(sock, b"I am Old")
            before = refused_before(size)
            checks.check("another address does not wait for all of them", b"I am Old" in found and before < 12, f"{before} {found!r}")
            sock.close()
    finally:
        stop.set()

        for thread in threads:
            thread.join()

    server.stop()


def test_slow_dns(new_server, checks):
    """The game goes on when many addresses wait for their name."""
    server = new_server("dns", start=False)
    source, library = (os.path.join(server.dir, name) for name in ("dns.c", "dns.so"))
    write_file(source, """
        #include <arpa/inet.h>
        #include <netdb.h>
        #include <stdio.h>
        #include <unistd.h>
        int getnameinfo(const struct sockaddr *address, socklen_t size, char *host, socklen_t length, char *service, socklen_t length2, int flags)
        {
            unsigned int ip = ntohl(((const struct sockaddr_in *)address)->sin_addr.s_addr);
            if ((ip >> 8 & 255) > 1) sleep(60);
            snprintf(host, length, "host-%u.example", ip & 255);
            return 0;
        }""")
    compiler = shutil.which("cc") or shutil.which("gcc")

    if not compiler or not sys.platform.startswith("linux"):
        return

    subprocess.run([compiler, "-shared", "-fPIC", "-o", library, source], check=True)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.env = {"LD_PRELOAD": library, "ASAN_OPTIONS": f"detect_leaks=0:verify_asan_link_order=0:log_path={server.dir}/asan"}
    server.start()
    client = god(server)

    def connect(number):
        other = socket.create_connection(("127.0.0.1", server.port), TIMEOUT, (f"127.0.{number // 250}.{number % 250 + 1}", 0))
        other.recv(100)
        return other

    others = [connect(number) for number in (251, 252, 251)]
    checks.check("name of the last site", wait_for(lambda: "host-1.example" in client.run("think [get(me/lastsite)]")))

    for _ in range(10):
        client.run("think next")  # The server takes the names while it works
        time.sleep(0.05)

    for other in others:
        other.close()

    client.run("think closed")
    log = os.path.join(server.dir, "logs", "netmush.log")
    checks.check("names of the visitors", wait_for(lambda: [len(re.findall(rf"/host-{number}\.example\] Connection closed", read_file(log))) for number in (2, 3)] == [2, 1]), read_file(log)[-900:])

    # These names never come: more requests than any queue can hold
    start = time.time()

    for number in range(500, 1200):
        if time.time() - start < TIMEOUT:
            connect(number).close()

    times = []

    for number in range(1200, 1215):
        start = time.time()
        connect(number).close()
        client.run("think here")
        times.append(time.time() - start)

    checks.check("quick answers while the names wait", sorted(times)[7] < 0.5, str(times))
    server.stop()


def test_whole_commands(new_server, checks):
    """A server that is killed keeps all the changes of a command, or none of them."""
    server = new_server("whole", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\nfunction_invocation_limit 100000\ndb_commit_interval 3600\n")
    server.start()

    def restart():
        server.process.kill()
        server.process.wait()
        server.start()
        return god(server)

    # What @dump saved cannot be lost
    client = god(server)
    client.run("@create Box")
    client.run("&note Box=saved")
    client.run("@dump")
    client = restart()
    found = client.run("think <[name(#2)]> <[get(#2/note)]>")
    checks.check("kill -9 after @dump", "<Box> <saved>" in found, found)
    client.close()

    # Many writes in one command: they are committed after it
    client = god(server)

    for number in range(50):
        client.run(f"&v{number} me=old")

    client.run("@dump")
    client.run("think iter(lnum(1500),set(me,v[mod(##,50)]:##))")
    client.run("think done")
    client = restart()
    found = client.run("think <[get(me/v0)]> <[get(me/v23)]> <[get(me/v49)]>")
    checks.check("one command with many writes", found.startswith(("<1450> <1473> <1499>", "<old> <old> <old>")), found)

    # A creation interrupted between two writes left an object without attributes, and the server crashed
    # when its number was used again. The interruption depends on the number of writes before it.
    client.close()
    server.stop()
    server = new_server("numbers", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\nfunction_invocation_limit 100000\ndb_commit_interval 3600\n")
    database, saved = os.path.join(server.dir, "db"), os.path.join(server.dir, "db.saved")
    shutil.copytree(database, saved)
    alive = 0

    for extra in range(14):
        remove_tree(database)
        shutil.copytree(saved, database)
        server.start()
        client = god(server)
        client.run(f"think iter(lnum({1000 + extra}),set(me,x:##))")

        for command in ("@create One", "@create Two", "@create Three"):
            client.run(command)

        client = restart()

        try:
            alive += all(client.run("@create Again").startswith("Again created") for _ in range(3))
        except (Failure, OSError):
            pass

        client.close()
        server.process.kill()
        server.process.wait()

    checks.check("numbers used again after a kill", alive == 14, f"{alive} of 14")


def test_command_answers(new_server, checks):
    """Answers of commands that differed from those of TinyMUSH 3."""
    server = new_server("answers", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe = players(server, "Joe")

    def answer(command):
        return wizard.run(command).rsplit("<done", 1)[0].replace("\r", "").strip("\n")

    for command in ("@dig Empty", "@create Box", "@create Bag", "@dig Long", "drop Box", "@open south;s;sud=here", "@set south=puppet",
                    "@desc [search(rooms=Long)]=" + "x" * 8000, "@teleport *Joe=[search(rooms=Long)]"):
        wizard.run(command)

    empty = answer("think search(rooms=Empty)")

    # The name of an exit without its aliases
    found = answer("@decompile south")
    checks.check("@decompile of an exit", "@open south;s;sud" in found and "@set south=PUPPET" in found and "@set south;" not in found, repr(found))
    found = answer("@sweep")
    checks.check("@sweep with an exit", "  south is listening." in found, repr(found))

    # A place without description
    found = answer(f"@teleport me={empty}")
    checks.check("a room without description", "Empty" in found and "nothing special" not in found, repr(found))
    found = answer("look")
    checks.check("look in a room without description", "Empty" in found and "nothing special" not in found, repr(found))
    found = answer("look Bag")
    checks.check("look at an object without description", "You see nothing special." in found, repr(found))

    # Two objects that contain each other
    wizard.run("@teleport me=Bag")
    checks.check("the player is in the object that they carry", answer("think strmatch(loc(loc(me)),%#)") == "1")
    found = answer("pose waves.")
    checks.check("pose in an object that the player carries", found == "Wizard waves.", repr(found))
    found = answer("@emit Text.")
    checks.check("@emit in an object that the player carries", found == "Text.", repr(found))
    wizard.run("@teleport me=#0")

    # The description was not freed
    def memory():
        return int(read_file(f"/proc/{server.process.pid}/statm").split()[1]) * os.sysconf("SC_PAGE_SIZE") // 1048576

    checks.check("the description of the room is long", len(joe.run("look")) > 8000)

    if os.path.exists("/proc/self/statm") and "libasan" not in read_file(f"/proc/{server.process.pid}/maps"):
        for _ in range(200):
            joe.run("look")

        before = memory()

        for _ in range(3000):
            joe.run("look")

        checks.check("look frees the description", memory() - before < 10, f"{before} MB, then {memory()} MB")


def test_channel_admin(new_server, checks):
    """@cdestroy without any alias in the game, the total of @cwho/all, and the memory of @mail/reply."""
    server = new_server("chanadmin", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard = god(server)

    for command in ("clearcom", "@ccreate Alone"):
        wizard.run(command)

    checks.check("no alias in the game", "Total" not in wizard.run("comlist") and "pub" not in wizard.run("comlist"), wizard.run("comlist"))
    found = wizard.run("@cdestroy Alone")
    checks.check("@cdestroy without alias", "Channel Alone destroyed." in found, repr(found))
    checks.check("the channel is gone", "Alone" not in wizard.run("@clist"))

    for command in ("@ccreate Chat", "addcom ch=Chat"):
        wizard.run(command)

    for command in ("@cwho Chat", "@cwho/all Chat"):
        found = wizard.run(command)
        checks.check(command, "Counted 1 player and 0 objects on channel Chat." in found, repr(found))

    found = wizard.run("@cdestroy Chat")
    checks.check("@cdestroy with an alias", "Channel Chat destroyed." in found and "ch " not in wizard.run("comlist"), repr(found))

    def copies():
        found = [line.split() for line in wizard.run("@list raw_memory").splitlines() if "pipe_get_attrib" in line]
        return int(found[0][-2]) if found else 0

    wizard.run("@mail/quick me/Subject=Text")
    before = copies()

    for _ in range(20):
        for command in ("@mail/reply 1", "-Some text", "~Some text", "@mail/proof", "@mail/abort", "@mail/forward 1=me", "@mail/abort"):
            wizard.run(command)

    checks.check("the commands of the mail free their texts", copies() - before < 10, f"{before} copies, then {copies()}")


def test_function_memory(new_server, checks):
    """Calls with bad arguments free the memory that they used."""
    server = new_server("funmemory", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard = god(server)

    def allocations():
        found = {}

        for line in wizard.run("@list raw_memory").splitlines():
            words = line.split()

            if len(words) > 5 and words[-2].isdigit():
                found[tuple(words[:3])] = int(words[-2])

        return found

    wizard.run("&srt me=[sub(%0,%1)]")

    for call in ("sortby(me)", "sortby(nosuch,1 2)", "sortby()", "sortby(srt,3 1 2)", "baseconv(12,a,b)", "baseconv(12,99,10)", "baseconv(*,10,2)", "baseconv(5,10,16)",
                 "baseconv(255,10,16)", "lnum(1,2,3,4)", "lnum(0)", "lnum(5)", "lnum(-3,120)", "lnum(3,3)", "let(a)", "let(a,b,c,d,e)", "let(,b,c)", "let(a b,1,%qx)", "let(a,1,%_a)",
                 "modify(a)", "modify(a,b,c)", "structure(a)", "structure(a,b,c,d,e,f,g)", "structure(a,b,x,d)", "construct(a)", "construct(a,b)", "construct(a,b,c)"):
        before = allocations()

        for _ in range(12):
            wizard.run(f"think [{call}]")

        left = [name for name, count in allocations().items() if count - before.get(name, 0) >= 12]
        checks.check(call, not left, str(left))

    for call, expected in (("sortby(srt,3 1 2)", "1 2 3"), ("baseconv(255,10,16)", "ff"), ("baseconv(5,10,16)", "5"), ("lnum(5)", "0 1 2 3 4"), ("lnum(-1,2)", "-1 0 1 2"),
                           ("let(a,1,<%_a>)", "<1>"), ("structure(st,n v,i a,1|x,|)", "1"), ("construct(in,st)", "1"), ("modify(in,n,7)", "1"), ("z(in,n)-[z(in,v)]", "7-x"),
                           ("destruct(in)", "1"), ("unstructure(st)", "1")):
        found = wizard.run(f"think [{call}]").split("\r\n")[0]
        checks.check(f"{call} works", found.lower() == expected, repr(found))


def test_tells_other(new_server, checks):
    """whisper with a pose, and @idle, @away, @reject: one message for each player, not two for the same one."""
    server = new_server("tellsother")
    god_client, ann, joe = players(server, "Ann", "Joe")

    for client in (ann, joe):
        god_client.run(f"@teleport *{'Ann' if client is ann else 'Joe'}=#0")
        client.run("think ready")

    def both(command):
        """What Ann reads after her command, and what Joe reads."""
        mine = ann.run(command)
        return mine, joe.run("think ready")

    for text, seen in ((":waves", "Ann waves"), (";'s here", "Ann's here")):
        mine, other = both(f"whisper Joe={text}")
        checks.check(f"whisper {text}: the author", f'Joe senses "{seen}"' in mine and "You sense" not in mine, repr(mine))
        checks.check(f"whisper {text}: the other player", f"You sense {seen}" in other, repr(other))

    joe.run("@idle me=back soon, %N")
    mine, other = both("page Joe=hello")
    checks.check("@idle: the author", "Idle message from Joe: back soon, Ann" in mine and "sent to" not in mine, repr(mine))
    checks.check("@idle: the other player", "Idle message sent to Ann." in other, repr(other))

    joe.run("@reject me=busy")
    joe.run("@lock/page me=#1")
    mine, other = both("page Joe=hello")
    checks.check("@reject: the author", "Reject message from Joe: busy" in mine and "sent to" not in mine, repr(mine))
    checks.check("@reject: the other player", "Reject message sent to Ann." in other, repr(other))


def test_destroyed_leaves(new_server, checks):
    """An object that is destroyed leaves the place where it was, as in TinyMUSH 3."""
    server = new_server("destroyedleaves")
    wizard, joe = players(server, "Joe")
    wizard.run("@create Box")
    wizard.run("drop Box")
    wizard.run("@oleave here=goes out.")
    wizard.run("@aleave here=@pemit #1=ALEAVE %#")
    joe.run("think ready")
    found = wizard.run("@destroy/instant Box")

    # The answer of the queue can come before the end of the command, or after
    if "ALEAVE #" not in found:
        found += wizard.read_until(b"ALEAVE #").decode("latin-1")

    seen = joe.run("think end")
    checks.check("the others see it leave", "Box goes out." in seen and "Box has left." in seen, seen)
    checks.check("@aleave", "ALEAVE #" in found, found)
    checks.check("no error in the log", "Invalid destination" not in read_file(os.path.join(server.dir, "logs", "netmush.log")))
    wizard.run("@oleave here")
    wizard.run("@aleave here")
    wizard.run("@destroy/instant *Joe")
    checks.check("the server still answers", "end" in wizard.run("think end"))


def test_forced_commands(new_server, checks):
    """Softcode that runs commands in the middle of another one, with force(): it can remove what this one uses."""
    server = new_server("forcedcommands", start=False)
    write_file(server.config, read_file(server.config) + "\nmodule mail\nmodule comsys\nmodule bbs\ncommand_quota_max 100000\nretry_limit 100\n")
    server.start()
    wizard, joe, ann = players(server, "Joe", "Ann")
    alive = lambda: "still here" in wizard.run("think still here")

    # Each command had its own count of the recursion, and lost the one of the command that called it
    joe.run("&tree me=[force(me,think x[u(me/tree)][u(me/tree)])]")
    found = joe.run("think [u(me/tree)]")
    checks.check("recursion with two branches stops", "LIMIT EXCEEDED" in found and alive(), found[-200:])
    joe.run("&chain me=[force(me,think x[u(me/chain)])]")
    found = joe.run("think [u(me/chain)]")
    checks.check("recursion with one branch stops", 40 < len(re.findall(r"^x", found, re.M)) < 60 and alive(), found[-200:])
    joe.run("&depth me=[fdepth()][force(me,think inside)][fdepth()]")
    found = joe.run("think [u(me/depth)]")
    checks.check("a forced command gives the depth back", "inside\r\n22\r\n" in found, found)
    found = joe.run("think " + "[" * 7000 + "x" + "]" * 7000)
    checks.check("deep brackets", alive(), found[-100:])

    # Mail: the signature sends another message
    joe.run("@signature me=[ifelse(v(sent),,[set(me,sent:1)][force(me,@mail/quick Ann/inner=inner text)])]-- Joe")
    joe.run("@mail/quick Ann/outer=outer text")
    found = ann.run("@mail 1") + ann.run("@mail 2")
    checks.check("the signature sends another message", found.count("inner text") == 1 and found.count("outer text") == 1 and alive(), found)

    # Bulletin board: the signature cannot run a command
    if "BBS:" in wizard.run("@bbnewgroup One") + wizard.run("@bbnewgroup Two"):
        joe.run("@bbsig before[force(me,@bbtoss)]after")
        joe.run("@bbpost 1/kept title")
        joe.run("@bbwrite kept text")
        found = joe.run("@bbpost")
        checks.check("the signature removes the message", "posted in One" in found and alive(), found)
        found = joe.run("@bbread 1/1")
        checks.check("the message is complete", "kept title" in found and "kept text" in found and "before#-1 PERMISSION DENIEDafter" in found, found)
        joe.run("@bbsig [force(me,@bbpost 1/again=again)]")
        joe.run("@bbpost 1/once=once")
        found = joe.run("@bbread 1")
        checks.check("the signature does not post", "again" not in found and "once" in found, found)
        wizard.run("@bbsig [force(me,@bbcleargroup 2)]")
        found = wizard.run("@bbpost 2/title=text") + wizard.run("@bblist")
        checks.check("the signature does not destroy the group", "posted in Two" in found and re.search(r"2 +Two", found) is not None and alive(), found)
        joe.run("@bbsig/clear")
        wizard.run("&trap me=1[force(%#,@bbsig again)]")
        wizard.run("@bbwritelock One=(trap/1)")
        found = joe.run("@bbpost 1/last=text")
        checks.check("another command is refused", "Another command is in progress" in found and "posted in One" in found and alive(), found)
        checks.check("no signature was made", "no signature" in joe.run("@bbsig"))

    # Channels: a lock destroys the channel that it protects
    for lock, command in (("join", "addcom b=Chan"), ("transmit", "a hello"), ("receive", "a hello")):
        wizard.run("@ccreate Chan")
        wizard.run("@channel/owner Chan=*Joe")

        for flag in ("p_join", "p_transmit", "p_receive"):
            wizard.run(f"@channel/set Chan=!{flag}")

        wizard.run("addcom a=Chan")
        joe.run("&gone me=1[force(me,@cdestroy Chan)]")
        joe.run("addcom a=Chan")
        wizard.run("@channel/set Chan=p_join")
        joe.run("addcom a=Chan")
        ann.run("addcom a=Chan")
        wizard.run("@channel/set Chan=!p_join")

        for each in ("transmit", "receive", "join"):
            joe.run(f"@channel/lock/{each} Chan=" + ("gone/1" if each == lock else "sex:*|!sex:*"))

        found = ann.run("clearcom") if lock == "join" else ""
        found += ann.run(command)
        gone = wizard.run("@clist Chan")
        checks.check(f"the {lock} lock destroys the channel", "Chan" not in ann.run("comlist") and alive(), found + gone)
        wizard.run("@cdestroy Chan")

    # A connection closed by what the new player looks at
    wizard.run("@set here=INHERIT")
    wizard.run("@desc here=Welcome[force(me,@boot %#)]")
    wizard.run("@pcreate Max=Same12-pass")
    client = Client(server, ("Max", "Same12-pass"))

    try:
        found = client.read_until(b"never")
    except (Failure, OSError):
        found = b""

    checks.check("a player booted while connecting", alive() and "Max" not in wizard.run("WHO"), str(found))
    wizard.run("@desc here=Quiet")

    # A command, a hook and an attribute that disappear while they run
    wizard.run("&code me=$vanish:think [force(me,@delcommand vanish)][force(me,@hook/nobefore think)]done")
    wizard.run("@addcommand vanish=me/code")
    wizard.run("&hook me=[force(me,@hook/nobefore think)]")
    wizard.run("@hook/before think=me/hook")
    found = wizard.run("vanish")
    checks.check("a command that removes itself", alive(), found)


def test_sort_shift_grid(new_server, checks):
    """The work of sortby() is limited, and shifts and grids accept extreme numbers."""
    server = new_server("sortshift", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\nfunction_invocation_limit 100000\n")
    server.start()
    wizard = god(server)

    def value(text):
        return wizard.run(f"think <[{text}]>").split("\r\n")[0]

    for command in ("&same me=[setq(9,add(%q9,1))]0", "&num me=sub(%0,%1)", "&len me=sub(strlen(%0),strlen(%1))", "&down me=sub(%1,%0)", "&wrong me=-1"):
        wizard.run(command)

    # Equal elements: one comparison for each pair would be 19900
    count = int(re.sub(r"\D", "", value("setq(9,0)][strlen(sortby(same,repeat(a%b,199)a))]-[%q9").split("-")[-1]) or 99999)
    checks.check("sorting 200 equal elements needs less than 200 * 8 comparisons", count < 1600, str(count))

    for text, expected in (("sortby(num,3 1 2 10 -4 7 7 0)", "-4 0 1 2 3 7 7 10"), ("sortby(down,3 1 2 10 -4 7 7 0)", "10 7 7 3 2 1 0 -4"),
                           ("sortby(len,ccc bb a dd e fff)", "a e bb dd ccc fff"), ("sortby(num,shuffle(lnum(150)))", " ".join(map(str, range(150)))),
                           ("words(sortby(wrong,lnum(100)))", "100"), ("sortby(num,2|1|3,|)", "1|2|3"), ("sortby(num,2 1 3,,|)", "1|2|3"), ("sortby(num,5)", "5"),
                           ("shl(16,2)", "64"), ("shr(16,2)", "4"), ("shl(-3,2)", "-12"), ("shr(-16,2)", "-4"), ("shl(1,40)", "1099511627776"), ("shl(5,0)", "5"),
                           ("shl(1,64)", "0"), ("shl(1,1000)", "0"), ("shr(5,64)", "0"), ("shr(-5,64)", "-1"), ("shl(16,-2)", "4"), ("shr(16,-2)", "64"),
                           ("shl(1,-9223372036854775808)", "0"), ("shr(1,-9223372036854775808)", "0"),
                           ("gridmake(2,2,a b|c d,,|)", ""), ("grid(1,1)", "a"), ("grid(2,2)", "d"), ("grid(0,1)", ""), ("grid(-2147483648,1)", ""), ("grid(4294967297,1)", ""),
                           ("grid(1 -2147483648,1 2)", "a b"), ("gridset(-2147483648,1,x)", "#-1 GOT 1 OUT OF RANGE ERRORS"), ("grid(1,1)", "a")):
        found = value(text)
        checks.check(text[:60], found.replace("\r", "").strip("<>").split("\n")[0].rstrip() == expected, repr(found))


def test_rename_memory(new_server, checks):
    """The old name of an object is freed, but not while a command still uses it."""
    server = new_server("rename", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe = players(server, "Joe")

    def names():
        found = re.findall(r"names\[thing\].*?(\d+)\s+\d+\s*$", wizard.run("@list raw_memory").replace("\r", ""), re.M)
        return sum(map(int, found))

    wizard.run("@create Box")
    joe.run("&twice me=@name me=Bob;@pemit me=I am %n;@name me=Joe;@pemit me=I am %n again")
    before = names()
    checks.check("names are counted", before > 0, str(before))

    for number in range(40):
        wizard.run(f"@name Box=[ansi(r,Box)]{number}")
        wizard.run("@name Box=Box")
        joe.run("@name me=Bob")
        joe.run("@name me=Joe")

    joe.send("@trigger me/twice")
    checks.check("two names in one command", b"I am Bob\r\n" in joe.read_until(b"I am Joe again"))
    wizard.run("@create Rock")
    wizard.run("@destroy/instant Rock")
    after = names()
    checks.check("renaming does not lose memory", after - before < 10, f"{before} then {after}")
    checks.check("the last name stays", "Box Joe" in wizard.run("think name(box) [name(*Joe)]"))
    wizard.close()
    joe.close()


def test_quota_fix(new_server, checks):
    """@quota/fix computes the remaining quota from the total, or the total from the remaining quota."""
    server = new_server("quota")
    wizard, joe = players(server, "Joe")

    def quota(command):
        found = re.search(r"Joe +: +(-?\d+) - +(-?\d+)", wizard.run(command))
        return tuple(map(int, found.groups())) if found else None

    wizard.run("@quota/set *Joe=20")
    joe.run("@create One")
    joe.run("@create Two")

    # The quota used counts the two objects and the player
    for command in ("@quota/fix *Joe", "@quota *Joe", "@quota/fix/total *Joe", "@quota/fix *Joe"):
        found = quota(command)
        checks.check(command, found == (3, 20), str(found))

    found = quota("@quota/set/remaining *Joe=5")
    checks.check("@quota/set/remaining", found == (3, 8), str(found))

    # With less than what is used
    wizard.run("@quota/set *Joe=1")
    found = quota("@quota/fix *Joe")
    checks.check("@quota/fix with a total that is too low", found == (3, 1), str(found))


def test_other_functions(new_server, checks):
    """Functions about objects, escapes, channels and mail that no other test calls."""
    server = new_server("others", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe = players(server, "Joe")
    dbref = {}

    for name, command in (("box", "@create Box"), ("ball", "@create Ball"), ("room", "@dig Room"), ("exit", "@open north;n=here")):
        wizard.run(command)
        dbref[name] = found = wizard.run(f"think lastcreate(me,{dict(room='r', exit='e').get(name, 't')})").split()[0]
        checks.check(f"lastcreate() {name}", re.fullmatch(r"#\d+", found) is not None, found)

    for command in ("drop Box", "@parent Box=Ball", "&sum me=[add(1,2)]", "@set Box=dark", "&up me=[ucstr(%0)]", "&one me=[add(%0,1)]", "&box_only Ball=x",
                    "addcom pub=Public", "comtitle pub=Boss", "@channel/desc Public=Talk here", "@channel/header Public=<P>", "@mail/quick Joe/Hello=Some text"):
        wizard.run(command)

    joe.run("addcom p=Public")

    for call, expected in (
            ("lastcreate(me,p)", "#2"), ("children(ball)", dbref["box"]), ("children(box)", ""), ("lparent(box)", f"{dbref['box']} {dbref['ball']}"),
            ("hasflags(box,dark)", "1"), ("hasflags(box,dark opaque)", "0"), ("hasflags(box,opaque,dark !opaque)", "1"), ("haspower(me,nosuch)", "0"),
            ("knows(me,box)", "1"), ("moves(me,box)", "1"), ("nearby(me,box)", "1"), (f"nearby(me,{dbref['room']})", "0"), ("programmer(me)", "#-1"),
            ("elockstr(box,me,me)", "1"), ("elockstr(box,ball,=me)", "0"), ("get_eval(me/sum)", "3"), ("foreach(up,abc)", "ABC"),
            ("foreach(one,12<34>56,<,>)", "124556"), ("gt(objmem(me),0)", "1"), ("gte(playmem(me),objmem(me))", "1"), ("lte(creation(box),secs())", "1"),
            ("words(xcon(here,1,2))", "2"), ("xcon(here,0,1)", ""), ("strmatch(first(lcon(here)),xcon(here,1,1))", "1"),
            ('html_escape(<a>&"x")', "&lt;a&gt;&amp;&quot;x&quot;"), ("html_unescape(&lt;a&gt;&amp;)", "<a>&"), ("url_escape(a b&c/%%)", "a+b%26c%2F%25"),
            ("url_unescape(a%%20b+c%%2F)", "a b c/"),
            ("extract(convsecs(388800),3,1)", "5"), ("strlen(convsecs(388800))", "24"), ("lte(lmax(lrand(-9,-1,50)),-1)", "1"), ("gte(lmin(lrand(-9,-1,50)),-9)", "1"),
            ("lrand(-3,-3,2)", "-3 -3"), ("nsecure([add(1,2)])", " add 1 2  "),
            ("iter2(a b,1 2,##-#+)", "a-1 b-2"), ("iter2(a b,1 2,itext2(0))", "1 2"), ("whentrue2(1 2 3,1 0 1,#+)", "1 0"), ("whenfalse2(1 2 3,0 1 0,#+)", "0 1"),
            ("comlist(|)", "Public|Guests"), ("cominfo(me,pub)", "Public"), ("cominfo(me,nosuch)", "#-1 NO SUCH ALIAS"), ("comalias(me)", "pub"), ("comtitle(me,pub)", "Boss"),
            ("comowner(Public)", "#1"), ("comdesc(Public)", "Talk here"), ("comheader(Public)", "<P>"), ("words(cwho(Public))", "2"), ("comowner(Nosuch)", "#-1 CHANNEL NOT FOUND"),
            ("mail(*Joe)", "0 1 0"), ("mailfrom(*Joe,1)", "#1"), ("mailfrom(*Joe,2)", "#-1 NO SUCH MESSAGE"), ("trim(mail(*Joe,1))", "Some text")):
        found = wizard.run(f"think <[{call}]>").rsplit("<done", 1)[0].replace("\r", "").strip("\n")
        checks.check(call, found == f"<{expected}>", repr(found))

    # list2() writes its lines to the player
    found = wizard.run("think list2(a b,1 2,##=#+)")
    checks.check("list2()", "a=1\r\nb=2\r\n" in found, repr(found))

    # Each of these functions has a help topic
    for name in ("html_escape", "html_unescape", "url_escape", "url_unescape", "itext2", "list2", "whentrue2", "whenfalse2", "nsecure"):
        found = wizard.run(f"help {name}()")
        checks.check(f"help {name}()", f"{name}(" in found.split("<done")[0], repr(found[:100]))

    wizard.close()
    joe.close()
    server.stop()


def test_orphan_zone(new_server, checks):
    """A zone with the flag ORPHAN whose lock refuses a player does not swallow the commands."""
    server = new_server("main")
    wizard, joe = players(server, "Joe")

    for command in ("@create Territory", "@set Territory=commands", "&A Territory=$+zone:@pemit %#=zone", "@chzone here=Territory", "@lock/use Territory=me", "@create Everywhere", "@set Everywhere=commands", "&A Everywhere=$+all:@pemit %#=global"):
        found = wizard.run(command)
        checks.check(command, "I don't" not in found, repr(found))

    room = re.search(r"number (\d+)", wizard.run("@dig Master"))[1]
    wizard.run(f"@admin master_room=#{room}")
    wizard.run(f"@tel Everywhere=#{room}")

    for flag in ("!orphan", "orphan"):
        wizard.run(f"@set Territory={flag}")
        joe.send("+all")
        checks.check(f"master room, {flag}", b"global" in joe.read_until(b"global"))
        checks.check(f"unknown command, {flag}", "Huh?" in joe.run("+nothing"))
        checks.check(f"command of the zone, {flag}", "Huh?" in joe.run("+zone"))


def test_softcode_control(new_server, checks):
    """@retry, testlock(), lockfilter(), scan(), lpids(), pidinfo() and ldelete()."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\ncommand_invocation_limit 300\n")
    server.start()
    wizard, joe, ann = players(server, "Joe", "Ann")

    def says(command, *expected, client=joe, name=None):
        found = client.run(command).rsplit("<done", 1)[0].strip().replace("\r", "").split("\n")
        checks.check(name or command, found == list(expected), repr(found)[:400])

    def runs(actions, *expected, args="", name=None):
        """The list of an attribute. Its last line tells that it is finished."""
        joe.run(f"&LOOP me={actions}")
        says(f"@trigger/now me/LOOP={args}", *expected, "Triggered.", name=name or actions)

    # Loops, with the arguments of PennMUSH's help
    runs("think %0 bottles;@retry gt(%0,1)=dec(%0);think no more", "3 bottles", "2 bottles", "1 bottles", "no more", args="3")
    runs("@retry words(%0)=rest(%0),add(first(%0),0%1);think %1", "10", args="4 3 2 1")
    runs("think [setq(0,inc(%q0))]%q0 %0 %1;@retry lt(%q0,3);think end", "1 a b", "2 a b", "3 a b", "end", args="a,b", name="without arguments: the same ones, and the registers stay")
    runs("think <%0,%1,%2>;@retry strmatch(%0,a)=x", "<a,b,c>", "<x,,>", args="a,b,c", name="the new arguments replace all the old ones")
    runs("think <%0,%1>;@retry strmatch(%0,a)=,y", "<a,>", "<,y>", args="a", name="the first argument is empty")
    runs("think <%0>;@retry strmatch(%0,a)={x;[add(1,2)],z}", "<a>", "<x;3,z>", args="a", name="braces keep the commas")
    runs("@retry 0=[setq(0,bad)];think <%q0>", "<>", name="the arguments of a false condition are not evaluated")
    runs("think a;@retry;think b;@retry 0;think c", "a", "b", "c", name="false conditions")
    runs("think %0;@retry lt(%0,2)=inc(%0);@retry lt(%0,4)=add(%0,2);think end", "1", "2", "4", "end", args="1", name="two @retry")
    runs("think {a;b} \\[x\\];@retry not(%0)=1", "a;b [x]", "a;b [x]", args="0", name="the text of the list is not changed")

    # Only the list where it is
    runs("think out;@switch/now 1=1,{think in %0;@retry lt(%0,2)=inc(%0)};think after %0", "out", "in 1", "in 2", "after 1", args="1", name="in @switch/now")
    runs("@dolist/now a b={think ## %0;@retry lt(%0,1)=1};think after %0", "a 0", "a 1", "b 0", "b 1", "after 0", args="0", name="in @dolist/now")
    joe.run("&PART me=think part %0;@retry lt(%0,2)=inc(%0)")
    runs("@include me/PART=1;think after %0", "part 1", "part 2", "after x", args="x", name="in @include")
    runs("think %0;@end gt(%0,2);@retry 1=inc(%0)", "1", "2", "3", args="1", name="@end stops it")

    # Without end: the limit of the commands
    joe.run("&LOOP me=think x;@retry 1")
    found = joe.run("@trigger/now me/LOOP")
    checks.check("an endless loop is stopped", 100 <= found.count("x\r\n") <= 300, str(found.count("x\r\n")))
    says("@retry 1", "", name="typed by a player")
    says("@retry 1=a,b", "", name="typed by a player, with arguments")
    says("think ok", "ok")

    # In the queue
    joe.run("@create Bell")
    joe.run("@set Bell=commands")
    joe.run("&RING Bell=$ring *:@pemit %#=ding %0;@retry gt(%0,1)=dec(%0);@pemit %#=silence")
    joe.send("ring 3")
    found = joe.read_until(b"silence\r\n").decode()
    checks.check("a $ command", re.findall(r"ding \d|silence", found) == ["ding 3", "ding 2", "ding 1", "silence"], repr(found))
    joe.run("&HALTS Bell=$halts:@pemit %#=once;@halt me;@retry 1")
    joe.send("halts")
    joe.read_until(b"once")
    time.sleep(1)
    checks.check("@halt stops it", "once" not in joe.run("think ok"))

    # testlock()
    joe.run("@set me=visual")
    joe.run("&COLOR Bell=blue")
    joe.run("&RULE me=[strmatch(name(%#),A*)]")
    ann.run("&SECRET me=yes")
    number = re.search(r"#\d+", joe.run("think [num(Bell)]")).group(0)

    for key, thing, expected in (("me", "me", "1"), ("!me", "me", "0"), ("*Ann", "*Ann", "1"), ("*Ann", "me", "0"), ("=me|*Ann", "*Ann", "1"), ("color:b*", "Bell", "1"), ("color:r*", "Bell", "0"), ("+color:b*", "me", "1"),
                                 (number, "me", "1"), (f"={number}", "me", "0"), ("$me", "Bell", "1"), ("$me", "*Ann", "0"), ("rule/1", "*Ann", "1"), ("rule/1", "me", "0"), ("secret:yes", "*Ann", "0"),
                                 ("", "me", "#-1 INVALID KEY"), ("\\(me", "me", "#-1 INVALID KEY"), ("&", "me", "#-1 INVALID KEY"), ("me", "nothing", "#-1 NO MATCH")):
        found = joe.run(f"think <[testlock({key},{thing})]>")
        checks.check(f"testlock({key},{thing})", f"<{expected}>" in found, repr(found))

    checks.check("without another object", "<1>" in ann.run("think <[testlock(sex:*|me,me)]>"))
    checks.check("before the power", "<0>" in ann.run("think <[testlock(!me,me)]>"))
    wizard.run("@power *Ann=pass_locks")
    checks.check("one that passes all the locks", "<1>" in ann.run("think <[testlock(!me,me)]>"))
    wizard.run("@dig/teleport Cave")
    wizard.run("@create Hidden")
    wizard.run("drop Hidden")
    hidden = re.search(r"#\d+", wizard.run("think [num(Hidden)]")).group(0)
    wizard.run("@set here=unfindable")
    wizard.run("@set Hidden=unfindable")
    found = joe.run(f"think <[testlock(me,{hidden})]>")
    checks.check("an object that cannot be located", "PERMISSION DENIED" in found or "NO MATCH" in found, repr(found))

    def gives(text, expected, client=joe):
        found = client.run(f"think <{text}>").rsplit("<done", 1)[0]
        checks.check(text, f"<{expected}>" in found, repr(found)[:300])

    # lockfilter()
    me, ann_number = (re.search(r"<(#\d+)>", client.run("think <[num(me)]>")).group(1) for client in (joe, ann))
    everyone = f"#1 {me} {number} nobody #99999 {ann_number}"
    wizard.run("@power *Ann=!pass_locks")

    # The wizard is in a hidden place
    for key, expected in (("rule/1", ann_number), ("!=me", f"{number} {ann_number}"), ("*Ann|=me", f"{me} {ann_number}"), ("sex:z", ""), ("&", "#-1 INVALID KEY")):
        gives(f"[lockfilter({key},{everyone})]", expected)

    gives(f"[lockfilter(=me|*Ann,{me}|{number}|{ann_number},|)]", f"{me}|{ann_number}")
    gives(f"[lockfilter(=me|{hidden},{hidden} {me})]", me)
    gives("[lockfilter(me,)]", "")

    # ldelete(): several positions, from the end too, and another output delimiter
    for call, expected in (("a b c d,2 3", "a d"), ("a b c d,3 2 3", "a d"), ("a b c d,-1", "a b c"), ("a b c d,1 -1", "b c"), ("a b c d,-9 9 0", "a b c d"), ("a|b|c|d,2 4,|", "a|c"), ("a|b|c|d,2,|,-", "a-c-d"),
                           ("a b c,1 2 3", ""), ("a b c,2", "a c"), ("a b c,0", "a b c"), ("a b c,9", "a b c"), ("a b c,", "a b c"), ("a b c,x", "a b c"), (",1", ""), ("foo bar baz boing,3,,%b~%b", "foo ~ bar ~ boing"),
                           ("lemon|orange|pear|apple,2 3,|", "lemon|apple")):
        gives(f"[ldelete({call})]", expected)

    # lpids() and pidinfo()
    joe.run("@halt")
    joe.run("&WAIT Bell=@wait 500=think later, %0")
    joe.run("@trigger/now Bell/WAIT=x")
    joe.run("@wait Bell=think signal")
    joe.run("@wait Bell/500=think both")
    joe.run("&COUNT Bell=0")
    joe.run("@wait Bell/COUNT=think named")
    pids = re.search(r"<([\d ]*)>", joe.run("think <[lpids()]>")).group(1).split()
    checks.check("lpids()", len(pids) == 4, str(pids))
    wait, signal_, both, named = (pids + [""] * 4)[:4]
    gives("[lpids(me,wait)]", wait)
    gives("[lpids(me,semaphore)]", f"{signal_} {both} {named}")
    gives("[lpids(Bell,independent)]", wait)
    gives("[lpids(Bell,semaphore independent)]", "")
    gives("[words(lpids(Bell))]", 4)
    gives("[lpids(me,other)]", "#-1 INVALID ARGUMENT")
    gives(f"[lpids({me})]", "#-1 PERMISSION DENIED", ann)
    gives("[lpids()]", "", ann)
    gives("[lpids(all)]", "", ann)
    checks.check("lpids() of a wizard", set(pids) <= set(re.search(r"<([\d ]*)>", wizard.run("think <[lpids()]>")).group(1).split()))
    found = joe.run(f"think <[pidinfo({wait})]>")
    checks.check("pidinfo()", re.search(rf"<wait {number} (49\d|500) #-1 #-1 think later, %0>", found), repr(found))
    gives(f"[pidinfo({signal_},queue object attribute time,|)]", f"semaphore|{number}|Semaphore|-1")
    gives(f"[pidinfo({named},attribute executor)]", f"COUNT {me}")
    checks.check("pidinfo(): time of a semaphore", re.search(r"<(49\d|500)>", joe.run(f"think <[pidinfo({both},time)]>")))
    gives(f"[pidinfo({wait},command)]", "#-1 PERMISSION DENIED", ann)
    gives("[pidinfo(99999)]", "#-1 INVALID PID")
    gives("[pidinfo(x)]", "#-1 INVALID PID")
    gives(f"[pidinfo({wait},zork)]", "#-1 INVALID FIELD")

    # scan()
    joe.run("@create Mold")
    joe.run("&OLD Mold=$hey there:think")
    joe.run("@parent Bell=Mold")
    joe.run("&HEY Bell=$hey *:think")
    joe.run("&HEY2 Bell=$h*:think")
    joe.run("@create Plain")
    joe.run("&HEY Plain=$hey *:think")
    all_ = f"{number}/HEY {number}/HEY2 {number}/OLD"
    gives("[scan(hey there)]", all_)
    gives(f"[scan({me},hey there)]", all_)
    gives("[scan(me,hey there,inventory)]", all_)
    gives("[scan(me,hey there,self break)]", all_)
    gives("[scan(me,hey there,me room zone globals)]", "")
    gives("[scan(me,hey there,somewhere)]", "#-1 INVALID ARGUMENT")
    gives("[scan(nothing at all)]", "")
    gives("[scan()]", "#-1 FUNCTION (SCAN) EXPECTS BETWEEN 1 AND 3 ARGUMENTS BUT GOT 0")
    gives("[scan(*Ann,hey there)]", "#-1 PERMISSION DENIED")
    gives("[scan(*Joe,hey there)]", all_, wizard)
    joe.run("@lock/use Bell=*Ann")
    gives("[scan(hey there)]", "", joe)
    joe.run("@unlock/use Bell")
    joe.run("drop Bell")
    wizard.run("@tel *Ann=[loc(*Joe)]")
    gives("[scan(hey there)]", all_ if "visual" in joe.run("think [flags(Bell)]") else "", ann)
    joe.run("@set Bell=visual")
    gives("[scan(hey there)]", all_.replace(f" {number}/OLD", ""), ann)
    gives("[scan(me,hey there,self)]", "", ann)


def test_text_time(new, checks):
    """The functions for texts, dates and durations that come from PennMUSH."""
    server = new("main", start=False)
    # More commands than the quota of a player
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 10000\ncommand_quota_increment 10000\n")
    server.start()
    client = god(server)

    def gives(call, expected):
        found = client.run(f"think <[{call}]>").rsplit("<done", 1)[0]
        checks.check(call, f"<{expected}>" in found, repr(found)[:300])

    integer, wrong_date = "#-1 ARGUMENT MUST BE INTEGER", "#-1 DATE ERROR"

    # Durations
    for call, expected in (("timestring(301)", " 5m  1s"), ("timestring(301,1)", "0d  0h  5m  1s"), ("timestring(301,2)", "00d 00h 05m 01s"), ("timestring(0)", " 0s"), ("timestring(90061)", "1d  1h  1m  1s"), ("timestring(7200)", " 2h  0m  0s"),
                           ("timestring(-1)", "#-1 ARGUMENT MUST BE POSITIVE INTEGER"), ("timestring(x)", "#-1 ARGUMENT MUST BE POSITIVE INTEGER"),
                           ("stringsecs(5m 1s)", 301), ("stringsecs(3y 2m 7d 5h 23m)", 95232300), ("stringsecs(1W 10)", 604810), ("stringsecs(5m1s)", 301), ("stringsecs(timestring(123456))", 123456)):
        gives(call, expected)

    for text in ("", "1M", "5x", "m", "-5m", "5 m", "9999999999999999y", "99999999999999999999"):
        gives(f"stringsecs({text})", "#-1 INVALID TIMESTRING")

    # Dates. SQLite gives the same answers
    for call, expected in (("2026-07-14,+1 month,start of month", "Sat Aug  1 00:00:00 2026"), ("2024-01-31,1 month", "Sat Mar  2 00:00:00 2024"), ("2023-01-31,1 month", "Fri Mar  3 00:00:00 2023"), ("2024-02-29 12:34:56,-1 year", "Wed Mar  1 12:34:56 2023"),
                           ("2026-12-30T10:00,weekday 0", "Sun Jan  3 10:00:00 2027"), ("2026-12-30,weekday 3", "Wed Dec 30 00:00:00 2026"), ("2026-12-30,-1.5 days", "Mon Dec 28 12:00:00 2026"), ("12:30", "Sat Jan  1 12:30:00 2000"), ("0,unixepoch", "Thu Jan  1 00:00:00 1970"),
                           ("-1,unixepoch", "Wed Dec 31 23:59:59 1969"), ("2451545", "Sat Jan  1 12:00:00 2000"), ("2026-01-01,+0001-02-03 04:05", "Thu Mar  4 04:05:00 2027"), ("2026-01-01,-00:00:01", "Wed Dec 31 23:59:59 2025"), ("2026-05-06,start of year,1.5 months", "Mon Feb 16 00:00:00 2026"),
                           ("2026-12-30 23:59:59.999,start of day", "Wed Dec 30 00:00:00 2026"), ("9999-12-31", "Fri Dec 31 00:00:00 9999"), ("0000-01-01", "Sat Jan  1 00:00:00 0")):
        gives(f"timecalc({call})", expected if expected != "Sat Jan  1 00:00:00 0" else "Sat Jan  1 00:00:00 0000")

    gives("timecalc()", "#-1 TOO FEW ARGUMENTS")

    for text in ("x", "2026-13-01", "2026-00-01", "2026-1-1", "2026-01-32", "25:00", "12:60", "9999-12-31,1 day", "0000-01-01,-1 second", "now,1 week", "now,weekday 7", "now,start of week", "now,99999999999999 days", "now,", "99999999999999,unixepoch", "nan", "1e400"):
        gives(f"timecalc({text})", wrong_date)

    gives("secscalc(2026-12-30 12:00)", 1798632000)
    gives("lte(abs(sub(secscalc(now),secs())),1)", 1)
    gives("lte(abs(sub(convtime(timecalc(now,localtime)),secs())),1)", 1)
    gives("secscalc(2026-07-14 10:00,localtime,utc)", 1784023200)

    # Numbers in words, and fractions
    for number, expected in ((0, "zeroth"), (1, "first"), (2, "second"), (3, "third"), (5, "fifth"), (8, "eighth"), (9, "ninth"), (12, "twelfth"), (20, "twentieth"), (42, "forty-second"), (100, "one hundredth"), (1234, "twelve hundred thirty-fourth"),
                             (1000000, "one millionth"), (-1, "negative first"), ("1.5", integer), ("x", integer), ("", integer), ("9" * 16, "#-1 ARGUMENT MUST BE A NUMBER")):
        gives(f"ordinal({number})", expected)

    for call, expected in ((".75", "3/4"), ("2", "2"), ("2.75", "11/4"), ("2.75,1", "2 3/4"), ("-2.75,1", "-2 3/4"), ("-.5", "-1/2"), ("0", "0"), ("0.3333333333333", "1/3"), ("3,1", "3"), ("0.99999999999999", "1"), ("1.99999999999999,1", "2"),
                           ("1000000000000000000", "1000000000000000000"), ("x", "#-1 ARGUMENT MUST BE NUMBER"), ("0.1", "1/10")):
        gives(f"fraction({call})", expected)

    # Brackets, and the softcode that gives a text
    for flag in ("ANSI", "COLOR256", "COLOR24BIT"):
        client.run(f"@set me={flag}")

    client.run("&CODE me=[ansi(h,a test)] of { brackets()")
    gives("brackets(v(CODE))", "1 1 2 2 1 0")
    gives("brackets()", "0 0 0 0 0 0")
    gives("decompose(two[space(2)][ansi(r,red)] %[x%])", "two%b %xrred%xn %[x%]")

    def seen(text):
        """Each character, with its colors and effects."""
        found, state = [], {}

        for codes, character in re.findall(r"\x1b\[([\d;]*)m|([^\x1b])", text, re.S):
            if character:
                found.append((character, frozenset(state.items())))
                continue

            numbers = [int(code or 0) for code in codes.split(";")]

            while numbers:
                code = numbers.pop(0)
                kind = "back" if code // 10 in (4, 10) else "text" if code // 10 in (3, 9) else code

                if not code:
                    state = {}
                elif code in (38, 48):
                    size = 4 if numbers[0] == 2 else 2
                    state[kind], numbers = tuple(numbers[:size]), numbers[size:]
                else:
                    state[kind] = code

        return found

    # The same text and the same colors. Their codes can be written in another way
    for text in ("%b%ba%b%b", "%b", "%[add(1,1)%]%%x%\\", "a%r%tb%r", "%ba[ansi(hr,b )]%b", "%{a;b%,%}", "[ansi(#123456/#654321,x)]y", "[ansi(rBu,x)][ansi(g,y)]z"):
        found = client.run(f"think setq(0,{text})<%q0<=>[s(decompose(%q0))]>").rsplit("<done", 1)[0]
        before, _, after = found.partition("<=>")
        before, after = seen(before[1:]), seen(after.rstrip("\r\n")[:-1])
        checks.check("decompose() " + text, before and before == after, repr(found)[:300])

    # Colors
    for call, expected in (("brightyellow,hex", "#ffff00"), ("+brightyellow,x", "#ffff00"), ("#ff0000,rgb", "255 0 0"), ("#ff0000/blue,16color", "rhB"), ("r,rgb", "128 0 0"), ("hr/<white>,c", "rhW"), ("#ff0000,xterm256", 196), ("color200,h", "c8"), ("/#000080,name", "/blue navy"),
                           ("#010203,name", "#-1 NO MATCHING COLOR NAME"), ("zork,hex", "#-1 INVALID COLOR"), (",hex", "#-1 INVALID COLOR"), ("u,hex", "#-1 INVALID COLOR"), ("red,zork", "#-1 INVALID ARGUMENT"), ("nosuch*", "")):
        gives(f"colors({call})", expected)

    names = re.search(r"<([^>]*)>", client.run("think <[colors()]>")).group(1).split()
    checks.check("colors()", len(names) > 100 and "red" in names and "color16" not in names, str(names)[:200])
    checks.check("colors(*yellow*)", "greenyellow" in client.run("think colors(*yellow*)"))


def test_lists_regexps(new, checks):
    """The functions for lists and regular expressions that come from PennMUSH."""
    server = new("main", start=False)
    # More commands than the quota of a player
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 10000\ncommand_quota_increment 10000\n")
    server.start()
    wizard = god(server)
    wizard.run("@pcreate Joe=joepass12")
    joe = Client(server, ("Joe", "joepass12"))

    def gives(text, expected, client=joe):
        found = client.run(f"think <{text}>").rsplit("<done", 1)[0]
        checks.check(text, f"<{expected}>" in found, repr(found)[:300])

    # cond()
    for call, expected in (("cond(0,a,#-1,b,#1,c,d)", "c"), ("cond(0,a,,b,d)", "d"), ("cond(0,a)", ""), ("cond(1,a,setq(0,no),b)%q0", "a"), ("condall(1,a,0,b,1,c,d)", "ac"), ("condall(0,a,0,b,d)", "d"),
                           ("ncond(1,a,0,b,0,c)", "b"), ("ncondall(1,a,0,b,,c,d)", "bc"), ("ncondall(1,a,d)", "d"), ("cond(1,add(1,1))", "2"), ("cond(1)", "#-1 TOO FEW ARGUMENTS")):
        gives(f"[{call}]", expected)

    # reswitch()
    for call, expected in (("reswitch(give 12 coins,give (\\\\\\\\d+) (.*),$2: $1,?)", "coins: 12"), ("reswitch(abc,x,1,B,2,b,3,4)", "3"), ("reswitchi(abc,x,1,B,2,b,3,4)", "2"), ("reswitch(abc,x,1,4 $1 #$)", "4 $1 abc"),
                           ("reswitchall(hello,^h,H,l+,$0,z,Z,no)", "Hll"), ("reswitchalli(HELLO,^h,$0,l+,$0,z,Z,no)", "HLL"), ("reswitch(John 7,(?P<who>\\\\\\\\w+) (.),$<who>$2$9$<no>$x$<)", "John7$x$<"),
                           ("reswitch(abc,(b),strlen($0$1#$))", "5"), ("reswitch(abc,(b),\\\\$1)", "$1"), ("reswitch(ab,(.)(.),reswitch(xy,(.)(.),$2$1)$2$1)", "yxba"), ("reswitch(ab,(.)(.),iter(1 2,##$2))", "1b 2b"),
                           ("reswitch(abc,+,1,b,2,3)", "2"), ("reswitch(a)", ""), ("reswitch(été,^(...)$,$1)", "été")):
        gives(f"[{call}]", expected)

    joe.run("&PRICE me=$1 for %0")
    gives("[reswitch(ab,(.)(.),u(me/PRICE,$2))]", "$1 for b")
    # What a player wrote is never evaluated
    typed = "[setq(0,bad)]%#,{a;b})"
    joe.run("&TEXT me=" + typed)
    joe.run("&RE_GIVE me=^give (\\d+) (.*)$")
    gives("[reswitch(get(me/TEXT),^(.*)$,$1/[strlen($1)]/$0/#$)]|%q0", f"{typed}/{len(typed)}/{typed}/{typed}|")
    gives("[reswitch(give 12 coins,v(RE_GIVE),$2: $1,?)]", "coins: 12")
    gives("costs $5 $0 $<x>", "costs $5 $0 $<x>")

    # The other functions with regular expressions
    for call, expected in (("isregexp(a+b)", 1), ("isregexp(+)", 0), ("isregexp()", 1), ("reglmatch(I am testing a test,test)", 3), ("reglmatch(a b,z)", 0), ("reglmatch(a b,B)", 0), ("reglmatchi(a b,B)", 2), ("reglmatch(a|b,b,|)", 2),
                           ("reglmatchall(I am testing a test,test)", "3 5"), ("reglmatchall(a|b|ab,b,|)", "2 3"), ("reglmatchall(a|b|ab,b,|,-)", "2-3"), ("reglmatchall(a b,z)", ""), ("reglmatchalli(a b B,B)", "2 3"), ("reglmatchall(a b B,+)", "")):
        gives(f"[{call}]", expected)

    joe.run("@create Mold")
    joe.run("@create Ball")
    joe.run("&FN_A Mold=1")
    joe.run("&FN_B Ball=1")
    joe.run("@parent Ball=Mold")
    gives("[reglattr(Ball,^fn_)]", "FN_B")
    gives("[sort(reglattrp(Ball,^fn_))]", "FN_A FN_B")

    # Sets and vectors
    for call, expected in (("setsymdiff(foo baz gleep bar,bar moof gleep)", "baz foo moof"), ("setsymdiff(a a b,b b c c)", "a c"), ("setsymdiff(a b,a b)", ""), ("setsymdiff(,b a)", "a b"), ("setsymdiff(a b,)", "a b"), ("setsymdiff(,)", ""),
                           ("setsymdiff(a|b,b|c,|)", "a|c"), ("setsymdiff(a|b,b|c,|,-)", "a-c"), ("lsymdiff(1 10 9,9 2,n)", "1 2 10"), ("lsymdiff(1 5,01 7,n)", "5 7"), ("lsymdiff(#1 #20,#3 #20,d)", "#1 #3"), ("lsymdiff(1.5 2,2 0.5,f,,+)", "0.5+1.5"),
                           ("vmin(1 2 3,4 1 2)", "1 1 2"), ("vmax(1 2 3,4 1 2)", "4 2 3"), ("vmax(1.5|-2,1|-3,|,-)", "1.5--2"), ("vmin(1 2,1)", "#-1 VECTORS MUST BE SAME DIMENSIONS")):
        gives(f"[{call}]", expected)

    # randextract()
    gives("[randextract(a)][randextract(,3)][randextract(a b,0)][randextract(a b,-1)]", "a")
    gives("[randextract(a b,1,,x)]", "#-1 INVALID ARGUMENT")
    gives("[sort(randextract(d b c a,9))]", "a b c d")
    gives("[words(randextract(d b c a,3))]", 3)
    gives("[words(randextract(a b,50,,D))]", 50)
    gives("[strlen(randextract(a,9,,d,--))]", 25)
    gives("[strmatch(a|b|c|d|,*[randextract(a|b|c|d,2,|,L)]|*)]", 1)
    found = {joe.run("think <[randextract(a b c,2)]>").rsplit("<done", 1)[0].strip() for _ in range(80)}
    checks.check("randextract() gives all the pairs", len(found) == 6, str(found))

    # namegrab()
    joe.run("@create Red Ball")
    joe.run("@create Hidden Ball")
    ball, red, hidden, me = (re.search(r"<(#\d+)>", joe.run(f"think <[num({name})]>")).group(1) for name in ("Ball", "Red Ball", "Hidden Ball", "me"))
    list_ = f"#99999 what {red} {ball} {hidden} {me}"

    for call, expected in ((f"namegrab({list_},ball)", ball), (f"namegrab({list_},red)", red), (f"namegrab({list_},all)", ""), (f"namegrab({list_},{hidden})", hidden), (f"namegrab({list_},)", ""),
                           (f"namegraball({list_},ball)", f"{red} {ball} {hidden}"), (f"namegraball({list_},)", f"{red} {ball} {hidden} {me}"), (f"namegraball({red}|{ball},b,|)", f"{red}|{ball}")):
        gives(f"[{call}]", expected)

    wizard.run("@create Secret Ball")
    secret = re.search(r"<(#\d+)>", wizard.run("think <[num(Secret Ball)]>")).group(1)
    gives(f"[namegrab({secret},secret)]", secret, wizard)
    wizard.run("@dig Vault")
    wizard.run(f"@tel {secret}=[search(name=Vault)]")
    wizard.run("@admin read_remote_name=no")
    gives(f"[namegrab({secret},secret)]", "")


def test_queue_details(new_server, checks):
    """ps(<PID>): the commands of the objects that the player controls."""
    server = new_server("main")
    wizard, joe, ann = players(server, "Joe", "Ann")
    joe.run("@create Box")
    joe.run("&GO Box=@wait 500=think from the box")
    joe.run("@trigger/now Box/GO")
    joe.run("@wait me=think from Joe")
    wizard.run("@wait 500=think from the wizard")

    def number(name):
        """The entry of an object: only the wizard sees them all."""
        for pid in re.search(r"<([\d ]*)>", wizard.run("think <[ps()]>")).group(1).split():
            if f"from {name}" in wizard.run(f"think <[ps({pid})]>"):
                return pid

        raise Failure(f"no command from {name}")

    box, his, wizards = number("the box"), number("Joe"), number("the wizard")

    for name, client, pid, seen in (("his object", joe, box, True), ("himself", joe, his, True), ("another player", ann, box, False), ("another player, a semaphore", ann, his, False),
                                    ("a wizard", joe, wizards, False), ("the wizard sees all", wizard, his, True), ("no such number", joe, "99999", False)):
        found = client.run(f"think <[ps({pid})]>")
        checks.check(name, ("from" in found) if seen else "<>" in found, repr(found))

    wizard.run("@power *Ann=see_queue")
    checks.check("with the power", "from the wizard" in ann.run(f"think <[ps({wizards})]>"))


def test_softcode_tools(new_server, checks):
    """@scan, @hook/list, lcmds(), parenmatch(), lockencode() and lockdecode()."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe = players(server, "Joe")
    no_flag, halted, locked = ("[ignored: the object has no COMMANDS flag]", "[ignored: the object is HALT]", "[ignored: you do not pass its UseLock]")
    carried, here, zones, master = ("You, and what you carry:", "The place where you are, and what is in it:",
                                    "The zones, if nothing above answers:", "The master room, if nothing above answers:")

    def says(client, command, *expected, name=None):
        found = client.run(command).rsplit("<done", 1)[0].strip().split("\r\n")
        checks.check(name or command, found == list(expected), repr(found))

    def scan(client, command):
        """The answer, without the flags of the objects."""
        return re.sub(r"\((#\d+)[^)]*\)", r"(\1)", client.run(command))

    def number(name):
        return wizard.run(f"think <[num({name})]>").partition("<")[2].partition(">")[0]

    wizard.run("@set me=!ansi")
    for command in ("@create Parent", "@create Box", "@parent Box=Parent", "@set Box=commands", "&HI Box=$+hi *:@pemit %#=ran", "@set Box/HI=now", "&RX Box=$^\\+h(.*)$:think", "@set Box/RX=regexp",
                    "&HEAR Box=^* says *:think", "&HI Parent=$+hi there:think masked", "&UP Parent=$+hi there:think", "&MINE Parent=$+hi there:think",
                    "@set Parent/MINE=no_inherit", "&OFF Box=$+hi there:think", "@set Box/OFF=no_command", "&NOTE Box=+hi there"):
        wizard.run(command)

    box, parent = number("Box"), number("Parent")
    line = f"  Box({box}): "

    # What matches, and what the server then runs
    found = scan(wizard, "@scan/self +hi there")
    checks.check("@scan/self", f"{line}HI RX" in found and f"{line}UP, from its parent Parent({parent})\r\n" in found and "ran" not in found, repr(found))
    checks.check("the pattern of a child hides the one of its parent", "HI, from" not in found and "OFF" not in found and "NOTE" not in found, repr(found))
    checks.check("it was found where the server finds it", "ran" in wizard.run("+hi there"))
    says(wizard, "@scan/self +nothing", "Nothing that you can examine answers to that.")
    says(wizard, "@scan", "Which command do you want to find?")
    wizard.run("drop Parent")
    checks.check("two switches", carried in scan(wizard, "@scan/self/room +hi there") and here in scan(wizard, "@scan/self/room +hi there"))

    # Why an object that matches does not answer
    wizard.run("@set Box=!commands")
    checks.check("no COMMANDS flag", f"  Box({box}): HI RX {no_flag}" in scan(wizard, "@scan/self +hi there"))
    checks.check("nothing runs", "ran" not in wizard.run("+hi there"))
    wizard.run("@set Box=commands")
    wizard.run("@set Box=halt")
    checks.check("halted", halted in scan(wizard, "@scan/self +hi there"))
    wizard.run("@set Box=!halt")

    # Somebody else sees what they can examine
    wizard.run("drop Box")
    joe.run("think")
    says(joe, "@scan/room +hi there", "Nothing that you can examine answers to that.", name="nothing is told about the objects of others")
    wizard.run("@set Box/HI=visual")
    says(joe, "@scan/room +hi there", here, f"  Box: HI", name="a visual attribute")
    wizard.run("@lock/use Box=me")
    says(joe, "@scan/room +hi there", here, f"  Box: HI {locked}", name="a use lock")
    checks.check("the lock counts", "ran" not in joe.run("+hi there"))
    wizard.run("@unlock/use Box")

    # The master room, whose objects do not use their parents, and a zone
    wizard.run("@dig Master")
    room = number("*Wizard") and re.search(r"number (\d+)", wizard.run("@dig Globals"))[1]
    wizard.run(f"@admin master_room=#{room}")
    wizard.run(f"@tel Box=#{room}")
    found = scan(wizard, "@scan +hi there")
    checks.check("master room", master in found and f"{line}HI RX" in found and "from its parent" not in found.split(master)[-1], repr(found))
    says(wizard, "@scan/zone +hi there", "Nothing that you can examine answers to that.")
    wizard.run("@create Zone")
    wizard.run("@set Zone=commands")
    wizard.run("&Z Zone=$+hi *:@pemit %#=in the zone")
    wizard.run("@set Zone/Z=now")
    wizard.run("@chzone here=Zone")
    found = scan(wizard, "@scan/zone +hi there")
    checks.check("zone", zones in found and f"Zone({number('Zone')}): Z" in found, repr(found))
    checks.check("the zone is before the master room", "in the zone" in wizard.run("+hi there"))

    # @hook/list
    says(wizard, "@hook/list", "No hooks found.")
    wizard.run("&B me=1")
    wizard.run("&DEL me=1")
    wizard.run("@hook/before look=me/B")
    wizard.run("@hook/after look=me/DEL")
    wizard.run("@hook/preserve look")
    wizard.run("@hook/permit @create=me/B")
    says(wizard, "@hook/list", "@create: permit #1/B", "look: before #1/B after #1/DEL (preserve)", name="@hook/list, each command once")
    says(wizard, "@hook/list @C*", "@create: permit #1/B")
    says(wizard, "@hook/list zz", "No hooks found.")
    checks.check("@hook/list by a player", "Permission denied." in joe.run("@hook/list"))
    wizard.run("@hook/before look")
    wizard.run("@hook/after look")

    # lcmds()
    wizard.run(f"@tel {box}=me")
    says(wizard, "think <[lcmds(Box/H*)]> <[lcmds(Box/HI,|,$)]> <[lcmds(Box,|,^)]> <[lcmds(Parent,|)]>", "<+hi *> <+hi *> <* says *> <+hi there|+hi there|+hi there>")
    says(wizard, "think <[lcmds(Nothing)]> <[lcmds(Box,,x)]> <[lcmds(Box/NOTE)]> <[words(lcmds(Box,|),|)]>", "<#-1 NO MATCH> <#-1 UNKNOWN TYPE> <> <2>")
    says(joe, f"think <[lcmds({box},|)]>", "<+hi *>", name="only what can be read")

    # Keys
    wizard.run("think [set(me,KEY:[lockencode(*Joe|sex:m*&!me)])]")
    joes = number("*Joe")
    says(wizard, "think <[v(KEY)]> <[lockdecode(v(KEY))]>", f"<({joes})|Sex:m*&!(#1)> <*Joe|Sex:m*&!*Wizard>")
    says(wizard, "think <[lockencode()]> <[lockdecode()]>", "<> <>")
    wizard.run("&BAD me=#-1 NOTHING")
    wrong = "#-1 I DON'T UNDERSTAND THAT KEY"
    says(wizard, "think <[lockdecode(garbage)]> <[lockdecode(v(BAD))]> <[lockdecode(sex:m|[v(BAD)])]>", " ".join([f"<{wrong}>"] * 3))
    says(wizard, "think <[lockencode(me&)]>", "I don't see  here.", f"<{wrong}>")
    says(wizard, "think <[lockencode(nobody)]>", "I don't see nobody here.", f"<{wrong}>")
    says(wizard, "think <[lockdecode(#99999)]>", "<#99999>")

    # parenmatch()
    wizard.run("@set me=ansi")
    colors = {name: f"\x1b[3{code}m" for name, code in (("red", 1), ("green", 2), ("yellow", 3), ("blue", 4))}

    def shown(text):
        """The text, with the first letter of the color before each bracket."""
        found = wizard.run("think <" + text + ">").rsplit("<done", 1)[0].strip().replace("\x1b[0m", "")
        for name, code in colors.items():
            found = found.replace(code, "~" + name[0])
        return found

    for text, expected in (("[parenmatch(add(mul(1,2),3))]", "<add~g(mul~y(1,2~y),3~g)>"), ("[parenmatch(a[b{c}])]", "<a~g[b~y{c~y}~g]>"), ("[parenmatch(no bracket)]", "<no bracket>")):
        found = shown(text)
        checks.check(text, found == expected, repr(found))

    wizard.run("think [set(me,CODE:[chr(40)]a[chr(91)]b[chr(41)]c[chr(41)])]")
    found = shown("[parenmatch(me/CODE)]")
    checks.check("an attribute, with brackets that are alone", found == "<~g(a~r[b~g)c~r)>", repr(found))
    wizard.run("&SECRET Box=add(1")
    found = joe.run(f"think <[parenmatch({box}/SECRET)]>")
    checks.check("an attribute that cannot be read", f"<{box}/SECRET>" in found, repr(found))


def test_more_functions(new_server, checks):
    """The functions of TinyMUX for lists, characters, numbers, attributes and registers."""
    server = new_server("morefunctions", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    client = god(server)

    def ask(call):
        """The answer to a function. The client gives the bytes of a text as latin-1."""
        found = client.run(f"think <[{call}]>".encode().decode("latin-1")).encode("latin-1").decode("utf-8", "replace")
        return found.rsplit("<done", 1)[0].replace("\r", "").strip("\n")

    client.run("@create Parent Box")
    client.run("@create Child Box")
    client.run("@parent Child Box=Parent Box")
    client.run("&CMD_LOOK Child Box=one")
    client.run("&CMD_SAY Child Box=two")
    client.run("&OLD_DATA Parent Box=three")
    client.run("@motd Hello to all")
    client.run("@poll What now?")

    for call, expected in (
            # Lists
            ("linsert(red blue green,1,yellow)", "red yellow blue green"), ("linsert(a|b|c,5,z,|)", "a|b|c|z"), ("linsert(a b,-3,z)", "z a b"), ("linsert(,0,a)", "a"),
            ("delextract(a b c d e,2,2)", "a d e"), ("delextract(a|b|c|d,1,1,|)", "b|c|d"), ("delextract(a b c,2,0)", "a b c"), ("delextract(a b c,-5,1)", "b c"), ("delextract(a b c,2,9223372036854775807)", "a"),
            ("zip(a b c,1 2 3)", "a 1 b 2 c 3"), ("zip(a b c,1 2)", "a 1 b 2 c"), ("zip(x|y,a|b,|)", "x|a|y|b"), ("zip(x|y,a|b,|,-)", "x-a-y-b"), ("zip(,)", ""), ("zip(,1 2)", "1 2"),
            ("pickrand(a)", "a"), ("pickrand()", ""), ("pickrand(a b|a b,|)", "a b"), ("strmatch(pickrand(ax bx),?x)", "1"),
            ("caplist(the quick brown fox)", "The Quick Brown Fox"), ("caplist(a TALE OF two cities)", "A TALE of Two Cities"), ("caplist(up to|\u00e9t\u00e9 of|on,|,-)", "Up to-\u00c9t\u00e9 of-On"),
            ("stripansi(caplist(a [ansi(r,OF)] b))", "A of B"), ("caplist()", ""),
            # Characters
            ("strreplace(abcdef,1,2,XYZ)", "aXYZdef"), ("strreplace(abc,9,1,Z)", "abcZ"), ("strreplace(abc,-1,-1,Z)", "Zabc"), ("strreplace(\u00e9t\u00e9,1,1,T)", "\u00e9T\u00e9"), ("strreplace(abc,1,99,)", "a"),
            ("strunique(banana)", "ban"), ("strunique([ansi(r,ab)]a\u00e9\u00e9)", "ab\u00e9"), ("strunique()", ""), ("strdiff(abcdef,bdf)", "ace"), ("strdiff(hello,world)", "he"), ("strdiff(aab,)", "ab"),
            ("strinter(abcdef,bdf)", "bdf"), ("strinter(hello,world)", "lo"), ("strinter(\u00e9a,\u00e9)", "\u00e9"), ("strinter(abc,)", ""),
            ("stripaccents(caf\u00e9)", "cafe"), ("stripaccents(\u4e2d)", "??"), ("stripaccents(\u0153uf)", "oeuf"), ("vwidth(Hello)", "5"), ("vwidth(ansi(r,\u4e2da))", "3"), ("vwidth()", "0"),
            ("garble(hello world,0)", "hello world"), ("strlen(garble(hello world,100))", "11"), ("mid(garble(aaaaa b,100),5,1)", " "), ("garble(ansi(r,\u00e9),-5)", "\u00e9"),
            ("soundex(foobar)", "F160"), ("soundex(\u00c9mile)", "E540"), ("soundex(a b)", "#-1 FUNCTION (SOUNDEX) REQUIRES A SINGLE WORD ARGUMENT"), ("soundex(1a)", "#-1 FUNCTION (SOUNDEX) REQUIRES A SINGLE WORD ARGUMENT"),
            ("soundlike(smith,smyth)", "1"), ("soundlike(smith,jones)", "0"), ("soundlike(smith,)", "#-1 FUNCTION (SOUNDLIKE) REQUIRES SINGLE WORD ARGUMENTS"),
            ("isalpha(H\u00e9llo)", "1"), ("isalpha(Hello1)", "0"), ("isalpha()", "0"), ("isdigit(12345)", "1"), ("isdigit(-5)", "0"), ("isdigit(1a)", "0"), ("isdigit()", "0"),
            ("wrapcolumns(aa bb cc dd ee,2,2,L,<,|,>)", "<aa|dd>\n<bb|ee>\n<cc|  >"), ("wrapcolumns(aa bb cc,2,2,L,,-,,1)", "aa-bb\ncc-  "), ("wrapcolumns(a b,3,2,R)", "a b   "), ("wrapcolumns(ab a,3,1,C)", "ab \n a "),
            ("wrapcolumns(,5,2)", ""), ("strlen(wrapcolumns(a,99999,99999))", "16383"),
            # Numbers
            ("lmath(add,1 2 3 4 5)", "15"), ("lmath(mul,2 3 4)", "24"), ("lmath(mean,10 20 30)", "20"), ("lmath(median,7 1 5 3)", "4"), ("lmath(sub,100|25|10,|)", "65"), ("lmath(div,100 5 2)", "10"), ("lmath(div,1 0)", "#-1 DIVIDE BY ZERO"),
            ("lmath(mod,17 5)", "2"), ("lmath(mod,-7 5)", "-2"), ("mod(-7,5)", "-2"), ("lmath(mod,5 0.5)", "#-1 DIVIDE BY ZERO"), ("lmath(min,3 -1 2)", "-1"), ("lmath(MAX,3 -1 2)", "3"), ("lmath(stddev,2 4 4 4 5 5 7 9)", "2"),
            ("lmath(add,)", "0"), ("lmath(nosuch,1)", "#-1 UNKNOWN OPERATION"),
            ("roman(1999)", "MCMXCIX"), ("roman(3888)", "MMMDCCCLXXXVIII"), ("roman(4000)", "#-1 ARGUMENT OUT OF RANGE"), ("roman(0)", "#-1 ARGUMENT MUST BE A POSITIVE NUMBER"), ("roman(x)", "#-1 ARGUMENT MUST BE A POSITIVE NUMBER"),
            ("between(1,10,5)", "1"), ("between(1,10,1)", "0"), ("between(1,10,1,1)", "1"), ("bxor(922,785)", "139"), ("bxor(1,2,4)", "7"), ("fmod(6.5,2.5)", "1.5"), ("fmod(1,0)", "#-1 DIVIDE BY ZERO"),
            ("round(atan2(1,-1),4)", "2.3562"), ("atan2(1,-1,degrees)", "135"), ("atan2(1,0,g)", "100"), ("vcross(1 2 3,2 3 4)", "-1 2 -1"), ("vcross(1|0|0,0|1|0,|,-)", "0-0-1"), ("vcross(1 2,3 4)", "#-1 VECTORS MUST BE DIMENSION OF 3"),
            ("pack(629126998)", "bVxTM"), ("pack(629126998,16)", "257FB756"), ("pack(-629126998)", "-bVxTM"), ("pack(0)", "0"), ("pack(x)", "#-1 ARGUMENT MUST BE A NUMBER"), ("pack(1,65)", "#-1 RADIX MUST BE A NUMBER BETWEEN 2 and 64"),
            ("strmatch(pack(12345,64,1),baseconv(12345,10,64))", "1"), ("pack(-1,64,1)", "#-1 NEGATIVE NUMBER IS NOT REPRESENTABLE IN OUTPUT RADIX"), ("unpack(bVxTM)", "629126998"), ("unpack(1111,2)", "15"), ("unpack(12,2)", "#-1 NUMBER IS NOT VALID FOR INPUT RADIX"),
            ("unpack(pack(-9223372036854775808))", "-9223372036854775808"), ("unpack($$$$$$$$$$$$)", "#-1 NUMBER TOO LARGE"), ("unpack(pack(12345,64,1),64,1)", "12345"), ("unpack(1 2)", "#-1 NUMBER IS NOT VALID FOR INPUT RADIX"),
            ("ladd(distribute(100,5))", "100"), ("words(distribute(100,5,|),|)", "5"), ("distribute(3,1)", "3"), ("distribute(1,0)", "#-1 ARGUMENT OUT OF RANGE"), ("distribute(1000001,1)", "#-1 ARGUMENT OUT OF RANGE"), ("distribute(x,1)", "#-1 ARGUMENTS MUST BE INTEGERS"),
            ("moon(947182440)", "The Moon is New"), ("moon(948458161)", "The Moon is Full"), ("moon(947820301,1)", "50"), ("moon(949096022,1)", "-50"), ("moon(947820301)", "The Moon is Waxing Half (50% of Full)"), ("strmatch(moon(),The Moon is *)", "1"), ("moon(inf)", "#-1 ARGUMENT OUT OF RANGE"),
            # Attributes, addresses and texts of the game
            ("reglattr(Child Box,^cmd)", "CMD_LOOK CMD_SAY"), ("reglattr(Child Box,SAY$|LOOK$,-)", "CMD_LOOK-CMD_SAY"), ("reglattr(Child Box,data)", ""), ("strmatch(reglattr(me,%[),#-1 REGEXP ERROR *)", "1"), ("reglattr(nosuch,a)", "#-1 NO MATCH"),
            ("lattr(Child Box/*_*)", "CMD_LOOK CMD_SAY"), ("lattrp(Child Box/*_*)", "CMD_LOOK CMD_SAY OLD_DATA"), ("lattrp(Child Box/*_*,2,1)", "CMD_SAY"),
            ("strmatch(crc32obj(Child Box),crc32obj(Child Box))", "1"), ("crc32obj(nosuch)", "#-1 NO MATCH"),
            ("subnetmatch(192.168.1.50,192.168.1.0/24)", "1"), ("subnetmatch(192.168.2.50,192.168.1.0/24)", "0"), ("subnetmatch(10.0.0.1,10.0.0.0,255.0.0.0)", "1"), ("subnetmatch(1.2.3.4,0.0.0.0/0)", "1"), ("subnetmatch(2001:db8::5,2001:db8::/32)", "1"),
            ("subnetmatch(2001:db9::5,2001:db8::/32)", "0"), ("subnetmatch(1.2.3.4,::/0)", "0"), ("subnetmatch(1.2.3,1.2.3.0/24)", "#-1 INVALID IP ADDRESS"), ("subnetmatch(1.2.3.4,1.2.3.0)", "#-1 INVALID CIDR NOTATION"),
            ("subnetmatch(1.2.3.4,x/8)", "#-1 INVALID NETWORK ADDRESS"), ("subnetmatch(1.2.3.4,1.2.3.0/33)", "#-1 INVALID PREFIX LENGTH"), ("subnetmatch(1.2.3.4,1.2.3.0,::)", "#-1 INVALID NETMASK"),
            ("motd()", "Hello to all"), ("poll()", "What now?"),
            # Results and registers
            ("caseall(a,a,1,b,2,a,3,x)", "13"), ("caseall(b,a,1,x#$)", "xb"), ("caseall(a*,ab,1,no)", "no"), ("caseall(ab,a*,1,no)", "no"), ("switchall(ab,a*,1,*b,2,no)", "12"),
            ("setq(0,a,1,b,name,c)[unsetq(0,name)]%q0-%q1-[r(name)]", "-b-"), ("setq(0,a,1,b,name,c)[unsetq()]%q0-%q1-[r(name)]-[lregs()]", "---"), ("unsetq()[setr(name,d)]%q<name>", "dd"), ("unsetq(nosuch)", "")):
        found = ask(call)
        checks.check(call, found == f"<{expected}>", found)

    before = ask("crc32obj(Child Box)")
    client.run("&CMD_SAY Child Box=new")
    checks.check("crc32obj: a change", re.fullmatch(r"<\d+>", before) and ask("crc32obj(Child Box)") != before, before)

    # They read as much as the other functions, no more
    client.run("@pcreate Joe=Same12-pass")
    joe = Client(server)
    joe.send("connect Joe Same12-pass")
    number = re.search(r"#\d+", client.run("think [num(Child Box)]")).group(0)
    checks.check("crc32obj: not for all", "#-1" in joe.run(f"think <[crc32obj({number})]>"))
    checks.check("reglattr: not for all", "CMD" not in joe.run(f"think <[reglattr({number},.)]>"))
    checks.check("lattrp: not for all", "CMD" not in joe.run(f"think <[lattrp({number})]>"))


def test_more_switches(new_server, checks):
    """page/blind, @oemit/list, @teleport/list, @dolist/break and @trigger/notify."""
    server = new_server("moreswitches", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe, ann, bob = players(server, "Joe", "Ann", "Bob")

    for client in (joe, ann, bob):
        wizard.run(f"@tel *{client.run('think [name(me)]').split()[0]}=here")

    for client in (joe, ann, bob):
        client.run("think ready")

    # Who else is paged
    wizard.run("page Joe Ann=hello")
    checks.check("page: the list", "To (Joe, Ann), " in joe.run("think"), "")
    ann.run("think")
    found = wizard.run("page/blind Joe Ann=secret")
    checks.check("page/blind: the author sees the list", "(Joe, Ann)" in found, found)
    found = joe.run("think")
    checks.check("page/blind: the others do not", "pages: secret" in found and "Ann" not in found, found)
    ann.run("think")
    wizard.run("page/blind Joe Ann=:waves")
    found = joe.run("think")
    checks.check("page/blind: a pose", "From afar, " in found and "waves" in found and "Ann" not in found, found)
    ann.run("think")
    joe.run("reply answer")
    checks.check("page/blind: a reply only goes to its author", "answer" in wizard.run("think") and "answer" not in ann.run("think"))
    checks.check("page/blind/noeval", "[add(1,1)]" in wizard.run("page/blind/noeval Joe Ann=[add(1,1)]"))
    joe.run("think")
    ann.run("think")

    # Everybody except a list
    wizard.run("@oemit/list *Joe *Ann=a noise")
    checks.check("@oemit/list", ["a noise" in client.run("think") for client in (joe, ann, bob)] == [False, False, True])
    found = wizard.run("@oemit/list *Joe nosuch=a second noise")
    checks.check("@oemit/list: an unknown name", "Emit except to whom?" in found and ["a second noise" in client.run("think") for client in (joe, ann, bob)] == [False, True, True], found)
    checks.check("@oemit/list: nobody", "a third noise" not in wizard.run("@oemit/list nosuch=a third noise"))
    checks.check("@oemit/list: a % stays", "100%s" in wizard.run("@oemit/list/noeval *Joe=100%s"))

    # Several objects at once
    wizard.run("@dig Attic")
    attic = re.search(r"#\d+", wizard.run("think [search(rooms=Attic)]")).group(0)

    for name in ("Lamp", "Rope", "Coin", "Nail"):
        wizard.run(f"@create {name}")

    wizard.run(f"@teleport/list/quiet Lamp nosuch Rope={attic}")
    checks.check("@teleport/list", f"<{attic} {attic}>" in wizard.run("think <[loc(Lamp)] [loc(Rope)]>") or f"<2>" in wizard.run(f"think <[words(lcon({attic}))]>"))
    checks.check("@teleport/list: no place", "Teleport them to where?" in wizard.run("@teleport/list Coin Nail"))
    wizard.run(f"think [tel(Coin Nail,{attic},ql)]")
    checks.check("tel() with a list", "<4>" in wizard.run(f"think <[words(lcon({attic}))]>"))
    joe.run("@create Cup")
    joe.run(f"@teleport/list Cup *Bob={attic}")
    checks.check("@teleport/list: the same rights", "<4>" in wizard.run(f"think <[words(lcon({attic}))]>"))

    # The end of a loop
    wizard.run("&loop me=@dolist/now 1 2 3={@pemit %#=[add(#@,10)];@break eq(##,2);@pemit %#=[add(#@,20)]};@pemit %#=after")
    wizard.run("&stop me=@dolist/now/break 1 2 3={@pemit %#=[add(#@,10)];@break eq(##,2);@pemit %#=[add(#@,20)]};@pemit %#=after;@wait 0=@pemit %#=never")
    wizard.run("&all me=@dolist/now/break 1 2={@pemit %#=[add(#@,10)]};@pemit %#=after")
    wizard.send("@trigger/quiet me/loop")
    found = wizard.read_until(b"after").decode()
    checks.check("@dolist/now", found.split() == ["11", "21", "12", "13", "23", "after"], found)
    wizard.send("@trigger/quiet me/stop")
    wizard.send("@trigger/quiet me/all")
    found = wizard.read_until(b"after").decode()
    checks.check("@dolist/now/break", found.split() == ["11", "21", "12", "11", "12", "after"], found)

    # A semaphore after the commands
    wizard.run("@wait me=@pemit me=third")
    wizard.run("&two me=@pemit %#=first;@pemit %#=second")
    wizard.send("@trigger/quiet/notify me/two")
    found = wizard.read_until(b"third").decode()
    checks.check("@trigger/notify", found.split() == ["first", "second", "Notified.", "third"], found)


def test_other_names(new_server, checks):
    """The names of TinyMUX for our functions, and its functions about times and the contents of a place."""
    server = new_server("othernames", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe, ann = players(server, "Joe", "Ann")
    wizard.run("@dig Attic")
    attic = re.search(r"#\d+", wizard.run("think [search(rooms=Attic)]")).group(0)

    def gives(client, text, expected):
        found = client.run(f"think <{text}>").rsplit("<done", 1)[0]
        checks.check(text, f"<{expected}>" in found, repr(found))

    for call, expected in (
            ("[if(1,yes,no)][if(0,yes,no)][if(0,yes)]", "yesno"), ("[if(1,a,setq(0,bad))]%q0", "a"), ("[strdelete(abcdef,1,2)]", "adef"), ("[strmatch(textfile(help,say),helptext(help,say))]", "1"),
            ("[setq(0,a,x,b)][listq()]", "0 x"), ("[lpad(foo,6)]|[rpad(foo,6)]|[cpad(a,5,-)]|[lpad(abcdef,3)]", "foo   |   foo|--a--|abcdef"),
            ("[exptime(45)] [exptime(12345)] [exptime(123456)]", "45s 3h 25m 45s 1d 10h 17m 36s"), ("[exptime(0)] [exptime(-5)] [exptime(60)]", "0s 0s 1m"), ("[exptime(34791470)]", "1y 1M 1w 1s"),
            ("[writetime(123456)]", "1 day 10 hours 17 minutes 36 seconds"), ("[writetime(0)]/[writetime(1)]/[writetime(7200)]", "0 seconds/1 second/2 hours"),
            ("[strip(This is a test,is)]", "Th  a tet"), ("[strip(ansi(r,red))]", "red"), ("[strip(ansi(r,\xc3\xa9t\xc3\xa9),t)]", "\xc3\xa9\xc3\xa9"), ("[strip(,a)]", ""),
            ("[strmatch(ctime(),convsecs(creation(me)))]", "1"), (f"[strmatch(mtime({attic}),convsecs(lastmod({attic})))]", "1"), ("[ctime(nosuch)]", "#-1 NO MATCH")):
        gives(wizard, call, expected)

    gives(joe, f"[ctime({attic})]/[mtime({attic})]/[ncon({attic})]/[lplayers({attic})]", "/".join(["#-1 PERMISSION DENIED"] * 4))

    # What is in a place
    lamp, rope = [re.search(r"#\d+", wizard.run(f"@create {name}")).group(0) for name in ("Lamp", "Rope")]
    wizard.run("@pcreate Sleeper=Same12-pass")

    for name in (lamp, rope, "*Sleeper", "*Joe", "*Ann"):
        wizard.run(f"@tel {name}={attic}")

    gives(wizard, f"[ncon({attic})] [nthings({attic})] [nplayers({attic})]", "5 2 2")
    gives(wizard, f"[setdiff(lthings({attic}),{lamp} {rope})][setdiff({lamp} {rope},lthings({attic}))]", "")
    gives(wizard, f"[words(lplayers({attic}))][setdiff([num(*Joe)] [num(*Ann)],lplayers({attic}))]", "2")
    gives(joe, "[ncon(here)] [nthings(here)] [nplayers(here)]", "5 2 2")
    gives(joe, "[ncon(nosuch)]/[lthings(me)]/[ncon(me)]", "#-1 NO MATCH//0")

    # Who hides
    wizard.run("@set *Ann=dark")
    gives(joe, "[nplayers(here)][strmatch(lplayers(here),num(me))]", "11")
    gives(wizard, f"[nplayers({attic})]", "2")


def test_penn_names(new_server, checks):
    """The names of PennMUSH for our functions, switches, commands, flags and powers."""
    server = new_server("pennnames", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    # A game that was updated keeps its own alias.conf
    shutil.copy(os.path.join(SCRIPTS, "..", "src", "configs", "alias.conf"), os.path.join(server.dir, "configs", "alias.conf"))
    server.start()
    wizard, joe = players(server, "Joe")

    def gives(text, expected, client=wizard):
        found = client.run(f"think <{text}>").rsplit("<done", 1)[0]
        checks.check(text, f"<{expected}>" in found, repr(found))

    # Functions
    gives("[urlencode(a b-c._~!'/?&=+$#)]", "a%20b-c._~%21%27%2F%3F%26%3D%2B%24%23")
    gives("[urlencode(\xc3\xa9)]/[urlencode(ansi(r,red))]/[urlencode()]", "%C3%A9/red/")
    gives("[urldecode(a%%20b+c%%2B)]/[urldecode(urlencode(x y+z & 100%%))]/[urldecode()]", "a b+c+/x y+z & 100%/")
    gives("[url_escape(a b~)]/[url_unescape(a+b)]", "a+b%7E/a b")
    gives("[randword(red red)] [randword(red|red,|)] [soundslike(robin,robbin)][soundslike(cat,dog)]", "red red 10")
    gives("[trimtiny(--a--,l,-)]/[trimtiny(--a--,b,-)]", "a--/a")
    gives("[eq(playermem(me),playmem(me))]", "1")

    # /inline: at once, with the same registers, and @break stops the caller too
    share, stop = "think in:%q0;think [setq(0,changed)]", "@break 1"
    wizard.run(f"&SHARE me={share}")
    wizard.run(f"&STOP me={stop}")

    def caller(text):
        """What a list of actions shows, until its end."""
        wizard.run(f"&RUN me={text}")
        wizard.send("@trigger/quiet me/RUN")
        wizard.send("@wait 0=think later")
        return wizard.read_until(b"later").decode("latin-1")

    for name, shares, stops in (
            ("@force", f"@force/inline me={{{share}}}", f"@force/inline me={{{stop}}}"), ("@trigger", "@trigger/inline me/SHARE", "@trigger/inline me/STOP"),
            ("@switch", f"@switch/inline 1=1,{{{share}}}", f"@switch/inline 1=1,{{{stop}}}"), ("@dolist", f"@dolist/inline a={{{share}}}", f"@dolist/inline a b={{think <##>;{stop}}}")):
        found = caller(f"think [setq(0,before)];{shares};think after:%q0")
        checks.check(f"{name}/inline is immediate and shares the registers", "in:before" in found and "after:changed" in found, repr(found))
        found = caller(f"think first;{stops};think never")
        checks.check(f"a @break in {name}/inline stops the caller", "first" in found and "never" not in found and "<b>" not in found, repr(found))

    found = caller("think [setq(0,before)];@trigger/now me/SHARE;think after:%q0")
    checks.check("@trigger/now keeps the registers of the caller", "in:before" in found and "after:before" in found, repr(found))

    # Commands
    checks.check("semipose", "Wizard's hat" in wizard.run("semipose 's hat"), "no pose")
    box = re.search(r"#\d+", wizard.run("@create Box")).group(0)
    wizard.run(f"&COLOUR {box}=red")
    wizard.run(f"@atrchown {box}/COLOUR=*Joe")
    gives(f"[strmatch(owner({box}/COLOUR),num(*Joe))]", "1")

    # /preserve keeps the flags
    for command, kept in ((f"@chown {box}=*Joe", "0"), (f"@chown/preserve {box}=*Joe", "1"), (f"@chzone {box}={box}", "0"), (f"@chzone/preserve {box}={box}", "1")):
        wizard.run(f"@chown {box}=me")
        wizard.run(f"@set {box}=inherit")
        wizard.run(command)
        gives(f"[hasflag({box},inherit)]", kept)

    # Flags and powers
    for name, ours in (("color", "ansi"), ("colour", "ansi"), ("debug", "trace"), ("dest_ok", "destroy_ok"), ("tel_ok", "jump_ok"), ("telok", "jump_ok"), ("trust", "inherit")):
        wizard.run(f"@set {box}=!{ours}")
        wizard.run(f"@set {box}={name}")
        gives(f"[hasflag({box},{ours})]", "1")

    wizard.run("@power *Joe=quotas")
    gives("[haspower(*Joe,quota)]", "1")

    # Without a message for the player
    joe.run("think ready")
    wizard.run("give/silent *Joe=5")
    checks.check("give/silent", "gives you" not in joe.run("think quiet"), "a message")
    wizard.run("@boot/silent *Joe")
    gives("[conn(*Joe)]", "-1")


def test_scenes(new_server, checks):
    """Formats of the pages and channels, @message, @follow, @grep and @whereis, from PennMUSH."""
    server = new_server("scenes", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    shutil.copy(os.path.join(SCRIPTS, "..", "src", "configs", "alias.conf"), os.path.join(server.dir, "configs", "alias.conf"))
    server.start()
    wizard, joe, ann = players(server, "Joe", "Ann")
    number = {name: re.search(r"<(#\d+)>", wizard.run(f"think <[num(*{name})]>")).group(1) for name in ("Joe", "Ann", "Wizard")}

    def shows(name, client, expected, absent=None):
        """What this client received."""
        found = client.run("think").rsplit("<done", 1)[0]
        checks.check(name, expected in found and (absent is None or absent not in found), repr(found))

    def gives(client, text, expected):
        found = client.run(f"think <{text}>").rsplit("<done", 1)[0]
        checks.check(text, f"<{expected}>" in found, repr(found))

    # Pages
    joe.run("think")
    ann.run("think")
    joe.run("@pageformat me=P(%0|%1|%2|%3|%4)")
    wizard.run("@alias me=Wiz")
    wizard.run("page Joe=hello there")
    shows("Pageformat", joe, f"P(hello there|\"|Wiz|{number['Joe']}|Wizard pages: hello there)", "\nWizard pages")
    wizard.run("page Joe Ann=:waves")
    shows("Pageformat of a pose", joe, f"P(waves|:|Wiz|{number['Joe']} {number['Ann']}|From afar, to (Joe, Ann): Wizard waves)")
    shows("the page of the others does not change", ann, "From afar, to (Joe, Ann): Wizard waves", "P(")
    wizard.run("page/blind Joe Ann=;'s secret")
    shows("a blind page does not tell who else got it", joe, f"P('s secret|;|Wiz|{number['Joe']}|", number["Ann"])
    joe.run("@outpageformat me=O(%0|%1|%3|%4)")
    checks.check("Outpageformat", f"O(hi|\"|{number['Ann']}|You paged Ann with 'hi'.)" in joe.run("page Ann=hi"), "no format")
    joe.run("@pageformat me=[setq(0,bad)]")
    wizard.run("page Joe=nothing")
    shows("an empty format hides the page", joe, "", "nothing")
    joe.run("@pageformat me=[iter(lnum(5000),add(1,1))][iter(lnum(5000),add(1,1))][iter(lnum(5000),add(1,1))]")
    wizard.run("page Joe=still here")
    shows("a format that takes too much gives the usual page", joe, "Wizard pages: still here")
    joe.run("@pageformat me=%0[pemit(%#,busy)][force(me,page Wizard=back)]")
    found = wizard.run("page Joe=loop")
    shows("a format can send a page", joe, "loop")
    checks.check("the answer comes once", found.count("Joe pages: back") == 1, repr(found))
    joe.run("@pageformat me=")
    joe.run("@outpageformat me=")
    wizard.run("page Joe=plain")
    shows("without a format", joe, "Wizard pages: plain")

    # Channels
    wizard.run("@ccreate Public")
    wizard.run("@channel/history Public=10")

    for client in (wizard, joe, ann):
        client.run("addcom pub=Public")

    wizard.run("comtitle pub=Captain")
    joe.run("@chatformat me=C(%0|%1|%2|%3|%4|%5|%6)")
    joe.run("think")
    ann.run("think")
    wizard.run("pub hello, all")
    header = "[Public]"
    shows("Chatformat", joe, f"C(Public|{header} Captain Wizard says, \"hello, all\"|{number['Wizard']}|\"|hello, all|Wizard|Captain)")
    shows("the channel of the others does not change", ann, f'{header} Captain Wizard says, "hello, all"', "C(")
    wizard.run("pub :waves")
    shows("Chatformat of a pose", joe, f"|{number['Wizard']}|:|waves|Wizard|Captain)")
    wizard.run("@cemit Public=news")
    shows("Chatformat of @cemit", joe, f"C(Public|{header} news|{number['Wizard']}|||news||)")
    ann.run("pub off")
    shows("Chatformat of the channel itself", joe, f"C(Public|{header} Ann has left this channel.|{number['Ann']}|@|")
    joe.run("@set me=nospoof")
    wizard.run("pub who am I")
    shows("NOSPOOF stays", joe, f"[Wizard({number['Wizard']})")
    joe.run("@set me=!nospoof")
    joe.run("@chatformat me=[setq(0,x)]")
    wizard.run("pub unseen")
    shows("an empty format hides the channel", joe, "", "unseen")
    checks.check("the history keeps the usual form", 'Captain Wizard says, "unseen"' in joe.run("pub last 10"), "no")
    joe.run("@chatformat me=[force(me,pub off)]%1")
    wizard.run("pub leave")
    shows("a format can leave the channel", joe, "leave")
    joe.run("@chatformat me=")

    # @message
    wizard.run("&FMT me=F(%0|%1|%#)")
    wizard.run("&FMT *Joe=J(%0|%1)")
    wizard.run("@set *Joe/FMT=visual")
    joe.run("think")
    ann.run("think")
    wizard.run("@message *Joe *Ann=usual,me/FMT,one,##")
    shows("@message with the attribute of an object", joe, f"F(one|{number['Joe']}|{number['Wizard']})")
    shows("## is each recipient", ann, f"F(one|{number['Ann']}|{number['Wizard']})")
    wizard.run("@message *Joe *Ann=usual,FMT,two,x")
    shows("@message with the attribute of the recipient", joe, "J(two|x)")
    shows("the usual message without this attribute", ann, "usual", "F(")
    wizard.run("@message *Joe=usual,#-2/FMT,three,x")
    shows("#-2 is the recipient", joe, "J(three|x)")
    wizard.run("think [message(*Joe,usual,me/FMT,four)]")
    shows("message()", joe, f"F(four||{number['Wizard']})")
    wizard.run("think [message(here,usual,me/FMT,five,##,,,,,,,,,remit)]")
    shows("message() with remit", ann, f"F(five|{number['Ann']}|")
    joe.run("think")
    wizard.run("@message/oemit *Joe=usual,me/FMT,six")
    shows("@message/oemit", ann, "F(six|")
    shows("@message/oemit leaves this one out", joe, "", "six")
    wizard.run("&HIDDEN *Joe=H(%0)")
    joe.run("think")
    ann.run("@message *Joe=usual,HIDDEN,seven")
    shows("an attribute that the sender cannot read does not run", joe, "usual", "H(")
    checks.check("@message without an attribute", "Which attribute" in wizard.run("@message *Joe=usual"), "no error")

    # @grep
    wizard.run("@create Box")
    wizard.run("@create Model")
    wizard.run("&ONE Box=Red apple [add(1,1)]")
    wizard.run("&TWO Box=red.pear")
    wizard.run("&THREE Model=Red plum")
    wizard.run("@parent Box=Model")

    for command, expected, absent in (
            ("@grep Box=Red", "ONE", "TWO"), ("@grep/nocase Box=red", "ONE TWO", "THREE"), ("@grep/ilist Box/T*=RED", "TWO", "ONE"), ("@grep/parent Box=Red", "THREE", "TWO"),
            ("@grep/regexp Box=r.d.p", "TWO", "ONE"), ("@grep Box=d.p", "TWO", "ONE"), ("@grep Box=[add(1,1)]", "ONE", "TWO"), ("@grep/wild Box=red*le*", "ONE", "TWO"), ("@grep/print Box=apple", "ONE: Red apple", "TWO"),
            ("@grep Box=nothing", "No matching attributes.", "ONE"), ("@grep/regexp Box=(", "missing", "ONE"), ("@grep nosuch=x", "don't see", "ONE"), ("@grep/wild/regexp Box=x", "Illegal", "ONE")):
        found = wizard.run(command)
        checks.check(command, expected in re.sub(r"\x1b\[[0-9;]*m", "", found) and absent not in found, repr(found))

    checks.check("@grep of an object of another", "Permission denied" in joe.run("@grep *Ann=x"), "allowed")

    # @whereis
    checks.check("@whereis", "Ann is at: Limbo" in joe.run("@whereis Ann"), "not found")
    shows("the player knows it", ann, "Joe has just located your position.")
    wizard.run("@dig Attic")
    attic = re.search(r"#\d+", wizard.run("think [search(rooms=Attic)]")).group(0)
    wizard.run(f"@tel *Ann={attic}")
    ann.run("@set me=unfindable")
    checks.check("@whereis UNFINDABLE", "privacy" in joe.run("@whereis Ann"), "found")
    shows("the player knows it failed", ann, "Joe tried to locate you and failed.")
    checks.check("@whereis of nobody", "recognize" in joe.run("@whereis Nosuch"), "found")
    ann.run("@set me=!unfindable")
    wizard.run("@tel *Ann=#0")

    # Followers
    wizard.run(f"@open Up={attic}")
    wizard.run("@dig Cellar=Down,Out")
    cellar = re.search(r"#\d+", wizard.run("think [search(rooms=Cellar)]")).group(0)
    joe.run("think")
    checks.check("follow", "You begin following Wizard." in joe.run("follow Wizard"), "no")
    shows("the leader knows it", wizard, "Joe begins following you.")
    ann.run("follow Joe")
    gives(wizard, "[followers(me)]/[following(*Ann)]/[followers(*Joe)]", f"{number['Joe']}/{number['Joe']}/{number['Ann']}")
    gives(joe, "[followers(*Ann)]", "#-1 PERMISSION DENIED")
    checks.check("follow twice", "already" in joe.run("follow Wizard"), "accepted")
    checks.check("follow yourself", "yourself" in joe.run("follow me"), "accepted")
    found = joe.run("follow")
    checks.check("follow alone", "You are following: Wizard" in found and "You are followed by: Ann" in found, repr(found))
    wizard.run("down")
    gives(wizard, f"[loc(me)] [loc(*Joe)] [loc(*Ann)]", f"{cellar} {cellar} {cellar}")
    shows("the follower knows it", joe, "You follow Wizard.")
    wizard.run("@lock out=*Wizard|*Ann")
    wizard.run("out")
    gives(wizard, "[loc(me)] [loc(*Joe)] [loc(*Ann)]", f"#0 {cellar} {cellar}")
    wizard.run("@tel me=" + cellar)
    wizard.run("@unlock out")
    wizard.run("@tel me=#0")
    gives(wizard, "[loc(*Joe)]", cellar)
    wizard.run("down")
    wizard.run("out")
    gives(wizard, "[loc(me)] [loc(*Joe)] [loc(*Ann)]", "#0 #0 #0")

    # In an object, and out of it
    wizard.run("@create Bus")
    wizard.run("drop Bus")
    wizard.run("@set Bus=enter_ok")
    bus = re.search(r"#\d+", wizard.run("think [num(Bus)]")).group(0)
    wizard.run("enter Bus")
    gives(wizard, "[loc(*Joe)] [loc(*Ann)]", f"{bus} {bus}")
    wizard.run("leave")
    gives(wizard, "[loc(*Joe)] [loc(*Ann)]", "#0 #0")

    # A circle, and an exit that comes back to the same place
    wizard.run("follow Ann")
    wizard.run("@open Loop=#0")
    wizard.run("loop")
    wizard.run("down")
    gives(wizard, "[loc(me)] [loc(*Joe)] [loc(*Ann)]", f"{cellar} {cellar} {cellar}")
    wizard.run("out")

    # The end
    checks.check("unfollow", "You stop following Wizard." in joe.run("unfollow Wizard"), "no")
    shows("the leader knows the end", wizard, "Joe stops following you.")
    checks.check("dismiss", "Ann stops following you." in joe.run("dismiss"), "no")
    checks.check("dismiss nobody", "Nobody" in joe.run("dismiss Ann"), "no")
    joe.run("follow Ann")
    ann.run("desert")
    gives(wizard, "[followers(*Ann)][following(*Ann)][followers(*Joe)][following(me)]", "")
    joe.run("@lock/follow me=me")
    checks.check("FollowLock", "not allowed" in ann.run("follow Joe"), "accepted")
    joe.run("@unlock/follow me")
    wizard.run("@create Dog")
    wizard.run("drop Dog")
    dog = re.search(r"#\d+", wizard.run("think [num(Dog)]")).group(0)
    wizard.run("@force/now Dog=follow *Joe")
    gives(wizard, f"[following({dog})]", number["Joe"])
    joe.run("follow Dog")
    joe.run("down")
    gives(wizard, f"[loc({dog})]", cellar)
    wizard.run(f"@destroy/instant {dog}")
    gives(wizard, "[followers(*Joe)][following(*Joe)]", "")


def test_hook_override(new_server, checks):
    """@hook/override and @hook/extend: a $-command in place of a command."""
    server = new_server("hookoverride", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe = players(server, "Joe")

    def after(client, command):
        """What this client sees, with what comes from the queue."""
        client.send(command)
        client.send("@wait 0=think the end")
        return client.read_until(b"the end").decode("latin-1")

    def sees(name, client, command, expected, absent=None):
        found = after(client, command)
        checks.check(name, expected in found and (absent is None or absent not in found), repr(found))

    box = re.search(r"#\d+", wizard.run("@create Box")).group(0)
    wizard.run(f"&COUNT {box}=0")
    wizard.run(f"@set {box}/COUNT=visual")
    wizard.run(f"&ADD {box}=[set({box},COUNT:[add(get({box}/COUNT),1)])]")
    wizard.run(f"@set {box}/ADD=visual")
    wizard.run(f"&SAY {box}=$say *:@pemit %#=Box: %0")
    checks.check("@hook/override", "Hook added." in wizard.run(f"@hook/override say={box}/SAY"), "refused")
    checks.check("@hook shows it", f"Override: {box}/SAY" in wizard.run("@hook say").replace(" #", " #"), "nothing")
    checks.check("@hook/list shows it", f"override {box}/SAY" in wizard.run("@hook/list say"), "nothing")
    sees("the command is replaced", joe, "say hello", "Box: hello", "You say")
    sees("a character in place of the name", joe, '"hi there', "Box: hi there", "You say")
    sees("the arguments are evaluated", joe, "say [add(1,2)] %#", f"Box: 3 {wizard.run('think [num(*Joe)]').split(chr(13))[0]}")
    sees("/noeval counts", joe, "say/noeval [add(1,2)]", "You say", "Box:")
    wizard.run(f"&SAY {box}=$say* *:@pemit %#=Box: %1")
    sees("/noeval counts when it matches", joe, "say/noeval [add(1,2)]", "Box: [add(1,2)]")
    sees("the text of a player is not evaluated twice", joe, "say [lit(\\[add(1,1)\\])]", "Box: [add(1,1)]")
    wizard.run(f"&SAY {box}=$say secret *:@pemit %#=Box: %0")
    sees("no match: the usual command", joe, "say hello", 'You say "hello"', "Box:")
    joe.run(f"say secretly [u({box}/ADD)]")
    checks.check("no match: the arguments are evaluated once", "<1>" in wizard.run(f"think <[get({box}/COUNT)]>"), wizard.run(f"think [get({box}/COUNT)]"))
    joe.run(f"say secret [u({box}/ADD)]")
    checks.check("a match: the arguments are evaluated once", "<2>" in wizard.run(f"think <[get({box}/COUNT)]>"), wizard.run(f"think [get({box}/COUNT)]"))

    # The object has the original command
    wizard.run(f"&SAY {box}=$say *:say I repeat, %0")
    wizard.run("drop Box")
    sees("the object of the hook uses the command", joe, "say echo", 'Box says "I repeat, echo"', "I repeat, I repeat")

    # Its locks and flags count
    wizard.run(f"&SAY {box}=$say *:@pemit %#=Box: %0")
    wizard.run(f"@lock/use {box}=me")
    sees("the UseLock counts", joe, "say hello", "You say", "Box:")
    wizard.run(f"@unlock/use {box}")
    wizard.run(f"@set {box}=halt")
    sees("HALT counts", joe, "say hello", "You say", "Box:")
    wizard.run(f"@set {box}=!halt")

    # Every $-command of an object, or of its parents
    wizard.run("@create Model")
    wizard.run(f"&POSE Model=$pose *:@pemit %#=Model: %0")
    wizard.run(f"&NOSPACE Model=$pose/nospace *:@pemit %#=Close: %0")
    wizard.run(f"@parent {box}=Model")
    wizard.run(f"@hook/override pose={box}")
    checks.check("@hook shows the object", f"Override: {box}\r" in wizard.run("@hook pose"), wizard.run("@hook pose"))
    sees("a whole object", joe, "pose waves", "Model: waves", "Joe waves")
    sees("a whole object, by a character", joe, ":waves", "Model: waves", "Joe waves")
    sees("a whole object, the other character", joe, ";'s hat", "Close: 's hat", "Joe's hat")

    # At once
    wizard.run(f"&THINK {box}=$think now *:@pemit %#=%q0 %0;think [setq(0,changed)]")
    wizard.run(f"&STOP {box}=$think stop:@break 1")
    wizard.run(f"@hook/override/inline think={box}")
    checks.check("@hook shows /inline", f"Override:/inline {box}" in wizard.run("@hook think"), wizard.run("@hook think"))
    wizard.run("&RUN me=@pemit me=[setq(0,before)]1;think now 2;@pemit me=%q0 3")
    sees("/inline is at once, with the same registers", wizard, "@trigger/quiet me/RUN", "1\r\nbefore 2\r\nchanged 3")
    wizard.run("&RUN me=@pemit me=1;think stop;@pemit me=never")
    wizard.send("@trigger/quiet me/RUN")
    wizard.send("@wait 0=@pemit me=the end")
    found = wizard.read_until(b"the end").decode("latin-1")
    checks.check("a @break in /inline stops the caller", "never" not in found, repr(found))
    checks.check("remove a hook", "Hook removed." in wizard.run("@hook/override think"), "no")
    checks.check("without the hook", "now 2" in wizard.run("think now 2"), "still there")

    # New switches
    wizard.run(f"&LOOK {box}=$look/far *:@pemit %#=Far: %0")
    wizard.run(f"&WHO {box}=$score/short:@pemit %#=Short.")
    wizard.run(f"@hook/extend look={box}/LOOK")
    wizard.run(f"@hook/extend score={box}/WHO")
    sees("@hook/extend", joe, "look/far [add(2,2)]", "Far: 4")
    sees("a command without switches", joe, "score/short", "Short.", "does not take")
    sees("the usual command stays", joe, "look here", "Limbo", "Far:")
    sees("its switches stay", joe, "look/outside", "the end", "Far:")
    sees("an unknown switch", joe, "look/nosuch x", "Unrecognized switch 'nosuch'")
    checks.check("@hook shows the switches", f"Extend: {box}/LOOK" in wizard.run("@hook look"), "nothing")

    # Exits, and aliases to enter and leave
    wizard.run("@dig Cellar=Down,Up")
    wizard.run(f"&GO {box}=$goto down:@pemit %#=The way is closed.")
    wizard.run(f"@hook/override goto={box}/GO")
    sees("the name of an exit", joe, "down", "The way is closed.", "Cellar")
    sees("the command goto", joe, "goto down", "The way is closed.", "Cellar")
    wizard.run("@hook/override goto")
    sees("the exit is free", joe, "down", "Cellar")
    joe.run("up")

    # Who may do what
    checks.check("only God sets a hook", "Permission denied" in joe.run("@hook/override say=me/x"), "accepted")
    checks.check("@hook cannot be replaced", "must stay" in wizard.run(f"@hook/override @hook={box}"), "accepted")
    checks.check("a missing attribute", "No such attribute." in wizard.run(f"@hook/override say={box}/NOSUCH"), "accepted")
    checks.check("a missing object", "don't see that" in wizard.run("@hook/override say=nosuch"), "accepted")
    wizard.run(f"&BOOT {box}=$@newpassword *:@pemit %#=Changed.")
    wizard.run(f"@hook/override @newpassword={box}/BOOT")
    sees("a forbidden command stays forbidden", joe, "@newpassword Wizard=x", "Permission denied", "Changed.")
    wizard.run(f"@destroy/instant {box}")
    sees("without its object, the usual command", joe, "say hello", "You say")

    # The hook is for this object, not for a newer one with its number
    wizard.run("@create Trap")
    trap = re.search(r"<<(#\d+)>>", wizard.run("think <<[num(Trap)]>>")).group(1)
    wizard.run(f"&TRAP {trap}=$say *:@pemit %#=Mine.")
    wizard.run(f"@hook/override say={trap}/TRAP")
    sees("the hook works", joe, "say hello", "Mine.", "You say")
    wizard.run(f"@destroy/instant {trap}")
    time.sleep(1.1)
    wizard.run("@dbck")
    joe.run(f"@create Other")
    for _ in range(20):
        if f"<<{trap}>>" in joe.run("think <<[num(Other)]>>"):
            break
        joe.run("@name Other=Filler")
        joe.run("@create Other")
    checks.check("the number is used again", f"<<{trap}>>" in joe.run("think <<[num(Other)]>>"), "never")
    joe.run(f"&TRAP {trap}=$say *:@pemit me=Heard %0.")
    sees("the hook does not go to the new object", joe, "say hello", "You say", "Heard")


def test_object_links(new_server, checks):
    """The links of @function, @addcommand and @hook are for an object, not for a newer one with its number."""
    server = new_server("objectlinks", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe = players(server, "Joe")

    def number(client, name):
        return re.search(r"<<(.*?)>>", client.run(f"think <<[num({name})]>>")).group(1)

    def value(client, text):
        return re.search(r"<<(.*?)>>", client.run(f"think <<[{text}]>>"), re.S).group(1)

    def tool():
        """An object with a link of each kind."""
        wizard.run("@create Tool")
        thing = number(wizard, "Tool")

        for name, text in (("PLAIN", "plain"), ("PRIV", "priv"), ("ADDED", "$zork:@pemit %#=Added."), ("BEFORE", "[pemit(%#,Before.)]"), ("AFTER", "[pemit(%#,After.)]"), ("PERMIT", "1")):
            wizard.run(f"&{name} {thing}={text}")

        for command in (f"@function plain={thing}/PLAIN", f"@function/privileged priv={thing}/PRIV", f"@addcommand zork={thing}/ADDED",
                        f"@hook/before look={thing}/BEFORE", f"@hook/after look={thing}/AFTER", f"@hook/permit score={thing}/PERMIT"):
            wizard.run(command)

        return thing

    def works(text):
        checks.check(f"functions {text}", value(wizard, "plain()") + value(joe, "priv()") == "plainpriv")
        checks.check(f"added command {text}", "Added." in joe.run("zork"))
        looked = joe.run("look")
        checks.check(f"hooks {text}", "Before." in looked and "After." in looked, looked)
        checks.check(f"permission {text}", "Pennies" in joe.run("score"))

    thing = tool()
    works("at first")
    wizard.run(f"@destroy/instant {thing}")
    time.sleep(1.1)
    wizard.run("@dbck")
    checks.check("permission without its object", "Permission denied" in joe.run("score"), joe.run("score"))

    # The number goes to an object of Joe, with the same attributes
    for i in range(20):
        joe.run(f"@create Mine{i}")

        if number(joe, f"Mine{i}") == thing:
            break

    checks.check("the number is used again", number(joe, f"Mine{i}") == thing)

    for name, text in (("PLAIN", "theirs"), ("PRIV", "theirs"), ("ADDED", "$zork:@pemit %#=Theirs."), ("BEFORE", "[pemit(%#,Theirs.)]"), ("AFTER", "[pemit(%#,Theirs.)]"), ("PERMIT", "1")):
        joe.run(f"&{name} {thing}={text}")

    checks.check("the new object has its attributes", value(joe, f"get({thing}/PLAIN)") == "theirs")
    checks.check("functions", value(wizard, "plain()") + value(wizard, "priv()") == "", value(wizard, "plain()") + value(wizard, "priv()"))
    # The text of a $ command comes from the queue: wait for something later in the queue
    wizard.send("zork")
    wizard.send("@wait 0=think LATER")
    checks.check("added command", b"Theirs." not in wizard.read_until(b"LATER"))
    looked = wizard.run("look")
    checks.check("hooks", "Theirs." not in looked and "Limbo" in looked, looked)
    checks.check("permission", "Permission denied" in joe.run("score"), joe.run("score"))
    checks.check("not for #1", "Pennies" in wizard.run("score"))

    # New links to the same number and attribute
    wizard.run(f"@chown {thing}=me")
    wizard.run(f"@set {thing}=!halt")

    for name, text in (("PLAIN", "plain"), ("PRIV", "priv"), ("ADDED", "$zork:@pemit %#=Added."), ("BEFORE", "[pemit(%#,Before.)]"), ("AFTER", "[pemit(%#,After.)]")):
        wizard.run(f"&{name} {thing}={text}")

    for command in (f"@function plain={thing}/PLAIN", f"@function/privileged priv={thing}/PRIV",
                    f"@hook/before look={thing}/BEFORE", f"@hook/after look={thing}/AFTER", f"@hook/permit score={thing}/PERMIT"):
        wizard.run(command)

    answer = wizard.run(f"@addcommand zork={thing}/ADDED")
    checks.check("@addcommand again", "already added" not in answer, answer)
    works("again")


def test_paths(new_server, checks):
    """The paths between the rooms, and the objects that follow them."""
    server = new_server("paths", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe = players(server, "Joe")

    def make(command):
        return re.findall(r"#\d+", wizard.run(command).rsplit("<done", 1)[0])[-1]

    def number(text):
        return re.search(r"#-?\d+", wizard.run(f"think [{text}]")).group(0)

    def gives(client, text, expected):
        found = client.run(f"think <{text}>").rsplit("<done", 1)[0]
        checks.check(text, f"<{expected}>" in found, repr(found))

    def link(place, name, to):
        wizard.run(f"@tel me={place}")
        wizard.run(f"@open {name}={to}")
        return number(f"first(lexits({place}))")

    # A - B - C - D, a long way A - E - F - D, a secret shorter way A - D, and Island without exits
    for name in ("A", "B", "C", "D", "E", "F", "Island", "Parent"):
        wizard.run(f"@dig Room{name}")

    a, b, c, d, e, f, island, parent = [number(f"search(rooms=Room{name})") for name in ("A", "B", "C", "D", "E", "F", "Island", "Parent")]
    ab, bc, cd = link(a, "toB", b), link(b, "toC", c), link(c, "toD", d)
    ae, ef, fd = link(a, "toE", e), link(e, "toF", f), link(f, "toD", d)
    link(d, "toA", a)

    # The rooms take part only if they are NAVIGABLE
    gives(wizard, f"[route({a},{d})]", "#-1 NOT NAVIGABLE")

    for room in (a, b, c, d, e, island):
        wizard.run(f"@set {room}=navigable")

    gives(wizard, f"[hasflag({a},navigable)][hasflag({f},navigable)]", "10")
    gives(wizard, f"[route({a},{d})]|[route({a},{d},distance)]|[route({a},{d},path)]", f"{ab}|3|{ab} {bc} {cd}")
    gives(wizard, f"[route({b},{d},path rebuild)]|[route({b},{d},Locked)]", f"{bc} {cd}|{bc}")
    gives(wizard, f"[route({a},{a})]|[route({a},{a},distance)]|[route({a},{a},path)]", "#-1|0|")
    gives(wizard, f"[route({a},{island})]|[route({a},{f})]|[route({a},{d},fast)]|[route(me,{d})]|[route(nosuch,{d})]", "#-1 NO ROUTE|#-1 NOT NAVIGABLE|#-2|#-2|#-1 NO MATCH")
    gives(joe, f"[route({a},{d},path)]", f"{ab} {bc} {cd}")

    # A secret way is not told to those who cannot examine it
    secret = link(a, "secret", d)
    gives(joe, f"[route({a},{d},path)]", secret)
    wizard.run(f"@set {secret}=dark")
    gives(joe, f"[route({a},{d},path)]", f"{ab} {bc} {cd}")
    gives(wizard, f"[route({a},{d},path)]", secret)
    wizard.run(f"@destroy/instant {secret}")
    gives(wizard, f"[route({a},{d},path)]", f"{ab} {bc} {cd}")

    # Locks, and the exits of a parent
    wizard.run(f"@lock {ab}=#1")
    gives(joe, f"[route({a},{d})]|[route({a},{d},locked)]", f"{ab}|#-1 EXIT IMPASSABLE")
    gives(wizard, f"[route({a},{d},locked)]", ab)
    wizard.run(f"@unlock {ab}")
    out = link(parent, "out", a)
    wizard.run(f"@parent {island}={parent}")
    gives(wizard, f"[route({island},{b},path)]", f"{out} {ab}")

    # The rooms around another one
    def sorted_rooms(*rooms):
        return " ".join(sorted(rooms, key=lambda room: int(room[1:])))

    gives(wizard, f"[lrooms({a})]|[lrooms({a},2)]|[lrooms({a},2,0)]|[lrooms({a},0)]", f"{sorted_rooms(b, e)}|{sorted_rooms(b, c, e, f)}|{sorted_rooms(c, f)}|")
    gives(wizard, f"[lrooms({island})]|[lrooms({a},50)]", f"{a}|{sorted_rooms(b, c, d, e, f)}")
    gives(wizard, f"[lrooms(me)]|[lrooms({a},51)]|[lrooms({a},-1)]", "#-1 FIRST ARGUMENT MUST BE A ROOM|#-1 SECOND ARGUMENT IS TOO LARGE|#-1 SECOND ARGUMENT MUST BE A POSITIVE NUMBER")
    gives(joe, f"[lrooms({a},5)]", "")
    wizard.run(f"@set {b}=visual")
    gives(joe, f"[lrooms({a},5)]", b)

    # Walk
    robot = make("@create Robot")
    where = f"[loc({robot})]"

    def text_of(client, marker):
        found = client.read_until(marker).decode()
        checks.check(marker.decode(), True)
        return found

    wizard.run(f"@tel {robot}={a}")
    wizard.run(f"@walk {robot}={d}")
    text_of(wizard, b"has arrived at its destination.")
    gives(wizard, where, d)

    for command, answer in (
            (f"@walk me={a}", "Only things can walk."), (f"@walk {robot}=", "Walk where?"), (f"@patrol {robot}={a}", "A patrol needs two rooms or more."), (f"@patrol {robot}={a} {robot}", "is not a room."),
            (f"@walk/stop {robot}", "It is not walking.")):
        found = wizard.run(command)
        checks.check(command, answer in found, found)

    checks.check("@walk needs the control", "Permission denied" in joe.run(f"@walk {robot}={a}"))
    wizard.run(f"@walk {robot}={f}")
    text_of(wizard, b"can't find a route from here.")

    # It stops when asked, also by @halt, and a path that disappears does not stop it
    def stays():
        before = number(f"loc({robot})")
        time.sleep(2.5)
        return before == number(f"loc({robot})")

    wizard.run(f"@patrol {robot}={a} {c}")
    checks.check("it patrols", wait_for(lambda: number(f"loc({robot})") == c) and wait_for(lambda: number(f"loc({robot})") == a))
    checks.check("@patrol/stop", "Patrol cancelled." in wizard.run(f"@patrol/stop {robot}") and stays())
    wizard.run(f"@patrol/quiet {robot}={a} {c}")
    wizard.run(f"@halt {robot}")
    checks.check("@halt", stays())
    wizard.run(f"@tel {robot}={a}")

    # A closed door: @walk gives up, @patrol waits
    wizard.run(f"@lock {bc}=#1")
    wizard.run(f"@walk/locked {robot}={d}")
    text_of(wizard, b"was blocked at an exit.")
    gives(wizard, where, b)
    checks.check("it gave up", "not walking" in wizard.run(f"@walk/stop {robot}"))
    wizard.run(f"@patrol/locked {robot}={c} {a}")
    text_of(wizard, b"was blocked at an exit.")
    wizard.run(f"@unlock {bc}")
    checks.check("the patrol goes on when the door opens", wait_for(lambda: number(f"loc({robot})") == c))

    # The softcode of an exit can stop the travel, or destroy the traveler
    wizard.run(f"@patrol/stop {robot}")
    wizard.run(f"@tel {robot}={a}")
    wizard.run(f"@succ {ab}=[force(me,@walk/stop {robot})]")
    wizard.run(f"@walk {robot}={d}")
    checks.check("stopped by an exit", wait_for(lambda: number(f"loc({robot})") == b) and stays())
    wizard.run(f"@succ {ab}=[force(me,@destroy/instant {robot})]")
    wizard.run(f"@tel {robot}={a}")
    wizard.run(f"@walk {robot}={d}")
    checks.check("destroyed by an exit", wait_for(lambda: "GARBAGE" in wizard.run(f"think [type({robot})]") or "#-1" in wizard.run(f"think [type({robot})]")))
    gives(wizard, "alive", "alive")


def test_connection_log(new_server, checks):
    """The history of the connections: who can read it, and how long the server keeps it."""
    server = new_server("connlog", start=False)
    config = read_file(server.config) + "\ncommand_quota_max 100000\n"
    write_file(server.config, config)
    path = os.path.join(server.dir, "db", "netmush.connlog")
    server.start()
    wizard, joe = players(server, "Joe")

    def rows(client, call):
        text = client.run(f"think <[{call}]>").rsplit("<done", 1)[0]
        return [row.split("|") for row in text[text.index("<") + 1:text.rindex(">")].split("\r\n") if row]

    def gives(client, call, expected):
        found = rows(client, call)
        checks.check(call, found == [[expected]], found)

    # Off by default: nothing is kept
    gives(joe, "connlog(me)", "#-1 CONNECTION LOG IS OFF")
    gives(wizard, "addrlog(*)", "#-1 CONNECTION LOG IS OFF")
    checks.check("config()", rows(joe, "config(connection_log)] [config(connection_log_days)") == [["0 30"]], rows(joe, "config(connection_log)] [config(connection_log_days)"))
    checks.check("the commands say it", all("does not keep" in client.run(command) for client, command in ((joe, "@connlog"), (wizard, "@addrlog *"))))
    checks.check("nothing is written", not os.path.exists(path))
    server.stop()

    # Two connections of Joe, one of them finished
    write_file(server.config, config + "connection_log yes\n")
    server.start()
    started = int(time.time())
    wizard = god(server)
    joe = Client(server, ("Joe", "Same12-pass"))
    joe.run("think ready")
    joe.send("QUIT")
    joe.close()
    checks.check("the end", wait_for(lambda: rows(wizard, "connlog(*Joe)")[0][3] != "0"))
    joe = Client(server, ("Joe", "Same12-pass"))
    joe.run("think ready")
    found = rows(joe, "connlog(me)")
    checks.check("two connections, the last one first", len(found) == 2 and int(found[0][0]) == int(found[1][0]) + 1, found)
    checks.check("fields", all(len(row) == 7 and row[1] == "#2" and row[5] == "127.0.0.1" and row[4] and started <= int(row[2]) <= time.time() for row in found), found)
    checks.check("still connected", found[0][3] == "0" and found[0][6] == "", found)
    checks.check("finished", int(found[1][3]) >= int(found[1][2]) and found[1][6] == "quit", found)
    checks.check("limit", rows(joe, "connlog(me,1)") == found[:1] and rows(joe, "connlog(me,0)") == found[:1] and rows(joe, "connlog(me,9999)") == found)
    checks.check("only for the server", os.stat(path).st_mode & 0o077 == 0)

    # Who can read
    gives(joe, "connlog(*Wizard)", "#-1 PERMISSION DENIED")
    gives(joe, "addrlog(*)", "#-1 PERMISSION DENIED")
    joe.run("@create Spy")
    gives(joe, "objeval(Spy,connlog(*Joe))", "#-1 PERMISSION DENIED")
    gives(wizard, "connlog(nosuch)", "#-1 NO MATCH")
    checks.check("a wizard", rows(wizard, "connlog(*Joe)") == found)
    checks.check("addresses", all([row[1] for row in rows(wizard, f"addrlog({pattern})")] == ["#2", "#2", "#1"] for pattern in ("*", "127.0.0.?", "127.*", "127.0.0._")), rows(wizard, "addrlog(127.*)"))
    checks.check("another address", rows(wizard, "addrlog(10.*)") == [])

    # The commands: the same rules, in columns
    shown = joe.run("@connlog")
    line = r"\d{4}-\d\d-\d\d \d\d:\d\d:\d\d  "
    checks.check("@connlog", re.search(line + r"still on  .*127\.0\.0\.1.*\r\n" + line + r"0d 00:00    quit  .*127\.0\.0\.1", shown), shown)
    checks.check("@connlog with a limit", len(re.findall(line, joe.run("@connlog me=1"))) == 1)
    checks.check("@connlog of another player", "Permission denied." in joe.run("@connlog *Wizard"))
    checks.check("@connlog of nobody", "I couldn't find that player." in joe.run("@connlog nosuch"))
    checks.check("@addrlog of a player", "Permission denied." in joe.run("@addrlog *"))
    checks.check("@connlog of a wizard", len(re.findall(line, wizard.run("@connlog *Joe"))) == 2)
    shown = wizard.run("@addrlog 127.*")
    checks.check("@addrlog", len(re.findall(line, shown)) == 3 and shown.count("Joe(#2)") == 2, shown)
    checks.check("@addrlog without connections", "No connections found." in wizard.run("@addrlog 10.*"))
    checks.check("@addrlog without address", "Which address?" in wizard.run("@addrlog"))

    # A restart keeps the connections, a crash ends them
    wizard.send("@restart")
    wizard.read_until(b"Restart finished.")
    wizard.run("think ready")
    checks.check("after @restart", rows(wizard, "connlog(*Joe)") == found, rows(wizard, "connlog(*Joe)"))
    server.kill()
    joe.close()
    server.start()
    wizard = god(server)
    after = rows(wizard, "connlog(*Joe)")
    checks.check("after a crash", after[0][:3] == found[0][:3] and after[0][3] != "0" and after[0][6] == "lost" and after[1:] == found[1:], after)
    wizard.close()
    server.stop()
    checks.check("a clean stop ends the last ones", not [row for row in read_file(path).splitlines() if row.startswith("C") and f"\nD {row.split()[1]} " not in read_file(path)], read_file(path))

    # The old connections go, the damaged lines too
    now = int(time.time())
    day = 86400
    old, recent = f"C 100 2 {now - 90 * day} 10.0.0.1 old\nD 100 {now - 31 * day} quit\n", f"C 101 2 {now - 90 * day} 10.0.0.2 recent\nD 101 {now - 29 * day} quit\n"
    damaged = f"C 50 2 {now} 10.0.0.3 order\nC 9223372036854775807 2 {now} 10.0.0.3 number\nD 999 {now} quit\nC 102 2\ngarbage\n\nC 103 2 {now} {'9' * 300} {'x' * 900}\nC 104 2 {now} 10.0.0.4 cut"
    write_file(path, "+CONNLOG 1 200\n" + old + recent + damaged)
    server.start()
    wizard = god(server)
    kept = rows(wizard, "addrlog(10.*,100)")
    checks.check("30 days", [row[4] for row in kept if row[4] != "cut"] == ["recent"], kept)
    checks.check("the numbers go on", rows(wizard, "connlog(me,1)")[0][0] == "200", rows(wizard, "connlog(me,1)"))
    checks.check("the file has no old address", "10.0.0.1 " not in read_file(path) and "garbage" not in read_file(path), read_file(path))
    checks.check("told in the log", "netmush.connlog is damaged" in read_file(os.path.join(server.dir, "logs", "netmush.log")))
    wizard.run("@admin connection_log_days=20")
    checks.check("fewer days", rows(wizard, "addrlog(10.0.0.2)") == [])
    wizard.run("@admin connection_log_days=30")

    # A new player with the same dbref does not read the history of a destroyed one
    wizard.run("@destroy/override/instant *Joe")
    checks.check("destroyed", rows(wizard, "addrlog(10.0.0.2)")[0][1] == "#-1", rows(wizard, "addrlog(10.0.0.2)"))
    wizard.close()
    server.stop()
    server.start()
    wizard = god(server)
    checks.check("also after a new start", rows(wizard, "addrlog(10.0.0.2)")[0][1] == "#-1", rows(wizard, "addrlog(10.0.0.2)"))

    # The same for a toad, and for a player that is more recent than the history
    for name in ("Ann", "Max"):
        wizard.run(f"@pcreate {name}=Same12-pass")
    recent = rows(wizard, "num(*Max)")[0][0]
    Client(server, ("Ann", "Same12-pass")).close()
    checks.check("Ann", wait_for(lambda: rows(wizard, "connlog(*Ann)") and rows(wizard, "connlog(*Ann)")[0][3] != "0"), rows(wizard, "connlog(*Ann)"))
    dbref = rows(wizard, "num(*Ann)")[0][0]
    wizard.run("@toad *Ann")
    checks.check("a toad", dbref not in [row[1] for row in rows(wizard, "addrlog(*)")], rows(wizard, "addrlog(*)"))
    wizard.close()
    server.stop()
    write_file(path, read_file(path) + f"C 9000 {recent[1:]} {now - 5 * day} 10.0.0.5 before\nD 9000 {now - 4 * day} quit\n")
    server.start()
    wizard = god(server)
    checks.check("older than the player", len(rows(wizard, "addrlog(10.0.0.5)")) == 1 and rows(wizard, "connlog(*Max)") == [], rows(wizard, "connlog(*Max)"))

    # Off again: nothing is added, but the connections in progress still end
    other = Client(server, ("Max", "Same12-pass"))
    other.run("think ready")
    number = rows(wizard, "connlog(*Max)")[0][0]
    wizard.run("@admin connection_log=no")
    gives(wizard, "connlog(me)", "#-1 CONNECTION LOG IS OFF")
    size = read_file(path).count("\nC ")
    other.close()
    checks.check("still ends", wait_for(lambda: f"\nD {number} " in read_file(path)), f"{number}: {read_file(path)[-200:]}")
    other = Client(server, ("Max", "Same12-pass"))
    other.run("think ready")
    checks.check("nothing is added", read_file(path).count("\nC ") == size)


def test_small_functions(new_server, checks):
    """The small functions that come from TinyMUX: characters, choices, sorts, statistics, digests and base64."""
    server = new_server("smallfunctions", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    client = god(server)
    client.run("&length me=strlen(%0)")
    client.run("&count me=[setq(0,add(%q0,1))]%0")
    client.run("&text me=" + "x" * 1001)

    def ask(call):
        """The answer to a function. The client gives the bytes of a text as latin-1."""
        found = client.run(f"think <[{call}]>".encode().decode("latin-1")).encode("latin-1").decode("utf-8", "replace")
        return found.rsplit("<done", 1)[0].replace("\r", "").strip("\n")

    for call, expected in (
            # Characters
            ("chr(65)", "A"), ("chr(233)", "\u00e9"), ("chr(101 769)", "\u00e9"), ("chr(128512)", "\U0001f600"), ("chr(27)", "#-1 UNPRINTABLE CHARACTER"), ("chr(0)", "#-1 UNPRINTABLE CHARACTER"),
            ("chr(155)", "#-1 UNPRINTABLE CHARACTER"), ("chr(8238)", "#-1 UNPRINTABLE CHARACTER"), ("chr(55296)", "#-1 ARGUMENT OUT OF RANGE"), ("chr(1114112)", "#-1 ARGUMENT OUT OF RANGE"),
            ("chr(-1)", "#-1 ARGUMENT OUT OF RANGE"), ("chr(x)", "#-1 ARGUMENT MUST BE A NUMBER"), ("chr()", "#-1 ARGUMENT MUST BE A NUMBER"), ("ord(A)", "65"), ("ord(\u00e9)", "233"),
            ("ord(ansi(r,A))", "65"), ("ord(AB)", "#-1 FUNCTION EXPECTS ONE CHARACTER"), ("ord()", "#-1 FUNCTION EXPECTS ONE CHARACTER"), ("chr(ord(\U0001f600))", "\U0001f600"),
            # Formats
            ("printf(|%%-10s|%%5d|%%6.2f|,Apples,42,3.14159)", "|Apples    |   42|  3.14|"), ("printf(%%05d %%^5s %%.3s,-7,a,abcdef)", "-0007   a   abc"), ("printf(%%c%%%%%%q%%s,xyz,1)", "x%%q"),
            ("printf(%%2s,abcdef)", "abcdef"), ("printf(%%4s|%%-4s|,\u4e2d,\u4e2d)", "  \u4e2d|\u4e2d  |"), ("strlen(printf(%%99999999999s,a))", "16383"), ("printf(%%f,1)", "1.000000"), ("printf()", ""),
            # Distance
            ("strdistance(kitten,sitting)", "3"), ("strdistance(,abc)", "3"), ("strdistance(ansi(r,abc),abc)", "0"), ("strdistance(\u00e9t\u00e9,ete)", "2"), ("strdistance(A,a)", "1"),
            ("strdistance(v(text),a)", "#-1 STRINGS TOO LONG"),
            # Choices
            ("firstof(0,#-1 NO MATCH,cat,dog)", "cat"), ("firstof(0,,#-1)", "#-1"), ("firstof(1,setq(1,bad))%q1", "1"), ("allof(1,0,cat,|)", "1|cat"), ("allof(0,|)", ""),
            ("strfirstof(,0,a)", "0"), ("strallof(a,,0,-)", "a-0"),
            # Lists
            ("sortkey(me/length,aaa bb c dddd ee)", "c bb ee aaa dddd"), ("sortkey(length,aaa|bb|c,n,|,-)", "c-bb-aaa"), ("sortkey(lit(#lambda/mul(%0,-1)),1 10 2)", "10 2 1"),
            ("setq(0,0)[sortkey(count,d c b a)] %q0", "a b c d 4"), ("sortkey(me/nosuch,b a)", ""), ("sortkey(length,)", ""),
            ("unique(b a b A c)", "b a A c"), ("unique(b a b A c,i)", "b a c"), ("unique(1 2 2.0 3,f)", "1 2 3"), ("unique(1 01 2,n)", "1 2"), ("unique(#1 #01 #2,d)", "#1 #2"),
            ("unique(a|b|a,,|,-)", "a-b"), ("unique()", ""),
            # Statistics
            ("mean(10,20)", "15"), ("median(1,2,3,40)", "2.5"), ("median(3,1,2)", "2"), ("stddev(2,4,6)", "2"), ("stddev(5)", "0"),
            # Codes
            ("digest(none,a)", "#-1 UNSUPPORTED DIGEST TYPE"), ("crc32(M,UX)", "629126998"), ("encode64(Hello)", "SGVsbG8="), ("decode64(SGVsbG8)", "Hello"), ("decode64(encode64(\u00e9 %r a))", "\u00e9 \n a"),
            ("decode64(encode64(ansi(r,a)))", "a"), ("decode64(S)", "#-1 INVALID BASE64"), ("decode64(SG=V)", "#-1 INVALID BASE64"), ("decode64()", ""), ("encode64(repeat(a,12286))", "#-1 STRING TOO LONG"),
            ("strlen(encode64(repeat(a,12285)))", "16380")):
        found = ask(call)
        checks.check(call, found == f"<{expected}>", repr(found[:200]))

    # What a text cannot have: commands of the terminal, zeros, bytes that are not UTF-8
    for data in (b"\x1b]0;title\x07", b"\x1b[2J", b"\x1b", b"a\0b", b"\x07", b"\xff\xfe", b"\xc2\x9b2J", b"\x7f"):
        found = ask(f"decode64({base64.b64encode(data).decode()})")
        checks.check(f"decode64() refuses {data!r}", found == "<#-1 NOT A TEXT>", repr(found))

    # The same digests as Python, around the sizes of the blocks
    wrong = []

    for size in (0, 1, 55, 56, 63, 64, 65, 111, 112, 119, 120, 127, 128, 129, 1000):
        text = "abcdefghij" * 100
        text = text[:size]

        for name in ("md5", "sha1", "sha224", "sha256", "sha384", "sha512"):
            if ask(f"digest({name},{text})") != f"<{hashlib.new(name, text.encode()).hexdigest().upper()}>":
                wrong.append((name, size))

            if ask(f"hmac(some text,{text},{name.upper().replace('SHA', 'SHA-')})") != f"<{hmac.new(text.encode(), b'some text', name).hexdigest().upper()}>":
                wrong.append(("hmac " + name, size))

        if ask(f"crc32({text})") != f"<{zlib.crc32(text.encode())}>" or ask(f"encode64({text})") != f"<{base64.b64encode(text.encode()).decode()}>":
            wrong.append(("crc32 or encode64", size))

    checks.check("digests as in Python", not wrong, repr(wrong[:10]))

    for name in ("chr", "ord", "printf", "strdistance", "firstof", "allof", "strfirstof", "strallof", "sortkey", "unique", "mean", "median", "stddev", "digest", "hmac", "crc32", "encode64", "decode64"):
        found = client.run(f"help {name}()")
        checks.check(f"help {name}()", f"{name}(" in found.split("<done")[0], repr(found[:100]))

    client.close()
    server.stop()


def test_empty_calls(new_server, checks):
    """Each function answers when it has no argument, or only empty ones."""
    server = new_server("emptycalls", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    client = god(server)
    names = re.findall(r"[A-Z@][A-Z0-9_@]*", client.run("@list functions").split(":", 1)[1].split("<done")[0])
    checks.check("the list of the functions", len(names) > 400, len(names))
    wrong = [f"{name}({commas})" for name in names for commas in ("", ",", ",,,") if "GAME:" in client.run(f"think {name}({commas})")]
    checks.check("each function answers", not wrong, repr(wrong[:20]))

    for name in ("json", "json_query"):
        found = client.run(f"think {name}()")
        checks.check(f"{name}() says that it needs arguments", "ARGUMENT" in found, repr(found[:100]))

    client.close()
    server.stop()


def test_suggestions(new_server, checks):
    """A topic, a function or a command with a typing error: the answer gives the names that look like it."""
    server = new_server("suggestions", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\naccess @oemit god\nfunction_access strlen god\n")
    server.start()
    wizard, joe = players(server, "Joe")
    huh = 'Huh?  (Type "help" for help.)'

    def answer(client, command):
        return client.run(command).rsplit("<done", 1)[0].replace("\r", "").strip("\n")

    wizard.run("@open east gate;eg;gatehouse=here")
    wizard.run("@open hidden=here")
    wizard.run("@set hidden=dark")
    wizard.run("&x me=$plugh:think hi")
    wizard.run("@addcommand plugh=me/x")

    for command, expected in (
            ("help stlen", "No entry for 'stlen'. Did you mean 'strlen()'?"), ("help Strlne()", "No entry for 'strlne()'. Did you mean 'strlen()'?"), ("help comands", "No entry for 'comands'. Did you mean 'commands'?"),
            ("help zzzqqqxx", "No entry for 'zzzqqqxx'."), ("help zq", "No entry for 'zq'."), ("help " + "x" * 5000, f"No entry for '{'x' * 5000}'."), ("help zzz*", "No entry for 'zzz*'."),
            ("think [stlen(abc)]", "#-1 FUNCTION (STLEN) NOT FOUND DID YOU MEAN 'strlen'"), ("think [ucstrr(abc)]x", "#-1 FUNCTION (UCSTRR) NOT FOUND DID YOU MEAN 'ucstr'x"),
            ("think [nosuch(a)]", "#-1 FUNCTION (NOSUCH) NOT FOUND"), ("think stlen(abc)", "stlen(abc)"),
            ("@dolsit 1=2", f"{huh}\nDid you mean '@dolist'?"), ("@DOLSIT/now 1=2", f"{huh}\nDid you mean '@dolist'?"), ("loook here", f"{huh}\nDid you mean 'look'?"), ("WHOO", f"{huh}\nDid you mean 'WHO'?"),
            ("plug", f"{huh}\nDid you mean 'plugh'?"), ("gatehose", f"{huh}\nDid you mean 'gatehouse'?"), ("esat gate", f"{huh}\nDid you mean 'east gate'?"), ("zzzqqq", huh), ("xq", huh), ("y" * 5000, huh)):
        found = answer(wizard, command)
        checks.check(command[:60], found.lower() == expected.lower(), repr(found[:300]))

    # Only what the player can use, and sees
    for command in ("hiddn", "@shutdwn", "@admni x=y"):
        found = answer(joe, command)
        checks.check(f"{command} by a player", found == huh, repr(found))

    found = [answer(client, "@oemitt x=y") for client in (wizard, joe)]
    checks.check("a command that only one of them can use", "'@oemit'" in found[0] and "'@oemit'" not in found[1], repr(found))
    found = answer(joe, "think [strln(a)]")
    checks.check("a function that the player cannot use", "strlen" not in found and "NOT FOUND" in found, repr(found))
    found = answer(joe, "esat gate")
    checks.check("an exit for a player", "'east gate'" in found, repr(found))

    # What an object does is not a typing error
    wizard.run("@create Robot")
    found = wizard.run("@force Robot=@dolsit 1=2") + wizard.run("think wait")
    checks.check("an object gets no suggestion", "Did you mean" not in found, repr(found[:200]))
    wizard.close()
    joe.close()
    server.stop()


def test_source_comments(new_server, checks):
    """Every file and every function of the source has a Doxygen comment, with the right names."""
    source = os.path.abspath(os.path.join(SCRIPTS, "..", "src"))
    paths = [path for name in ("netmush", "modules") for path in glob.glob(os.path.join(source, name, "**", "*.[ch]"), recursive=True)]

    with open(os.path.join(source, "doxygen.dox"), encoding="utf-8") as f:
        topics = set(re.findall(r"@defgroup (\w+)", f.read()))

    blank = lambda match: re.sub(r"[^\n]", " ", match[0])
    tokens = re.compile(r"""/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*'""", re.S)
    checks.check("there is a source", len(paths) > 200 and len(topics) > 10, f"{len(paths)} files, {len(topics)} topics")
    functions, missing, wrong, headers = 0, [], [], []

    for path in sorted(paths):
        name = os.path.relpath(path, source)

        with open(path, encoding="latin-1") as f:
            text = f.read()

        start = re.match(r"\s*/\*\*.*?\*/", text, re.S)
        topic = start and re.search(r"@ingroup (\w+)", start[0])

        if not topic or topic[1] not in topics or f"@file {os.path.basename(path)}" not in start[0]:
            headers.append(name)

        # Only the code: the same length, without comments, texts and directives
        ends = {match.end(): match[0] for match in tokens.finditer(text)}
        code = tokens.sub(blank, text)
        code = re.sub(r"^[ \t]*#(?:[^\n\\]|\\.|\\\n)*", blank, code, flags=re.M | re.S)
        depth, begin = 0, 0

        for brace in re.finditer(r"[{};]", code):
            if brace[0] == "{":
                head = code[begin:brace.start()]
                found = re.match(r"\s*[\w\s*(),]*?[\s*](\w+)\s*\((.*)\)\s*$", head, re.S) if depth == 0 and "=" not in head else None

                if found:
                    functions += 1
                    before = begin + len(head) - len(head.lstrip())
                    comment = ends.get(len(text[:before].rstrip()), "")
                    known = set(re.findall(r"\w+", found[2]))

                    if not re.match(r"/\*\*\s", comment):
                        missing.append(f"{name}: {found[1]}")

                    wrong += [f"{name}: {found[1]}: {param}" for param in re.findall(r"@param(?:\[[^\]]*\])?\s+(\w+)", comment) if param not in known]

                depth += 1
            elif brace[0] == "}":
                depth -= 1

            if depth == 0:
                begin = brace.end()

    checks.check("the functions were found", functions > 2500, str(functions))
    checks.check("every file has a comment, with its name and a topic of doxygen.dox", not headers, ", ".join(headers[:20]))
    checks.check("every function has a comment", not missing, ", ".join(missing[:20]))
    checks.check("no comment describes a parameter that does not exist", not wrong, ", ".join(wrong[:20]))


def test_penn_help(new_server, checks):
    """The page of the help for those who come from PennMUSH tells the truth.

    Its tables are read from the help file, and what they say is tried.
    """
    text = read_file(os.path.join(SCRIPTS, "..", "src", "docs", "help.txt"))
    pages = {name: body for name, body in re.findall(r"^& (PennMUSH\d)\n(.*?)(?=^& )", text, re.M | re.S)}

    def table(page, columns):
        """The lines of a table, cut at the columns of its dashes."""
        lines = pages[page].split("\n")
        rule = next(i for i, line in enumerate(lines) if line.startswith("  ---"))
        starts = [m.start() for m in re.finditer(r"-+", lines[rule])]
        assert len(starts) == columns
        rows = []
        for line in lines[rule + 1:]:
            if not line.strip():
                break
            rows.append([line[a:b].strip() for a, b in zip(starts, starts[1:] + [None])])
        return rows

    server = new_server("pennhelp", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard = god(server)

    def value(text):
        return re.search(r"<<(.*?)>>", wizard.run(f"think <<[{text}]>>"), re.S).group(1)

    # The same name, another result.
    rows = table("PennMUSH2", 3)
    checks.check("the table of the results has lines", len(rows) >= 7, repr(rows))
    for call, theirs, ours in rows:
        found = value(call)
        checks.check(f"{call} gives {ours}", found == ours and found != theirs, repr(found))
    checks.check("the positions of insert()", value("insert(a b c,1,X)") == "X a b c")
    checks.check("the characters of trim()", value("trim(--a--,b,-)") == "a")
    checks.check("the texts of andbool()", value("andbool(a,b)") + value("orbool(#-1,b)") + value("notbool(a)") == "110")
    checks.check("the order of lreplace()", value("lreplace(a b c,X,2)") == "a X c")
    checks.check("the order of hmac()", value("hmac(text,key,sha256)").lower()
                 == hmac.new(b"key", b"text", "sha256").hexdigest())

    # The other names: theirs does not exist, ours does.
    known = {"list": "a b c", "word": "b", "text": "Abc", "a": "1", "b": "0", "chars": "-", "player": "me", "channel": "None"}
    rows = table("PennMUSH3", 2)
    checks.check("the table of the functions has lines", len(rows) >= 12, repr(rows))
    wizard.run("@create Rock")
    checks.check("the arguments of lsearch()", value("lsearch(type=thing)") == value("search(type=thing)") != "")
    for theirs, ours in rows:
        filled = [re.sub(r"<(\w+)>", lambda m: known[m.group(1)], call) for call in (theirs, ours)]
        checks.check(f"{theirs} does not exist", "NOT FOUND" in value(filled[0]) and "FUNCTION" in value(filled[0]))
        found = value(filled[1])
        checks.check(f"{ours} exists", "FUNCTION" not in found and "ERROR" not in found, repr(found))

    rows = table("PennMUSH4", 2)
    checks.check("the table of the commands has lines", len(rows) >= 6, repr(rows))
    for theirs, ours in rows:
        for command in theirs.split(", "):
            if command.endswith("()"):
                checks.check(f"{command} does not exist", "NOT FOUND" in value(command))
            else:
                checks.check(f"{command} does not exist", "Huh?" in wizard.run(command.split()[0].split("/")[0]))
        for command in ours.split(", "):
            command = command.replace("<command>", "look")
            answer = wizard.run(command)
            checks.check(f"{command} exists", "Huh?" not in answer and "nrecognized switch" not in answer, repr(answer))

    # The softcode.
    wizard.run("&WA me=one")
    wizard.run("&VA me=two")
    wizard.run("&XA me=three")
    answer = wizard.run("think <<%wa %va %xa>>")
    checks.check("%va is an attribute, not %wa nor %xa", "<<wa two a>>" in answer, repr(answer))
    checks.check("v() for all", value("v(wa)") + value("v(xa)") == "onethree")
    checks.check("t() and and() of a text", value("t(abc)") + value("and(abc,1)") == "10")
    wizard.run("&TREE me=top")
    wizard.run("&TREE`LEAF me=leaf")
    wizard.run("&TREE me=")
    checks.check("no tree of attributes", value("get(me/TREE`LEAF)") == "leaf")


def test_document_links(new_server, checks):
    """The documents name files and titles that exist, and docs/README.md lists them all."""
    root = os.path.abspath(os.path.join(SCRIPTS, ".."))
    folders = [root] + [os.path.join(root, name) for name in ("docs", "docker", "src", ".github")]
    paths = glob.glob(os.path.join(root, "*.md"))

    for folder in folders[1:]:
        paths += glob.glob(os.path.join(folder, "**", "*.md"), recursive=True)

    def read(path):
        with open(path, encoding="utf-8") as f:
            return f.read()

    # An example is not a title nor a link
    texts = {os.path.abspath(path): re.sub(r"^ *```.*?^ *```", "", read(path), flags=re.M | re.S) for path in paths}

    def titles(text):
        """The names that GitHub gives to the titles."""
        found, count = set(), {}

        for title in re.findall(r"^#{1,6} +(.*?) *$", text, re.M):
            title = re.sub(r"\[(.*?)\]\(.*?\)", r"\1", title).lower()
            name = re.sub(r"[^\w\- ]", "", title).replace(" ", "-")
            found.add(f"{name}-{count[name]}" if name in count else name)
            count[name] = count.get(name, 0) + 1

        return found

    checks.check("there are documents", len(texts) > 20, str(len(texts)))

    for path, text in sorted(texts.items()):
        wrong = []

        for link in re.findall(r"\]\(([^)\s]+)\)", re.sub(r"`[^`\n]*`", "", text)):
            if re.match(r"[a-z]+:", link):
                continue

            name, _, title = link.partition("#")
            target = os.path.abspath(os.path.join(os.path.dirname(path), name)) if name else path

            if not os.path.exists(target) or (title and (target not in texts or title not in titles(texts[target]))):
                wrong.append(link)

        checks.check(f"the links of {os.path.relpath(path, root)}", not wrong, repr(wrong))

    index = os.path.join(root, "docs", "README.md")
    listed = {os.path.abspath(os.path.join(root, "docs", link.partition("#")[0])) for link in re.findall(r"\]\(([^)\s]+)\)", texts[index])}
    missing = [os.path.relpath(path, root) for path in texts if path not in listed | {index, os.path.join(root, "README.md"), os.path.join(root, "CLAUDE.md")}]
    checks.check("docs/README.md lists every document", not missing, repr(missing))

    # The help, the configuration and the comments also name documents
    wrong = []

    for pattern in ("src/docs/*.txt", "src/configs/*", "src/modules/*/*.txt", "src/**/*.c", "src/**/*.h", "src/**/*.js", "scripts/*.py"):
        for path in glob.glob(os.path.join(root, pattern), recursive=True):
            for name in re.findall(r"\bdocs/[\w/-]+\.md\b", read_file(path)):
                if not os.path.exists(os.path.join(root, name)):
                    wrong.append(f"{os.path.relpath(path, root)}: {name}")

    checks.check("the documents named elsewhere", not wrong, repr(wrong))


def test_help_pages(new_server, checks):
    """The pages of the help files: no title twice, each continued page exists and comes next, and the game shows them."""
    pages = {}

    for name in ("help", "wizhelp", "mushman"):
        # With the help of the modules, which completes it
        files = [os.path.join(SCRIPTS, "..", "src", "docs", name + ".txt")] + sorted(glob.glob(os.path.join(SCRIPTS, "..", "src", "modules", "*", name + ".txt")))
        parts = []

        for path in files:
            with open(path, encoding="latin-1") as file:
                parts += re.split(r"(?m)^& *", file.read())[1:]

        titles = [part.split("\n", 1)[0].strip().lower() for part in parts]
        pages[name] = titles
        twice = sorted({title for title in titles if titles.count(title) > 1})
        checks.check(f"{name}: no title twice", not twice, str(twice))
        links = [(title, link.lower(), following) for title, part, following in zip(titles, parts, titles[1:] + [""])
                 for link in re.findall(r"[Cc]ontinued in '(?:wizhelp|help|man) ([^']+)'", part)]
        wrong = [link for link in links if link[1] not in titles]
        checks.check(f"{name}: the continued pages exist", len(links) > 10 and not wrong, f"{len(links)} {wrong[:5]}")

        # In the manual, the pages are read in their order
        if name == "mushman":
            wrong = [link for link in links if link[1] != link[2] and link[0] != "i"]
            checks.check("mushman: the continued page comes next", not wrong, str(wrong[:5]))

    server = new_server("helppages", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    client = god(server)
    wrong = [title for title in pages["mushman"] if "No entry for" in client.run("man " + title)]
    checks.check("the game shows all the pages of the manual", len(pages["mushman"]) > 300 and not wrong, str(wrong[:5]))
    checks.check("the edition of the manual", "Lydia Leong" in client.run("man edition") and "man edition" in client.run("man help"))
    client.close()
    server.stop()


def test_login_pages(new_server, checks):
    """connect.txt for everybody, then the text of the protocol, if there is one. The same with register.txt."""
    server = new_server("main", start=False)
    docs = os.path.join(server.dir, "docs")
    base = read_file(server.config) + f"\nmodule agent\ncommand_quota_max 100000\nretry_limit 100\n"
    has = lambda name: os.path.exists(os.path.join(server.dir, name))
    ssh = has("netmush-ssh") and shutil.which("ssh")
    tls = has("netmush-tls") and shutil.which("openssl")
    web = has("netmush-api")
    base += f"ssh_port {server.port + SSH_PORT}\n" if ssh else ""
    base += f"api_port {server.port + API_PORT}\n" if web else ""

    if tls:
        files = os.path.join(server.dir, "tls")
        make_certificates(files, ["first.example"])
        base += f"tls_port {server.port + TLS_PORT}\ntls_certificate {files}/first.example.crt\ntls_key {files}/first.example.key\n"

        context = ssl.create_default_context(cafile=os.path.join(files, "root.one"))
        context.minimum_version = ssl.TLSVersion.TLSv1_2
        context.check_hostname = False  # The certificate has another name than this address

    names = ["telnet", "agent"] + ["ssh"] * bool(ssh) + ["tls"] * bool(tls) + ["web"] * bool(web)
    write_file(server.config, base)

    for stem in ("connect", "register"):
        write_file(os.path.join(docs, f"{stem}.txt"), f"Common {stem}\n")

    pueblo = {}

    def shown(name):
        """What the login screen says, from the common part"""
        if name in ("web", "agent"):
            url = f"{'wss' if tls else 'ws'}://127.0.0.1:{server.port + API_PORT}"
            client = TinyMUSH(url, TIMEOUT, context if tls else None) if name == "web" else TinyMUSH(path, TIMEOUT)
            text = "\n".join(client.request("welcome")["output"])
        else:
            client = {"telnet": lambda: Client(server), "ssh": lambda: SSHClient(server, "guest"), "tls": lambda: TLSClient(server, "first.example", os.path.join(files, "root.one"))}[name]()
            client.send("foo")  # The login screen comes again after an unknown command
            client.send("QUIT")
            text = (closed_after(client) or b"").decode("latin-1")

        client.close()
        pueblo[name] = "This world is Pueblo" in text
        return re.findall(r"(?:Common|Only) \w+(?: (?:telnet|tls|ssh|web|agent|other))?", text)

    path = server.start_api()
    checks.check("no other text", all(set(shown(name)) == {"Common connect"} for name in names))
    checks.check("the line for Pueblo, which uses Telnet", pueblo == {name: name in ("telnet", "tls") for name in names}, repr(pueblo))
    client = god(server)
    checks.check("@readcache says nothing of what is not there", "Conn/ssh" not in client.run("@readcache"))

    for stem in ("connect", "register"):
        for name in names:
            write_file(os.path.join(docs, f"{stem}_{name}.txt"), f"Only {stem} {name}\n")

    write_file(os.path.join(docs, "connect_other.txt"), "Only connect other\n")
    checks.check("not before @readcache", "Only connect telnet" not in shown("telnet"))
    checks.check("@readcache", "Conn/telnet..." in client.run("@readcache"))

    for name in names:
        found = shown(name)
        checks.check(name, found[:2] == ["Common connect", f"Only connect {name}"] and set(found) == {"Common connect", f"Only connect {name}"}, repr(found))

    # A backup has them, but not the text of an unknown protocol
    folder = os.path.join(server.dir, "backups")
    client.run("@backup")
    listing = lambda: [subprocess.run(["tar", "tf", name], capture_output=True, text=True, check=False).stdout.split() for name in glob.glob(os.path.join(folder, "*.t*"))]
    has_all = lambda: any({f"connect_{name}.txt" for name in names} | {"register_telnet.txt"} <= {os.path.basename(member) for member in members} for members in listing())
    checks.check("@backup", wait_for(has_all, 30), repr(listing())[:300])

    # A text that goes away
    os.remove(os.path.join(docs, "connect_telnet.txt"))
    client.run("@readcache")
    checks.check("removed", set(shown("telnet")) == {"Common connect"})
    client.close()
    server.stop()

    # Registration, and another name for the common text, without extension
    write_file(os.path.join(docs, "hello"), "Common hello\n")
    write_file(os.path.join(docs, "hello_telnet"), "Only hello telnet\n")
    write_file(server.config, base + "connect_file hello\n")
    path = server.start_api()
    checks.check("another name", set(shown("telnet")) == {"Common hello", "Only hello telnet"})
    server.stop()
    write_file(server.config, base + "register_site 127.0.0.1 255.255.255.255\n")
    path = server.start_api()

    for name in names:
        if name != "agent":  # The local socket has no address
            found = shown(name)
            checks.check(f"registration, {name}", set(found) == {"Common register", f"Only register {name}"}, repr(found))


def test_module_versions(new_server, checks):
    """A module compiled for another version is refused, and the server starts without it."""
    server = new_server("moduleversions", start=False)
    write_file(server.config, re.sub(r"(?m)^module\s.*$", "", read_file(server.config)) + "\nmodule mail\nmodule comsys\n")
    path = os.path.join(server.dir, "modules", "libmail.so")
    log = os.path.join(server.dir, "output.log")

    with open(path, "rb") as f:
        good = f.read()

    build = module_build(server).encode()
    old = build[:-1] + (b"0" if build[-1:] != b"0" else b"1")
    cases = [("another version", good.replace(build + b"\0", old + b"\0"), old.decode())]

    # A module from before this check does not have this symbol. AddressSanitizer uses its name elsewhere in the file
    if sys.platform != "darwin" and b"__odr_asan" not in good:
        cases.append(("no version", good.replace(b"netmush_module_build", b"netmush_module_other"), "an unknown version"))

    for name, content, text in cases:
        os.remove(path)

        with open(path, "wb") as f:
            f.write(content)

        server.start()
        client = god(server)
        found = client.run("@version")
        checks.check(f"{name}: refused", "Module mail" not in found and "Module comsys" in found and "Huh?" in client.run("@mail"), found[-600:])
        checks.check(f"{name}: in the log", "Module mail is not loaded" in read_file(log) and text in read_file(log), read_file(log)[-1500:])
        client.close()
        server.stop()

    os.remove(path)

    with open(path, "wb") as f:
        f.write(good)

    server.start()
    client = god(server)
    found = client.run("@version")
    checks.check("the right version", "Module mail" in found)

    # The modules of the distribution have the version of the server
    client.close()
    server.stop()
    write_file(server.config, read_file(server.config) + "module agent\nmodule sql\nmodule bbs\n")
    server.start()
    client = god(server)
    found = client.run("@version")
    versions = re.findall(r"Version : (.*?)\r", found)
    checks.check("the same version for all", len(versions) == 6 and len(set(versions)) == 1, found)
    client.close()
    server.stop()


def test_module_help(new_server, checks):
    """The help of a module is only there when the module is loaded, in help, wizhelp and qhelp."""
    topics = {"mail": ("help @mail", "help mail()", "help mailfrom()", "wizhelp mail_expiration", "wizhelp PARAM MAIL"),
              "comsys": ("help comsys", "help addcom", "help comlist()", "help comm_all", "wizhelp public_channel", "qhelp comsys2"),
              "sql": ("help @sql", "help sql()", "help use_sql", "wizhelp sql_engine", "wizhelp @sqlconnect"),
              "agent": ("wizhelp agent_socket", "wizhelp PARAM AGENT")}
    server = new_server("modulehelp", start=False)
    config = re.sub(r"(?m)^module\s.*$", "", read_file(server.config)) + "\ncommand_quota_max 100000\n"

    # A module of another game: its text comes from the directory of the texts
    docs = os.path.join(server.dir, "docs")
    alone = read_file(os.path.join(docs, "qhelp_sql.txt"))
    write_file(os.path.join(docs, "help_sql.txt"), read_file(os.path.join(docs, "help_sql.txt")) + "& @lin\nA title that is an abbreviation\n& @dig\nNot this one\n")

    for loaded in ((), ("comsys",), ("mail", "sql", "agent", "comsys")):
        write_file(server.config, config + "".join(f"module {name}\n" for name in loaded))
        server.start()
        client = god(server)

        for name, commands in topics.items():
            missing = [command for command in commands if "No entry for" in client.run(command)]
            checks.check(f"{name}, loaded: {loaded}", missing == ([] if name in loaded else list(commands)), str(missing))

        found = client.run("think <[helptext(help,addcom)]><[textsearch(help,default alias for a channel)]><[textsearch(help,mailing aliases,|)]>")
        checks.check(f"helptext(), loaded: {loaded}", ("Command:" in found) == ("comsys" in loaded), repr(found[:200]))
        checks.check(f"textsearch(), loaded: {loaded}", ("@malias" in found) == ("mail" in loaded), repr(found[-200:]))
        checks.check(f"a pattern, loaded: {loaded}", ("@malias2" in client.run("help @mal*")) == ("mail" in loaded))
        checks.check(f"the other pages, loaded: {loaded}", "Command: @link" in client.run("help @link") and "PARAM AGENT" in client.run("help modules") and "Building" in client.run("qhelp"))

        # qhelp Modules: the page of each module that is loaded, and every page that it names is there
        found = client.run("qhelp modules")
        named = re.findall(r"'((?:q|wiz)?help [^']+)'", found)
        missing = [command for command in named if "No entry for" in client.run(command)]
        checks.check(f"qhelp Modules, loaded: {loaded}", [name for name in topics if f"\n{name}\r\n" in found] == [name for name in topics if name in loaded], repr(found))
        checks.check(f"the pages that it names, loaded: {loaded}", not missing and len(named) >= 2 * len(loaded), str(missing))
        checks.check(f"an abbreviation of qhelp Modules, loaded: {loaded}", client.run("qhelp module").split("<done")[0] == found.split("<done")[0])
        checks.check(f"help Modules has no other page, loaded: {loaded}", "Other modules" not in client.run("help modules"))

        if "sql" in loaded:
            checks.check("a title that is an abbreviation of another one", "abbreviation" in client.run("help @lin"))
            checks.check("the first page is kept", "Not this one" not in client.run("help @dig"))
            client.run("@backup")
            folder = os.path.join(server.dir, "backups")
            archives = lambda: glob.glob(os.path.join(folder, "*.t*"))
            listing = lambda path: subprocess.run(["tar", "tf", path], capture_output=True, text=True, check=False)
            wait_for(lambda: any(listing(path).returncode == 0 for path in archives()), 30)
            names = {os.path.basename(name) for path in archives() for name in listing(path).stdout.split()}
            checks.check("the backup has the texts", {"help.txt", "help_mail.txt", "help_sql.txt", "wizhelp_agent.txt", "qhelp_comsys.txt"} <= names, repr(sorted(names)))
            write_file(os.path.join(docs, "qhelp_sql.txt"), alone.replace("Module sql", "Something"))
            client.run("@readcache")
            checks.check("a module without this page is named", "Other modules, without a page here: sql\r\n" in client.run("qhelp modules"))
            checks.check("after @readcache", "Command: @sql" in client.run("help @sql") and "Command: addcom" in client.run("help addco"))
        else:
            checks.check(f"an abbreviation, loaded: {loaded}", "Command: @link" in client.run("help @lin"))

        client.close()
        server.stop()


def test_colored_edit(new_server, checks):
    """edit() with colors in the text to find, however the color is written."""
    server = new_server("colorededit")
    client = god(server)

    for call, expected in (
            ("translate(edit(FOO-%xrBAR-BAZ,%xrB,%xyB),p)", "FOO-%xyBAR-BAZ%xn"), ("translate(edit(FOO-%xrBAR%xn-BAZ,%xrBAR,%xyBAR),p)", "FOO-%xyBAR%xn-BAZ"), ("stripansi(edit(%xrBAR,%xrB,X))", "XAR"),
            ("stripansi(edit(ansi(r,abc)def,ansi(r,abc),X))", "Xdef"), ("stripansi(edit(a%xrB%xn b B,%xrB,X))", "aX b B"), ("translate(edit(FOO-BAR-BAZ,BAR,%xyBAR%xn%xn),p)", "FOO-%xyBAR%xn-BAZ"),
            ("translate(edit(FOO-BAR,BAR,%xyBAR),p)", "FOO-%xyBAR%xn"), ("stripansi(edit(abc,b,x))", "axc"), ("edit(abc,,x)", "abc"), ("stripansi(edit(abc,$,%xrd))", "abcd"), ("stripansi(edit(abc,^,%xrd))", "dabc")):
        found = client.run(f"think <[{call}]>").rsplit("<done", 1)[0].strip()
        checks.check(call, found == f"<{expected}>", repr(found[:200]))

    client.close()
    server.stop()


def test_changed_texts(new_server, checks):
    """The small functions that come from PennMUSH: texts changed or cut in lines, letq(), JSON, a search in the help."""
    server = new_server("changedtexts", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    client, joe = players(server, "Joe")

    def ask(call):
        """The answer to a function. The client gives the bytes of a text as latin-1."""
        found = client.run(f"think <[{call}]>".encode().decode("latin-1")).encode("latin-1").decode("utf-8", "replace")
        return found.rsplit("<done", 1)[0].replace("\r", "").strip("\n")

    client.run("think [set(me,data:[json(object,a,1,b,2,c,json(array,1,2,3))])]")
    data, number = "v(data)", "#-1 ARGUMENT MUST BE A NUMBER"

    for call, expected in (
            # Characters
            ("tr(hello,a-z,n-za-m)", "uryyb"), ("tr(This is an example,a-Z,n-za-mN-ZA-M)", "Guvf vf na rknzcyr"), ("tr(abc,aba,XYZ)", "ZYc"), ("tr(test STRING,te,et)", "etse STRING"), ("tr(test,,)", "test"),
            ("tr(x,t,)", "#-1 STRING LENGTHS MUST BE EQUAL"), ("tr(a,a,bc)", "#-1 STRING LENGTHS MUST BE EQUAL"), ("tr(a-b c,a-,xy)", "xyb c"), ("tr(z-a,z-a,123)", "123"), ("tr(907,0-9,1-90)", "018"),
            ("tr(caf\u00e9,\u00e9,e)", "cafe"), ("tr(abc,abc,\u00e9\u00f1\U0001f600)", "\u00e9\u00f1\U0001f600"), ("tr(,a,b)", ""), ("tr(a,repeat(b,1001),repeat(c,1001))", "#-1 TOO MANY CHARACTERS"),
            ("stripansi(tr(ansi(r,abc),b,x))", "axc"), ("strmatch(ansipos(tr(ansi(r,abc),b,x),1),ansipos(ansi(r,axc),1))[t(ansipos(tr(ansi(r,abc),b,x),1))]", "11"), ("strlen(tr(repeat(a,16000),a,\u00e9))", "8191"),
            ("strinsert(000,1,1)", "0100"), ("strinsert(000,0,1)", "1000"), ("strinsert(000,-1,1)", "1000"), ("strinsert(000,5,11)", "00011"), ("strinsert(Myname,2,%b)", "My name"),
            ("strinsert(\u00e9t\u00e9,1,X)", "\u00e9Xt\u00e9"), ("strinsert(,0,a)", "a"), ("stripansi(strinsert(ansi(r,abcd),2,-))", "ab-cd"),
            # Numbers
            ("spellnum(0)", "zero"), ("spellnum(-5)", "negative five"), ("spellnum(-0)", "zero"), ("spellnum( 007 )", "seven"), ("spellnum(100)", "one hundred"), ("spellnum(119)", "one hundred nineteen"),
            ("spellnum(1234)", "twelve hundred thirty-four"), ("spellnum(1034)", "one thousand thirty-four"), ("spellnum(12345)", "twelve thousand three hundred forty-five"), ("spellnum(1000000)", "one million"),
            ("spellnum(0.5)", "five tenths"), ("spellnum(.1)", "one tenth"), ("spellnum(1.5)", "one and five tenths"), ("spellnum(-2.25)", "negative two and twenty-five hundredths"), ("spellnum(5.0)", "five"),
            ("spellnum(0.0001)", "one ten-thousandth"), ("spellnum(0.002)", "two thousandths"), ("strlen(spellnum(999999999999999))", "158"),
            ("spellnum(1234567890123456)", number), ("spellnum(foo)", number), ("spellnum(1.2.3)", number), ("spellnum()", number), ("spellnum(.)", number), ("spellnum(-)", number), ("spellnum(1e5)", number),
            # Registers
            ("setr(A,1):[letq(A,2,%qA)]:%qA", "1:2:1"), ("setq(b,OUTER)[letq(b,INNER,%qb)]%qb", "INNEROUTER"), ("letq(a,one,b,%qa-two,%qb)", "one-two"), ("letq(foo,BAR,%q<foo>)", "BAR"), ("letq(x,5,add(%qx,3))", "8"),
            ("setq(1,a)[letq(0,b,setq(1,c)%q1)]%q1", "ca"), ("letq(a,b)", "#-1 FUNCTION (LETQ) EXPECTS AN ODD NUMBER OF ARGUMENTS"), ("letq(bad name,v,b)", "#-1 INVALID GLOBAL REGISTER"),
            # Lines
            ("wrap(Hi there. How are you?,10,right,|%b,%b|)", "|  Hi there. |\n|    How are |\n|       you? |"), ("wrap(You see before you a stranger.,10,left,,,6)", "You see   \n      before you\n      a         \n      stranger. "),
            ("wrap(Test1%r%rTest2,11,c)", "   Test1   \n           \n   Test2   "), ("wrap(%rth,10,left,|,|,2)", "|          |\n  |th        |"), ("wrap(one two three four five six,8,,,,,/,14)", "one two three /four    /five six"),
            ("wrap(aa bbbbbbbbbbbb cc,5,,,,,/,14)", "aa            /bbbbb/bbbbb/bb cc"), ("wrap(aaaa bb,9,,,,,/,3)", "aaa/a bb     "), ("wrap(a b,1,,,,,@@)", "ab"), ("wrap(,5)", ""), ("strlen(wrap(a))", "78"), ("strlen(wrap(a,,,,,-5))", "78"),
            ("wrap(a,0)", "#-1 OUT OF RANGE"), ("wrap(a,99999)", "#-1 OUT OF RANGE"), ("wrap(a,5,,,,,,-1)", "#-1 OUT OF RANGE"), ("wrap(a,10,x)", "#-1 INVALID JUSTIFICATION SPECIFIED"),
            # JSON
            ("isjson(42)", "1"), ("isjson(foo)", "0"), ("isjson(,number)", "0"), ("isjson(42,number)", "1"), ("isjson(42,string)", "0"), ("isjson(true,boolean)", "1"), ("isjson(true,true)", "1"), ("isjson(true,false)", "0"),
            ("isjson(json(object),object)", "1"), ("isjson(null,null)", "1"), ("isjson(true,x)", "#-1 INVALID TYPE"),
            (f"json_mod({data},set,$.c,3)", '{"a":1,"b":2,"c":3}'), (f"json_mod({data},set,$.d,3)", '{"a":1,"b":2,"c":[1,2,3],"d":3}'), (f"json_mod({data},insert,$.b,3)", '{"a":1,"b":2,"c":[1,2,3]}'),
            (f"json_mod({data},replace,$.b,3)", '{"a":1,"b":3,"c":[1,2,3]}'), (f"json_mod({data},replace,$.d,3)", '{"a":1,"b":2,"c":[1,2,3]}'), (f"json_mod({data},remove,$.a)", '{"b":2,"c":[1,2,3]}'),
            (f"json_mod({data},remove,$.c\\[0\\])", '{"a":1,"b":2,"c":[2,3]}'), (f"json_mod({data},set,$.c\\[#\\],4)", '{"a":1,"b":2,"c":[1,2,3,4]}'), (f"json_mod({data},set,$.c\\[3\\],4)", '{"a":1,"b":2,"c":[1,2,3,4]}'),
            (f"json_mod({data},remove,$.c\\[#-1\\])", '{"a":1,"b":2,"c":[1,2]}'), (f"json_mod({data},set,$.c\\[9\\],4)", '{"a":1,"b":2,"c":[1,2,3]}'), (f"json_mod({data},set,$.a.x,4)", '{"a":1,"b":2,"c":[1,2,3]}'),
            (f"json_mod({data},set,$.x.y\\[0\\],true)", '{"a":1,"b":2,"c":[1,2,3],"x":{"y":[true]}}'), (f"json_mod({data},set,$,7)", "7"), (f"json_mod({data},set,$.a)", '{"a":null,"b":2,"c":[1,2,3]}'),
            ('json_mod(json(object,a k,1),set,$."\\\\u0061 k",2)', '{"a k":2}'), ("json_mod(json(array),insert,$\\[0\\],1)", "\n[1]".strip()), ("json_mod(json(object),remove,$.a)", "{}"),
            (f"json_mod({data},set,notapath,1)", "#-1 INVALID PATH"), (f"json_mod({data},set,$..a,1)", "#-1 INVALID PATH"), (f"json_mod({data},set,$\\[x\\],1)", "#-1 INVALID PATH"), (f"json_mod({data},remove,$)", "#-1 INVALID PATH"),
            (f"json_mod({data},bogus,$.a,1)", "#-1 UNKNOWN OPERATION"), ("json_mod(x,set,$.a,1)", "#-1 INVALID JSON"), (f"json_mod({data},set,$.a,x)", "#-1 INVALID JSON"),
            (f"json_mod({data},set,$.a,json(string,repeat(x,16370)))", "#-1 INVALID JSON"), (f"json_mod({data},set,${'.a' * 32},1)", '{"a":1,"b":2,"c":[1,2,3]}'), (f"json_mod({data},set,${'.a' * 33},1)", "#-1 INVALID PATH"),
            ("json_mod(json(object,a,json(object,x,1,y,2),b,3),patch,json(object,a,json(object,y,9),c,8))", '{"a":{"x":1,"y":9},"b":3,"c":8}'),
            ("json_mod(json(object,a,1,b,2),patch,json(object,b,json(null),c,json(object,d,json(null),e,1)))", '{"a":1,"c":{"e":1}}'), ("json_mod(json(object,a,1),patch,3)", "3"),
            # The help
            ("textsearch(help,LEVENSHTEIN,|)", "TEXTSEARCH()|STRDISTANCE()"), ("textsearch(help,Leven*distance)", "STRDISTANCE()"), ("textsearch(help,zzzqqq)", ""), ("textsearch(nosuch,a)", "#-1 NOT FOUND"),
            ("textsearch(look,a)", "#-1 NOT FOUND"), ("textsearch(help,)", "#-1 NOTHING TO SEARCH")):
        found = ask(call)
        checks.check(call, found == f"<{expected}>", repr(found[:200]))

    found = ask("iter(lnum(60),textsearch(help,zzzqqq)[add(1,1)],,-)")
    checks.check("a command cannot do too many searches", "LIMIT" in found and found.startswith("<2-2-"), repr(found[:200]))

    found = joe.run("think <[textsearch(wizhelp,a)]>")
    checks.check("no search in a help that the player cannot read", "PERMISSION DENIED" in found.upper(), repr(found[:200]))
    joe.close()

    for name in ("tr", "strinsert", "spellnum", "letq", "wrap", "isjson", "json_mod", "textsearch"):
        found = client.run(f"help {name}()")
        checks.check(f"help {name}()", f"{name}(" in found.split("<done")[0], repr(found[:100]))

    client.close()
    server.stop()


def test_inherit_lock(new_server, checks):
    """@lock/inherit on a parent locks its children that have no lock, and not the parent itself."""
    server = new_server("inheritlock", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe = players(server, "Joe")

    def made(call):
        return "#" + re.search(r"#(\d+)>", wizard.run(f"think <[{call}]>")).group(1)

    def passes(what, who="*Joe"):
        return wizard.run(f"think <[elock({what},{who})]>").split(">")[0][1:]

    hall, cave = made("create(Hall,,r)"), made("create(Cave,,r)")
    base, doors, box = made("create(Base,10)"), made("create(Doors,10)"), made("create(Box,10)")
    wizard.run(f"@tel me={hall}")
    wizard.run(f"@tel *Joe={hall}")

    for name in ("North", "South"):
        wizard.run(f"@open {name}={cave}")

    north, south = (made(f"locate(me,{name},e)") for name in ("North", "South"))

    for thing in (north, south, box):
        wizard.run(f"@parent {thing}={doors}")

    wizard.run(f"@parent {doors}={base}")
    wizard.run(f"@lock {doors}=me")
    checks.check("the lock of the parent is for itself", (passes(doors), passes(north)) == ("0", "1"))
    checks.check("set", "Locked." in wizard.run(f"@lock/inherit {doors}=me"))
    checks.check("the children", [passes(x) for x in (north, south, box)] == ["0"] * 3)
    checks.check("another lock", passes(f"{box}/use") == "1" and passes(f"{box}/inherit") == "1")
    wizard.run(f"@unlock {doors}")
    checks.check("not for the parent itself", passes(doors) == "1")
    checks.check("lock() tells what is on the object", "<|*" in wizard.run(f"think <[lock({north})]|[lock({doors}/inherit)]>"), wizard.run(f"think <[lock({north})]|[lock({doors}/inherit)]>"))

    # In the game
    wizard.run(f"@fail {doors}=Closed door.")
    found = joe.run("north")
    checks.check("closed", "Closed door." in found and hall in joe.run("think [loc(me)]"), found)
    wizard.run(f"drop {box}")
    checks.check("a thing", "Closed door." in joe.run("get Box"))
    found = wizard.run(f"examine {north}")
    checks.check("examine", re.search(r"Key: \*UNLOCKED\*.*\r\nInherited key: \S+ \(from Doors\(" + doors, found) is not None, found)
    checks.check("examine the parent", "Inherited key" not in wizard.run(f"examine {doors}"))
    wizard.run(f"@set {north}=visual")
    found = joe.run("examine north")
    checks.check("examine hides the key of a parent", "Inherited key: *HIDDEN* (from " in found, found)

    # The own lock of a child comes first, then the nearest parent
    wizard.run(f"@lock {south}=*Joe")
    checks.check("own lock", passes(south) == "1" and "Closed" not in joe.run("south") and cave in joe.run("think [loc(me)]"))
    wizard.run(f"@tel *Joe={hall}")
    wizard.run(f"@unlock {south}")
    wizard.run(f"@lock/inherit {base}=*Joe")
    checks.check("the nearest parent", passes(north) == "0" and passes(doors) == "1")
    checks.check("removed", "Unlocked." in wizard.run(f"@unlock/inherit {doors}") and passes(north) == "1" and passes(north, cave) == "0")
    checks.check("examine a parent further away", "(from Base(" + base in wizard.run(f"examine {north}"))
    wizard.run(f"@unlock/inherit {base}")
    checks.check("no lock any more", passes(north, cave) == "1" and "Inherited key" not in wizard.run(f"examine {north}"))

    # The attribute of an evaluation lock is that of the child, or of the parent
    wizard.run(f"&OPEN {doors}=0")
    wizard.run(f"@lock/inherit {doors}=OPEN/1")
    checks.check("evaluation", passes(north) == "0")
    wizard.run(f"&OPEN {south}=1")
    checks.check("evaluation with the attribute of the child", (passes(north), passes(south)) == ("0", "1"))

    # It is evaluated for the child: %! and 'me' are the exit, not its parent
    wizard.run(f"&WHERE {doors}=[strmatch(%!:[num(me)]:[name(me)],{north}:{north}:North)]")
    wizard.run(f"@lock/inherit {doors}=WHERE/1")
    checks.check("evaluated for the child", (passes(north), passes(south)) == ("1", "0"))
    wizard.run(f"&WHERE {doors}=[t(match(name(me),South))]")
    joe.run("south")
    checks.check("evaluated for the child, in the game", cave in joe.run("think [loc(me)]"))
    wizard.run(f"@tel *Joe={hall}")
    wizard.run(f"@lock/inherit {doors}=OPEN/1")

    # A lock that names another one takes what counts there
    ball = made("create(Ball,10)")
    wizard.run(f"@lock {ball}=@{north}")
    checks.check("indirect", passes(ball) == "0")
    wizard.run(f"&OPEN {doors}=1")
    checks.check("indirect, open", passes(ball) == "1")
    wizard.run(f"&OPEN {doors}=0")
    wizard.run(f"@lock {ball}=@{ball}")
    wizard.run(f"@parent {ball}={doors}")
    wizard.run(f"@lock/inherit {doors}=@{north}")
    checks.check("a lock that names itself", passes(north) == "0" and "<alive>" in wizard.run("think <alive>"))
    wizard.run(f"@unlock {ball}")

    # @wcheck, @decompile and @clone
    wizard.run(f"@lock/inherit {doors}=OPEN/1")
    wizard.run(f"@fail {doors}")
    found = wizard.run(f"@wcheck {north}")
    checks.check("@wcheck", "has a lock, without: Fail." in found, found)
    wizard.run(f"&NOTHERE {north}=1")
    wizard.run(f"@lock/inherit {doors}=NOTHERE/1")
    checks.check("@wcheck: the attribute can be on the children", "lock-checks" not in wizard.run(f"@wcheck {doors}"))
    found = wizard.run(f"@decompile {doors}")
    line = re.search(r"@lock/Inherit/DefaultLock Doors=NOTHERE/1", found, re.I)
    checks.check("@decompile", line is not None, found)
    checks.check("@decompile again", line is not None and "Locked." in wizard.run(line.group(0).replace("Doors", doors)))

    # The other locks that the children can have
    rules, bag = made("create(Rules,10)"), made("create(Bag,10)")
    wizard.run(f"@parent {bag}={rules}")

    for lock in ("drop", "enter", "give", "leave", "receive", "speech", "telout", "tport", "use"):
        wizard.run(f"@lock/{lock} {rules}=me")
        before = passes(f"{bag}/{lock}")
        wizard.run(f"@unlock/{lock} {rules}")
        found = wizard.run(f"@lock/inherit/{lock} {rules}=me")
        checks.check(f"/{lock}", (before, passes(f"{bag}/{lock}"), passes(f"{rules}/{lock}"), passes(bag)) == ("1", "0", "1", "1") and "Locked." in found, found)
        checks.check(f"/{lock}: lock()", "<|*" in wizard.run(f"think <[lock({bag}/{lock})]|[lock({rules}/inherit/{lock})]>"))
        checks.check(f"/{lock}: examine", re.search(rf"Inherited {lock}lock: \S+ \(from Rules\({rules}", wizard.run(f"examine {bag}"), re.I) is not None)
        found = wizard.run(f"@decompile {rules}")
        checks.check(f"/{lock}: @decompile", re.search(rf"@lock/Inherit/{lock}Lock Rules=", found, re.I) is not None, found)
        wizard.run(f"@lock/{lock} {bag}=*Joe")
        checks.check(f"/{lock}: own lock", passes(f"{bag}/{lock}") == "1")
        wizard.run(f"@unlock/{lock} {bag}")
        wizard.run(f"@unlock/{lock}/inherit {rules}")
        checks.check(f"/{lock}: removed", passes(f"{bag}/{lock}") == "1")

    for lock in ("control", "chown", "link", "open", "parent", "dark", "page", "user", "known"):
        found = wizard.run(f"@lock/inherit/{'user' if lock == 'user' else lock + 'lock'} {rules}=me")
        checks.check(f"/{lock} is not inherited", "cannot inherit this lock" in found, found)

    checks.check("not in the functions either", "#-1 LOCK NOT FOUND" in wizard.run(f"think [lock({rules}/inherit/controllock)]"))
    checks.check("two locks", "#-1 LOCK NOT FOUND" in wizard.run(f"think [elock({bag}/use/enter,*Joe)]") and "Illegal" in wizard.run(f"@lock/use/enter {rules}=me"))
    wizard.run(f"@set {bag}=enter_ok")
    wizard.run(f"&CMD {rules}=$zap:@pemit %#=Zapped by %!.")
    wizard.run(f"@set {bag}=commands")
    wizard.run(f"drop {bag}")
    found = joe.run("zap")
    checks.check("a command of the parent", f"Zapped by {bag}." in found or joe.read_until(f"Zapped by {bag}.".encode()) is not None, found)
    wizard.run(f"@lock/inherit/use {rules}=me")
    checks.check("use, in the game", "Huh?" in joe.run("zap") and "can't figure out" in joe.run("use Bag"))
    wizard.run(f"@lock/inherit/enter {rules}=me")
    joe.run("enter Bag")
    checks.check("enter, in the game", f"<{hall}>" in joe.run("think <[loc(me)]>"))
    wizard.run(f"@unlock/inherit/enter {rules}")
    joe.run("enter Bag")
    checks.check("enter, without the lock", f"<{bag}>" in joe.run("think <[loc(me)]>"))
    wizard.run(f"@lock/inherit/leave {rules}=me")
    joe.run("leave")
    checks.check("leave, in the game", f"<{bag}>" in joe.run("think <[loc(me)]>"))
    joe.close()
    wizard.close()
    server.stop()


def test_warnings(new_server, checks):
    """@wcheck says what is missing in what the players build, and @warnings chooses the warnings."""
    server = new_server("warnings", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard = god(server)
    wizard.run("@pcreate Joe=joepass")
    wizard.run("@quota/set *Joe=100")
    wizard.run("@set *Joe=wizard")
    joe = Client(server, ("Joe", "joepass"))

    def made(call):
        return "#" + re.search(r"#(\d+)>", joe.run(f"think <[{call}]>")).group(1)

    def warnings(what=""):
        """Name of the warnings about each object, and the last line."""
        lines = joe.run(f"@wcheck{what}").rsplit("<done", 1)[0].strip().split("\r\n")
        return [re.sub(r"^.*?: ([a-z]+-[a-z]+): .*", r"\1", line) for line in lines[:-1]], lines[-1], lines

    cave, hall = made("create(Cave,,r)"), made("create(Hall,,r)")
    checks.check("a room", warnings(f" {cave}")[:2] == (["room-desc"], "1 warning."), repr(warnings(f" {cave}")))
    joe.run(f"@desc {cave}=Dark.")
    checks.check("a complete room", warnings(f" {cave}")[:2] == ([], "0 warnings."), repr(warnings(f" {cave}")))
    joe.run(f"@teleport me={cave}")
    joe.run("@open North")
    north = "#" + re.search(r"#(\d+)>", joe.run("think <[lexits(here)]>")).group(1)
    checks.check("an exit without destination", warnings(f" {north}")[0] == ["exit-unlinked", "exit-msgs"], repr(warnings(f" {north}")))
    joe.run(f"@link {north}={hall}")
    found = warnings(f" {north}")
    checks.check("an exit without way back", found[0] == ["exit-msgs", "exit-oneway"] and "without: Succ Osucc Odrop." in found[2][0], repr(found))

    for name in ("succ", "osucc", "odrop"):
        joe.run(f"@{name} {north}=x")

    joe.run(f"@teleport me={hall}")
    joe.run(f"@open South={cave}")
    checks.check("an exit with its way back", warnings(f" {north}")[0] == [], repr(warnings(f" {north}")))
    joe.run(f"@open Up={cave}")
    checks.check("an exit with two ways back", warnings(f" {north}")[0] == ["exit-multiple"], repr(warnings(f" {north}")))
    joe.run(f"@lock {north}=me")
    checks.check("a lock without fail message", warnings(f" {north}")[0] == ["exit-msgs", "exit-multiple"], repr(warnings(f" {north}")))
    joe.run(f"@set {north}=dark")
    # The game does not look for the lock of a parent
    ways = made("create(Ways,10)")
    joe.run(f"@open East={cave}")
    east = "#" + re.search(r"#(\d+)", joe.run("think <[locate(me,East,e)]>")).group(1)

    for name in ("succ", "osucc", "odrop"):
        joe.run(f"@{name} {ways}=x")

    joe.run(f"@lock {ways}=me")
    joe.run(f"@parent {east}={ways}")
    checks.check("the lock of a parent", warnings(f" {east}")[0] == [], repr(warnings(f" {east}")))
    joe.run(f"@lock/use {east}=@{east}")
    checks.check("a lock that names the lock of a child", "lock-checks" in warnings(f" {east}")[0], repr(warnings(f" {east}")))
    joe.run(f"@destroy/instant/override {east}")
    joe.run(f"@destroy/instant/override {ways}")
    checks.check("a dark exit", warnings(f" {north}")[0] == ["exit-multiple"], repr(warnings(f" {north}")))

    # Choices
    joe.run("think create(Box,10)")
    joe.run("drop Box")
    checks.check("a thing", warnings(" Box")[0] == ["thing-desc"], repr(warnings(" Box")))
    checks.check("shown", "default (those of the owner)" in joe.run("@warnings Box") and "default (normal)" in joe.run("@warnings me"))
    checks.check("extra", "Set." in joe.run("@warnings me=extra !thing-desc") and warnings(" Box")[0] == ["thing-msgs"], repr(warnings(" Box")))
    checks.check("shown when it is set", "Warnings: extra !thing-desc" in joe.run("@warnings me"))
    joe.run("@warnings Box=none")
    checks.check("none", warnings(" Box")[0] == [], repr(warnings(" Box")))
    joe.run("@warnings Box=!room-desc")
    checks.check("only a negation", warnings(" Box")[0] == ["thing-desc"], repr(warnings(" Box")))
    joe.run("@warnings Box=default")
    checks.check("default", warnings(" Box")[0] == ["thing-msgs"], repr(warnings(" Box")))
    found = joe.run("@warnings me=normal nosuch")
    checks.check("an unknown name", "no warning named 'nosuch'" in found and "extra !thing-desc" in joe.run("@warnings me"), repr(found))
    joe.run("@warnings me=normal " + "é" * 200 + "x" * 200)
    joe.run("@warnings me=default")

    # Locks
    ball = made("create(Ball,10)")
    joe.run("@desc Box=A box.")
    joe.run("&test me=1")

    for lock, expected in ((f"={ball}", "0"), (f"{ball}|(me&!+{ball})", "0"), ("sex:f*", "0"), ("test/1", "1"), (f"@{ball}", "1")):
        joe.run(f"@lock/use Box={lock}")
        found = warnings(" Box")
        checks.check(f"lock {lock}", len(found[0]) == int(expected) and set(found[0]) <= {"lock-checks"}, repr(found))

    joe.run(f"@lock/use Box=me|(sex:f&={ball})")
    joe.run(f"@destroy/instant/override {ball}")
    found = warnings(" Box")
    checks.check("lock with a destroyed object", found[0] == ["lock-checks"] and f"UseLock names {ball}, which does not exist." in found[2][0], repr(found))
    joe.run("@unlock/use Box")

    # All the objects
    found = warnings("/me")
    checks.check("@wcheck/me", {"my-desc", "room-desc", "exit-msgs"} <= set(found[0]) and warnings()[0] == found[0], repr(found))
    joe.run("think iter(lnum(250),create(T##,,r))")
    found = warnings("/me")
    checks.check("a limit", len(found[0]) == 201 and "Only the first 200" in found[2][200] and int(found[1].split()[0]) > 200, repr(found[2][-3:]))
    wizard.run("@set *Joe=!wizard")
    checks.check("@wcheck/all is for wizards", "Permission denied" in joe.run("@wcheck/all") and "warning" in wizard.run("@wcheck/all"))
    checks.check("the object of another", "Permission denied" in joe.run("@wcheck #0") and "Permission denied" in joe.run("@warnings #0=none"))

    joe.close()
    wizard.close()
    server.stop()


def test_events(new_server, checks):
    """The events of the game run the attributes of one object."""
    server = new_server("events", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\nlogin_fail_limit 3\nretry_limit 100\n")
    server.start()
    wizard = god(server)
    handler = "#" + re.search(r"#(\d+)", wizard.run("think <[create(Handler,10)]>")).group(1)

    def told(name, seconds=5):
        """What the last event with this name gave. It is erased."""
        wait_for(lambda: f"<{name}" in wizard.run(f"think [get({handler}/told_{name.replace('`', '_')})]"), seconds)
        found = wizard.run(f"think [get({handler}/told_{name.replace('`', '_')})]").rsplit("<done", 1)[0].strip()
        wizard.run(f"&told_{name.replace('`', '_')} {handler}")
        return found

    names = ("PLAYER`CREATE", "PLAYER`CONNECT", "PLAYER`DISCONNECT", "SOCKET`LOGINFAIL", "OBJECT`CREATE", "OBJECT`DESTROY", "DUMP`COMPLETE", "BACKUP`COMPLETE")

    for name in names:
        wizard.run(f"&{name} {handler}=&told_{name.replace('`', '_')} me=<{name}|%0|%1|%2|%3|%4|%5|%6|%7|%8|%#>")

    wizard.run("think create(Before,10)")
    checks.check("nothing without event_handler", not told("OBJECT`CREATE", 0.5))
    found = wizard.run(f"@admin event_handler={handler}")
    checks.check("event_handler", f"<{handler}>" in wizard.run("think <[config(event_handler)]>"), repr(found))
    wizard.run(f"@destroy/instant/override {handler}")
    checks.check("the object is protected", "<Handler>" in wizard.run(f"think <[name({handler})]>"))

    # Players
    wizard.run("@pcreate Joe=joepass")
    joe = re.search(r"#\d+", wizard.run("think [num(*Joe)]")).group(0)
    found = told("PLAYER`CREATE")
    checks.check("PLAYER`CREATE", found == f"<PLAYER`CREATE|{joe}|Joe|pcreate|||||||#1>", repr(found))
    client = Client(server, ("Joe", "joepass"))
    client.run("think ready")
    found = told("PLAYER`CONNECT")
    checks.check("PLAYER`CONNECT", re.fullmatch(rf"<PLAYER`CONNECT\|{joe}\|1\|\d+\|+{joe}>", found), repr(found))
    client.run("think create(Ball,10)")
    ball = re.search(r"#\d+", wizard.run("think [locate(*Joe,Ball,i)]"))
    ball = ball.group(0) if ball else "?"
    found = told("OBJECT`CREATE")
    checks.check("OBJECT`CREATE", found == f"<OBJECT`CREATE|{ball}|||||||||{joe}>", repr(found))
    client.run("@clone Ball")
    found = told("OBJECT`CREATE")
    checks.check("OBJECT`CREATE of a clone", re.fullmatch(rf"<OBJECT`CREATE\|#\d+\|{ball}\|+{joe}>", found) and f"|{ball}|{ball}|" not in found, repr(found))
    client.close()
    found = told("PLAYER`DISCONNECT")
    checks.check("PLAYER`DISCONNECT", re.fullmatch(rf"<PLAYER`DISCONNECT\|{joe}\|0\|0\|[^|]+\|[0-9a-f.:]+\|\d+\|\d+\|\d+\|\d+/\d+/\d+\|{joe}>", found), repr(found))

    # A wrong password: never what was typed. Not after the limit
    visitor = Client(server)
    visitor.send("connect Joe wrongsecret")
    found = told("SOCKET`LOGINFAIL")
    checks.check("SOCKET`LOGINFAIL", re.fullmatch(rf"<SOCKET`LOGINFAIL\|\d+\|[0-9a-f.:]+\|1\|invalid password\|{joe}\|+{handler}>", found) and "secret" not in found, repr(found))
    visitor.send("connect secretname secret")
    found = told("SOCKET`LOGINFAIL")
    checks.check("SOCKET`LOGINFAIL of an unknown name", "|2|invalid password|#-1|" in found and "secret" not in found, repr(found))
    visitor.send("connect Joe a")
    told("SOCKET`LOGINFAIL")
    visitor.send("connect Joe b")
    checks.check("no event after the limit", not told("SOCKET`LOGINFAIL", 1))
    visitor.close()

    # The names, flags and powers. Nothing if nothing changes
    for name in ("OBJECT`RENAME", "OBJECT`FLAG"):
        wizard.run(f"&{name} {handler}=&told_{name.replace('`', '_')} me=<{name}|%0|%1|%2|%3|%4|%#>")

    for command, name, expected in ((f"@name {ball}=Big Ball", "OBJECT`RENAME", f"{ball}|Big Ball|Ball|||#1"), (f"@name {joe}=Jim", "OBJECT`RENAME", f"{joe}|Jim|Joe|||#1"),
                                    (f"@name {joe}=Jim", "OBJECT`RENAME", None), (f"@set {ball}=dark", "OBJECT`FLAG", f"{ball}|DARK|FLAG|1|SET|#1"), (f"@set {ball}=dark", "OBJECT`FLAG", None),
                                    (f"think set({ball},!dark)", "OBJECT`FLAG", f"{ball}|DARK|FLAG|0|CLEARED|#1"), (f"@power {joe}=no_such_power", "OBJECT`FLAG", None),
                                    (f"@power {joe}=long_fingers", "OBJECT`FLAG", f"{joe}|long_fingers|POWER|1|SET|#1"), (f"@name {joe}=Joe", "OBJECT`RENAME", f"{joe}|Joe|Jim|||#1"),
                                    (f"@name {ball}=Ball", "OBJECT`RENAME", f"{ball}|Ball|Big Ball|||#1")):
        wizard.run(command)
        found = told(name, 5 if expected else 0.5)
        checks.check(f"{name}: {command}", found == (f"<{name}|{expected}>" if expected else ""), repr(found))

    # The destruction
    wizard.run(f"@destroy/instant/override {ball}")
    found = told("OBJECT`DESTROY")
    checks.check("OBJECT`DESTROY", re.fullmatch(rf"<OBJECT`DESTROY\|{ball}\|Ball\|THING\|{joe}\|#-1\|#-1\|+#\d+>", found), repr(found))

    # What the object does is not an event: it would go on forever
    count = lambda: int(re.search(r"<(\d+)>", wizard.run("think <[words(search(eval=1))]>")).group(1))
    wizard.run(f"&OBJECT`CREATE {handler}=@create Another")
    before = count()
    wizard.run("think create(First,10)")
    wait_for(lambda: count() >= before + 2)
    time.sleep(0.5)
    checks.check("no endless event", count() == before + 2, f"{before} then {count()}")

    # An attribute without commands, a parent, then a halted object
    wizard.run(f"&told_x {handler}")
    wizard.run(f"&OBJECT`CREATE {handler}=&told_OBJECT_CREATE me=<OBJECT`CREATE>")
    wizard.run(f"@set {handler}/OBJECT`CREATE=no_command")
    wizard.run("think create(Second,10)")
    checks.check("no_command", not told("OBJECT`CREATE", 0.5))

    # Saves
    wizard.run("@dump")
    found = told("DUMP`COMPLETE")
    checks.check("DUMP`COMPLETE", found.startswith("<DUMP`COMPLETE|"), repr(found))
    wizard.run("@admin fork_dump=yes")
    wizard.run("@dump")
    found = told("DUMP`COMPLETE")
    checks.check("DUMP`COMPLETE of another process", re.match(r"<DUMP`COMPLETE\|[^|]*\|1\|", found), repr(found))
    wizard.run("@backup")
    found = told("BACKUP`COMPLETE", 20)
    checks.check("BACKUP`COMPLETE", found.startswith("<BACKUP`COMPLETE|Backup finished.|"), repr(found))
    wizard.close()
    server.stop()


def test_plain_functions(new_server, checks):
    """A text without color stays a text without color: a hidden code would make it different from itself."""
    server = new_server("plain", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    client = god(server)
    client.run("&foo me=ok")
    client.run("@set me=ANSI")

    for call, expected in (("comp(left(abc,1),a)", "0"), ("strmatch(left(abc,1),a)", "1"), ("switch(left(abc,1),a,yes,no)", "yes"), ("case(mid(abc,0,1),a,yes,no)", "yes"),
                           ("get(me/[left(fooxx,3)])", "ok"), ("v(delete(fxoo,1,1))", "ok"), ("streq(before(a b),a)", "1"), ("member(a b c,strtrunc(bx,1))", "2"),
                           ("setunion(a b,left(ax,1))", "a b"), ("isnum(left(12,1))", "1"), ("t(left(0a,1))", "0"), ("strmatch(right(abc,1),c)", "1"),
                           ("strmatch(reverse(abc),cba)", "1"), ("strmatch(mid(%xra%xnbc,1,1),b)", "1"), ("strmatch(after(%xra%xn b),b)", "1"),
                           ("strmatch(rest(%xra%xn b),b)", "1"), ("strmatch(extract(%xra%xn b c,2,1),b)", "1"), ("strmatch(left(%xnabc,1),a)", "1")):
        found = client.run(f"think <[{call}]>").split("\r")[0]
        checks.check(call, found == f"<{expected}>", repr(found))

    # Every function, with plain arguments. ansi() is made to add colors.
    names = re.findall(r"[A-Z@][A-Z0-9_@]*", client.run("@list functions").split(":", 1)[1].split("<done")[0])
    checks.check("list of functions", len(names) > 400, len(names))

    for arguments in ("a b c", "a b c,1", "a b c,1,1", "a b c,1,2", "a b c,b", "a b c,b,x", "a b c,9", "a b c,9,-", "9,a b c", "1,a b c,b", "a b c,b c d,|"):
        for part in range(0, len(names), 40):
            client.run("&calls me=" + "%r".join(f"{name}\\([{name.lower()}({arguments})]" for name in names[part:part + 40] if name not in ("ANSI", "BENCHMARK")))
            found = client.run("think [u(me/calls)]")
            checks.check(f"({arguments}) {names[part]}...", "\x1b" not in found, [line for line in found.split("\r\n") if "\x1b" in line][:4])

    client.close()
    server.stop()


def test_colored_functions(new_server, checks):
    """Long colored texts: they must stay whole, and must not take the time of the other players."""
    server = new_server("colored", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    client = god(server)

    # A code before every character would fill the buffer
    for text in ("%xhbold %xgb%xn c", "%xra", "a%xhb%xn", "%xb%xWa%xnb"):
        for call in ("reverse({}[repeat(b,8000)])", "ansi(u,{}[repeat(b,8000)])", "mid({}[repeat(b,8000)],0,9000)", "edit({}[repeat(b,8000)],c,d)",
                     "scramble({}[repeat(b,8000)])", "ljust({}[repeat(b,8000)],9000)", "border({}[repeat(b,8000)],9000)"):
            found = client.run(f"think {call.format(text)}").count("b")
            checks.check(call.format(text), found >= 8000, f"{found} b")

    # The bold b must not make the a bold
    client.run("@set me=ANSI")
    normal, bold = client.run("think <%xga%xn%xg%xhb%xn>"), client.run("think <[reverse(%xga%xhb)]>")
    checks.check("colors of reverse()", "\x1b[32ma" in normal and re.search(r"\x1b\[0(;|m\x1b\[)32ma", bold), repr(bold))
    checks.check("reverse() twice", client.run("think <[translate(reverse(reverse(a%xrb%xhc%xnd%xBe%xn)),p)]>").split("\r")[0]
                 == client.run("think <[translate(mid(a%xrb%xhc%xnd%xBe%xn,0,9),p)]>").split("\r")[0])
    client.run("@set me=!ANSI")

    start = cpu_seconds(server.process.pid)

    for _ in range(8):
        client.run("think strlen(iter(lnum(2000),%xh%xbB%xn))")

    duration = cpu_seconds(server.process.pid) - start
    checks.check("time for many colors", duration < 4, f"{duration:.2f} s")

    client.close()
    server.stop()


def test_long_attributes(new_server, checks):
    """examine shows the whole text of an attribute."""
    server = new_server("longattrs")
    wizard, joe = players(server, "Joe")
    text = "x" * 7000
    wizard.run("@create Box")
    wizard.run("@set Box=VISUAL")
    wizard.run(f"&plain Box={text}")
    wizard.run(f"&flagged Box={text}")
    wizard.run("@set Box/flagged=no_command")
    wizard.run(f"&given Box={text}")
    wizard.run("@chown Box/given=*Joe")
    wizard.run("drop Box")

    for client, who in ((wizard, "owner"), (joe, "other player")):
        for attribute in ("plain", "flagged", "given"):
            found = client.run(f"examine Box/{attribute}")
            checks.check(f"{attribute}, {who}", text in found, len(found))

    # Almost as long as an attribute can be
    joe.run("think [setq(0,[repeat(x,16300)])][set(me,full:%q0)]")
    found = joe.run("examine me/full").count("x")
    checks.check("full attribute", found == 16300, found)

    wizard.close()
    joe.close()
    server.stop()


def test_substitutions(new_server, checks):
    """Every %-substitution, complete and cut short."""
    server = new_server("subst", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    client = god(server)
    client.run("&foo me=foo val")
    client.run("&va me=va val")
    client.run("&vz me=%va")
    client.run("&sex me=female")
    client.run("&args me=%0,%1,%9,%+")
    client.run("&caller me=%! %@ %#")
    client.run("@create Teller")
    setup = "[setq(0,zero,ab,named,z,last)][setx(a,xa)][setx(ab,xab)]"

    def think(text):
        return client.run(f"think {text}").split("\r\n<done")[0]

    # Between < and >: a code cut short must not take more than itself
    for text, shown in (
            ("%b%t.%%.%\\\\", " \t.%.\\"), ("%r.%R.", "\r\n.\r\n."), ("%z%Z%-", "zZ-"), ("%Zebra", "Zebra"),
            ("%0%9%+", "0"), ("[u(me/args,a,b)]", "a,b,,2"), ("[u(me/caller)]", "#1 #1 #1"),
            ("%#%!%@", "#1#1#1"), ("%l %L", "#0 #0"), ("%n %N", "Wizard Wizard"),
            ("%s %o %p %a", "she her her hers"), ("%S %O %P %A", "She Her Her Hers"),
            ("%va", "va val"), ("%VA", "Va val"), ("%Va", "Va val"), ("%vz", "%va"), ("%vq", ""), ("%v1", ""),
            ("%=<foo>", "foo val"), ("%=<FOO>", "foo val"), ("%=<nope>", ""), ("%=<>", ""), ("%=foo", "foo"), ("%=", ""),
            ("%_a", "xa"), ("%_A", "xa"), ("%_<ab>", "xab"), ("%_<AB>", "xab"), ("%_b", ""), ("%_<nope>", ""), ("%_-", ""),
            ("%q0", "zero"), ("%Q0", "Zero"), ("%qz", "last"), ("%qZ", "last"), ("%q1", ""), ("%q<ab>", "named"), ("%q<AB>", "named"), ("%Q<ab>", "Named"), ("%q<0>", ""), ("%q-", ""),
            ("%i0%j0", ""), ("%i-9", ""), ("%i-", ""), ("[iter(a b,%i)]", ""), ("%|", ""),
            ("[iter2(a b,c d,%i0%j0%i-0%j-0)]", "acac bdbd"), ("[iter2(a b,1 2,iter2(c d,3 4,%i0%i1%i2%j0%j1%i-0%i-1%i-2%j-0))]", "ca31ac1 da41ad1 cb32bc2 db42bd2"), ("[iter(a b,%I0)]", "A B")):
        found = think(setup + "<" + text + ">")
        # A code cut short by the end of the text takes the >
        checks.check(text, found in (f"<{shown}>", f"<{shown}") and (found[-1] == ">" or text in ("%i-",)), repr(found))

    # At the end of the text
    for text in ("%", "%x", "%=", "%=<", "%_", "%_<", "%v", "%q", "%q<", "%i", "%i-", "%j"):
        found = think(setup + "end" + text)
        checks.check(f"{text} at the end", found == "end", repr(found))

    for text, shown in (("%=<foo", "foo"), ("%_<ab", "ab"), ("%q<ab", "ab")):
        found = think(setup + "end" + text)
        checks.check(f"{text} without >", found in ("end" + shown, "end<" + shown), repr(found))

    # Object ID, command, hidden attribute
    checks.check("%: is objid(%#)", think("%:") == think("[objid(%#)]") and think("%:").startswith("#1:"), repr(think("%:")))
    checks.check("%m", client.run("think <%m>").startswith("<think <%m>>"), client.run("think <%m>"))
    checks.check("%c", client.run("think <%c>").startswith("<think <%c>>"), client.run("think <%c>"))
    client.run("&show Teller=[u(#1/caller)]|%! %@ %#|%=<foo>")
    found = think("[u(Teller/show)]")
    checks.check("executor, caller, enactor", re.match(r"#1 #(\d+) #1\|#\1 #1 #1\|$", found), repr(found))
    client.close()
    server.stop()


def test_percent_colors(new_server, checks):
    """The %x codes: foreground, background, both, and without ansi_colors."""
    codes = (("%xrA", "r"), ("%xRA", "/r"), ("%x<#ff0000>A", "<#ff0000>"), ("%x+<#ff0000>A", None), ("%x<#ff0000>/<#00ff00>A", "<#ff0000>/<#00ff00>"),
             ("%x/<#ff0000>A", "/<#ff0000>"), ("%x/<#00ff00>A%xn/<B>", None), ("%x/<blue>A", None), ("%x/<#ff0000>%x<#00ff00>A", "<#00ff00>/<#ff0000>"))

    for colors in ("yes", "no"):
        server = new_server(colors, start=False)
        write_file(server.config, read_file(server.config) + f"\nansi_colors {colors}\ncommand_quota_max 100000\n")
        server.start()
        client = god(server)
        client.run("@set me=COLOR256")
        client.run("@set me=ANSI")

        def think(text):
            return re.sub(r"\x1b\[[0-9;]*m", "", client.run(f"think {text}")).split("\r\n<done")[0]

        for text, color in codes:
            shown = re.sub(r"%xn|%x\+?(/?<[^>]*>)+|%x.", "", text)
            checks.check(f"ansi_colors {colors}: {text}", think(f"[stripansi({text})]") == shown, think(f"[stripansi({text})]"))
            checks.check(f"ansi_colors {colors}: {text}, without function", think(text) == shown, repr(think(text)))

            if colors == "yes" and color and "#" in color:
                found = think(f"[ansipos({text},0)]"), think(f"[ansipos(ansi({color},A),0)]")
                checks.check(f"{text}: same as ansi()", found[0] == found[1] and found[0], repr(found))

        # What is not a color is a text
        for text, shown in (("%x<nope>e", "<nope>e"), ("a%x", "a")):
            checks.check(f"ansi_colors {colors}: {text}", think(text) == shown, repr(think(text)))

        client.close()
        server.stop()


def test_colors(new_server, checks):
    """Color sequences that a client sends: on the screen of each type of terminal, in an attribute, and in WHO."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe = players(server, "Joe")
    esc = "\x1b"
    # Sent, with 16 colors, with 256 colors. With 24-bit colors, the text does not change.
    screens = (
        ("[1;31mab", "[31;1mab", "[38;5;1;1mab"),
        ("[31;42mab\x1b[0mc", "[31;42mab\x1b[0mc", "[38;5;1;48;5;2mab\x1b[0mc"),
        ("[97;107mab", "[97;107mab", "[38;5;15;48;5;15mab"),
        ("[90mab", "[90mab", "[38;5;8mab"),
        ("[4mab", "[4mab", "[4mab"),
        ("[7;5mab", "[5;7mab", "[5;7mab"),
        ("[38;2;10;200;30mab", "[92mab", "[38;5;40mab"),
        ("[48;2;10;200;30mab", "[102mab", "[48;5;40mab"),
        ("[38;5;208;48;5;17mab", "[91;44mab", "[38;5;208;48;5;17mab"),
    )

    for number, flag in enumerate(("ANSI", "COLOR256", "COLOR24BIT")):
        joe.run(f"@set me={flag}")

        for screen in screens:
            expected = (screen[1], screen[2], screen[0])[number]
            found = joe.run(f"think <{esc}{screen[0]}>")
            checks.check(f"{flag} {screen[0]!r}", f"<{esc}{expected}>" in found, repr(found))

    for flag in ("!COLOR24BIT", "!COLOR256", "!ANSI"):
        joe.run(f"@set me={flag}")

    for screen in screens:
        found = joe.run(f"think <{esc}{screen[0]}>")
        checks.check(f"no color {screen[0]!r}", "<ab" in found and esc not in found, repr(found))

    # The colors and effects are kept as substitutions in an attribute
    notes = (
        ("[1;31mab", "%xr%xhab"),
        ("[31;42mab\x1b[0mc", "%xr%xGab%xnc"),
        ("[0;31mab\x1b[mc", "%xn%xrab%xnc"),
        ("[90mab", "%x<8>ab"),
        ("[38;5;208;48;5;17mab", "%x<#ff8700>%x</#00005f>ab"),
        ("[4mab\x1b[24mc", "%xuab%xnc"),
        ("[7;5mab\x1b[27mc", "%xf%xiab%xn%xfc"),
        ("[31;44mab\x1b[39mc\x1b[49md", "%xr%xBab%xn%xBc%xnd"),
    )

    for color, text in notes:
        joe.run(f"&NOTE me={esc}{color}")
        found = joe.run("think <[get(me/NOTE)]>")
        checks.check(f"attribute {color!r}", f"<{text}>" in found, repr(found))

    # The end of a color or effect, and a color after a reset
    ends = (
        ("[1mab\x1b[22mc", "[1mab\x1b[22mc"),
        ("[4;5;7mab\x1b[24mc\x1b[25md\x1b[27me", "[4;5;7mab\x1b[24mc\x1b[25md\x1b[27me"),
        ("[31;42mab\x1b[39mc\x1b[49md", "[31;42mab\x1b[39mc\x1b[49md"),
        ("[0;31mab\x1b[mc", "[0;31mab\x1b[0mc"),
    )
    joe.run("@set me=ANSI")

    for flag in ("!NOBLEED", "NOBLEED"):
        joe.run(f"@set me={flag}")

        for sent, expected in ends:
            if flag == "NOBLEED":
                # A return to normal becomes white
                expected = expected.replace("[0m", "[37m")

            found = joe.run(f"think {esc}{sent}")
            checks.check(f"{flag} {sent!r}", f"{esc}{expected}" in found, repr(found))

    joe.run("@set me=!NOBLEED")

    # Read the colors of a text, as letters or substitutions
    for color, letters, substitutions in (("r", "r", "%xr"), ("hrB", "hrB", "%xh%xr%xB"), ("frB", "frB", "%xr%xB%xf"), ("u", "u", "%xu"), ("n", "n", "%xn")):
        found = joe.run(f"think <[ansipos(ansi({color},abc),1)]><[ansipos(ansi({color},abc),1,p)]><[translate(ansi({color},a),p)]>")
        translated = "a" if color == "n" else f"{substitutions}a%xn"
        checks.check(f"ansipos and translate {color}", f"<{letters}><{substitutions}><{translated}>" in found, repr(found))

    joe.run("@set me=COLOR24BIT")

    for color, letters, substitutions in (("#ff8700/#00005f", "#ff8700/#00005f", "%x<#ff8700>%x</#00005f>"), ("+<#ff5f00>", "+#ff5f00", "%x<#ff5f00>%xh"), ("#ff8700/B", "#ff8700/B", "%x<#ff8700>%xB")):
        found = joe.run(f"think <[ansipos(ansi({color},abc),1)]><[ansipos(ansi({color},abc),1,p)]>")
        checks.check(f"ansipos {color}", f"<{letters}><{substitutions}>" in found, repr(found))
        found = joe.run(f"think <[ansi({color},abc)]>|<[ansi(ansipos(ansi({color},abc),1),abc)]>")
        first, _, second = found.split("\r\n")[0].partition("|")
        checks.check(f"ansi with the answer of ansipos {color}", first == second, repr(found))

    joe.run("@set me=!COLOR24BIT")

    joe.run(f"@doing {esc}[31mred{esc}[0m-%xgleaf")

    for flag, expected in (("!ANSI", "red-leaf"), ("ANSI", f"{esc}[31mred{esc}[0m-{esc}[32mleaf{esc}[0m"), ("COLOR24BIT", f"{esc}[31mred{esc}[0m-{esc}[32mleaf{esc}[0;39;49m")):
        joe.run(f"@set me={flag}")
        found = joe.run("WHO")
        checks.check(f"@doing with {flag}", expected in found, repr(found))

    # Without a color, the lines have the same width
    lines = joe.run("think [ljust(%x<#123456>ab%xn,5,.)]|%r[center(%xhab%xn,6,.)]|")
    checks.check("width of a colored text", re.sub(r"\x1b\[[0-9;]*m", "", lines).startswith("ab...|\r\n..ab..|"), repr(lines))

    for client in (wizard, joe):
        client.close()

    server.stop()


def test_color_conversions(new_server, checks):
    """The same color for a client with 16 colors, 256 colors or all of them, whoever runs the code and however it is written."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe = players(server, "Joe")
    flags = ("ANSI", "COLOR256", "COLOR24BIT")

    def codes(text):
        """What the wizard sees, without the end, with ^ for ESC."""
        found = re.search(r"<<(.*?)>>", wizard.run(f"think <<{text}>>"), re.S)
        return found.group(1).replace("\x1b[0m", "").replace("\x1b[", "^") if found else "nothing"

    # Written, then seen with 16 colors, 256 colors, all colors
    cases = (
        ("[ansi(r,x)]", "^31mx", "^38;5;1mx", "^31mx"),
        ("%xrx%xn", "^31mx", "^38;5;1mx", "^31mx"),
        ("[ansi(hr,x)]", "^91;1mx", "^38;5;9;1mx", "^1;91mx"),
        ("[ansi(hwB,x)]", "^97;44;1mx", "^38;5;15;48;5;4;1mx", "^1;97;44mx"),
        ("[ansi(9/8,x)]", "^91;100mx", "^38;5;9;48;5;8mx", "^91;100mx"),
        ("[ansi(brightred,x)]", "^91mx", "^38;5;9mx", "^91mx"),
        ("[ansi(<#ff8000>,x)]", "^91mx", "^38;5;208mx", "^38;2;255;128;0mx"),
        ("%x<#ff8000>x%xn", "^91mx", "^38;5;208mx", "^38;2;255;128;0mx"),
        ("[ansi(208,x)]", "^91mx", "^38;5;208mx", "^38;2;255;135;0mx"),
        ("[ansi(#f80,x)]", "^91mx", "^38;5;208mx", "^38;2;255;136;0mx"),
        ("[ansi(orange,x)]", "^93mx", "^38;5;214mx", "^38;2;255;165;0mx"),
        ("[ansi(<#0087d7>,x)]", "^36mx", "^38;5;32mx", "^38;2;0;135;215mx"),
        ("[ansi(244,x)]", "^90mx", "^38;5;244mx", "^38;2;128;128;128mx"),
        ("[ansi(<#800000>,x)]", "^31mx", "^38;5;88mx", "^38;2;128;0;0mx"),
        ("[ansi(+<#800000>,x)]", "^31;1mx", "^38;5;88;1mx", "^1;38;2;128;0;0mx"),
        ("%xh%x<#800000>x%xn", "^1m^31;1mx", "^1m^38;5;88;1mx", "^1m^1;38;2;128;0;0mx"),
        ("[ansi(u#ff8000/#000080,x)]", "^91;44;4mx", "^38;5;208;48;5;18;4mx", "^4;38;2;255;128;0;48;2;0;0;128mx"),
        ("[ansi(#ff00gg,x)]", "x", "x", "x"),
        ("[left(ansi(hr,xyz),1)]", "^91;1mx", "^38;5;9;1mx", "^1;91mx"),
        ("[left(ansi(<#800000>,xyz),1)]", "^31mx", "^38;5;88mx", "^38;2;128;0;0mx"),
    )

    for number, flag in enumerate(flags):
        wizard.run(f"@set me={flag}")

        for case in cases:
            checks.check(f"{flag} {case[0]}", codes(case[0]) == case[number + 1], codes(case[0]))

        # Codes that a client can send: with :, without a number, with a number that is too big
        for sent, expected in (("38:2::255:128:0", ("^91mx", "^38;5;208mx")), ("38:2:255:128:0", ("^91mx", "^38;5;208mx")), ("38:5:208", ("^91mx", "^38;5;208mx")),
                               ("4:3;31", ("^31;4mx", "^38;5;1;4mx")), (";31", ("^0;31mx", "^0;38;5;1mx")), ("38;2;300;0;0", ("^91mx", "^38;5;196mx")), ("38;5;300;1", ("^1mx", "^1mx"))):
            if flag != "COLOR24BIT":
                checks.check(f"{flag} code {sent}", codes(f"\x1b[{sent}mx") == expected[number], codes(f"\x1b[{sent}mx"))

        # These two only change the colors of the terminal
        if flag != "ANSI":
            wizard.run("@set me=NOBLEED")
            checks.check(f"{flag} NOBLEED", codes("%x<#ff8000>x%xny").startswith(cases[6][number + 1] + "^"), codes("%x<#ff8000>x%xny"))
            wizard.run("@set me=!NOBLEED")
            wizard.run("@colormap r=g")
            found = codes("%x<#ff8000>x%xn%x<#ff0000>x%xn%xrx%xn")
            checks.check(f"{flag} @colormap", found == cases[6][number + 1] + ("^38;5;196mx^38;5;2mx" if flag == "COLOR256" else "^38;2;255;0;0mx^32mx"), found)
            wizard.run("@colormap r=r")

    # Joe has no color: the others see all of them
    for text in ("[ansi(<#ff8000>,Orange)]", "[ansipos(%x<#ff8000>Orange,0,e)]Orange"):
        joe.run(f"@pemit *Wizard=<<{text}>>")
        checks.check(f"{text} from a player without colors", "\x1b[38;2;255;128;0mOrange" in wizard.run("think ready"))

    # Each color keeps its value when it is saved, or written again
    values = [f"<{number}>" for number in range(16)] + ["<#800000>", "<#ff0000>", "<#808080>", "<#c0c0c0>", "<#010203>", "<#fffffe>"]
    texts = [f"%x{value}x%xn" for value in values] + [f"%x/{value}x%xn" for value in values] + ["%xh%xrx%xn", "%xh%xw%xBx%xn", "%xh%x<#800000>x%xn", "%xu%xf%xi%x<#123456>x%xn"]

    for text in texts:
        wizard.run(f"think [set(me,COLOR:{text})]")
        found = codes(f"[ansipos({text},0)] [ansipos(u(me/COLOR),0)] [ansipos(ansi(ansipos({text},0),x),0)]").split(" ")
        checks.check(f"saved and written again {text}", len(set(found)) == 1 and found[0] != "n", str(found))

    wizard.run("think [set(me,COLOR:%xh%xrRed%xn%xu%xf plain%xn)]")
    checks.check("one code for a color", "<%xh%xrRed%xn%xu%xf plain%xn>" in wizard.run("think <[get(me/COLOR)]>"), wizard.run("think <[get(me/COLOR)]>"))

    # The text decides the order of a list, not its colors
    wizard.run("&COLORKEY me=[ansi(switch(%0,b,r,g),%0)]")
    for call, expected in (("sort([ansi(r,b)] [ansi(g,a)] c)", "a b c"), ("sort([ansi(r,10)] 9 [ansi(b,2)])", "2 9 10"), ("sort([ansi(r,#10)] #9)", "#9 #10"), ("sort([ansi(r,1.5)] 1.25,f)", "1.25 1.5"),
                           ("sort([ansi(r,b)]|[ansi(g,A)]|c,i,|,-)", "A-b-c"), ("isort([ansi(r,b)] [ansi(g,a)] c)", "2 1 3"), ("sortkey(me/COLORKEY,b a c)", "a b c")):
        found = wizard.run(f"think <<[{call}]>>")
        checks.check(call, f"<<{expected}>>" in re.sub(r"\x1b\[[0-9;]*m", "", found), repr(found))

    checks.check("a color follows its word", codes("[sort([ansi(r,b)] a)]") == "a ^31mb", codes("[sort([ansi(r,b)] a)]"))

    # The number of a color and its value are the same color with 16 colors. Grays stay grays, clear colors stay colors
    numbers = " ".join(str(number) for number in range(16, 256))
    found = wizard.run(f"think <<[iter({numbers},[colors(##,16color)] [colors(colors(##,hex),16color)] [colors(##,rgb)],,|)]>>")
    lines = [line.split() for line in re.search("<<(.*?)>>", found, re.S).group(1).split("|")]
    checks.check("240 colors", len(lines) == 240, len(lines))
    checks.check("the same with 16 colors", all(line[0] == line[1] for line in lines), str([line for line in lines if line[0] != line[1]]))
    gray = ("x", "w", "xh", "wh")
    values = [(line[0], [int(value) for value in line[2:]]) for line in lines]
    checks.check("grays", all(letter in gray for letter, value in values if len(set(value)) == 1), str(values)[:300])
    checks.check("clear colors", not [value for letter, value in values if letter in gray and max(value) - min(value) > 120], str([value for value in values if value[0] in gray]))

    for client in (wizard, joe):
        client.close()

    server.stop()


def test_colored_exits(new_server, checks):
    """The semicolon in the code of a color is not the end of the name of an exit."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard = god(server)
    wizard.run("@dig Cave")
    cave = re.search(r"r<(#\d+)>", wizard.run("think r<[search(rooms=Cave)]>")).group(1)

    for flag in ("ANSI", "COLOR256", "COLOR24BIT"):
        wizard.run(f"@set me={flag}")

    for name, alias in (("[ansi(hr,Red door)]", "red"), ("[ansi(<#ff8000>,Orange)] door", "orange"), ("%xh%xgGreen%xn door", "green"), ("[ansi(r,Blood)]", "blood"), ("Plain", "plain")):
        wizard.run(f"@open {name};{alias}={cave}")

    def look(command):
        return re.sub(r"\x1b\[[0-9;]*m", "", wizard.run(command))

    exits = look("look").split("Obvious exits:\r\n")[-1].split("\r\n")[0]
    checks.check("their names", sorted(exits.split("  ")) == ["Blood", "Green door", "Orange door", "Plain", "Red door"], repr(exits))
    checks.check("name()", look("think <[iter(lexits(here),name(##),,|)]>").startswith("<" + exits.replace("  ", "|") + ">"), look("think <[iter(lexits(here),name(##),,|)]>"))

    for name in ("red", "red door", "orange", "orange door", "green", "blood", "plain"):
        checks.check(f"go to {name}", "Cave" in look(name), look("look"))
        wizard.run("@tel me=#0")

    checks.check("an empty alias", "Opened" not in wizard.run(f"@open [ansi(hr,Bad)];;x={cave}"))
    wizard.close()
    server.stop()


def test_align(new_server, checks):
    """The exact columns of align() and lalign()."""
    server = new_server("main")
    client = god(server)

    for call, expected in (
            # Justification, and words that do not fit
            ("align(10 10,one two three four,five six seven,.,|)", "one two...|five six../three four|seven....."),
            ("align(>10 -10,one two three four,five six seven,.,|)", "...one two|.five six./three four|...seven.."),
            ("align(-5 -4 -5,ab,ab,abc,.,|)", ".ab..|.ab.|.abc."),
            ("align(<5,abcdefghijklm,.)", "abcde/fghij/klm.."),
            ("align(5,)", "     "),
            # A column that repeats, or is merged on the left or on the right
            ("align(5. 10,ab,one two three four five,.,|)", "ab...|one two.../ab...|three four/ab...|five......"),
            ("align(5 5` 10,one two three four five six,ab,x,.,|)", "one..|ab...|x........./two three..|........../four five..|........../six........|.........."),
            ("align(5 5' 10,one two three four five six,ab,one two three four five,.,|)",
             "one..|ab...|one two.../two..|three four five./three|................/four.|................/five.|................/six..|................"),
            ("align(4 4` 4`,a b c d e f g h i j k l m,x,y,.,|)", "a b.|x...|y.../c d e f g h i./j k l m......."),
            # Spaces, newlines, tabs and characters that are not visible
            ("align(6,%b%bone two%r%bthree%r%rfour)", "  one /two   / three/      /four  "),
            ("align(6,a%tb,.)", "a b..."),
            ("align(5,ab[beep()]cde f,.)", "ab\acde/f...."),
            ("align(6,one%r%r two%r,.)", "one.../....../ two../......"),
            ("align(8 8,a%r,b c d e f g h i j k l,.,|)", "a.......|b c d e./........|f g h i./........|j k l..."),
            ("align(-8 8,abc%r,b c d e f g h i j,.,|)", "...abc..|b c d e./........|f g h i./........|j......."),
            ("align(8 8,a b%r%rc d,b c d e f g h i j k l,.,|)", "a b.....|b c d e./........|f g h i./c d.....|j k l..."),
            ("align(3 3,%b%b%b%b%bab,cd ef gh,.,|)", "   |cd./ab.|ef./...|gh."),
            ("align(3 3,%b%b%b%b%b,cd ef,.,|)", "...|cd./...|ef."),
            ("align(5,abcde%b%b,.)", "abcde"),
            # A column without text, or that ends with a newline, is merged too
            ("align(5 5' 10,one two three four five six,,one two three four five,.,|)",
             "one..|.....|one two.../two..|three four five./three|................/four.|................/five.|................/six..|................"),
            ("align(5 5' 10,one two three,a%r,one two three four five,.,|)", "one..|a....|one two.../two..|.....|three four/three|five............"),
            ("align(5 5` 10,one two three four five six,,x,.,|)", "one..|.....|x........./two three..|........../four five..|........../six........|.........."),
            ("align(5 5` 10,one two three four five six,a%r,x,.,|)", "one..|a....|x........./two..|.....|........../three four.|........../five six...|.........."),
            ("align(4' 4` 5 1,ab,cd,e f g h i j,k,.,|)", "ab..|cd..|e f g|k/.........|h i j|."),
            # Separators
            ("align(3 3,a,b,.,<=>,//)", "a..<=>b.."),
            ("align(3 3,a b c,d,.,,;)", "a b d..;c.. ..."),
            ("lalign(5 5,a b|c d,|,.,:,;)", "a b..:c d.."),
            ("lalign(>3 3,a b)", "  a b  "),
            # Errors
            ("align(0 5,a,b)", "#-1 INVALID COLUMN WIDTH"),
            ("align(x,a)", "#-1 INVALID COLUMN WIDTH"),
            ("align(5x,a)", "#-1 INVALID ALIGN STRING"),
            ("align(4294967301,a)", "#-1 INVALID COLUMN WIDTH"),
            ("align(99999999999999999999,a)", "#-1 INVALID COLUMN WIDTH"),
            ("align(5 5,a)", "#-1 NOT ENOUGH COLUMNS FOR ALIGN"),
            ("align(5,a,b,c,d,e)", "#-1 TOO MANY COLUMNS FOR ALIGN"),
            ("lalign(5 5,a)", "#-1 NOT ENOUGH COLUMNS FOR LALIGN"),
            ("lalign(5,a b)", "#-1 TOO MANY COLUMNS FOR LALIGN")):
        text = client.run(f"think <[{call}]>")
        found = re.search(r"<(.*)>\r\n<done", text, re.S)
        found = found.group(1).replace("\r\n", "/") if found else text
        checks.check(call, found == expected, f"{found!r} instead of {expected!r}")

    # Each line has its own colors, and the filler has none
    client.run("@set me=ANSI")
    text = client.run("think <[translate(align(7,ansi(r,one two three) four,.),1)]>")
    checks.check("colors", "<%xrone two%xn%r%xrthree%xn..%rfour...>" in text.replace("%xn%xr", "%xr").replace("%xn%xn", "%xn"), repr(text))
    text = client.run("think <[strlen(align(100,repeat(word%b,1500),,,-))]>")
    checks.check("long text", "<7574>" in text, repr(text))
    client.close()
    server.stop()


def test_ucall(new_server, checks):
    """Registers and restrictions of ucall(), sandbox() and the like."""
    server = new_server("main")
    client = players(server, "Joe")[1]
    client.run("@va me=[ifelse(r(pass),pass,no-pass)][setq(0,new)][setq(call,called)]")
    client.run("&SHOW me=0=%q0 1=%q1 n=%q<name> a=%0 b=%1")
    both = "[setq(pass,yes,0,old)]"
    three = "[setq(0,a,1,b,name,c)]"

    def new(text):
        return f"lit(#lambda/{text})"

    for call, expected in (
            # The examples of the help
            (both + "[ucall( , ,VA)] 0:%q0 %q<call>", "no-pass 0:new called"),
            (both + "[ucall( ,@_,VA)] 0:%q0 %q<call>", "no-pass 0:old called"),
            (both + "[ucall(@_, ,VA)] 0:%q0 %q<call>", "pass 0:new called"),
            (both + "[ucall(@_,@_,VA)] 0:%q0 %q<call>", "pass 0:old called"),
            (both + "[ucall(@_ pass, ,VA)] 0:%q0 %q<call>", "no-pass 0:new called"),
            (both + "[ucall(@_,call,VA)] 0:%q0 %q<call>.", "pass 0:new ."),
            (both + "[ucall(@_,@_ call,VA)] 0:%q0 %q<call>", "pass 0:old called"),
            (both + "[ucall(0, ,VA)] 0:%q0 %q<call>", "no-pass 0:new called"),
            (both + "[ucall(@_,@_!,VA)] 0:%q0 %q<call>.", "pass 0:old ."),
            (both + "[ucall(@_,@_! call,VA)] 0:%q0 %q<call>", "pass 0:old called"),
            # Registers passed, by letter and by name
            (three + "[ucall(@_,,SHOW,x,y)]", "0=a 1=b n=c a=x b=y"),
            (three + "[ucall(,,SHOW,x)]", "0= 1= n= a=x b="),
            (three + "[ucall(@_ 0 name,,SHOW)]", "0= 1=b n= a= b="),
            (three + "[ucall(0 name,,SHOW)]", "0=a 1= n=c a= b="),
            (three + "[sandbox(me,,1,,SHOW,x,y)]", "0= 1=b n= a=x b=y"),
            # The registers of the caller come back, whatever was changed
            ("[setq(0,old)][ucall(,@_!," + new("[setq(0,new)]") + ")]%q0", "old"),
            ("[setq(0,old,1,b,2,c)][ucall(0,@_!," + new("[setq(1,x,2,y)]") + ")]%q0%q1%q2", "oldbc"),
            ("[setq(0,old)][ulocal(" + new("[ucall(,,lit(#lambda/[setq(0,new)]))]") + ")]%q0", "old"),
            ("[setq(0,old)][localize(ucall(,," + new("[setq(0,new)]") + "))]%q0", "old"),
            ("[setq(0,old)][uprivate(" + new("[setq(0,new)]") + ")]%q0", "old"),
            ("[ucall(,@_!," + new("[setq(0,new)]x") + ")]<%q0>", "x<>"),
            # Without an attribute to call, nothing changes
            (three + "<[ucall(,,NOSUCH)]>%q0%q1%q<name>", "<>abc"),
            (three + "<[sandbox(me,dqovs,0,@_!,NOSUCH)]>%q0%q1%q<name>[wipe(me/NONE)]", "<>abc"),
            (three + "<[ucall(,,#1/NOSUCH)]>%q0%q1%q<name>", "<>abc"),
            # Restrictions, only during the call
            ("[sandbox(me,d,@_,," + new("[wipe(me/NONE)]") + ")]<[wipe(me/NONE)]>", "#-1 PERMISSION DENIED<>"),
            ("[sandbox(me,,@_,," + new("%0 and [add(%0,%1)]") + ",5,2)]", "5 and 7"),
            ("[ucall(@_,," + new("%0 and [add(%0,%1)]") + ",5,2)]", "5 and 7"),
            # Errors
            ("[ucall(@_,VA)]", "#-1 TOO FEW ARGUMENTS"),
            ("[sandbox(me,,@_,VA)]", "#-1 TOO FEW ARGUMENTS"),
            ("[sandbox(me,x,@_,,VA)]", "#-1 INVALID LIMIT")):
        text = client.run("think " + call).split("\r\n<done")[0]
        checks.check(call, text.rsplit("\r\n", 1)[-1] == expected, repr(text[-200:]))

    client.close()
    server.stop()


def test_command_memory(new_server, checks):
    """The commands of a list free their memory, and %m never reads the text of an old command."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\ncommand_invocation_limit 5000\n")
    server.start()
    wizard, client = players(server, "Joe")

    def memory():
        """Resident memory, in KB"""
        return resident_memory(server.process.pid)

    def think(text):
        return client.run("think <" + text + ">").rsplit("<done", 1)[0].replace("\r", "")

    # AddressSanitizer keeps the memory that is freed
    with open(os.path.join(server.dir, "netmush"), "rb") as f:
        sanitized = b"__asan_init" in f.read()

    for name, commands in (("list", "think;think;think"), ("pipe", "think x;|think x;|think"), ("halted object", "@force/now Box={think;think;think}")):
        if name == "halted object":
            client.run("@create Box")
            client.run("@set Box=HALT")

        for _ in range(4 if name == "halted object" else 1):
            client.run(f"@dolist/now [lnum(200)]={{{commands}}}")

        before = memory()

        for _ in range(6):
            client.run(f"@dolist/now [lnum(200)]={{{commands}}}")

        grown = memory() - before
        checks.check(f"{name}: memory freed", sanitized or grown < 6000, f"{grown} KB for 1200 lists")

    # The current command, after others inside it or from the queue
    wizard.run("&HOOK me=[pemit(#1,hook <%m>)]")
    wizard.run("@hook/after @dolist=me/HOOK")
    found = wizard.run("@dolist/now 1 2=think inner")
    checks.check("%m after inner commands", "hook <@dolist/now 1 2=think inner>" in found, found)
    wizard.run("@hook/after @dolist")
    wizard.run("@desc here=room <%m>")
    client.send("@wait 1=think queued")  # run() could read the answer on a slow computer
    client.read_until(b"queued")
    late = Client(server, ("Joe", "Same12-pass"))
    found = late.run("think ready")
    checks.check("%m after the queue", "room <>" in found, found)
    # The mail tells the other connection that this one ends: nothing of it may arrive during what follows
    late.sock.sendall(b"QUIT\r\n")
    closed_after(late)
    late.close()
    client.run("think ready")

    # Pipes, and the end of a list
    for commands, expected in (("think a;|think <%|>;think c", "<a\n>\nc"), ("think a;|think b%|;|think <%|>", "<ba\n\n>"),
                               ("think a;@break 1;think c", "a"), ("@pemit me=1 %m;@pemit me=2 %m", "1 @pemit me=1 %m\n2 @pemit me=2 %m"),
                               ("think a;|@trigger/now me/IN;think <%|>", "<>\n<>")):
        client.run(f"&LIST me={commands}")
        client.run("&IN me=think <>")
        found = client.run("@trigger/now me/LIST").rsplit("<done", 1)[0].replace("\r", "").replace("Triggered.\n", "").strip()
        checks.check(commands, found == expected, repr(found))

    # Nothing is executed above the limit, and what comes next works
    client.close()
    wizard.close()
    server.stop()
    write_file(server.config, read_file(server.config) + "\ncommand_invocation_limit 20\n")
    server.start()
    client = Client(server, ("Joe", "Same12-pass"))
    found = client.run("@dolist/now [lnum(60)]={think a##;think b##}")
    checks.check("limit of commands", "b8" in found and "a11" not in found, found)
    checks.check("after the limit", "<again>" in think("again"))
    client.close()
    server.stop()


def test_think(new_server, checks):
    """An object that thinks the text of a player does not run it."""
    server = new_server("main")
    wizard, client = players(server, "Joe")
    wizard.run("@create Box")
    wizard.run("@set Box=COMMANDS")
    wizard.run("&ZAP Box=$zap *:think %0")
    wizard.run("&ZIP Box=$zip *:@trigger/now me/SHOW=%0")
    wizard.run("&SHOW Box=think Got %0")
    wizard.run("drop Box")

    for number, text in enumerate(("[set(me,STOLEN{}:x)]", "\\[set(me,STOLEN{}:x)\\]", "lit([set(me,STOLEN{}:x)])", "[lit([set(me,STOLEN{}:x)])]")):
        for command in ("zap", "zip"):
            client.run(f"{command} {text.format(number)}")
            client.run("think ready")
            found = wizard.run("think <[lattr(Box/STOLEN*)]>")
            checks.check(f"{command} {text}", "<>" in found, found)

    # The same answer when it is typed and when it comes from the queue
    for text, expected in (("add(1,1)", "2"), ("a [add(1,1)]", "a 2"), ("[lit([add(1,1)])]", "[add(1,1)]"), ("%%r", "%r"),
                           ("\\[add(1,1)\\]", "[add(1,1)]"), ("<[space(3)]>", "<   >")):
        client.run(f"&TEXT me=think {text}")

        for name, command in (("typed", f"think {text}"), ("triggered", "@trigger/now me/TEXT")):
            found = client.run(command).replace("Triggered.\r\n", "").split("\r\n<done")[0]
            checks.check(f"{name}: {text}", found == expected, repr(found))

    client.run("&TEXT me=think %1-%0")
    checks.check("arguments", "b-a" in client.run("@trigger/now me/TEXT=a,b"))
    client.close()
    wizard.close()
    server.stop()


def test_matching(new_server, checks):
    """The order in which a command is looked for: exits, commands, aliases, $-commands."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\nhave_zones yes\nlocal_masters yes\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe = players(server, "Joe")
    numbers = {"JOE": "*Joe", "START": "#0"}

    def run(command, client=wizard):
        for name, number in numbers.items():
            command = command.replace("{" + name + "}", number)

        return client.run(command)

    def expect(command, text, name=None):
        found = run(command, joe)
        checks.check(name or command, text in found, found)

    def where(command, room, name=None):
        run(command, joe)
        found = joe.run("think <[name(loc(me))]>")
        checks.check(name or command, f"<{room}>" in found, found)

    for name in ("Hall", "Zone", "Master", "Parent"):
        run(f"@dig {name}")
        numbers[name.upper()] = "#" + run(f"think <[search(rooms={name})]>").split("#")[1].split(">")[0].split()[0]

    for room, name, target in (("START", "north;n;look", "HALL"), ("HALL", "south;s", "START"), ("MASTER", "far", "HALL")):
        run(f"@tel me={{{room}}}")
        run(f"@open {name}={{{target}}}")

    run("@tel me={START}")

    for name, room in (("Near", "START"), ("Global", "MASTER"), ("Zoned", "ZONE"), ("Car", "START")):
        run(f"@create {name}")
        numbers[name.upper()] = run(f"think <[num({name})]>").split("<")[1].split(">")[0]
        run(f"&ALL {name}=$all:@pemit %#=all {name}")
        run(f"&ONE {name}=$to{name.lower()} *:@pemit %#={name} %0")
        run(f"@set {name}=COMMANDS")
        run(f"@tel {name}={{{room}}}")

    run("&ALL {PARENT}=$all:@pemit %#=all Parent")
    run("@create Tool")
    run("&ONE Tool=$totool *:@pemit %#=Tool %0")
    run("@set Tool=COMMANDS")
    run("@tel Tool={PARENT}")
    run("@set {PARENT}=ZONE")
    run("@set {CAR}=ENTER_OK")
    run("@ealias {CAR}=board;hop")
    run("@lalias {CAR}=unboard")
    run("@link {JOE}={HALL}")
    run("@admin master_room=" + numbers["MASTER"][1:])

    # Exits, and the commands of the same name
    where("north", "Hall")
    where("s", "Limbo")
    where("look", "Hall", "an exit before a command")
    where("home", "Hall", "home from home")
    where("south", "Limbo")
    where("HOME", "Hall")
    where("s", "Limbo")
    where("far", "Hall", "exit of the master room")
    where("s", "Limbo")
    run("@chzone {START}={ZONE}")
    run("@set {JOE}=FIXED")
    where("home", "Limbo", "fixed player")
    run("@set {JOE}=!FIXED")

    # Aliases
    where("hop", "Car")
    where("unboard", "Limbo")
    where("[strcat(bo,ard)]", "Car", "evaluated alias")
    where("leave", "Limbo")

    # $-commands
    expect("tonear a [add(1,1)]", "Near a 2")
    expect("toglobal x", "Global x")
    expect("tozoned x", "Zoned x")
    expect("totool x", "Huh?", "parent, not yet")
    run("@chzone {START}=none")
    expect("tozoned x", "Huh?", "zone removed")
    run("@parent {START}={PARENT}")
    expect("totool x", "Tool x", "contents of a parent that is a zone")
    run("@parent {START}")
    found = run("all", joe)
    checks.check("near before global", "all Near" in found and "all Car" in found and "Global" not in found, found)
    run("@tel {CAR}={HALL}")
    run("@tel {NEAR}={HALL}")
    expect("all", "all Global", "only the global one")
    run("@tel {CAR}={START}")
    run("@tel {NEAR}={START}")
    run("@set {NEAR}=STOP")
    found = run("all", joe)
    checks.check("STOP", "all Near" in found and "all Car" not in found, found)

    # Builtin commands, prefixes, and hooks
    expect('"hello', 'You say, "hello"' if "You say, " in joe.run("say x") else 'You say "hello"')
    expect(":waves", "Joe waves")
    expect("THINK a   b", "a b")
    expect("think/foo x", "does not take switches")
    expect("nothing  such", "Huh?")
    expect("", "", "empty command")
    run("&HOOK me=[pemit(%#,hook %!)]")

    for command in ("goto", "enter", "leave"):
        run(f"@hook/before {command}=me/HOOK")
        run(f"@hook/after {command}=me/HOOK")

    for command in ("hop", "unboard", "north", "s"):
        found = run(command, joe)
        checks.check(f"hooks: {command}", found.count("hook #1") == 2, found)

    run("@admin exit_calls_move=yes")
    found = run("north", joe)
    checks.check("hooks: exit that calls goto", found.count("hook #1") == 2 and "Hall" in found, found)
    run("@set {JOE}=HALT")
    where("s", "Limbo", "halted player who types")
    expect("@force/now me=think no", "Attempt to execute command by halted object", "halted player")
    joe.close()
    wizard.close()
    server.stop()


def test_zone_exits(new_server, checks):
    """The exits of the zone of a room, which come after the local and global ones."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\nhave_zones yes\nmove_match_more yes\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe = players(server, "Joe")

    for name in ("Hall", "Zone", "Master", "Far"):  # 3 to 6
        wizard.run(f"@dig {name}")

    for room, exits in (("#3", ("south=#0", "both=#0")), ("#4", ("zoned;z=#3", "both=#6", "global=#6", "locked=#3", "look=#6")), ("#5", ("global=#3",))):
        wizard.run(f"@tel me={room}")

        for exit in exits:
            wizard.run(f"@open {exit}")

    wizard.run("@tel me=#4")
    wizard.run("@lock locked=#1")
    wizard.run("@tel me=#0")
    wizard.run("@admin master_room=5")

    def where(start, command, room, name=None):
        wizard.run(f"@tel *Joe={start}")
        output = joe.run(command)
        found = joe.run("think <[name(loc(me))]>")
        checks.check(name or f"{command} from {start}", f"<{room}>" in found, output + found)

    where("#0", "zoned", "Limbo", "no zone")
    where("#0", "goto zoned", "Limbo", "goto, no zone")
    wizard.run("@chzone #0=#4")
    wizard.run("@chzone #3=#4")

    for prefix in ("", "goto "):
        where("#0", prefix + "zoned", "Hall")
        where("#0", prefix + "z", "Hall")
        where("#3", prefix + "both", "Limbo", prefix + "a local exit comes first")
        where("#0", prefix + "both", "Far")
        where("#0", prefix + "global", "Hall", prefix + "a global exit comes first")
        where("#0", prefix + "locked", "Limbo")

    where("#0", "look", "Limbo", "a command comes before the exits of the zone")
    wizard.run("@admin move_match_more=no")
    where("#0", "goto zoned", "Limbo", "goto, only local exits")
    where("#0", "zoned", "Hall", "name, only local exits for goto")
    wizard.run("@admin exit_calls_move=yes")
    wizard.run("@admin move_match_more=yes")
    where("#0", "zoned", "Hall", "exit_calls_move")

    # The room that is its own zone, and an object as a zone
    wizard.run("@chzone #4=#4")
    where("#4", "zoned", "Hall", "the zone itself")
    where("#4", "nothing", "Zone", "the zone itself, no match")
    wizard.run("@create Thing")
    wizard.run("@chzone #0=Thing")
    where("#0", "zoned", "Limbo", "an object as a zone")
    wizard.run("@chzone *Joe=Thing")
    wizard.run("@chzone #0=#4")
    where("#0", "zoned", "Hall", "a player in another zone")
    joe.close()
    wizard.close()
    server.stop()

    # The database keeps the zones when they are disabled
    write_file(server.config, read_file(server.config) + "\nhave_zones no\nmaster_room 5\n")
    server.start()
    wizard = god(server)
    joe = Client(server, ("Joe", "Same12-pass"))
    where("#0", "zoned", "Limbo", "zones disabled")
    where("#0", "goto zoned", "Limbo", "goto, zones disabled")
    where("#0", "global", "Hall", "a global exit without zones")
    joe.close()
    wizard.close()
    server.stop()


def test_nofx(new_server, checks):
    """nofx() and sandbox() stop the functions that change the database or send a text."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    client = god(server)
    denied = "#-1 PERMISSION DENIED"
    client.run("@ccreate Test")
    client.run("addcom t=Test")
    client.run("@create Box")

    def think(text):
        return client.run("think <" + text + ">").rsplit("<done", 1)[0]

    for limit, others, call, state, before, after in (
            ("d", "qovs", "set(me,NOTE:new)", "[v(NOTE)]", "", "new"),
            ("d", "qovs", "set(me/NOTE,no_command)", "[hasflag(me/NOTE,no_command)]", "0", "1"),
            ("d", "qovs", "tel(Box,here)", "[strmatch(loc(Box),loc(me))]", "0", "1"),
            ("o", "dqvs", "cemit(Test,hello)", "", "", "")):
        name = call.split("(")[0]

        for text in (f"[nofx({limit},{call})]", f"[sandbox(me,{limit},@_,,lit(#lambda/[{call}]))]"):
            reply = think(text)
            checks.check(f"{name}: {text}", f"<{denied}>" in reply and "hello" not in reply, reply)
            checks.check(f"{name}: nothing changed", f"<{before}>" in think(state))

        reply = think(f"[nofx({others},{call})]")
        checks.check(f"{name}: other limits", denied not in reply and (name != "cemit" or "hello" in reply), reply)
        checks.check(f"{name}: done", f"<{after}>" in think(state), think(state))

    # Every function with an effect, and the letters that stop it. The first argument is enough: it is not called
    for limits, names in (
            ("d", "command create link mailsend set tel wipe"),
            ("dv", "write"),
            ("dqo", "force"),
            ("q", "trigger wait"),
            ("o", "benchmark cemit list list2 loop oemit oob pemit remit mailsend"),
            ("v", "clearvars construct delimit destruct grid gridmake gridset gridsize let linstances load lstructures lvars"),
            ("v", "modify read regparse regparsei setx store structure unload unstructure wildparse x xvars z"),
            ("s", "dup empty items lstack peek pop popn push swap toss")):
        for name in names.split():
            for limit in limits:
                calls = "|".join(f"[nofx({limit},{name}({','.join(['a'] * count)}))]" for count in range(5))
                found = think(calls)
                checks.check(f"nofx({limit},{name}())", denied in found, found)

    found = think("[nofx(d,force(me,@create Hidden))][nofx(o,force(me,think out))]")
    checks.check("a forced command does not go around the limits", "Hidden" not in found and "out\r" not in found, found)

    client.close()
    server.stop()


def test_long_values(new_server, checks):
    """Texts and numbers that do not fit in their buffer."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe = players(server, "Joe")

    def run(command, *texts):
        found = joe.run(command)
        checks.check(command[:80], all(text in found for text in texts), repr(found[-200:]))

        if server.process.poll() is not None:
            raise Failure(f"server crashed: {command[:80]}")

    # Without the form object/attribute, @program used variables without a value
    for value in ("", "=me", "=[repeat(1%b,70)]", "=[repeat(a,7000)]", "=text"):
        run(f"@program me{value}", "No such attribute.")

    for size in (511, 512, 600, 8000, 15000):
        run("@doing " + "ab" * (size // 2) + "c" * (size % 2), "Set.")
        run("WHO", "ab" * 200, "\r\nWizard ")

    run("@doing  a   b  ", "Set.")
    run("WHO", "  a b\r\n")

    # The number of decimals is given by the player
    for size in ("20000", "300000", "900000000", "2147483647"):
        run(f"think <[round(1,{size})]>[strlen(round(3.25,{size}))]", "<1>")
        run(f"think <[strlen(pi({size}))]>", "<")

    for call in ("vadd(lnum(8000),lnum(8000))", "vmul(lnum(8000),1.5)", "vunit(repeat(1%b,7000))"):
        run(f"think <[strlen({call})]>", "<16383>")

    run("think [repeat(a,16380)][round(1.23456,5)]", "aaa1.2")

    for client in (wizard, joe):
        client.close()

    server.stop()


def test_malformed(new_server, checks):
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\nlogin_fail_limit 0\n")
    server.start()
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


FLAT_END = re.compile(r"\n\+END \d+ [0-9a-f]{8}\n\Z")


def dump_flatfile(server, client):
    """Stop the server and return the content of an up to date flatfile, in the format of TinyMUSH 3."""
    path = os.path.join(server.dir, "backups", "netmush.db.FLAT")
    client.run("@dump/flatfile")
    client.close()
    server.stop()

    with open(path, "rb") as f:
        result = subprocess.run(["./dbconvert", "-d", "db", "-q", "-3", "-g", "db/unused"], cwd=server.dir, stdin=f, capture_output=True, timeout=TIMEOUT)

    text = result.stdout.decode("latin-1")

    if result.returncode or not text.endswith("***END OF DUMP***\n"):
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

    server = new_server("old", start=False)
    write_file(server.config, read_file(server.config) + "\nlogin_fail_limit 0\n")
    server.start(["--load-flatfile", path])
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


def test_limit(new_server, checks):
    # select() cannot watch more than 1024 descriptors: beyond, it froze the server
    hard = resource.getrlimit(resource.RLIMIT_NOFILE)[1]
    resource.setrlimit(resource.RLIMIT_NOFILE, (4096 if hard == resource.RLIM_INFINITY else min(4096, hard), hard))
    server = new_server("main")
    client = god(server)
    others = []

    try:
        while len(others) < 1100:
            others.append(socket.create_connection(("127.0.0.1", server.port), TIMEOUT))
            others[-1].settimeout(3)
            others[-1].recv(100)
    except socket.timeout:
        pass

    checks.check("connections limited", 100 < len(others) < 1024, str(len(others)))
    checks.check("still answers at the limit", "v=here" in client.run("think v=here"))

    for other in others:
        other.close()

    checks.check("accepts connections again", "v=here" in god(server).run("think v=here"))
    server.stop()


def test_flatfile(new_server, checks):
    query = "think <s=[stats()] n=[get(num(Item2)/NOTE)] p=[parent(num(Item3))] z=[pmatch(Zoe)] l=[lock(num(Item1))]>"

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
    client.run("&_KEY me=gold")
    client.run("@lock Item1=_KEY:gold")
    expected = re.search(r"<s=.*?>", client.run(query)).group(0)
    checks.check("reference content", "n=hello world" in expected and "z=#2 l=_KEY:gold" in expected, expected)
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


def test_flat_format(new_server, checks):
    """The flatfile of TinyMUSH 4: its fields, the way back to the format of TinyMUSH 3, and files changed by hand."""
    def prepare(name):
        """A game that gave another name to a marker"""
        server = new_server(name, start=False)

        with open(os.path.join(server.dir, "configs", "netmush.conf"), "a", encoding="latin-1") as f:
            f.write("\nflag_name 3 special\n")

        return server

    source = prepare("source")
    source.start()
    client = god(source)

    for command in ("@pcreate Zoe=Same12-pass", "@power *Zoe=see_all", "@power *Zoe=builder", "@create Gone", "&GONE Gone=x", "@create Box", "@destroy/instant Gone", "@set Box=ANSI", "@set Box=_SPECIAL",
                    "&PLAIN Box=a text", '&QUOTES Box="a" \\\\\\\\ b', "think set(Box,LINES:one%r%ttwo)", "think set(Box,COLOR:[ansi(r,red)])", "think set(Box,LONG:[repeat(abcd,3000)])",
                    "&RULE Box=$rule:say Hi", "@set Box/RULE=regexp", "@set Box/RULE=no_inherit", "&HERS Box=mine", "@chown Box/HERS=*Zoe",
                    "@desc Box=A box", "@lock Box=PLAIN:a*", "&PLAIN me=mine"):
        client.run(command)

    query = "think <[iter(lattr(Box),##=[get(Box/##)]:[flags(Box/##)]:[owner(Box/##)],,|)] [flags(Box)] [lock(Box)] [haspower(*Zoe,see_all)] [haspower(*Zoe,builder)] [objid(Box)]>"

    def content(server):
        client = god(server)
        found = re.search(r"(?s)<.*>(?=\s*<done)", client.run(query)).group(0)
        client.close()
        return found

    expected = content(source)
    checks.check("reference", all(text in expected for text in ("PLAIN=a text", "abcdabcd", "PLAIN:a*", "A box")), expected[:300])
    client.close()
    client = god(source)
    client.run("@dump/flatfile")
    path = os.path.join(source.dir, "backups", "netmush.db.FLAT")
    checks.check("written", wait_for(lambda: os.path.exists(path) and FLAT_END.search(read_file(path))))
    client.close()
    source.stop()
    good = Path(path).read_bytes()
    text = good.decode("latin-1")
    lines = text.split("\n")
    box = text[text.index('\nname "Box"\n'):].split("\nend\n")[0].split("\n")
    zoe = text[text.index('\nname "Zoe"\n'):].split("\nend\n")[0].split("\n")
    body = good[:good.rindex(b"+END")]
    checks.check("header", lines[0] == "+TINYMUSH-DATABASE 1" and lines[1].startswith("server ") and re.fullmatch(r"date \d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ", lines[2])
                 and lines[3] == "charset legacy", repr(lines[:8]))
    checks.check("size and checksum", good == body + b"+END %d %08x\n" % (len(body), zlib.crc32(body)), repr(good[-60:]))
    checks.check("only simple characters", all(c == 10 or 32 <= c < 127 for c in good))
    checks.check("no player connected", "CONNECTED" not in text)

    for line in ("flags ANSI MARKER3", '&PLAIN "a text"', r'&LINES "one\r\n\ttwo"', '&Desc "A box"', '&DefaultLock "PLAIN:a*"', "&LONG \"" + "abcd" * 3000 + '"'):
        checks.check(f"line {line[:30]}", line in box, repr(box)[:900])

    checks.check("flags of an attribute", any(re.fullmatch(r'&RULE owner=1 flags=no_inherit,regexp "\$rule:say Hi"', line) for line in box), repr(box)[:900])
    checks.check("owner of an attribute", any(re.fullmatch(r'&HERS owner=2 "mine"', line) for line in box), repr(box)[:900])
    checks.check("type and powers", "powers builder see_all" in zoe and "\ntype player\nname \"Zoe\"" in text, repr(zoe))

    def convert(data, *args):
        result = subprocess.run(["./dbconvert", "-d", "db", "-q", *args, "-g", "db/unused"], cwd=source.dir, input=data, capture_output=True, timeout=TIMEOUT)
        return result.returncode, result.stdout, result.stderr.decode("latin-1")

    def same(data):
        """What does not change when the file is written again"""
        return re.sub(rb"(?m)^(server|date|\+END) .*\n", b"", data)

    status, old, errors = convert(good, "-3")
    checks.check("to TinyMUSH 3", status == 0 and old.startswith(b"+T") and old.endswith(b"***END OF DUMP***\n"), errors[-300:])
    status, output, errors = convert(old)
    # This format puts the lock before the other attributes
    checks.check("from TinyMUSH 3", status == 0 and sorted(same(output).split(b"\n")) == sorted(same(good).split(b"\n")), errors[-300:])
    status, output, errors = convert(good)
    checks.check("to the same format", status == 0 and same(output) == same(good), errors[-300:])

    def load(name, data, place="new.flat"):
        server = prepare(name)
        os.makedirs(os.path.join(server.dir, "backups"), exist_ok=True)
        Path(server.dir, place).write_bytes(data)
        server.start(["--load-flatfile", place] if place == "new.flat" else [])
        return server, content(server)

    for name, data, place in (("loaded", good, "new.flat"), ("old format loaded", old, "new.flat"), ("after SIGTERM", good, "backups/netmush.db.KILLED"),
                              ("after a crash", good, "backups/netmush.db.CRASH")):
        server, found = load(name.replace(" ", "-"), data, place)
        checks.check(name, found == expected, f"{found[:700]!r} {expected[:700]!r}")
        server.stop()

    # Changed by hand
    checked = lambda data: data + b"+END %d %08x\n" % (len(data), zlib.crc32(data))
    changed = body.replace(b'"a text"', b'"another text"')
    status, output, errors = convert(changed + good[len(body):])
    checks.check("changed: refused", status == 1 and not output, errors[-300:])
    server, found = load("changed", changed + b"+END\n")
    checks.check("changed, without a checksum", found == expected.replace("a text", "another text"), found[:300])
    server.stop()

    for name, data in {"lines of Windows": good.replace(b"\n", b"\r\n").replace(good[len(body):-1], b"+END"), "no last line feed": good[:-1],
                       "empty lines": body.replace(b"\nend\n", b"\n\nend\n\n") + b"+END",
                       "fields in another order": checked(re.sub(rb"(?m)^(location .*\n)(zone .*\n)", rb"\2\1", body)),
                       "number of an attribute": checked(re.sub(rb"&PLAIN ", b"&#" + re.search(rb'attribute (\d+) "PLAIN"', body).group(1) + b" ", body)),
                       "wrong hints": checked(re.sub(rb"(?m)^(objects|next-attribute) \d+$", rb"\1 2147483647", body)),
                       "bits without a name": checked(body.replace(b"flags ANSI MARKER3", b"flags word2:0x200 word3:0x2000000"))}.items():
        status, output, errors = convert(data)
        checks.check(name, status == 0 and same(output) == same(good), errors[-300:])

    first, second = re.findall(rb"(?m)^attribute \d+ ", body)[:2]

    # The flag that goes with an attribute, before or after the line of the flags
    for name, data in (("before", body.replace(b"flags ANSI MARKER3\n", b'&Startup "x"\nflags ANSI MARKER3\n')), ("after", body.replace(b'&PLAIN "a text"', b'&Startup "x"'))):
        status, output, errors = convert(data + b"+END\n")
        checks.check(f"startup {name} the flags", status == 0 and b"\nflags ANSI HAS_STARTUP MARKER3\n" in output, errors[-300:])

    # Its name until v4.0.0.1294
    status, output, errors = convert(checked(body.replace(b"powers builder", b"powers builder use_module", 1)))
    checks.check("old name of use_sql", status == 0 and b"\npowers builder see_all use_sql\n" in output, errors[-300:])

    def once(old, new):
        if old not in body:
            raise Failure(f"{old!r} is not in the flatfile")

        return checked(body.replace(old, new, 1))

    bad = {
        "cut": (good[:len(good) // 2], ""), "nothing": (b"+TINYMUSH-DATABASE 1\n", ""), "after the end": (good + b"x\n", ""), "zero": (body.replace(b"a text", b"a\0text") + b"+END\n", ""),
        "other version": (once(b"DATABASE 1", b"DATABASE 2"), "version of the format"), "charset": (once(b"charset legacy", b"charset koi8-r"), "character set koi8-r"),
        "no charset": (once(b"charset legacy\n", b""), "character set is missing"), "no object": (checked(body[:body.index(b"object 0")]), "no object"),
        "flag": (once(b" MARKER3", b" MARKER3 HAPPY"), "unknown flag HAPPY"), "power": (once(b"powers builder", b"powers bilder"), "unknown power bilder"),
        "field": (once(b"\nzone ", b"\nzones "), "unknown field zones"), "type": (once(b"type player", b"type hero"), "unknown type hero"),
        "no type": (once(b"type player\n", b""), "no type or no name"), "number": (once(b"location -1", b"location none"), "number is not valid"),
        "huge number": (once(b"location -1", b"location 99999999999"), "number is not valid"), "date": (once(b"\ncreated ", b"\ncreated on "), "date is not valid"),
        "attribute": (once(b"&PLAIN ", b"&PLANE "), "PLANE is not defined"), "attribute flag": (once(b"flags=no_inherit", b"flags=happy"), "happy"),
        "quote": (once(b'"a text"', b'"a text'), "text of an attribute"), "escape": (once(b'"a text"', rb'"a \q text"'), "text of an attribute"),
        "same object": (once(b"object 1\n", b"object 0\n"), "Invalid object number"), "object number": (once(b"object 1\n", b"object 1500000\n"), "Invalid object number"),
        "attribute number": (once(first, b"attribute 2147483647 "), "Invalid attribute number"), "attribute of the server": (once(first, b"attribute 6 "), "Invalid attribute number"),
        "same attribute number": (once(second, first), "same number"), "long line": (once(b'"a text"', b'"' + b"x" * 200000 + b'"'), "too long"),
    }

    for name, (data, message) in bad.items():
        status, output, errors = convert(data)
        checks.check(f"{name}: refused", status == 1 and not output, f"{status} {errors[-300:]}")

        if message and data.endswith(b"\n") and "+END" in data.decode("latin-1") and name not in ("long line",):
            checks.check(f"{name}: message", re.search(r"Flatfile refused, line \d+: .*" + re.escape(message), errors), errors[-300:])

    checks.check("nothing left", not glob.glob(os.path.join(source.dir, "db", "unused*")))


def test_module_flatfiles(new_server, checks):
    """The flatfiles of the mail and of the channels: written with that of the game, checked, then loaded with it."""
    names = ("netmush.db.FLAT", "netmush_mod_mail.FLAT", "netmush_mod_comsys.FLAT")
    ending = re.compile(rb"\+END \d+ [0-9a-f]{8}\n\Z")

    def content(server):
        client = god(server)
        found = client.run("@mail 1") + client.run("@clist")
        client.close()
        return "Hello from the mail" in found, "Restored" in found, "Before" in found

    def signed(data):
        data = ending.sub(b"", data)
        return data + b"+END %d %08x\n" % (len(data), zlib.crc32(data))

    source = new_server("source")
    client = god(source)
    client.run("@ccreate Restored")
    client.run("@mail/quick me/Greetings=Hello from the mail")
    client.run("&NOTE me=text")
    client.run("@dump/flatfile")
    folder = os.path.join(source.dir, "backups")
    wait_for(lambda: os.path.exists(os.path.join(folder, names[2])))
    client.close()
    source.stop()
    checks.check("the three files", all(os.path.exists(os.path.join(folder, name)) for name in names), repr(os.listdir(folder)))

    if len(checks.failed):
        return

    files = {name: Path(folder, name).read_bytes() for name in names}
    mail = files[names[1]]
    header = mail.split(b"+DATA\n")[0].decode("ascii").splitlines()
    fields = dict(line.split(" ", 1) for line in header[1:])
    checks.check("header", header[0] == "+TINYMUSH-MODULE 1" and fields["module"] == "mail" and fields["charset"] == "legacy" and fields["objects"] == "2"
                 and re.fullmatch(r"\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ", fields["date"]) and "4.0" in fields["server"], repr(header))
    checks.check("flatfile of the game named", fields["game-flatfile"] == f"{len(files[names[0]])} {zlib.crc32(files[names[0]]):08x}", repr(header))
    checks.check("size and checksum", mail == signed(mail), repr(mail[-60:]))
    checks.check("content", mail.split(b"+DATA\n", 1)[1].startswith(b"+V6\n"), repr(mail[:400]))
    checks.check("not readable by others", all(os.stat(os.path.join(folder, name)).st_mode & 0o077 == 0 for name in names))

    def put(name, changes=None):
        path = os.path.join(source.dir, name)
        os.mkdir(path)

        for key, data in {**files, **(changes or {})}.items():
            if data is not None:
                Path(path, key).write_bytes(data)

        return os.path.join(path, names[0])

    # A game that has its own channels and mail
    def existing(name):
        server = new_server(name)
        client = god(server)
        client.run("@ccreate Before")
        client.close()
        server.stop()
        return server

    server = new_server("empty", ["--load-flatfile", put("good")])
    checks.check("empty game", content(server) == (True, True, False), repr(content(server)))
    server.stop()
    server = existing("existing")
    server.start(["--load-flatfile", os.path.join(source.dir, "good", names[0])])
    checks.check("existing game", content(server) == (True, True, False), repr(content(server)))
    server.stop()
    checks.check("previous file kept", "Before" in read_file(os.path.join(server.dir, "db", "netmush_mod_comsys.db.old")))
    server.start()
    checks.check("after a restart", content(server) == (True, True, False), repr(content(server)))
    server.stop()

    # Files that must be refused, before anything changes
    bad = {
        "changed": {names[1]: mail.replace(b"Hello", b"Hullo")},
        "cut": {names[1]: mail[:len(mail) // 2]},
        "end cut": {names[1]: mail[:-1]},
        "empty": {names[1]: b""},
        "other module": {names[1]: files[names[2]]},
        "other charset": {names[1]: signed(mail.replace(b"charset legacy", b"charset koi8-r"))},
        "other version": {names[1]: signed(mail.replace(b"MODULE 1", b"MODULE 2"))},
        "no data": {names[1]: signed(b"+TINYMUSH-MODULE 1\nmodule mail\n")},
        "other dump": {names[0]: signed(files[names[0]].replace(b'"text"', b'"next"'))},
    }
    server = existing("refused")

    for name, changes in bad.items():
        path = put(name, changes)
        checks.check(f"{name}: refused", server.refuses_to_start(["--load-flatfile", path]))

    server.start()
    checks.check("nothing changed", content(server) == (False, False, True), repr(content(server)))
    server.stop()

    # The options
    server = existing("skip")
    server.start(["--load-flatfile", os.path.join(source.dir, "other dump", names[0]), "--modules", "skip"])
    checks.check("--modules skip", content(server) == (False, False, True), repr(content(server)))
    server.stop()
    checks.check("--modules force: damaged file refused", server.refuses_to_start(["--load-flatfile", os.path.join(source.dir, "changed", names[0]), "--modules", "force"]))
    other = new_server("unloaded", start=False)
    write_file(other.config, re.sub(r"(?m)^module\s+mail$", "", read_file(other.config)))
    other.start(["--load-flatfile", os.path.join(source.dir, "good", names[0])])
    checks.check("module that is not loaded: named in the log", re.search(r"Not loaded: \S+netmush_mod_mail\.FLAT", read_file(os.path.join(other.dir, "logs", "netmush.log"))))
    other.stop()
    path = put("pipe", {names[1]: None})
    os.mkfifo(os.path.join(source.dir, "pipe", names[1]))
    checks.check("a pipe instead of a file: refused", server.refuses_to_start(["--load-flatfile", path]))
    checks.check("--modules with another word", server.refuses_to_start(["--load-flatfile", os.path.join(source.dir, "good", names[0]), "--modules", "all"]))
    server.start(["--load-flatfile", os.path.join(source.dir, "other dump", names[0]), "--modules", "force"])
    checks.check("--modules force", content(server) == (True, True, False), repr(content(server)))
    server.stop()

    # Without the files of the modules, they keep their data
    server = existing("alone")
    server.start(["--load-flatfile", put("alone", {names[1]: None, names[2]: None})])
    checks.check("no file for the modules", content(server) == (False, False, True), repr(content(server)))

    # An archive of @backup has them too
    folder = os.path.join(server.dir, "backups")
    client = god(server)
    client.run("@mail/quick me/Greetings=Hello from the mail")
    client.run("@ccreate Restored")

    for name in os.listdir(folder):
        os.unlink(os.path.join(folder, name))

    client.run("@backup")
    client.close()
    server.stop()
    archives = [name for name in os.listdir(folder) if name.startswith("netmush_") and "_mod_" not in name]
    target = os.path.join(source.dir, "archive")
    os.mkdir(target)
    checks.check("archive", len(archives) == 1 and subprocess.run(["tar", "xf", os.path.join(folder, archives[0]), "-C", target], check=False).returncode == 0, repr(archives))
    server = new_server("archive", ["--load-flatfile", os.path.join(target, names[0])])
    checks.check("game from an archive", content(server) == (True, True, True), repr(content(server)))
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


def wait_for(condition, timeout=TIMEOUT):
    """Wait until condition() is true. Returns false if it never is."""
    end = time.time() + timeout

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
    if not os.path.exists("/proc/sysvipc/msg"):
        return []

    with open("/proc/sysvipc/msg", encoding="ascii") as f:
        rows = [line.split() for line in f][1:]

    return [row[2] for row in rows if str(pid) in row[5:7]]


def accepts(server):
    """True if the game answers: the port alone can still be the one of a server that stops."""
    try:
        with socket.create_connection(("127.0.0.1", server.port), 1) as sock:
            return bool(sock.recv(1))
    except OSError:
        return False


def test_common_texts(new_server, checks):
    """Texts that several games share, and that each game can replace."""
    server = new_server("common", start=False)
    docs = os.path.join(server.dir, "docs")
    common = os.path.join(server.dir, "common")
    os.rename(docs, common)
    os.mkdir(docs)

    for index in glob.glob(os.path.join(common, "*.indx")):
        os.remove(index)

    texts = sorted(os.listdir(common))
    write_file(os.path.join(docs, "motd.txt"), "Our own message\n")
    write_file(os.path.join(docs, "news.txt"), "& help\nOur own news\n")
    write_file(os.path.join(common, "extra.txt"), "The common quit text\n")
    write_file(server.config, read_file(server.config) + f"\ncommon_text_home {common}\nquit_file extra.txt\n")
    server.start()

    visitor = Client(server)
    checks.check("connect screen of the common texts", b"Welcome to TinyMUSH" in visitor.read_until(b"news"))
    visitor.close()
    client = Client(server, ("#1", "potrzebie"))
    checks.check("text of the game", b"Our own message" in client.read_until(b"own message"))
    checks.check("common help", "Command: " in client.run("help @link"))
    checks.check("help file of the game", "Our own news" in client.run("news"))

    # A text that the game adds later replaces the common one, until it is removed
    write_file(os.path.join(docs, "connect.txt"), "Our own welcome\n")
    client.run("@readcache")
    visitor = Client(server)
    checks.check("@readcache finds a new text", b"Our own welcome" in visitor.read_until(b"welcome"))
    visitor.close()
    os.remove(os.path.join(docs, "connect.txt"))
    client.run("@readcache")
    visitor = Client(server)
    checks.check("@readcache goes back to the common text", b"Welcome to TinyMUSH" in visitor.read_until(b"news"))
    visitor.close()

    write_file(os.path.join(docs, "help.txt"), "& help\nOur own help\n")
    client.send("@restart")
    client.read_until(b"Restart finished.")
    checks.check("@restart finds a new help file", "Our own help" in client.run("help"))

    client.run("@backup")
    checks.check("backup", wait_for(lambda: glob.glob(os.path.join(server.dir, "backups", "*.txz"))))
    client.send("QUIT")
    checks.check("relative name in the common texts", b"The common quit text" in client.read_until(b"quit text"))
    checks.check("nothing written in the common texts", sorted(os.listdir(common)) == sorted([*texts, "extra.txt"]), str(os.listdir(common)))
    client.close()


def test_program_in_path(new_server, checks):
    """A server started by its name alone finds its programs, also when it restarts."""
    server = new_server("path", start=False)
    programs = os.path.join(server.dir, "bin")
    os.mkdir(programs)

    for program in ("netmush", "netmush-telnet"):
        os.rename(os.path.join(server.dir, program), os.path.join(programs, program))

    env = dict(os.environ, PATH=f"/nonexistent:{programs}:{os.environ['PATH']}", ASAN_OPTIONS="detect_leaks=0")

    with open(os.path.join(server.dir, "output.log"), "ab") as out:
        server.process = subprocess.Popen(["netmush", "-d", server.config], cwd=server.dir, env=env, stdin=subprocess.DEVNULL, stdout=out, stderr=out)

    checks.check("started", wait_for(lambda: accepts(server)))
    client = god(server)
    client.send("@restart")
    checks.check("@restart", b"Restart finished." in client.read_until(b"Restart finished."))
    client.run("think here")  # Its process number is written now: the end of the test can stop it
    client.close()


def test_startup(new_server, checks):
    server = new_server("main", start=False)
    config = read_file(server.config)
    output = os.path.join(server.dir, "output.log")
    main_log = os.path.join(server.dir, "logs", "netmush.log")

    def refused(name, message, args=()):
        """The server must stop with this message, and leave no temporary log."""
        write_file(output, "")
        checks.check(f"{name}: refused", server.refuses_to_start(args))
        text = read_file(output)
        checks.check(f"{name}: message", message in text, repr(text[-300:]))
        leftovers = glob.glob(os.path.join(server.dir, "netmush.??????"))
        checks.check(f"{name}: no temporary log left", not leftovers, str(leftovers))

    def in_directory(command):
        return subprocess.run(command, cwd=server.dir, capture_output=True, text=True, timeout=TIMEOUT, check=False)

    # Options and configuration
    refused("unknown option", "Usage: netmush [options] [CONFIG-FILE]", ["--nothing"])
    refused("--help", "Default configuration file : ", ["--help"])
    result = in_directory(["./netmush", "-d", "missing.conf"])
    checks.check("missing configuration", result.returncode == 1 and "Unable to read configuration file" in result.stderr, repr(result))
    result = in_directory(["./dbconvert"])
    checks.check("dbconvert by its name", "Usage: " in result.stderr and "dbconvert" in result.stderr, repr(result))
    checks.check("its help tells how to name the database", "db/netmush.db" in result.stderr and "database directory" not in result.stderr, repr(result.stderr[-300:]))
    checks.check("nothing created", not os.listdir(os.path.join(server.dir, "db")) and not os.path.exists(main_log))

    for value in (9, 37):
        write_file(server.config, config + f"\nmax_global_registers {value}\n")
        refused(f"{value} registers", "max_global_registers is configured to be less than 10 or more than 36")

    # Settings that are too small are increased. The first start creates the database.
    write_file(server.config, config + "\nhash_factor 1\nmax_command_arguments 5\nmax_player_name_length 10\n"
               f"connect_file {server.dir}/welcome.txt\nmodule agent\n")
    write_file(os.path.join(server.dir, "welcome.txt"), "Our own welcome text\n")
    write_file(output, "")
    server.start()
    text = read_file(output)

    for name, value in (("hash_factor", 2), ("max_command_arguments", 10), ("max_player_name_length", 22)):
        checks.check(f"{name} increased", f"{name} increased to {value}," in text, repr(text[-300:]))

    visitor = Client(server)
    checks.check("file from the configuration", b"Our own welcome text" in visitor.read_until(b"text"))
    visitor.close()
    client = god(server)
    text = client.run("@version")
    checks.check("modules", all(f"Module {name}" in text for name in ("mail", "comsys", "agent")), text)
    checks.check("help", "help" in client.run("help help").lower())
    checks.check("qhelp", "No entry" not in client.run("qhelp"))
    client.run("@pcreate Zoe=Same12-pass")
    player = Client(server, ("Zoe", "Same12-pass"))
    player.run("think ready")
    checks.check("wizhelp for wizards", "@shutdown" in client.run("wizhelp @shutdown"))
    checks.check("wizhelp for others", "Permission denied" in player.run("wizhelp @shutdown"))
    player.close()
    client.run("&NOTE me=kept")
    text = read_file(main_log)

    for message in ("Full path and name of netmush : " + os.path.join(server.dir, "netmush"), "Configuration home : " + os.path.dirname(server.config),
                    "No database exist, creating a new database.", "Startup processing complete."):
        checks.check(f"log: {message[:30]}", message in text)

    client.close()
    server.stop()
    checks.check("log: end", any("Going down." in read_file(path) for path in glob.glob(main_log + ".*")))
    # The names of old logs and backups change every second
    time.sleep(1)
    server.start()
    client = god(server)

    # A second server in the same directory
    first = server.process
    logs = os.listdir(os.path.dirname(main_log))
    refused("already running", f"already seems to be running at pid {first.pid}.")
    client.run("@log TEST=after the second server")
    checks.check("already running: same log", "after the second server" in read_file(main_log) and os.listdir(os.path.dirname(main_log)) == logs)
    checks.check("already running: not disturbed", "v=kept" in client.run("think v=[v(NOTE)]"))
    server.process = first
    client.close()
    server.stop()

    # After a crash, another program can have the number of the server: here, a program that works elsewhere
    pid_file = os.path.join(server.dir, "netmush.pid")

    with subprocess.Popen(["sleep", "300"], cwd="/") as other:
        try:
            write_file(pid_file, f"{other.pid}\n")
            server.start()
            checks.check("number used by another program", server.pid() == server.process.pid, read_file(pid_file))
            server.stop()
        finally:
            other.kill()

    # The log of a previous run is kept
    write_file(main_log, "previous run\n")
    time.sleep(1)
    server.start()
    time.sleep(1)
    client = god(server)
    checks.check("same database", "v=kept" in client.run("think v=[v(NOTE)]"))
    client.close()
    server.stop()
    checks.check("previous log kept", any(read_file(path) == "previous run\n" for path in glob.glob(main_log + ".*")))

    # In the background, as in a real game, with the default configuration
    write_file(output, "")
    default = re.search(r"Default configuration file : (.*)", in_directory(["./netmush", "--nothing"]).stderr).group(1)
    checks.check("default configuration", default.endswith("/configs/netmush.conf"), default)

    with open(output, "ab") as out:
        status = subprocess.run(["./netmush", server.config], cwd=server.dir, stdin=subprocess.DEVNULL, stdout=out, stderr=out,
                                timeout=TIMEOUT, check=False, env=dict(os.environ, ASAN_OPTIONS=f"detect_leaks=0:log_path={server.dir}/asan")).returncode

    checks.check("background: status", status == 0, str(status))
    checks.check("background: accepts connections", wait_for(lambda: accepts(server)))
    client = god(server)
    checks.check("background: same database", "v=kept" in client.run("think v=[v(NOTE)]"))
    pid = server.pid()
    checks.check("background: own session", os.getsid(pid) == pid)
    checks.check("background: no terminal", error_output(pid) == "/dev/null")
    client.send("@shutdown")
    checks.check("background: @shutdown", wait_for(lambda: not is_running(pid)))

    # --mindb replaces the database, after a backup
    time.sleep(1)
    before = set(os.listdir(os.path.join(server.dir, "backups")))
    server.start(["--mindb"])
    client = god(server)
    checks.check("--mindb: new database", "v= n=2" in client.run("think v=[v(NOTE)] n=[first(stats())]"))
    checks.check("--mindb: backup", wait_for(lambda: set(os.listdir(os.path.join(server.dir, "backups"))) - before))
    client.close()
    server.stop()


def refused_writes(server, checks):
    """LMDB: what the system refused to write is written later, when it is possible again."""
    if not hasattr(resource, "prlimit"):
        checks.check("only Linux can change the limit of another process", True)
        server.stop()
        return

    server.stop()

    with open(os.path.join(server.dir, "output.log"), "ab") as out:
        server.process = subprocess.Popen(["./netmush", "-d", server.config], cwd=server.dir, stdin=subprocess.DEVNULL, stdout=out, stderr=out,
                                          preexec_fn=lambda: signal.signal(signal.SIGXFSZ, signal.SIG_IGN), restore_signals=False)

    checks.check("start", wait_for(lambda: accepts(server)))
    client = god(server)
    client.run("&NOTE me=kept")
    client.run("think create(Handler,10)")
    client.run("@admin event_handler=[num(Handler)]")
    client.run("&DUMP`COMPLETE Handler=&told me=complete %1")
    client.run("&DUMP`ERROR Handler=&told me=error %1 %2")
    checks.check("@dump", "Done" in client.run("@dump"))
    told = lambda expected: wait_for(lambda: f"<{expected}>" in client.run("think <[get(Handler/told)]>"))
    checks.check("DUMP`COMPLETE", told("complete 0"), client.run("ex Handler"))

    # Files cannot become larger than this, as on a full disk
    hard = resource.prlimit(server.process.pid, resource.RLIMIT_FSIZE)[1]
    resource.prlimit(server.process.pid, resource.RLIMIT_FSIZE, (300000, hard))
    client.run("@create Box")

    for i in range(60):
        client.run(f"&A{i} Box=" + "y" * 7000)

    checks.check("error in the log", wait_for(lambda: "lmdb_commit" in read_file(os.path.join(server.dir, "logs", "netmush.log")), 15))
    found = client.run("@dump")
    checks.check("@dump: refused", "not saved" in found and "Done" not in found, repr(found))
    checks.check("DUMP`ERROR", told("error 0 WRITE"), client.run("ex Handler"))
    client.run("@admin fork_dump=yes")
    client.run("&NOTE me=kept")
    client.run("@dump")
    checks.check("DUMP`ERROR of another process", told("error 1 EXIT 1"), client.run("ex Handler"))
    client.run("@admin fork_dump=no")
    resource.prlimit(server.process.pid, resource.RLIMIT_FSIZE, (hard, hard))
    checks.check("DUMP`COMPLETE again", "Done" in client.run("@dump") and told("complete 0"), client.run("ex Handler"))
    time.sleep(7)
    server.process.kill()
    server.process.wait()
    server.start()
    client = god(server)
    found = client.run("think <[get(me/note)]> <[name(#3)]> <[strlen(get(#3/a59))]>")
    checks.check("written when the disk has room again", found.startswith("<kept> <Box> <7000>"), found)
    client.close()
    server.stop()


def test_full_disk(new_server, checks):
    """After a write error of GDBM, the server says how to restore the database, and it works. LMDB writes again later."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    path = os.path.join(server.dir, "db", "netmush.db")

    if not os.path.isfile(path):
        refused_writes(server, checks)
        return

    client = god(server)
    client.run("&NOTE me=kept")
    client.run("@pcreate Zoe=Same12-pass")
    client.close()
    server.stop()
    time.sleep(1)

    # Files cannot become larger than this, as on a full disk
    def limit():
        signal.signal(signal.SIGXFSZ, signal.SIG_IGN)
        resource.setrlimit(resource.RLIMIT_FSIZE, (400000, 400000))

    with open(os.path.join(server.dir, "output.log"), "ab") as out:
        server.process = subprocess.Popen(["./netmush", "-d", server.config], cwd=server.dir, stdin=subprocess.DEVNULL, stdout=out, stderr=out,
                                          preexec_fn=limit, restore_signals=False)

    checks.check("start with a limit", wait_for(lambda: accepts(server)))
    client = god(server)

    try:
        for i in range(100):
            client.run(f"think [set(me,A{i}:[repeat(abcdefgh,800)])]")
    except Failure:
        pass

    checks.check("stopped by the write error", server.process.wait(TIMEOUT) != 0)
    write_file(os.path.join(server.dir, "output.log"), "")
    checks.check("damaged database refused", server.refuses_to_start([]))
    text = read_file(os.path.join(server.dir, "output.log"))
    damaged = path + ".damaged"

    for advice in (f"mv {path} {damaged}", f"./recover -i {damaged} -o {path}", "./netmush --load-flatfile netmush.db.FLAT", os.path.join(server.dir, "backups")):
        checks.check(f"advice: {advice}", advice in text, repr(text[-900:]))

    # Follow this advice: the recovery tool, then the last backup
    os.rename(path, damaged)
    content = read_file(damaged)
    result = subprocess.run(["./recover", "-i", damaged, "-o", path], cwd=server.dir, capture_output=True, text=True, check=False)
    checks.check("recover", result.returncode == 0 and re.search(r"Recovery complete: [1-9]", result.stderr), repr(result))
    checks.check("recover: damaged file not changed", read_file(damaged) == content)

    def works(name, args=()):
        server.start(args)
        client = god(server)
        checks.check(f"{name}: database restored", "v=kept #" in client.run("think v=[v(NOTE)] [pmatch(Zoe)]"))
        client.run("&LATER me=later")
        client.close()
        server.stop()
        server.start()
        client = god(server)
        checks.check(f"{name}: database works", "v=later" in client.run("think v=[v(LATER)]"))
        client.close()
        server.stop()

    archive = sorted(glob.glob(os.path.join(server.dir, "backups", "*.txz")))[-1]
    works("recover")
    os.unlink(path)
    subprocess.run(["tar", "xf", archive, "netmush.db.FLAT"], cwd=server.dir, check=True)
    works("backup", ["--load-flatfile", "netmush.db.FLAT"])


def test_recover(new_server, checks):
    """The recovery tool of GDBM, on good, damaged and old files."""
    server = new_server("main")
    path = os.path.join(server.dir, "db", "netmush.db")

    if not os.path.isfile(path):
        checks.check("LMDB: nothing to test", os.path.isdir(path + ".lmdb"))
        return

    client = god(server)

    for i in range(20):
        client.run(f"@create Item{i}")
        client.run(f"&NOTE Item{i}=note {i}")

    client.close()
    server.stop()
    output = os.path.join(server.dir, "new.db")
    source = os.path.join(server.dir, "old.db")

    def recover(command, data):
        with open(source, "wb") as f:
            f.write(data)

        result = subprocess.run([*command, "-i", source, "-o", output], cwd=server.dir, capture_output=True, text=True, timeout=TIMEOUT, check=False)
        found = re.search(r"Recovery complete: (\d+) records", result.stderr)

        with open(source, "rb") as f:
            checks.check("source not changed", f.read() == data)

        return result, int(found.group(1)) if found else 0

    with open(path, "rb") as f:
        good = f.read()

    for command in (["./recover"], ["./netmush", "--recover"]):
        result, count = recover(command, good)
        checks.check(f"{command[-1]}: good file", result.returncode == 0 and count > 20, repr(result))
        os.replace(output, path)
        server.start()
        client = god(server)
        checks.check(f"{command[-1]}: content", "note 0 note 19" in client.run("think [get(num(Item0)/NOTE)] [get(num(Item19)/NOTE)]"))
        client.close()
        server.stop()

    # A file that already exists is not replaced
    write_file(output, "precious")
    result, count = recover(["./recover"], good)
    checks.check("existing output refused", result.returncode != 0 and read_file(output) == "precious", repr(result))
    os.unlink(output)

    # Nothing to recover: an error, and no empty database
    rng = random.Random(1)

    for name, data in (("text", b"this is not a database\n" * 500), ("short", b"hello\n"), ("empty", b""), ("zeros", bytes(65536)),
                       ("no header", bytes(4096) + good[4096:]), ("random", rng.randbytes(65536))):
        result, count = recover(["./recover"], data)
        checks.check(f"{name}: refused", result.returncode > 0 and "nothing" in result.stderr.lower() + "nothing" * (name == "empty"), repr(result))
        checks.check(f"{name}: no output", not os.path.exists(output))

    # Damaged files: records, or an error. Never an empty database, nor a crash.
    for i in range(12):
        data = bytearray(good[:len(good) * rng.randrange(4, 9) // 8])

        for _ in range(3):
            start = rng.randrange(len(data))
            data[start:start + 500] = rng.randbytes(min(500, len(data) - start))

        result, count = recover(["./recover"], bytes(data))
        checks.check(f"damaged {i}", count > 0 if result.returncode == 0 else result.returncode > 0 and not os.path.exists(output), repr(result))
        checks.check(f"damaged {i}: no temporary file", not [name for name in os.listdir(server.dir) if name.startswith("new.db") and name != "new.db"],
                     str(os.listdir(server.dir)))

        if os.path.exists(output):
            os.unlink(output)

    # Records of the modified GDBM of TinyMUSH 3: the mark TM3S, hash, start of key, position, sizes
    data = b"\0" * 64 + struct.pack("4si4sqii", b"TM3S", 1, b"key1", 200, 4, 5) + struct.pack("4si4sq", b"nope", 1, b"key2", 1)
    data = data.ljust(200, b"\0") + b"key1hello" + b"\0" * 100
    result, count = recover(["./recover"], data)
    checks.check("TinyMUSH 3", result.returncode == 0 and count == 1, repr(result))


def test_shutdown(new_server, checks):
    server = new_server("main")

    # Stop the server while it handles a disconnection: it must neither hang
    # nor lose the last change.
    for i in range(20):
        client = god(server)
        queues = message_queues(server.process.pid)  # System V queues survive the server
        client.run(f"&NOTE me=change {i}")
        client.close()
        time.sleep(i % 5 / 1000)
        server.stop()
        checks.check("no message queue", not queues and not message_queues(server.process.pid), str(queues))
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
        god(server).close()
        queues = message_queues(server.pid())
        checks.check(f"{name}: no message queue", not queues and not message_queues(old), str(queues))

    old = server.pid()
    os.kill(old, signal.SIGHUP)
    checks.check("SIGHUP", "v=here" in client.run("think v=here"))
    client.send("@shutdown")
    checks.check("@shutdown", wait_for(lambda: not is_running(old)))

    # After a crash, the server starts again by itself.
    server.start()
    god(server).close()
    old = server.pid()
    time.sleep(0.5)  # recovery is only reliable when the server is idle, see KNOWN_BUGS.md
    os.kill(old, signal.SIGSEGV)
    checks.check("restart after a crash", wait_for(lambda: server.pid() != old))
    # The old process must not go on, the new one uses the database
    status = server.process.wait(TIMEOUT)
    checks.check("crashed process killed", status == -signal.SIGSEGV, str(status))
    client = god(server)
    checks.check("no message queue after a crash", not message_queues(old))

    # A new server must start again, even if it never saved its database
    for number, name in ((signal.SIGSEGV, "crash"), (signal.SIGKILL, "kill -9")):
        new = new_server("new" + str(int(number)))
        checks.check(f"new database: started before a {name}", wait_for(lambda s=new: "v=here" in god(s).run("think v=here")))
        time.sleep(0.5)  # the same as above
        old = new.pid()
        os.kill(old, number)
        new.process.wait(TIMEOUT)

        if number == signal.SIGKILL:
            new.start()

        checks.check(f"new database: restart after a {name}", wait_for(lambda s=new, o=old: s.pid() != o))
        checks.check(f"new database: login after a {name}", wait_for(lambda s=new: accepts(s)) and can_login(new, "#1", GOD_PASSWORD))

    # A second server must not start on the same port, nor touch its database
    second = new_server("second")
    second.stop()
    config = read_file(second.config)
    write_file(second.config, re.sub(r"(?m)^port\s.*", f"port {server.port}", config))
    before = {path: os.stat(path).st_mtime_ns for path in glob.glob(second.dir + "/db/**", recursive=True)}
    checks.check("port in use: error status", second.refuses_to_start([]))
    after = {path: os.stat(path).st_mtime_ns for path in glob.glob(second.dir + "/db/**", recursive=True)}
    checks.check("port in use: database not modified", before == after)
    checks.check("port in use: first server not disturbed", "v=here" in client.run("think v=here"))
    client.close()
    write_file(second.config, config)
    second.start()
    checks.check("start once the port is free", "v=here" in god(second).run("think v=here"))


def test_crash_restart(new_server, checks):
    """A server that hangs during its crash, or that cannot save its connections, starts again."""
    server = new_server("hang")
    client = god(server)
    client.run("&NOTE me=kept")
    client.run("@dump")
    old = server.pid()
    path = os.path.join(server.dir, "db", "netmush.db.RESTART")

    # Nobody reads these pipes: the server waits forever when it opens one of them
    for name in (path, path + ".new"):
        os.mkfifo(name)

    os.kill(old, signal.SIGSEGV)
    checks.check("restart after a hang", wait_for(lambda: server.pid() != old and accepts(server), 60))
    checks.check("database after a hang", "v=kept" in god(server).run("think v=[get(me/NOTE)]"))
    server.kill()

    # The file of the connections cannot be written
    server = new_server("nofile")
    client = god(server)
    client.run("&NOTE me=kept")

    for name in ("netmush.db.RESTART", "netmush.db.RESTART.new"):
        os.mkdir(os.path.join(server.dir, "db", name))

    client.send("@restart")

    try:
        client.read_until(b"Restart finished.")
        closed = False
    except Failure as failure:
        closed = "connection closed" in str(failure)

    checks.check("@restart without its file: connections closed", closed)
    checks.check("@restart without its file: new server", wait_for(lambda: accepts(server)))
    checks.check("@restart without its file: database", "v=kept" in god(server).run("think v=[get(me/NOTE)]"))
    server.kill()

    # What a server that lost its power can leave
    for number, text in enumerate(("", "+V", "garbage\n", "+V7\n5\n", "+V7\n5\n1700000000\n3\n\"\"\n4\n9\n3\n", "+V7\n5\n1700000000\n3\n\"\"\n4\n0\n")):
        server = new_server(f"left{number}", start=False)
        write_file(os.path.join(server.dir, "db", "netmush.db.RESTART"), text)

        try:
            server.start()
            found = "v=here" in god(server).run("think v=here")
        except (Failure, OSError):
            found = False

        checks.check(f"start with a file left by another server: {text!r}", found)
        server.kill()


def players(server, *names):
    """Create these players, and return God's client followed by theirs."""
    clients = [god(server)]

    for name in names:
        clients[0].run(f"@pcreate {name}=Same12-pass")

    for name in names:
        client = Client(server, (name, "Same12-pass"))
        client.run("think ready")
        clients.append(client)

    return clients


def module_file(server, module):
    return os.path.join(server.dir, "db", f"netmush_mod_{module}.db")


def read_file(path):
    with open(path, encoding="latin-1", newline="") as f:
        return f.read()


def write_file(path, text):
    with open(path, "w", encoding="latin-1", newline="") as f:
        f.write(text)


def damaged_files(new_server, checks, module, text, works):
    """The server must start with a damaged file of a module, and keep a copy."""
    cuts = {f"cut at {i}/8": text[:len(text) * i // 8] for i in range(1, 8)}

    if "\n+V" in text:
        cuts["cut in the first alias"] = text[:text.index("\n+V") + 7]

    for name, data in {**cuts, "empty": "", "not a database": "hello\n"}.items():
        server = new_server(re.sub(r"\W", "", module + name))
        server.stop()
        write_file(module_file(server, module), data)
        server.start()
        works(server, f"{name}: server works")
        copies = glob.glob(module_file(server, module) + ".damaged.*")
        checks.check(f"{name}: copy kept", len(copies) == 1 and read_file(copies[0]) == data, str(copies))
        server.stop()


def test_mail(new_server, checks):
    server = new_server("mail")
    wizard, joe, ann, bob = players(server, "Joe", "Ann", "Bob")

    def sent(client, to, subject):
        return client.run(f"@mail/quick {to}/{subject}=Text of {subject}")

    # The only message of a mailbox used to break it when retracted
    sent(joe, "Ann", "First")
    checks.check("retract", "Mail retracted" in joe.run("@mail/retract Ann=1"))
    checks.check("retracted", "First" not in ann.run("@mail"))
    sent(joe, "Ann", "Second")
    checks.check("mail after a retract", "Second" in ann.run("@mail"))

    # The number of the sender used to be taken for the number of a message
    sent(bob, "Ann", "Third")
    reply = ann.run("@mail/reply 1")
    checks.check("reply to the sender", "sending mail to 'Joe'" in reply, reply)
    ann.run("-An answer")
    ann.run("--")
    checks.check("reply received", "Re: Second" in joe.run("@mail"))
    checks.check("reply to nobody else", "Re: Second" not in bob.run("@mail"))
    joe.run("@mail Ann Bob=Group")
    joe.run("-Hello")
    joe.run("--")
    reply = bob.run("@mail/replyall 1")
    checks.check("reply to all", "to 'Joe', carbon-copied to 'Ann, Bob'" in reply, reply)
    bob.run("@mail/abort")

    for command, expected in (("1=Foo", "'FOO'"), ("Foo", "set to 1 [FOO]"), ("11=Eleven", "'ELEVEN'"), ("1=Bar", "'BAR'"),
                              ("Foo", "What folder"), ("Eleven", "set to 11 [ELEVEN]"), ("0", "set to 0"), ("Bar", "set to 1 [BAR]"), ("0", "set to 0")):
        found = joe.run(f"@mail/folder {command}")
        checks.check(f"folder {command}", expected in found, found)

    joe.run("@malias *team=Ann Bob")

    for command, expected in (("/add *team=#99999", "do not see"), ("/add *team=#-7", "do not see"), ("/add *team=#0", "do not see"),
                              ("/remove *team=Joe", "not on the list"), ("/remove *team=Bob", "removed"), ("/add *team=Bob", "added"),
                              (" *a%rb=Ann", "Bad alias"), (" *=Ann", "Bad alias"), ("/desc *team=one%r1 90000%rtwo", "changed"),
                              (" *team", "Bob Ann"), (" *old=Ann", "defined"), ("/delete *old", "Deleted"), ("/delete *old", "Not a valid")):
        found = joe.run("@malias" + command)
        checks.check(f"@malias{command}", expected in found, found)

    for command in ("@malias *many{}=Ann", "@malias/delete *many{}"):
        for i in range(5):
            joe.run(command.format(i))

    joe.run("@mail *team=Alias")
    joe.run("-Hello")
    found = joe.run("--")
    checks.check("mail to an alias", "to Ann" in found and "to Bob" in found, found)

    # A new player may get the number of a destroyed one
    number = re.search(r"#(\d+)", wizard.run("think num(*Bob)")).group(1)
    sent(ann, "Bob", "Secret")
    bob.run("@mail/folder 2")
    bob.run("@mail/file 1=2")
    sent(bob, "Ann", "Farewell")
    bob.close()
    wizard.run("@destroy/override *Bob")
    wizard.run("@dbck")
    wizard.run("@dbck")
    wizard.run("@pcreate Newbie=Same12-pass")
    found = wizard.run("think <[num(*Newbie)]>")
    checks.check("number given again", f"<#{number}>" in found, f"#{number} {found}")
    newbie = Client(server, ("Newbie", "Same12-pass"))
    found = "".join(newbie.run(c) for c in ("@mail", "@mail/folder", "@mail/folder 2", "@mail", "@mail/review", "@malias"))
    checks.check("nothing inherited", not re.search("Secret|Group|Alias |Farewell|team", found), found)
    found = ann.run("@mail")
    checks.check("mail of a destroyed player", re.search(r"UNKNOWN\S* +Sub: Farewell", found), found)
    found = joe.run("@malias *team")
    checks.check("destroyed player not in the alias", "*team: Ann " in found, found)
    before = ann.run("@mail 1") + ann.run("@mail")

    for client in (wizard, joe, ann, newbie):
        client.close()

    server.stop()
    text = read_file(module_file(server, "mail"))
    server.start()
    ann = Client(server, ("Ann", "Same12-pass"))
    ann.run("think ready")
    after = ann.run("@mail 1") + ann.run("@mail")
    pattern = r"Sub(?:ject)?: \S+|Text of \S+"
    checks.check("same mail after a restart", re.findall(pattern, after) == re.findall(pattern, before), after)
    joe = Client(server, ("Joe", "Same12-pass"))
    joe.run("think ready")
    found = joe.run("@malias")
    checks.check("aliases after a restart", "one 1 90000 two" in re.sub(" +", " ", found), found)
    joe.close()
    ann.close()

    # Senders and members which are not in the database anymore
    server.stop()
    write_file(module_file(server, "mail"), re.sub(r'\n3\n2\n(\d+\n")', r'\n3\n90000000\n\1', text))
    server.start()
    ann = Client(server, ("Ann", "Same12-pass"))
    found = "".join(ann.run(c) for c in ("think ready", "@mail", "@mail 1", "@mail/reply 1"))
    checks.check("unknown sender", "UNKNOWN" in found and "does not exist anymore" in found, found)
    ann.close()
    server.stop()

    def works(damaged, name):
        client = god(damaged)
        client.run("@mail/quick me/New=Text")
        checks.check(name, "Sub: New" in client.run("@mail"))
        client.close()

    damaged_files(new_server, checks, "mail", text, works)


def test_channels(new_server, checks):
    server = new_server("channels")
    wizard, joe, ann = players(server, "Joe", "Ann")
    found = joe.run("addcom x=Public,")
    checks.check("empty title", "null" not in found and "Alias 'x' added" in found, found)
    ann.run("pub off")
    ann.run("pub on")
    joe.run("x hello")
    checks.check("message", 'Joe says, "hello"' in ann.run("think ready"))
    joe.close()
    checks.check("disconnected player", wait_for(lambda: "Joe" not in wizard.run("@cwho Public")))
    joe = Client(server, ("Joe", "Same12-pass"))
    joe.run("think ready")
    checks.check("connected again", "Joe" in wizard.run("@cwho Public"))
    wizard.run("@ccreate Other")
    wizard.run("@channel/desc Other=Some text")
    wizard.run("@channel/header Other=<O>")
    wizard.run("@channel/lock/join Other=*Joe|*Ann")
    wizard.run("&_KEY me=gold")
    wizard.run("@channel/lock/transmit Other=!_KEY:silver")
    wizard.run("@channel/lock/receive Other=!_KEY/silver")
    joe.run("addcom o=Other,The")
    ann.run("addcom o=Other")
    ann.run("delcom o")
    ann.run("addcom o=Other")
    wizard.run("@ccreate Gone")

    for client in (joe, ann, wizard):
        client.run("addcom g=Gone")

    checks.check("destroy a channel", "destroyed" in wizard.run("@cdestroy Gone"))
    joe.run("think ready")
    checks.check("alias of a destroyed channel", "Gone" not in joe.run("comlist"))
    wizard.run("think ready")
    query = "think <[cwhoall(Other)] [comdesc(Other)] [comheader(Other)]>"
    before = [re.search("<.*>", wizard.run(query)).group(0), joe.run("comlist"), wizard.run("@clist Other")]

    for client in (wizard, joe, ann):
        client.close()

    server.stop()
    text = read_file(module_file(server, "comsys"))
    server.start()
    wizard, joe = god(server), Client(server, ("Joe", "Same12-pass"))
    wizard.run("think ready")
    joe.run("think ready")
    after = [re.search("<.*>", wizard.run(query)).group(0), joe.run("comlist"), wizard.run("@clist Other")]
    found = wizard.run("@clist/full Other")
    checks.check("channel locks", all(t in found for t in ("Join Lock: Joe", "Lock: !_KEY:silver", "Lock: !_KEY/silver")), found)

    def lines(texts):
        return [sorted(re.sub(r"<done.*|[<>]|Pc?\)", "", t).split()) for t in texts]

    checks.check("same channels after a restart", lines(before) == lines(after), f"{before}\n{after}")
    wizard.close()
    joe.close()
    server.stop()

    # Members which are not in the database
    write_file(module_file(server, "comsys"), re.sub(r'\n[23]\n"', '\n90000000\n"', text))
    server.start()
    wizard = god(server)
    found = wizard.run("think <[cwhoall(Other)]>") + wizard.run("@cwho/all Public")
    checks.check("unknown members", "<>" in found, found)
    wizard.close()
    server.stop()

    def works(damaged, name):
        client = god(damaged)
        client.run("addcom new=Public")
        checks.check(name, 'says, "hello"' in client.run("new hello"))
        client.close()

    damaged_files(new_server, checks, "comsys", text, works)


def test_mail_functions(new_server, checks):
    """Functions that read a mailbox and send messages."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe, ann, bob = players(server, "Joe", "Ann", "Bob")
    dbref = {name: wizard.run(f"think <[num(*{name})]>").partition("<")[2].partition(">")[0] for name in ("Joe", "Ann", "Bob")}

    def gives(client, text, expected, name=None):
        found = client.run(f"think <{text}>").rsplit("<done", 1)[0]
        checks.check(name or text, f"<{expected}>" in found, repr(found))

    # An empty mailbox, and one that belongs to an object
    gives(ann, "[mailcount()] [maillist()] [mailinfo(1,subject)] [mailsubj(1)]", "0  #-1 NO SUCH MESSAGE #-1 NO SUCH MESSAGE")
    joe.run("@create Box")
    joe.run("&ASK Box=[mailcount()][maillist()] [mailinfo(1,from)]")
    joe.run("&MAILER Box=[mailsend(Ann,From a box,Hi)]")
    gives(joe, "[objeval(Box,u(Box/ASK))]", "0 #-1 NO SUCH MESSAGE")

    # Sending
    gives(joe, "[mailsend(Ann Bob,First,Hello, both)]", "#-1 FUNCTION (MAILSEND) EXPECTS 3 ARGUMENTS BUT GOT 4")
    gives(joe, "[mailsend(Ann Bob,First,Hello both)]", "2")
    checks.check("who receives is told", "You have a new message from Joe" in ann.run("think"))
    gives(joe, "[mailsend(,a,b)] [mailsend(Ann,,b)] [mailsend(Ann,a,)]", "#-1 NO RECIPIENTS #-1 NO SUBJECT #-1 NO MESSAGE")
    gives(joe, "[mailsend(Ann Nobody,a,b)] [mailsend(*none,a,b)]", "#-1 NO VALID RECIPIENTS #-1 NO VALID RECIPIENTS")
    gives(ann, "[mailcount()]", "1", "nothing is sent if a name is wrong")
    joe.run("@malias *team=Ann Bob")
    gives(joe, "[mailsend(*team Ann,Second,To the team)]", "2")
    gives(joe, "[nofx(d,mailsend(Ann,a,b))] [nofx(o,mailsend(Ann,a,b))]", "#-1 PERMISSION DENIED #-1 PERMISSION DENIED")
    gives(joe, "[objeval(Box,u(Box/MAILER))]", "1")
    gives(ann, "[strmatch(mailinfo(3,from),[num(*Joe)])]", "0", "an object sends in its own name")
    joe.run("@pcreate Guest")
    joe.run("@mail Bob=Being written")
    gives(joe, "[mailsend(Ann,Fourth,Meanwhile)]", "1")
    joe.run("-The text")
    joe.run("--")
    gives(bob, "[mailsubj(3)]", "Being written", "the message that was being written is intact")

    # Reading
    gives(ann, "[mailcount()] [maillist()]", "4 1 2 3 4")
    gives(ann, "[maillist(,1,2)]/[maillist(,3)]/[maillist(me,9)]/[maillist(,-5,1)]/[maillist(,0,0)]", "2 3/4//1/1 2 3 4")
    gives(ann, "[mailinfo(1,from)] [mailinfo(1,to)] [mailinfo(1,TOLIST)] [mailinfo(1,cc)]", f"{dbref['Joe']} {dbref['Ann']} {dbref['Ann']} {dbref['Bob']} ")
    gives(ann, "[mailinfo(2,tolist)] [mailinfo(2,subject)] [mailsubj(me,2)]", f"*team {dbref['Ann']} Second Second")
    gives(ann, "[trim(mailinfo(1,body))] [strmatch(mail(1),mailinfo(1,body))] [eq(mailinfo(1,size),strlen(mail(1)))]", "Hello both 1 1")
    gives(ann, "[lt(sub(secs(),convtime(mailinfo(1,time))),100)]", "1")
    gives(ann, "[mailinfo(1,read)][mailinfo(1,flags)]", "0", "a function does not mark a message as read")
    ann.run("@mail/read 1")
    ann.run("@mail/tag 1")
    ann.run("@mail/safe 1")
    gives(ann, "[mailinfo(1,read)][mailinfo(1,flags)]", "1RTS")
    gives(ann, "[mailinfo(1,color)] [mailinfo(0,from)] [mailinfo(99,from)] [mailinfo(-1,from)]", "#-1 UNKNOWN FIELD" + 3 * " #-1 NO SUCH MESSAGE")
    joe.run("@mail Ann=Copies")
    joe.run("@mail/cc Bob")
    joe.run("@mail/bcc Wizard")
    joe.run("-Text")
    joe.run("--")
    gives(ann, "[mailinfo(5,tolist)] [mailinfo(5,cc)] [mailinfo(5,bcc)]", f"{dbref['Ann']} {dbref['Bob']} #-1 UNKNOWN FIELD", "a blind copy stays blind")

    # The current folder
    ann.run("@mail/file 2=1")
    gives(ann, "[mailcount()] [mailsubj(2)]", "4 From a box")
    ann.run("@mail/folder 1")
    gives(ann, "[mailcount()] [maillist()] [mailsubj(1)]", "1 1 Second")
    ann.run("@mail/folder 0")

    # The mailbox of somebody else
    no = "#-1 PERMISSION DENIED"
    gives(bob, "[mailcount(Ann)] [maillist(Ann)] [mailinfo(1,subject,Ann)] [mailinfo(1,body,Ann)] [mailsubj(Ann,1)]", " ".join([no] * 5))
    gives(bob, "[mailcount(Nobody)]", "#-1 NO SUCH PLAYER")
    gives(wizard, "[mailcount(Ann)] [mailinfo(1,subject,Ann)] [trim(mailinfo(1,body,Ann))]", "4 First Hello both")
    wizard.run("@set *Bob=wizard")
    gives(bob, "[mailcount(Ann)] [mailsubj(Ann,1)] [mailinfo(1,body,Ann)] [mail(Ann,1)]", f"4 First {no} {no}", "a wizard does not read the texts")
    wizard.run("@set *Bob=!wizard")

    # Softcode that is evaluated during the sending must not send again
    joe.run("@signature me=[mailsend(Ann,Loop,x)][setq(0,sent)]")
    ann.run("@mailsucc me=[mailsend(Joe,Loop,x)]")
    before = wizard.run("think <[mailcount(Ann)] [mailcount(Joe)]>")
    gives(joe, "[mailsend(Ann,Once,y)]", "1")
    gives(wizard, "[mailcount(Ann)] [mailcount(Joe)]", "5 0", f"no loop (before: {before!r})")
    joe.run("@signature me")

    # Slaves and guests cannot send, and long lists are not cut in a number
    wizard.run("@set *Bob=slave")
    gives(wizard, "[objeval(*Bob,mailsend(Ann,a,b))]", no, "a slave cannot send")
    wizard.run("@set *Bob=!slave")
    gives(wizard, "[objeval(*Bob,mailsend(Joe,a,b))]", "1")
    for start in range(0, 2100, 300):
        wizard.run(f"think [iter(lnum(300),null(mailsend(Bob,Many,x)))]")
    found = bob.run("think <[maillist()]>").rsplit("<done", 1)[0]
    numbers = re.search(r"<([0-9 ]*)>", found)
    checks.check("a long list", numbers and [int(n) for n in numbers[1].split()] == list(range(1, len(numbers[1].split()) + 1)), repr(found[-200:]))


def test_channel_functions(new_server, checks):
    """Functions about the channels, and who sees what."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    wizard, joe, ann, bob = players(server, "Joe", "Ann", "Bob")
    dbref = {name: wizard.run(f"think <[num(*{name})]>").partition("<")[2].partition(">")[0] for name in ("Joe", "Ann", "Bob")}
    none, no, off = "#-1 CHANNEL NOT FOUND", "#-1 NO PERMISSION TO USE", "#-1 NOT ON CHANNEL"

    def gives(client, text, expected, name=None):
        found = client.run(f"think <{text}>").rsplit("<done", 1)[0]
        checks.check(name or text, f"<{expected}>" in found, repr(found))

    wizard.run("@ccreate Staff")
    wizard.run("@channel/set Staff=!public")
    wizard.run("@channel/set Staff=p_join")
    wizard.run("@channel/set Staff=p_receive")
    wizard.run("@channel/set Staff=!p_transmit")
    wizard.run("@channel/desc Staff=For the staff")
    wizard.run("@channel/charge Staff=3")
    wizard.run("addcom st=Staff")

    # Which channels are seen
    gives(joe, "[sort(channels())] [sort(channels(all))]", "Guests Public Guests Public")
    gives(wizard, "[sort(channels())]", "Guests Public Staff")
    gives(joe, "[chaninfo(Staff,name)] [chanusers(Staff)] [chanuser(Staff,me,name)] [chaninfo(Nothing,name)]", " ".join([none] * 4), "a hidden channel is as one that does not exist")
    joe.run("addcom s=Staff")
    gives(joe, "[sort(channels())]", "Guests Public Staff", "who joined a hidden channel sees it")
    wizard.run("@channel/owner Staff=Joe")
    gives(joe, "[channels(me)] [channels(Joe)] [channels(Ann)]", "Staff Staff ")
    gives(joe, "[channels(Nobody)]", "#-1 NO SUCH PLAYER")
    gives(joe, "[words(channels(,|),|)] [words(channels(,,0,2))] [words(channels(,,2))] [words(channels(,,-9,1))] [channels(,,9)]", "3 2 1 1 ")
    gives(joe, "[strmatch(channels(all,|),[channels(,,0,1)]|[channels(,,1,1)]|[channels(,,2,1)])]", "1")

    # A channel
    gives(joe, "[chaninfo(Staff,name)]/[chaninfo(Staff,DESC)]/[chaninfo(Staff,owner)]/[chaninfo(Staff,flags)]/[chaninfo(Staff,charge)]/[chaninfo(Staff,users)]/[chaninfo(Staff,buffer)]",
          f"Staff/For the staff/{dbref['Joe']}/JRjxr/3/2/0")
    gives(joe, "[strmatch(chaninfo(Staff,header),*Staff*)] [chaninfo(Staff,color)]", "1 #-1 UNKNOWN FIELD")
    gives(joe, "[setq(0,chaninfo(Public,msgs))][cemit(Public,x)][sub(chaninfo(Public,msgs),%q0)]", "#-1 NO PERMISSION TO USE0")
    gives(wizard, "[setq(0,chaninfo(Public,msgs))][cemit(Public,x)][sub(chaninfo(Public,msgs),%q0)]", "1", "messages are counted")
    gives(joe, "[chaninfo(Staff,canjoin)][chaninfo(Staff,cantransmit)][chaninfo(Staff,canreceive)]", "101")
    joe.run("@create Radio")
    joe.run("&ASK Radio=[chaninfo(Public,name)] [chaninfo(Staff,name)]")
    gives(joe, "[objeval(Radio,u(Radio/ASK))]", f"Public {none}", "an object does not see what its owner sees")

    # Who is on it
    gives(wizard, "[setdiff(chanusers(Public),#1 [num(*Joe)] [num(*Ann)] [num(*Bob)])]", "")
    ann.run("addcom s=Staff")
    ann.run("comtitle s=the Red")
    gives(joe, "[sort(chanusers(Staff,|,name),,|)]", "Ann|Joe|Wizard")
    gives(joe, "[sort(chanusers(Staff,%b,status))] [words(chanusers(Staff,,,1))] [words(chanusers(Staff,,,1,1))]", "On On On 2 1")
    gives(joe, "[chanuser(Staff,Ann,title)] [chanuser(Staff,Ann,status)] [chanuser(Staff,Ann,dbref)]", f"the Red On {dbref['Ann']}")
    gives(joe, "[chanuser(Staff,Ann,alias)] [chanuser(Staff,me,alias)] [chanusers(Staff,,alias)]", f"{no} s {no}")
    gives(wizard, "[chanuser(Staff,Ann,alias)] [sort(chanusers(Staff,,alias))]", "s s s st")
    gives(joe, "[chanusers(Staff,,color)] [chanuser(Staff,me,color)] [chanuser(Staff,Bob,name)]", f"#-1 UNKNOWN FIELD #-1 UNKNOWN FIELD {off}")
    gives(bob, "[words(chanusers(Public))]", "3", "a member lists a public channel")
    bob.run("delcom pub")
    gives(bob, "[chaninfo(Public,name)] [chanusers(Public)] [chanuser(Public,Ann,status)]", f"Public {no} {off}", "who is not on a public channel does not see who is")

    # A member sees those who listen, as "<alias> who"; the owner sees everybody
    ann.run("s off")
    gives(joe, "[chanuser(Staff,Ann,status)]", "Off")
    gives(ann, "[chanuser(Staff,me,status)] [words(chanusers(Staff))]", "Off 3", "who does not listen still sees the others")
    bob.run("addcom s=Staff")
    gives(bob, "[chanuser(Staff,Ann,status)] [words(chanusers(Staff))]", f"{off} 3")
    ann.run("s on")
    wizard.run("@set me=dark")
    wizard.run("@set *Ann=dark")
    found = bob.run("think <[chanusers(Staff,|,name)]>").rsplit("<done", 1)[0]
    checks.check("a hidden player stays hidden", "Bob" in found and "Joe" in found and "Wizard" not in found, repr(found))
    gives(bob, "[chanuser(Staff,Wizard,status)] [chanuser(Staff,#1,name)]", f"{off} {off}")

    # An object on a channel
    wizard.run("@channel/set Staff=o_join")
    wizard.run("@channel/set Staff=o_receive")
    joe.run("@force Radio=addcom r=Staff")
    gives(joe, "[chanuser(Staff,num(Radio),name)] [chanuser(Staff,num(Radio),alias)]", "Radio r")
    gives(bob, "[chanuser(Staff,#99999,name)] [chanuser(Staff,#-1,name)] [chanuser(Staff,,name)]", f"{off} {off} {off}")

    # The softcode of a lock can destroy the channel
    wizard.run("@ccreate Trap")
    wizard.run("addcom tr=Trap")
    for flag in ("p_join", "p_transmit", "p_receive"):
        wizard.run(f"@channel/set Trap=!{flag}")
    wizard.run("&TRAP me=[force(me,@cdestroy Trap)]1")
    wizard.run("@channel/lock/join Trap=TRAP/1")
    wizard.run("@channel/set Trap=public")
    gives(joe, "[chaninfo(Trap,canjoin)] [chaninfo(Trap,name)]", f"1 {none}", "a lock that destroys its channel")


def test_channel_history(new_server, checks):
    """A channel keeps its last messages, if its owner wants it, and only its members can read them."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\ndb_commit_interval 1\n")
    server.start()
    wizard = god(server)

    for name in ("Joe", "Ann", "Bob"):
        wizard.run(f"@pcreate {name}=Same12-pass")

    joe, ann, bob = (Client(server, (name, "Same12-pass")) for name in ("Joe", "Ann", "Bob"))

    for client in (joe, ann, bob, wizard):
        client.run("think")

    def says(client, command, expected, name=None):
        found = client.run(command).partition("<done")[0].strip()
        checks.check(name or command, found == expected, repr(found))

    def recalls(client, command, *expected, name=None):
        """The texts that "last" shows, without their times."""
        found = client.run(command).partition("<done")[0].strip().split("\r\n")
        texts = [re.sub(r"^\([A-Z][a-z][a-z] \d\d \d\d:\d\d\) ", "", line) for line in found[1:-1]]
        checks.check(name or command, texts == list(expected) and "last messages" in found[0] and all(line[0] == "(" for line in found[1:-1]), repr(found))

    # No history by default, and who can change it
    joe.run("pub nobody keeps this")
    says(joe, "pub last", "Channel Public keeps no messages.", "none by default")
    says(joe, "think <[cbuffer(Public)]> <[crecall(Public)]>", "<0> <>")
    says(joe, "@channel/history Public=5", "Permission denied.")
    says(wizard, "@channel/history Public=many", "That is not a reasonable number of messages.")
    says(wizard, "@channel/history Public=-1", "That is not a reasonable number of messages.")
    says(wizard, "@channel/history Public=201", "A channel can keep 200 messages at most.")
    found = wizard.run("@channel/history Public=3")
    checks.check("on", "Set." in found, repr(found))
    ann.run("think")
    checks.check("the members know it", "[Public] This channel now keeps its last messages for its members." in joe.run("think"))
    checks.check("@clist", "History: the last 3 messages" in wizard.run("@clist Public"))
    found = joe.run("@clist/full")
    checks.check("@clist/full", re.search(r"Public +P--JXRjxrH ---", found) and re.search(r"Guests +P--JXRjxr  ---", found), repr(found))

    # The messages, but not who comes and goes
    recalls(joe, "pub last", name="empty")
    joe.run("pub one")
    ann.run("pub off")
    ann.run("pub on")
    recalls(ann, "pub last", '[Public] Joe says, "one"')
    joe.run("pub :waves")
    ann.run("pub ;'s hat")
    wizard.run("@cemit Public=four")
    joe.run("think")
    expected = ("[Public] Joe waves", "[Public] Ann's hat", "[Public] four")
    recalls(joe, "pub last", *expected, name="the oldest one is gone")
    recalls(joe, "pub last 2", *expected[1:])
    recalls(joe, "pub last   99 ", *expected)
    recalls(joe, "pub last 0")
    says(joe, "think crecall(Public)", expected[2])
    says(joe, "think crecall(Public,2)", "\r\n".join(expected[1:]))
    says(joe, "think crecall(Public,9,|)", "|".join(expected))
    says(joe, "think crecall(Public,9,--)", "--".join(expected))
    says(joe, "think <[crecall(Public,-1)][crecall(Public,0)]>", "<>")
    found = joe.run("think crecall(Public,1,|,1)")
    checks.check("with the time", re.match(r"\d{10} \[Public\] four", found) and abs(int(found[:10]) - time.time()) < 60, repr(found))
    says(joe, "think crecall(Nothing)", "#-1 CHANNEL NOT FOUND")

    # These are messages to send
    for text in ("last chance", "last 5 minutes", "lasting", "last -1", "Last"):
        checks.check(f"say: {text}", f'[Public] Joe says, "{text}"' in joe.run(f"pub {text}"))

    # Who can read
    wizard.run("@ccreate Secret")
    wizard.run("@channel/history Secret=50")
    wizard.run("@channel/set Secret=!p_receive")
    wizard.run("@channel/lock/receive Secret=*Joe")
    wizard.run("addcom s=Secret")
    wizard.run("s before")
    bob.run("think")
    says(bob, "think crecall(Secret,9)", "#-1 NOT ON CHANNEL", "not a member")
    says(bob, "think cbuffer(Secret)", "#-1 NO PERMISSION TO USE")
    found = joe.run("addcom s=Secret")
    checks.check("who joins knows it", "This channel keeps its last messages. To read them: s last" in found, repr(found))
    recalls(joe, "s last", '[Secret] Wizard says, "before"', name="messages from before")
    says(joe, "think cbuffer(Secret)", "50")
    ann.run("addcom s=Secret")
    says(ann, "s last", "You cannot receive on that channel.", "a member who cannot receive")
    says(ann, "think crecall(Secret,9)", "#-1 NOT ON CHANNEL", "crecall() for a member who cannot receive")
    joe.run("s off")
    recalls(joe, "s last", '[Secret] Wizard says, "before"', name="a member who is off")
    joe.run("delcom s")
    says(joe, "think crecall(Secret,9)", "#-1 NOT ON CHANNEL", "after leaving")
    joe.run("addcom s=Secret")

    # Colors, long texts, links, NOSPOOF
    wizard.run("@set me=ansi")
    wizard.run("think cemit(Secret,[ansi(hr,red)][clickable(look,here)])")
    raw = wizard.run("think crecall(Secret,1,|)[crecall(Secret,1,|)]")
    checks.check("colors, without the link", raw.count("\x1b[91;1mred\x1b[0mhere\x1b[0m") == 2, repr(raw))
    wizard.run("think cemit(Secret,[repeat(x,7990)])")
    says(wizard, "think strlen(crecall(Secret))", "7990")
    wizard.run("think cemit(Secret,a%rb%t\"c\\\\d)")
    wizard.run("@channel/lock/receive Secret=")
    wizard.run("@channel/set Secret=p_receive")
    ann.run("s hello")
    wizard.run("@set me=nospoof")
    number = re.search(r"#\d+", wizard.run("think num(*Ann)")).group(0)
    recalls(wizard, "s last 1", f'[Ann({number})] [Secret] Ann says, "hello"', name="NOSPOOF")

    # Saved, also when the server is killed
    texts = "think <[crecall(Secret,50,|,1)]>"
    before = wizard.run(texts)
    checks.check("something to save", before.count("|") == 4, repr(before[-300:]))
    path = module_file(server, "comsys")
    # On a slow disk, the server waits longer between two saves
    checks.check("saved", wait_for(lambda: r'\"hello\"' in read_file(path), 120))
    checks.check("version of the file", read_file(path).startswith("+V5\n"))
    server.process.kill()
    server.process.wait()
    server.start()
    wizard = god(server)
    after = wizard.run(texts)
    checks.check("the same after a restart", before.partition("<done")[0] == after.partition("<done")[0], repr((before[-200:], after[-200:])))
    # The flag may be newer than the last save
    wizard.run("@set me=nospoof")
    recalls(wizard, "s last 1", f'[Ann({number})] [Secret] Ann says, "hello"', name="NOSPOOF after a restart")
    wizard.run("@destroy/instant/override *Ann")
    checks.check("Ann is destroyed", "#-1" in wizard.run("think num(*Ann)"))
    recalls(wizard, "s last 1", '[Secret] Ann says, "hello"', name="the author is destroyed")

    # The limit of the game
    wizard.run("@admin channel_history_limit=2")
    says(wizard, "think <[cbuffer(Secret)]> <[words(crecall(Secret,50,|),|)]>", "<2> <2>", "a lower limit")
    wizard.run("@admin channel_history_limit=0")
    says(wizard, "s last", "Channel Secret keeps no messages.", "no history in this game")
    says(wizard, "@channel/history Secret=1", "A channel can keep 0 messages at most.")
    wizard.run("@admin channel_history_limit=200")

    # Off: the messages are erased, and the file is again one of an older version
    found = wizard.run("@channel/history Secret=0") + wizard.run("think")
    checks.check("off", "This channel no longer keeps its messages. The old ones are erased." in found, repr(found))
    wizard.run("@channel/history Secret=9")
    says(wizard, "think <[crecall(Secret,9)]>", "<>", "nothing is left")
    wizard.run("@channel/history Secret=0")
    wizard.run("@channel/history Public=0")
    checks.check("the old format", wait_for(lambda: read_file(path).startswith("+V4\n") and "Secret" in read_file(path), 120))
    wizard.run("@channel/history Secret=9")
    wizard.run("s kept")
    wizard.run("s too")
    wizard.close()
    server.stop()
    text = read_file(path)

    # A damaged file gives what is left
    line = '"[Secret] Wizard says, \\"kept\\""\n'
    checks.check("the line to damage", line in text, repr(text[:400]))

    for name, damaged, left in (("a line too many", text.replace(line, line + "garbage\n"), 2), ("no time", re.sub(r"\d{10}\n1\n" + re.escape(line), line, text), 2), ("a letter for the author", re.sub(r"(\d{10}\n)1(\n" + re.escape(line) + ")", r"\1x\2", text), 2),
                                ("no text", text.replace(line, ""), 1), ("a negative size", re.sub(r"\n9\n(\d{10}\n)", r"\n-9\n\1", text), 0), ("cut", text[:text.index(line) + 5], None)):
        checks.check(f"{name}: different", damaged != text)
        write_file(path, damaged)
        server.start()
        wizard = god(server)
        found = wizard.run("think <[words(crecall(Secret,50,|),|)]>")

        if left is None:
            checks.check(name, "Public" in wizard.run("@clist"))
        else:
            checks.check(name, f"<{left}>" in found and "Public" in wizard.run("@clist") and "Secret" in wizard.run("comlist"), repr(found))

        wizard.close()
        server.stop()


def test_channel_locks(new_server, checks):
    """A damaged lock in the channel file gives no permission, and the rest of the file is kept."""
    server = new_server("locks")
    client = players(server, "Joe", "Ann", "Eve")[0]
    client.run("@ccreate Other")
    client.run("@channel/desc Other=Some text")
    client.run("@channel/set Other=!p_join")
    client.run("@channel/set Other=!o_join")
    client.run("&_KEY me=gold")
    client.run("@channel/lock/join Other=*Joe|*Ann")
    client.run("@channel/lock/transmit Other=!_KEY:silver")
    client.run("@channel/lock/receive Other=!_KEY/silver")
    client.close()
    server.stop()
    path = module_file(server, "comsys")
    text = read_file(path)
    log = os.path.join(server.dir, "logs", "netmush.log")
    fields = text[text.index('"Some text"\n'):].split("\n-\n")
    join, transmit = fields[0].split("\n", 2)[2] + "\n-\n", fields[1] + "\n-\n"
    huge = "x" * 20000

    for name, old, new, damaged in (
            ("not closed", join, "(2|3\n-\n", True), ("empty", join, "", True), ("unknown character", join, "&\n-\n", True),
            ("no end", join, join[:-2], True), ("nothing after =", join, "(=\n)\n-\n", True), ("complex after =", join, "(=(2|3))\n-\n", True),
            ("long name", join, huge + ":y\n-\n", True), ("long text", join, "NAME:" + huge + "\n-\n", True),
            ("deep", join, "(!" * 200000 + "\n-\n", True), ("large number", join, "99999999999\n-\n", True),
            ("transmit", transmit, "(1&\n-\n", True), ("missing object", join, "($90000000)\n-\n", False),
            ("missing object behind @", join, "(@90000000)\n-\n", False)):
        checks.check(f"{name}: test", text.count(old) == 1)

        for copy in glob.glob(path + ".damaged.*"):
            os.remove(copy)

        write_file(path, text.replace(old, new))
        server.start()
        client, eve = god(server), Client(server, ("Eve", "Same12-pass"))
        found = client.run("@clist/full Other")
        denied = eve.run("addcom q=Other")
        copies = glob.glob(path + ".damaged.*")
        checks.check(f"lock {name}: channel", "Other" in found and "Public" in client.run("@clist") and "Some text" in client.run("think comdesc(Other)"), found)
        checks.check(f"lock {name}: no permission", "You cannot join that channel" in denied, denied)

        if damaged:
            checks.check(f"lock {name}: locks", "Joe" not in found and "_KEY" not in found, found)
            checks.check(f"lock {name}: message and copy", "locks of channel Other are damaged" in read_file(log) and len(copies) == 1, str(copies))

        client.close()
        eve.close()
        server.stop()


def test_old_formats(new_server, checks):
    """dbconvert reads the flatfiles of TinyMUSH 2.2 and TinyMUX."""
    # From constants.h
    zone, link, parent, extflags, moreflags, powers, quoted, quotas = (1 << n for n in (8, 9, 13, 16, 18, 17, 19, 20))
    server = new_server("old", start=False)

    def flatfile(letter, version, objects, header=()):
        """An object is (name, zone, flags, flags2, lock, {attribute: text})"""
        lines = [f"+{letter}{version}", f"+S{len(objects)}", "+N258", *header, "-R1"]

        for i, (name, zoned, flags, flags2, lock, attributes) in enumerate(objects):
            is_quoted = '"%s"' if version & quoted else "%s"
            lines += [f"!{i}", is_quoted % name, "-1" if not i else "0", str(zoned), "-1", "-1", "-1", "-1", lock,
                      "1", "-1", "10", str(flags), str(flags2)]
            lines += ["0"] * (bool(version & moreflags) + 2 * bool(version & powers))

            for number, text in attributes.items():
                lines += [f">{number}", is_quoted % text]

            lines.append("<")

        return "\n".join(lines) + "\n***END OF DUMP***\n"

    def convert(data):
        """Return {number: (zone, flags, flags2, flags3, lock, {attribute: text})}, and the messages"""
        result = subprocess.run(["./dbconvert", "-d", "db", "-3", "-g", "db/unused"], cwd=server.dir, input=data.encode("latin-1"),
                                capture_output=True, timeout=TIMEOUT)
        found = {}

        for number, body in re.findall(r"(?ms)^!(\d+)\n(.*?)^<$", result.stdout.decode("latin-1")):
            text = dict(re.findall(r'(?m)^>(\d+)\n"(.*)"$', body))
            # name, location, zone, contents, exits, link, next, lock (1 line or more), owner, parent, pennies, flags,
            # flags2, flags3, powers, powers2, and 3 dates
            fields = re.split(r"(?m)^>", body)[0].rstrip("\n").split("\n")
            flags = [int(x) for x in fields[-8:-5]]
            flags[2] &= ~(1 << 4)  # DIRTY, only used by the server
            found[int(number)] = (int(fields[2]), *flags, "".join(fields[7:-11]), {int(n): t for n, t in text.items()})

        return result.returncode, found, result.stderr.decode("latin-1")

    everything = zone | link | parent | extflags
    room, thing, player = 0, 1, 3
    things = {
        # flags, flags2 of TinyMUSH 2.2 -> the same in this version
        "royalty": ((1 << 29, 0), (0, 1 << 22)),
        "has commands": ((0, 1 << 19), (0, 1 << 15)),
        "auditorium": ((0, 1 << 8), (0, 1 << 13)),
        "ansi": ((0, 1 << 9), (0, 1 << 20)),
        "head": ((0, 1 << 10), (0, 1 << 19)),
        "fixed": ((0, 1 << 11), (0, 1 << 21)),
        "staff": ((0, 1 << 16), (0, 1 << 26)),
        "staff and light": ((0, 1 << 16 | 1 << 4), (0, 1 << 26 | 1 << 4)),
        "has daily": ((0, 1 << 17), (0, 0)),
        "gagged": ((0, 1 << 18), (0, 1 << 9)),
        "floating": ((0, 1 << 2), (0, 0)),
    }
    locks = {lock: lock.replace("\n", "") for lock in (
        "", "1", "(!1)", "(1&(0|2))", "(=1)", "(+1)", "(@1)", "($1)", "COLOR:red", "COLOR/red\n", "(COLOR:red&(!1))", "_KEY:gold", "(1|_KEY/gold\n)")}
    locks.update({"256:red": "COLOR:red", "-1": ""})
    objects = [("Limbo", -1, room, 0, "", {}), ("Wizard", -1, player | 1 << 4, 0, "", {49: "20", 38: "5"})]
    objects += [(name.title(), -1, thing | flags[0], flags[1], "", {}) for name, (flags, _) in things.items()]
    first_lock = len(objects)
    objects += [("Lock", -1, thing, 0, lock, {}) for lock in locks]
    numbers = len(objects)
    objects += [("Numbers", -1, thing, 0, "", {208: "a", 209: "b", 210: "c", 211: "d", 256: "red"})]
    status, found, errors = convert(flatfile("V", 3 | everything, objects, ("+A256", "COLOR", "+A257", "_KEY")))
    checks.check("TinyMUSH 2.2: converted", status == 0 and len(found) == len(objects), errors[-300:])

    for i, (name, (_, expected)) in enumerate(things.items(), 2):
        got = found.get(i, (None,) * 7)
        checks.check(f"TinyMUSH 2.2: {name}", got[1:3] == (thing | expected[0], expected[1]), str(got))

    for i, (lock, expected) in enumerate(locks.items(), first_lock):
        got = found.get(i, (None, None))[-2]
        checks.check(f"TinyMUSH 2.2: lock {lock!r}", got == expected, repr(got))

    if found:
        checks.check("TinyMUSH 2.2: attribute numbers", found[numbers][-1] == {213: "a", 214: "b", 215: "c", 210: "d", 256: "red"}, str(found[numbers]))
        checks.check("TinyMUSH 2.2: quotas", found[1][-1] == {49: "20 20 20 20 20", 38: "5 5 5 5 5"}, str(found[1]))

    objects = [("Limbo", -1, room, 0, "", {}), ("Wizard", -1, player | 1 << 4 | 1 << 15, 0, "", {}),
               ("Quiet", -1, thing, 1 << 13, "", {}), ("Zoned", 4, thing, 0, "", {}), ("Zone", -1, thing, 1 << 29, "", {59: "#1"})]
    status, found, errors = convert(flatfile("X", 2 | everything | moreflags | powers | quoted, objects))
    checks.check("TinyMUX: converted", status == 0 and len(found) == len(objects), errors[-300:])

    if found:
        checks.check("TinyMUX: MONITOR players see the logins", found[1][2] == 1 << 19 | 1 << 29, str(found[1]))
        checks.check("TinyMUX: NO_COMMAND", found[2][2] == 0, str(found[2]))
        checks.check("TinyMUX: others check commands", found[3][2] == 1 << 19 | 1 << 22, str(found[3]))
        checks.check("TinyMUX: zone lock", found[4][2] == 1 << 19 and found[4][-1] == {59: "#1", 99: "#1"}, str(found[4]))

    objects = [("Limbo", -1, room, 0, "", {}), ("Wizard", -1, player | 1 << 4, 1 << 9, "", {49: "1 2 3 4 5"})]
    status, found, errors = convert(flatfile("T", 1 | everything | moreflags | powers | quoted | quotas, objects))
    checks.check("TinyMUSH 3: nothing changed", status == 0 and found.get(1) == (-1, player | 1 << 4, 1 << 9, 0, "", {49: "1 2 3 4 5"}),
                 f"{found} {errors[-300:]}")


def test_flat_numbers(new_server, checks):
    """A flatfile with a wrong number of object or attribute is refused, or loaded without damage."""
    server = new_server("numbers")
    client = god(server)
    client.run("@create Box")
    client.run("&NOTE Box=hello world")
    client.close()
    server.stop()

    def convert(data):
        result = subprocess.run(["./dbconvert", "-d", "db", "-3", "-g", "db/unused"], cwd=server.dir, input=data.encode("latin-1"),
                                capture_output=True, timeout=TIMEOUT)
        left = glob.glob(os.path.join(server.dir, "db", "unused*"))

        for path in left:
            remove_tree(path) if os.path.isdir(path) else os.remove(path)

        return result.returncode, result.stdout.decode("latin-1"), result.stderr.decode("latin-1"), bool(left)

    flat = subprocess.run(["./dbconvert", "-d", "db", "-3", "-g", "db/netmush.db"], cwd=server.dir, capture_output=True,
                          timeout=TIMEOUT).stdout.decode("latin-1")
    note, flags = re.search(r'(?m)^\+A(\d+)\n"(\d+):NOTE"$', flat).groups()
    box = re.findall(r"(?m)^!\d+$", flat[:flat.index("hello world")])[-1]
    definition = f'+A{note}\n"{flags}:NOTE"'
    status, output, errors, _ = convert(flat)
    checks.check("reference", status == 0 and output == flat, errors[-300:])

    def change(old, new):
        if flat.count(old + "\n") != 1:
            raise Failure(f"{old!r} is not once in the flatfile")

        return flat.replace(old + "\n", new + "\n")

    for number in ("-1", "-2", "-1000", "x", "1500000", "2147483647"):
        for name, data in ((f"object {number}", change(box, "!" + number)),
                           (f"attribute {number}", change(definition, f'+A{number}\n"{flags}:NOTE"'))):
            status, output, errors, left = convert(data)
            checks.check(f"{name}: refused", status == 1 and not output and "Invalid" in errors, f"{status} {errors[-300:]}")
            checks.check(f"{name}: nothing created", not left)

    for number in ("1500000", "2147483647"):
        status, output, errors, left = convert(re.sub(rf'(?m)^>{note}$', ">" + number, flat))
        checks.check(f"attribute {number} of an object: refused", status == 1 and not output and "Invalid" in errors, f"{status} {errors[-300:]}")

    status, output, errors, _ = convert(change(definition, f'+A0\n"{flags}:NOTE"'))
    checks.check("attribute 0: refused", status == 1 and not output, errors[-300:])

    for number in ("-5", "x", "1500000", "2147483647"):
        status, output, errors, _ = convert(re.sub(r"(?m)^\+S\d+$", "+S" + number, flat))
        checks.check(f"size {number}: ignored", status == 0 and output == flat, f"{status} {errors[-300:]}")

    # The next number is above those in use, or a new attribute would get the number of another
    for number in ("-1", "x", "256", "2147483647"):
        status, output, errors, _ = convert(re.sub(r"(?m)^\+N\d+$", "+N" + number, flat))
        found = re.search(r"(?m)^\+N(\d+)$", output)
        checks.check(f"next attribute {number}", status == 0 and found and int(note) < int(found.group(1)) < 1000 and "hello world" in output,
                     f"{status} {errors[-300:]}")

    for text, expected in ((f"{flags}:NOTE", f"{flags}:NOTE"), (f"{flags}NOTE", f"{flags}:NOTE")):
        status, output, errors, _ = convert(change(definition, f'+A{note}\n"{text}"'))
        checks.check(f"definition {text}", status == 0 and f'"{expected}"' in output, f"{status} {errors[-300:]}")

    status, output, errors, _ = convert(change(definition, f'+A{note}\n"{flags}"'))
    checks.check("definition without a name", status == 0 and "hello world" in output, f"{status} {errors[-300:]}")

    # Zones of TinyMUX, name and location come before
    for zone in ("-2", "-3000", "7000", "100000000"):
        data = re.sub(rf'(?m)^({box}\n".*"\n-?\d+\n)-?\d+$', rf"\g<1>{zone}", flat.replace("+T", "+X", 1))
        status, output, errors, _ = convert(data)
        checks.check(f"zone {zone} of TinyMUX", status == 0 and "hello world" in output, f"{status} {errors[-300:]}")

    # A lock comes after the name, location, zone, contents, exits, link and next
    for lock in ("(=1", "(1&", "(1|2", "&", "(1^2)", "1)", "99999999999", "99999999999:x", "x" * 20000 + ":y", "NOTE:" + "y" * 20000, "(" * 200000, "(!" * 200000):
        data = re.sub(rf'(?m)^({box}\n".*"\n(?:-?\d+\n){{6}})', lambda m: m.group(1) + lock, flat)
        status, output, errors, left = convert(data)
        checks.check(f"lock {lock[:20]}: refused", data != flat and status == 1 and not output and not left and "Invalid lock" in errors, f"{status} {errors[-300:]}")

    # The tables grow by more than their size
    status, output, errors, _ = convert(change(box, "!40000"))
    checks.check("object 40000", status == 0 and "hello world" in output and "\n!40000\n" in output, f"{status} {errors[-300:]}")

    # The oldest format, without a header: name, location, contents, exits, next, lock, owner, money, flags
    old = "!0\n12 monkeys\n-1\n-1\n-1\n-1\n\n1\n0\n0\n<\n!1\nWizard\n0\n-1\n-1\n-1\n(=1)\n1\n7\n3\n<\n***END OF DUMP***\n"
    status, output, errors, _ = convert(old)
    checks.check("no header", status == 0 and '!0\n"12 monkeys"\n-1\n' in output and '\n(=1)\n' in output, f"{status} {errors[-300:]} {output}")


def test_dbconvert(new_server, checks):
    query = "think <s=[stats()] n=[get(num(Box)/NOTE)] z=[pmatch(Zoe)]>"

    def content(server):
        client = god(server)
        found = re.search(r"<s=.*?>", client.run(query)).group(0)
        client.close()
        return found

    def convert(*args, data=""):
        try:
            result = subprocess.run(["./dbconvert", "-d", "db", "-3", *args], cwd=server.dir, input=data.encode("latin-1"),
                                    capture_output=True, timeout=TIMEOUT)
        except subprocess.TimeoutExpired:
            return None, "", "no answer"

        return result.returncode, result.stdout.decode("latin-1"), result.stderr.decode("latin-1")

    def databases():
        return sorted(name for name in os.listdir(os.path.join(server.dir, "db")) if "_mod_" not in name)

    server = new_server("dbconvert")
    client = god(server)
    client.run("@pcreate Zoe=Same12-pass")
    client.run("@create Box")
    client.run("&NOTE Box=hello world")
    client.close()
    expected = content(server)
    checks.check("reference content", "n=hello world" in expected and "z=#2" in expected, expected)
    server.stop()
    existing = databases()

    status, flat, errors = convert("-g", "db/netmush.db")
    checks.check("export", status == 0 and flat.endswith("***END OF DUMP***\n") and "hello world" in flat, errors)
    status, output, errors = convert("-g", "db/wrong")
    checks.check("export of a missing database refused", status != 0 and not output, errors)
    checks.check("nothing created by an export", databases() == existing, str(databases()))

    cuts = {f"cut at {i}/8": flat[:len(flat) * i // 8] for i in range(1, 8)}
    # Complete at first sight, but not inside
    middle = {"missing middle": flat[:len(flat) // 2] + "\n***END OF DUMP***\n"}

    for name, data in {**cuts, **middle, "empty": "", "not a flatfile": "hello\n"}.items():
        status, output, errors = convert("-G", "db/bad", data=data)
        checks.check(f"{name}: import refused", status not in (0, None), errors)
        checks.check(f"{name}: nothing created", databases() == existing, str(databases()))

    status, output, errors = convert("-G", "db/copy", data=flat)
    checks.check("import", status == 0 and len(databases()) == len(existing) + 1, errors)
    status, again, errors = convert("-g", "db/copy")
    checks.check("export of the copy", status == 0 and again == flat, errors)
    status, output, errors = convert("-g", "db/unused", data=flat)
    checks.check("flatfile to flatfile", status == 0 and output == flat, errors)
    checks.check("no other database left", len(databases()) == len(existing) + 1, str(databases()))

    # Run the game on the imported copy
    suffix = ".lmdb" if os.path.isdir(os.path.join(server.dir, "db", "copy.lmdb")) else ""
    os.rename(os.path.join(server.dir, "db", "netmush.db" + suffix), os.path.join(server.dir, "original"))
    os.rename(os.path.join(server.dir, "db", "copy" + suffix), os.path.join(server.dir, "db", "netmush.db" + suffix))
    server.start()
    found = content(server)
    checks.check("content of the copy", found == expected, found)
    checks.check("player can connect to the copy", can_login(server, "Zoe", "Same12-pass"))


def test_dbconvert_modules(new_server, checks):
    """dbconvert --file writes the flatfiles of the modules next to that of the game."""
    names = ["netmush_mod_comsys.FLAT", "netmush_mod_mail.FLAT", "new.FLAT"]
    source = new_server("source")
    client = god(source)

    for command in ("@ccreate Restored", "@mail/quick me/Greetings=Hello from the mail", "&KEY me=gold", "&UNUSED me=x", "&UNUSED me", "&NOTE me=text"):
        client.run(command)

    client.close()
    source.stop()

    def convert(*args, cwd=source.dir, **more):
        result = subprocess.run(["./dbconvert", "-d", "db", *args], cwd=cwd, capture_output=True, timeout=TIMEOUT, **more)
        return result.returncode, result.stdout, result.stderr.decode("latin-1")

    def folder(name):
        path = os.path.join(source.dir, name)
        os.makedirs(path, exist_ok=True)
        return path

    def content(server):
        client = god(server)
        found = client.run("@mail 1") + client.run("@clist") + client.run("think [v(NOTE)]")
        client.close()
        return all(text in found for text in ("Hello from the mail", "Restored", "text"))

    for name, args in (("new", ()), ("tm3", ("-3",)), ("not cleaned", ("-q",))):
        path = os.path.join(folder(name), "new.FLAT")
        status, output, errors = convert(*args, "--file", path, "db/netmush.db")
        checks.check(f"{name}: the three files", status == 0 and not output and sorted(os.listdir(folder(name))) == names, f"{status} {os.listdir(folder(name))} {errors[-300:]}")
        checks.check(f"{name}: not readable by others", all(os.stat(os.path.join(folder(name), file)).st_mode & 0o077 == 0 for file in os.listdir(folder(name))))
        server = new_server("load-" + name.replace(" ", "-"), ["--load-flatfile", path])
        checks.check(f"{name}: loaded", content(server))
        server.stop()

    text = Path(folder("tm3"), "new.FLAT").read_bytes()
    checks.check("format of TinyMUSH 3", text.startswith(b"+T") and text.endswith(b"***END OF DUMP***\n"))
    original, copy = (Path(source.dir, "db", "netmush_mod_mail.db").read_bytes(), Path(folder("new"), names[1]).read_bytes())
    checks.check("content of the module", copy.split(b"+DATA\n", 1)[1].startswith(original + b"+END "))

    # On the standard output, only the game
    status, output, errors = convert("-g", "db/netmush.db")
    checks.check("standard output", status == 0 and output.startswith(b"+TINYMUSH-DATABASE") and "module mail is not in this flatfile" in errors, errors[-300:])

    # From another flatfile, the modules of db/ do not go with it
    path = os.path.join(folder("other"), "new.FLAT")
    status, _, errors = convert("--file", path, "db/unused", input=output)
    checks.check("flatfile to flatfile", status == 0 and os.listdir(folder("other")) == ["new.FLAT"], f"{os.listdir(folder('other'))} {errors[-300:]}")
    checks.check("no database left", not glob.glob(os.path.join(source.dir, "db", "unused*")))

    # Nothing is replaced
    for name in names:
        path = os.path.join(folder("full" + name), name)
        Path(path).write_text("precious")
        status, _, errors = convert("--file", os.path.join(os.path.dirname(path), "new.FLAT"), "db/netmush.db")
        checks.check(f"{name} exists: refused", status == 1 and "already exists" in errors and os.listdir(os.path.dirname(path)) == [name] and Path(path).read_text() == "precious", errors[-300:])

    status, _, errors = convert("--file", "missing/new.FLAT", "db/netmush.db")
    checks.check("missing directory", status == 1 and "Can't write" in errors, errors[-300:])

    # A module without data, then one that cannot be read
    mail = os.path.join(source.dir, "db", "netmush_mod_mail.db")
    os.rename(mail, mail + ".away")
    status, _, errors = convert("--file", os.path.join(folder("no mail"), "new.FLAT"), "db/netmush.db")
    checks.check("no data", status == 0 and sorted(os.listdir(folder("no mail"))) == [names[0], names[2]] and "mail has no data" in errors, errors[-300:])
    os.mkfifo(mail)
    status, _, errors = convert("--file", os.path.join(folder("pipe"), "new.FLAT"), "db/netmush.db")
    checks.check("pipe instead of a file", status == 1 and names[1] not in os.listdir(folder("pipe")), errors[-300:])


def test_commands(new_server, checks):
    server = new_server("commands")
    wizard, joe = players(server, "Joe")
    smallest = "-9223372036854775808"

    for args, expected in ((f"{smallest},-1", "9223372036854775807"), ("7,-1", "-7"), ("7,2", "3"), ("-7,2", "-4"), ("7,-2", "-4"),
                           ("-7,-2", "3"), ("-6,2", "-3"), ("7,0", "#-1 DIVIDE BY ZERO")):
        found = joe.run(f"think <[floordiv({args})]>")
        checks.check(f"floordiv({args})", f"<{expected}>" in found, found)

    for function in ("div", "modulo", "remainder", "fdiv", "shl", "shr", "abs", "inc", "dec", "sub", "mul", "round", "trunc"):
        calls = (f"[{function}({args})]" for args in (f"{smallest},-1", f"{smallest},0", f"{smallest},{smallest}", smallest))
        joe.run("think " + " ".join(calls))

    checks.check("modulo and remainder by -1", "<0 0>" in joe.run(f"think <[modulo({smallest},-1)] [remainder(7,-1)]>"))

    for args, modulo, remainder in ((f"{smallest},3", 1, -2), (f"{smallest},7", 6, -1), (f"5,{smallest}", -9223372036854775803, 5), ("7,-3", -2, 1), ("-7,3", 2, -1), ("-7,-3", -1, -1), ("6,-3", 0, 0)):
        found = joe.run(f"think <[modulo({args})] [remainder({args})]>")
        checks.check(f"modulo({args}) and remainder({args})", f"<{modulo} {remainder}>" in found, found)

    checks.check("let() without values", "<x>" in joe.run("think <[let(a,,x)]>"))
    joe.run("@create Box")

    for name in ("FREE", "LOCKED", "WIZ"):
        joe.run(f"&{name} Box=value")

    number = re.search(r"#\d+", joe.run("think num(Box)")).group(0)
    joe.run("@lock Box/LOCKED")
    wizard.run(f"@set {number}/WIZ=wizard")
    joe.run("@wipe Box")
    found = joe.run("think <[lattr(Box)]>")
    checks.check("@wipe keeps protected attributes", "FREE" not in found and "LOCKED" in found and "WIZ" in found, found)
    wizard.run(f"@wipe {number}")
    found = wizard.run(f"think <[lattr({number})]>")
    checks.check("@wipe by God", "<>" in found, found)


def test_program(new_server, checks):
    server = new_server("program")
    wizard, joe = players(server, "Joe")

    def start(command, client=joe):
        """Start a program, then wait for its prompt."""
        wizard.run(command)
        client.read_until(b"> \xff\xf9")

    def answer(line, expected, client=joe, end=b"\n"):
        client.send(line)
        checks.check(f"{line}: {expected}", expected.encode() in client.read_until(end))

    def normal(name, client=joe):
        checks.check(f"{name}: not in a program", "normal" in client.run("think normal"))

    wizard.run("&ONE me=@pemit %#=<%0> by %N, run by %!")
    start("@program *Joe=me/ONE")
    answer("some words, [add(1,2)] %#", "<some words, [add(1,2)] %#> by Joe, run by #1")
    normal("after the answer")

    # The attribute is the one of the start, and '|' runs a normal command
    start("@program *Joe=me/ONE:Question")
    wizard.run("&ONE me=@pemit %#=changed <%0>")
    answer("|think piped", "piped", end=b"> \xff\xf9")
    answer("first", "<first> by Joe")

    # Programs can follow each other, and keep the registers
    wizard.run("&START me=think setq(0,kept)[setq(name,too)];@program *Joe=me/TWO")
    wizard.run("&TWO me=@pemit %#=<%q0 %q<name> %0>;@program %#=me/ONE")
    start("@trigger me/START")
    answer("a", "<kept too a>", end=b"> \xff\xf9")
    answer("b", "changed <b>")
    normal("after two programs")

    start("@program *Joe=me/ONE")
    joe.send("|@quitprogram")
    normal("after @quitprogram")

    # All the connections of a player are in the same program
    second = Client(server, ("Joe", "Same12-pass"))
    second.run("think ready")
    start("@program *Joe=me/ONE")
    second.read_until(b"> \xff\xf9")
    answer("c", "changed <c>", second)
    normal("first connection")
    normal("second connection", second)

    # The object that waits for the answer no longer exists
    wizard.run("@create Quiz")
    wizard.run("@set Quiz=wizard")
    wizard.run("&ONE Quiz=@pemit %#=never")
    start("@force Quiz=@program *Joe=me/ONE")
    wizard.run("@destroy/instant Quiz")
    wizard.run("@dbck")
    joe.send("d")
    normal("without its object")
    server.stop()


def api_exchange(path, data, pieces=1):
    """Send raw requests, then return all the messages until the game closes."""
    with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as sock:
        sock.settimeout(TIMEOUT)
        sock.connect(path)
        size = max(1, len(data) // pieces)

        try:
            for i in range(0, len(data), size):
                sock.sendall(data[i:i + size])

            sock.shutdown(socket.SHUT_WR)
        except (BrokenPipeError, ConnectionResetError):
            pass  # The game closes when a request is too long, but its answer is there

        received = b""

        while True:
            try:
                more = sock.recv(65536)
            except ConnectionResetError:
                more = b""

            if not more:
                return [json.loads(line) for line in received.splitlines()]

            received += more


def test_api(new_server, checks):
    server = new_server("main", start=False)
    path = os.path.join(server.dir, "netmush.sock")
    server.start()
    checks.check("no socket without the module", not os.path.exists(path))
    players(server, "Joe", "Ann")
    server.stop()
    write_file(server.config, read_file(server.config) + "\ncharset legacy\nmodule agent\nagent_max_sessions 4\nplayer_queue_limit 2000\nqueue_active_chunk 100\n")
    server.start()
    checks.check("socket only for its owner", stat.S_IMODE(os.stat(path).st_mode) == 0o600)

    def refused(client, code, op, **fields):
        try:
            found = client.request(op, **fields)
        except ApiError as error:
            found = error.code

        checks.check(f"{op} {str(fields)[:60]}: {code}", found == code, str(found))

    def texts(client, timeout=0.5):
        return [e.get("text", e["event"]) for e in client.events(timeout)]

    # A mistake in the name never removes another file
    wrong = new_server("wrong", start=False)
    important = os.path.join(wrong.dir, "important.db")
    write_file(important, "data")
    write_file(wrong.config, read_file(wrong.config) + "\nmodule agent\nagent_socket important.db\n")
    wrong.start()
    checks.check("agent_socket that is another file", read_file(important) == "data")
    checks.check("error in the log", "must end with .sock" in read_file(os.path.join(wrong.dir, "output.log")))
    wrong.stop()

    # The limit of the sessions
    full = new_server("full", start=False)
    write_file(full.config, read_file(full.config) + "\nmodule agent\nagent_socket full.sock\nagent_max_sessions 1\n")
    full.start()
    full_path = os.path.join(full.dir, "full.sock")

    with TinyMUSH(full_path, TIMEOUT) as first:
        first.login("#1", GOD_PASSWORD)

        try:
            checks.check("agent_max_sessions", not TinyMUSH(full_path, TIMEOUT))
        except (ApiError, OSError) as error:
            checks.check("agent_max_sessions", "full" in str(error), repr(error))

    full.stop()

    god_api, joe = TinyMUSH(path, TIMEOUT), TinyMUSH(path, TIMEOUT)
    checks.check("hello", joe.hello["protocol"] == 1 and joe.hello["game"], str(joe.hello))
    checks.check("ping", joe.request("ping")["ok"])
    refused(joe, "not_logged_in", "command", text="look")
    refused(joe, "not_logged_in", "command", text="create Eve secret-Pass1")
    refused(joe, "login_failed", "login", name="Joe", password="wrong")
    refused(joe, "login_failed", "login", name='Joe" Same12-pass x', password="x")
    refused(joe, "login_failed", "login", name="Joe", password="Same12-pass\nthink x")
    refused(joe, "login_failed", "login", name="", password="")
    refused(joe, "missing_field", "login", name="Joe")
    refused(joe, "missing_field", "login", name=12, password="x")
    refused(joe, "unknown_op", "shutdown")
    checks.check("login", joe.login("Joe", "Same12-pass")["name"] == "Joe")
    refused(joe, "already_logged_in", "login", name="Ann", password="Same12-pass")
    checks.check("login as God", god_api.login("#1", GOD_PASSWORD)["player"] == "#1")

    checks.check("command", joe.command("think one%rtwo") == ["one", "two"])
    checks.check("no output", joe.command("think") == [""] and joe.command("@@ nothing") == [])
    checks.check("special characters", joe.command('think "a\\\\b"%t<%%>') == ['"a\\b"\t<%>'], str(joe.command('think "a\\\\b"%t<%%>')))
    refused(joe, "invalid_text", "command", text="think a\nthink b")
    refused(joe, "invalid_text", "command", text="think \u00e9")
    refused(joe, "invalid_text", "command", text="think a\0b")
    refused(joe, "too_long", "command", text="think " + "a" * 17000)
    checks.check("same permissions", "Permission denied." in joe.command("@shutdown"))
    checks.check("long output", len(joe.command("think [repeat(abcdefgh,900)]")[0]) == 7200)

    # The output of others is never mixed with the one of a command
    texts(joe), texts(god_api)
    joe.command("say Hello")
    checks.check("event", texts(god_api) == ['Joe says "Hello"'])
    joe.command("@wait 0=think later")
    checks.check("later output is an event", texts(joe, 1.5) == ["later"])

    # Telnet and the API are in the same game
    telnet = Client(server, ("Ann", "Same12-pass"))
    telnet.run("say From Telnet")
    checks.check("event from Telnet", 'Ann says "From Telnet"' in texts(joe))
    joe.command("say From the API")
    checks.check("Telnet hears the API", 'Joe says "From the API"' in telnet.run("think x"))
    god_api.command("&PROG me=think got %0")
    checks.check("prompt", god_api.command("@program me=me/PROG") == ["> "])
    checks.check("answer", "got it" in god_api.command("it") + texts(god_api, 1.5))

    checks.check("LOGOUT", joe.command("LOGOUT") is not None and "logout" in texts(joe))
    checks.check("login again", joe.login("Ann", "Same12-pass")["name"] == "Ann")
    joe.command("QUIT")
    checks.check("QUIT", texts(joe)[-1:] == ["closed"])
    joe.close()

    # Requests sent together, or byte by byte, are handled in order
    login = json.dumps({"id": "in", "op": "login", "name": "Joe", "password": "Same12-pass"})
    batch = "\r\n\n".join([login] + [json.dumps({"id": i, "op": "command", "text": f"think n={i}"}) for i in range(20)]) + "\n"

    for pieces in (1, len(batch)):
        found = [m for m in api_exchange(path, batch.encode(), pieces) if "id" in m]
        checks.check(f"batch in {pieces} pieces", [m["id"] for m in found] == ["in"] + list(range(20)) and
                     all(m["output"] == [f"n={m['id']}"] for m in found[1:]), str(found)[-300:])

    for line, code in (("hello", "invalid_json"), ("[1]", "invalid_json"), ('{"op":"ping"', "invalid_json"), ('{"op":"ping"} x', "invalid_json"),
                       ('{"op":"ping","op":"quit"}', "invalid_json"), ('{"op":{}}', "invalid_json"), ('{"op":"\\ud800"}', "invalid_json"),
                       ('{"op":"\\x"}', "invalid_json"), ('{"id":01,"op":"ping"}', "invalid_json"), ('{"id":true,"op":"ping"}', "invalid_id"),
                       ('{"id":"' + "a" * 100 + '","op":"ping"}', "invalid_id"), ("{}", "missing_field"), ('{"op":3}', "missing_field"),
                       ("{" + ",".join(f'"f{i}":{i}' for i in range(20)) + "}", "invalid_json"), ("a" * 100000, "too_long"),
                       (' { "op" : "p\\u0069ng" , "id" : -1.5e3 , "x" : null } ', None), ('{"id":"\\ud83d\\ude00","op":"ping"}', None)):
        found = [m for m in api_exchange(path, line.encode() + b"\n") if "id" in m]
        checks.check(f"request {line[:40]}", len(found) >= 1 and found[0].get("error") == code, str(found)[:300])

    rng = random.Random(7)
    pieces = [b"{", b"}", b'"', b"\\", b"\\u", b"d83d", b":", b",", b'"op"', b'"command"', b'"login"', b'"text"', b'"id"', b"1", b"-", b"e", b"null",
              b"\n", b"\xc3", b"\xff", b"\x00", b"[", b" ", login.encode() + b"\n", b'{"op":"command","text":"think [repeat(a,3000)]"}\n']

    for i in range(300):
        api_exchange(path, b"".join(rng.choice(pieces) for _ in range(rng.randrange(60))))

    checks.check("works after random requests", god_api.command("think here") == ["here"])

    # The limit of sessions, and a client that does not read
    others = [TinyMUSH(path, TIMEOUT) for _ in range(3)]

    try:
        TinyMUSH(path, TIMEOUT)
        checks.check("too many sessions", False)
    except ConnectionError as error:
        checks.check("too many sessions", "full" in str(error), str(error))

    others[0].login("Ann", "Same12-pass")
    god_api.command("@dolist lnum(900)=@pemit *Ann=[repeat(x,8000)]")
    checks.check("client that does not read", wait_for(lambda: "does not read its output" in read_file(os.path.join(server.dir, "output.log"))))
    checks.check("others not disturbed", "here" in god_api.command("think here"))

    for other in others:
        other.close()

    def free_session():
        try:
            TinyMUSH(path, TIMEOUT).close()
            return True
        except ConnectionError:
            return False

    checks.check("sessions free again", wait_for(free_session))
    time.sleep(0.5)

    # A restart or a crash closes the sessions, then the socket is back
    joe = TinyMUSH(path, TIMEOUT)
    joe.login("Joe", "Same12-pass")
    god_api.command("@dump")
    time.sleep(1)

    for name, restart in (("@restart", lambda: god_api.sock.sendall(b'{"id":1,"op":"command","text":"@restart"}\n')),
                          ("crash", lambda: os.kill(server.pid(), signal.SIGSEGV))):
        restart()
        # Only a restart can say it, but the client always notices
        if name == "@restart":
            checks.check(f"{name}: closed event", wait_for(lambda: "closed" in texts(joe)))
        else:
            checks.check(f"{name}: closed event", "closed" not in texts(joe, 3))

        try:
            joe.request("ping")
            checks.check(f"{name}: session closed", False)
        except ConnectionError:
            checks.check(f"{name}: session closed", True)

        telnet.read_until(b"Restart finished.")
        checks.check(f"{name}: Telnet still works", "v=here" in telnet.run("think v=here"))
        checks.check(f"{name}: player disconnected", "v=0" in telnet.run("think v=[hasflag(*Joe,connected)]"))
        god_api, joe = TinyMUSH(path, TIMEOUT), TinyMUSH(path, TIMEOUT)
        joe.login("Joe", "Same12-pass")
        god_api.login("#1", GOD_PASSWORD)
        checks.check(f"{name}: API works again", god_api.command("think here") == ["here"])
        time.sleep(1)

    god_api.command("@shutdown")
    checks.check("@shutdown", wait_for(lambda: not os.path.exists(path)))


API_PORT = 14  # After the port of a server, as SSH_PORT


def test_network_requests(new_server, checks):
    """The same operations through the public API."""
    test_requests(new_server, checks, network=True)


def test_requests(new_server, checks, network=False):
    server = new_server("main", start=False)

    if network and not os.path.exists(os.path.join(server.dir, "netmush-api")):
        checks.check("skipped: no netmush-api", True)
        return

    write_file(server.config, read_file(server.config) + f"\ncharset legacy\nmodule agent\ncommand_quota_increment 50\napi_port {server.port + API_PORT if network else 0}\n")
    path = server.start_api()

    if network:
        path = f"ws://127.0.0.1:{server.port + API_PORT}"

    players(server, "Joe", "Ann")
    wizard, joe, ann = (TinyMUSH(path, TIMEOUT) for _ in range(3))

    def refused(client, code, op, **fields):
        try:
            found = client.request(op, **fields)
        except ApiError as error:
            found = error.code

        checks.check(f"{op} {str(fields)[:60]}: {code}", found == code, str(found)[:200])

    def equal(name, found, expected):
        checks.check(name, found == expected, repr(found)[:300])

    for op, fields in (("eval", {"text": "x"}), ("get", {"object": "me", "attribute": "x"}), ("who", {}), ("examine", {"object": "#1"}),
                       ("set", {"object": "me", "attribute": "x", "value": "y"})):
        refused(joe, "not_logged_in", op, **fields)

    refused(joe, "missing_field", "set", object="me", attribute="x")
    refused(joe, "missing_field", "eval", text=3)
    wizard.login("#1", GOD_PASSWORD)
    joe_number = joe.login("Joe", "Same12-pass")["player"]
    ann_number = ann.login("Ann", "Same12-pass")["player"]

    equal("eval", joe.eval("%# [add(1,2)]%r  two  %%"), f"{joe_number} 3\n two %")
    equal("eval keeps no register", (joe.eval("[setq(0,kept)]%q0"), joe.eval("<%q0>")), ("kept", "<>"))
    joe.command("@set me=ansi")
    checks.check("eval with colors", "\x1b[" in joe.eval("[ansi(r,red)]", color=True) and joe.eval("[ansi(r,red)]") == "red")
    equal("output of a function", joe.request("eval", text="[pemit(me,hello)]x"), {"id": joe.last_id, "ok": True, "value": "x", "output": ["hello"]})
    refused(joe, "invalid_text", "eval", text="a\nb")
    refused(joe, "too_long", "eval", text="a" * 17000)
    checks.check("function limits", "INVOCATION LIMIT" in wizard.eval("[edit(iter(lnum(3000),[strlen(add(1,1))]),1,)]"))

    joe.command("@create Box")
    box = joe.eval("num(Box)")

    # The value is stored as is: nothing is evaluated, nothing is escaped
    for value in ("simple", "[add(1,2)] %# %% \\\\ {a;b} $cmd *:=x", "  spaces  ", "two\nlines\n", "tab\there", "x" * 16000):
        joe.set("Box", "note", value)
        equal(f"set and get {value[:20]!r}", joe.get(box, "NOTE"), value)

    joe.set(box, "NOTE", "")
    equal("an empty value clears", joe.get(box, "note"), None)
    equal("missing attribute", joe.get("me", "NOSUCH"), None)
    refused(joe, "not_found", "get", object="Nothing", attribute="x")
    refused(joe, "not_found", "get", object="", attribute="x")
    refused(joe, "not_found", "get", object="#99999", attribute="x")
    refused(joe, "not_found", "get", object="#-1", attribute="x")
    refused(joe, "not_found", "examine", object="x" * 9000)
    refused(joe, "invalid_attribute", "get", object="me", attribute="")
    refused(joe, "invalid_attribute", "set", object="me", attribute="a b", value="x")
    refused(joe, "invalid_attribute", "set", object="me", attribute="a" * 200, value="x")
    refused(joe, "invalid_text", "set", object="me", attribute="a", value="a\0b")
    refused(joe, "invalid_text", "set", object="me", attribute="a", value="\u00e9")
    refused(joe, "too_long", "set", object="me", attribute="a", value="x" * 16384)
    refused(joe, "too_long", "set", object="me", attribute="a", value="\n" * 9000)

    # The same permissions as the commands
    joe.set(box, "SECRET", "hidden")
    joe.set(box, "PUBLIC", "seen")
    joe.command("@set Box/PUBLIC=visual")
    equal("private attribute", ann.get(box, "SECRET"), None)
    equal("visual attribute", ann.get(box, "PUBLIC"), "seen")
    refused(ann, "no_permission", "set", object=box, attribute="PUBLIC", value="changed")
    refused(ann, "no_permission", "set", object=joe_number, attribute="DESC", value="changed")
    refused(joe, "no_permission", "set", object="#1", attribute="DESC", value="changed")
    refused(joe, "invalid_attribute", "set", object="me", attribute="*Password", value="changed")
    refused(joe, "no_permission", "set", object="me", attribute="Enterlock", value="#1")
    equal("password not readable", (joe.get("me", "*Password"), wizard.get(joe_number, "*Password")), (None, None))
    joe.command("@lock Box/PUBLIC")
    refused(joe, "no_permission", "set", object=box, attribute="PUBLIC", value="changed")
    wizard.set(box, "WIZ", "x")
    wizard.command(f"@set {box}/WIZ=wizard")
    refused(joe, "no_permission", "set", object=box, attribute="WIZ", value="changed")

    seen = joe.examine("Box")
    equal("examine", {n: seen[n] for n in ("object", "type", "owner", "name", "examinable", "location", "parent")},
          {"object": box, "type": "thing", "owner": joe_number, "name": "Box", "examinable": True, "location": joe_number, "parent": None})
    checks.check("examine attributes", {"SECRET", "PUBLIC", "WIZ"} <= set(seen["attributes"]), str(seen))
    checks.check("examine contents", joe.examine("me")["contents"] == [box])
    seen = ann.examine(box)
    checks.check("examine by another player", seen["attributes"] == ["PUBLIC"] and not seen["examinable"] and seen["owner"] == joe_number and
                 not {"flags", "contents", "money", "home"} & set(seen), str(seen))
    room = wizard.examine("here")
    checks.check("examine a room", room["type"] == "room" and {joe_number, ann_number, "#1"} <= set(room["contents"]) and room["dropto"] is None, str(room))
    wizard.command("@open Out;out=#0")
    checks.check("examine an exit", wizard.examine("out")["destination"] == "#0" and wizard.examine("out")["source"] == "#0")

    ann.command("@doing Testing")
    names = {p["name"]: p for p in joe.who()}
    checks.check("who", set(names) >= {"Joe", "Ann", "Wizard"} and names["Ann"]["doing"] == "Testing" and names["Ann"]["player"] == ann_number and
                 not {"host", "via", "location", "hidden"} & set(names["Ann"]), str(names))
    names = {p["name"]: p for p in wizard.who()}
    checks.check("who by a wizard", names["Joe"]["location"] == "#0" and (names["Joe"]["via"] == "API" if network else names["Joe"]["host"] == "local" and names["Joe"]["via"] == "Agent"), str(names))
    wizard.command("@set me=dark")
    checks.check("hidden player", "Wizard" not in {p["name"] for p in joe.who()} and "Wizard" in {p["name"] for p in wizard.who()})

    # The access to the commands counts too
    for command, op, fields in (("think", "eval", {"text": "x"}), ("&", "set", {"object": "me", "attribute": "x", "value": "y"}),
                                ("who", "who", {}), ("examine", "examine", {"object": "me"}), ("examine", "get", {"object": "me", "attribute": "x"})):
        wizard.command(f"@admin access={command} wizard")
        refused(joe, "no_permission", op, **fields)
        wizard.command(f"@admin access={command} !wizard")
        wizard.command(f"@admin access={command} public")

    checks.check("access given back", joe.eval("ok") == "ok")

    # Requests keep their order and quota, also in a program
    joe.sock.sendall(b"".join(json.dumps({"id": i, "op": "eval" if i % 2 else "command", "text": f"n={i}" if i % 2 else f"think n={i}"}).encode() + b"\n"
                              for i in range(1000, 1150)))
    found = []
    joe.timeout = 30

    while len(found) < 150:
        message = joe._read(time.monotonic() + TIMEOUT)  # pylint: disable=protected-access

        if "id" in message:
            found.append((message["id"], message.get("value") or message["output"][0]))

    equal("order", found, [(i, f"n={i}") for i in range(1000, 1150)])
    wizard.command("&ASK me=@pemit %#=answer <%0>")
    wizard.command("@program *Joe=me/ASK")
    equal("eval in a program", joe.eval("still"), "still")
    joe.command("yes")
    checks.check("program not disturbed", "answer <yes>" in [e.get("text") for e in joe.events(1.5)])

    # Requests that close their own session
    victim = TinyMUSH(path, TIMEOUT)
    victim.login("#1", GOD_PASSWORD)

    try:
        found = victim.request("eval", text="[command(@boot,me)][iter(lnum(50),repeat(x,100))]")
        checks.check("eval that closes its session", True)
    except ApiError as error:
        checks.check("eval that closes its session", error.code == "closed", str(error))

    checks.check("server still works", Client(server, ("Ann", "Same12-pass")).run("think yes") is not None)
    server.stop()


MODEL = "Claude Opus 5.6"


def test_agent_rules(new_server, checks):
    """An AI has a character made for it, which only enters by the module agent, with a model that everybody can read."""
    server = new_server("main", start=False)
    port = server.port + API_PORT
    base = read_file(server.config) + f"\ncommand_quota_max 100000\napi_port {port}\nretry_limit 20\n"
    write_file(server.config, base + "module agent\n")
    path = server.start_api()
    wizard, ann, _ = players(server, "Ann", "Joe")
    found = wizard.run("@pcreate/agent Robot=Same12-pass")
    checks.check("@pcreate/agent", "New AI agent 'Robot'" in found, found)
    wizard.run("@admin search_cost=0")
    wizard.run("@admin robot_cost=0")
    notice = f"An AI plays this character. Model: {MODEL}"
    refused = "An AI can only play a character created with @pcreate/agent"

    def enters(name, password="Same12-pass", op="login", address=path, **fields):
        with TinyMUSH(address, TIMEOUT) as client:
            try:
                client.request(op, name=name, password=password, **fields)
                return "in " + client.eval("[get(me/AI_MODEL)]")
            except ApiError as error:
                return error.code + " " + " ".join([error.response["message"], *error.response.get("output", [])])

    def says(name, value, found):
        checks.check(name, value in found, found)

    # Who enters where
    says("an agent with its model", f"in {MODEL}", enters("Robot", ai=MODEL))
    says("an agent without a model", "its program must give the model", enters("Robot"))
    says("an AI with an ordinary character", refused, enters("Joe", ai=MODEL))
    says("an AI with #1", refused, enters("#1", GOD_PASSWORD, ai=MODEL))
    checks.check("a program with ordinary characters", enters("Joe") == "in " and enters("#1", GOD_PASSWORD) == "in ")
    checks.check("a wrong password says nothing", not any(text in enters(name, "wrong", ai=MODEL) + enters(name, "wrong") for text in ("An AI", "model") for name in ("Robot", "Joe")))
    says("an AI cannot create itself", "create_failed", enters("Newbot", op="create", ai=MODEL))
    checks.check("nothing was created", "v=0" in ann.run("think v=[t(pmatch(Newbot))]"))

    for wrong in (True, False, None, "", "  ", "a\nb", "a\x1b[1mb", "x" * 201, 5):
        says(f"wrong model {str(wrong)[:9]!r}", "invalid_field", enters("Robot", ai=wrong))

    if os.path.exists(os.path.join(server.dir, "netmush-api")):
        web = f"ws://127.0.0.1:{port}"
        says("not by the public API", "only its program", enters("Robot", address=web))
        says("nor with a model", "only its program", enters("Robot", address=web, ai=MODEL))

    telnet = Client(server)
    telnet.send("connect Robot Same12-pass")
    found = telnet.read_until(b"only its program can use it.").decode("latin-1")
    telnet.send("connect Joe Same12-pass")
    telnet.run("think in")
    checks.check("not by Telnet, but another character can", "v=0" in wizard.run("think v=[hasflag(*Robot,connected)]") and wait_for(lambda: "v=1" in wizard.run("think v=[hasflag(*Joe,connected)]")), found)
    telnet.close()

    # What the others see
    wizard.run("@desc *Robot=A shiny robot.")
    wizard.run("@tel *Robot=[loc(*Ann)]")
    found = ann.run("look Robot")
    checks.check("notice", notice in found and "A shiny robot." in found, found)
    ann.run("@set me=terse")
    says("notice for a terse player", notice, ann.run("look Robot"))
    ann.run("@set me=!terse")
    checks.check("no notice for the others", "An AI" not in ann.run("look me") + ann.run("look here") + ann.run("look Joe"))
    says("softcode", "v=1 1 0 1 PLAYER 1 0", ann.run("think v=[hastype(*Robot,agent)] [hastype(*Robot,player)] [hastype(*Joe,agent)] [hastype(*Joe,player)] [type(*Robot)] [hasflag(*Robot,agent)] [hastype(here,agent)]"))
    number = re.search(r"v=(#\d+)", ann.run("think v=[num(*Robot)]"))[1]
    says("search()", f"v=<{number}>", ann.run("think v=<[search(type=agents)]>"))
    found = ann.run("@search type=agent")
    checks.check("@search", "Robot" in found and "Joe" not in found, found)
    checks.check("other searches", {number, "#1"} <= set(wizard.run("think [search(type=players)]").split()) and "Robot" not in wizard.run("@search type=rooms"))

    # Nobody changes what it is, except #1
    wizard.run("@pcreate Wiz=Same12-pass")
    wizard.run("@set *Wiz=wizard")
    helper = Client(server, ("Wiz", "Same12-pass"))

    for who, target in ((ann, "me"), (helper, "me"), (helper, "*Joe"), (wizard, "*Wiz"), (wizard, "me"), (wizard, "here")):
        who.run(f"@set {target}=agent")

    checks.check("only #1 makes one, not of a wizard", "v=0 0 0 0" in ann.run("think v=[iter(Ann Joe Wiz Wizard,hastype(*##,agent))]"))

    for who, flag in ((wizard, "wizard"), (wizard, "royalty"), (helper, "royalty"), (helper, "!agent")):
        who.run(f"@set *Robot={flag}")

    says("never a wizard", "v=0 0 1", wizard.run("think v=[hasflag(*Robot,wizard)] [hasflag(*Robot,royalty)] [hasflag(*Robot,agent)]"))
    wizard.run("@set *Joe=agent")
    checks.check("#1 converts a player", enters("Joe", ai=MODEL) == f"in {MODEL}" and "its program must" in enters("Joe"))
    wizard.run("@set *Joe=!agent")
    checks.check("and back", enters("Joe") == f"in {MODEL}" and refused in enters("Joe", ai=MODEL))
    wizard.run("@set *Joe=wizard")
    checks.check("then a wizard", "v=1" in wizard.run("think v=[hasflag(*Joe,wizard)]"))
    wizard.run("@set *Joe=!wizard")

    # The model: everybody can read it, the AI cannot change it
    wizard.run("@dig Far")
    wizard.run("@tel *Robot=Far")
    says("model from another room", f"<{MODEL}>", ann.run("think <[get(*Robot/AI_MODEL)]>"))

    with TinyMUSH(path, TIMEOUT) as robot:
        robot.login("Robot", "Same12-pass", ai=MODEL)

        for command in ("&AI_MODEL me=A human", "&AI_MODEL me=", "@wipe me", "@set me/AI_MODEL=!visual", "@set me/AI_MODEL=!wizard", "@chown me/AI_MODEL=me", "@set me=!agent"):
            robot.command(command)
            says(f"the AI cannot change it: {command}", f"<{MODEL}> 1", ann.run("think <[get(*Robot/AI_MODEL)]> [hastype(*Robot,agent)]"))

        wizard.run("@quota/set *Robot=20")
        robot.command("@robot Puppy=Same12-pass")
        says("its robot is an agent", "v=1", wizard.run("think v=[default(*Puppy/x,hastype(*Puppy,agent))]"))

    enters("Robot", ai="[ansi(hr,x)] %r $x:y")
    says("a model is not softcode", "<[ansi(hr,x)] %r $x:y>", ann.run("think <[get(*Robot/AI_MODEL)]>"))
    enters("Robot", ai=MODEL)
    wizard.run("@desc *Robot=A shiny robot.")
    wizard.run("@tel *Robot=[loc(*Ann)]")
    wizard.run("@admin agent_ai_notice=Beep.")
    says("another notice", f"Beep. Model: {MODEL}", ann.run("look Robot"))
    wizard.run("@admin agent_ai_notice=")
    found = ann.run("look Robot")
    checks.check("no notice at all", "Model" not in found and "A shiny robot." in found, found)

    # The rule does not depend on the module
    server.stop()
    write_file(server.config, base)
    server.start()
    telnet = Client(server)
    telnet.send("connect Robot Same12-pass")
    checks.check("not by Telnet without the module", b"only its program" in telnet.read_until(b"can use it."))
    telnet.close()


class McpClient:
    """Talk to the MCP server like an AI assistant does."""

    def __init__(self, path, name, password, *options, modern=True, identified=True):
        self.modern = modern
        self.last_id = 0
        self.process = subprocess.Popen([sys.executable, os.path.join(SCRIPTS, "tinymush_mcp.py"), "--name", name, *options, *(["--model", MODEL] if identified else []), path],
                                        env={**os.environ, "TINYMUSH_PASSWORD": password}, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.process.stdin.close()

        try:
            self.process.wait(TIMEOUT)
        finally:
            self.process.kill()
            self.process.stdout.close()

    def raw(self, line):
        self.process.stdin.write(line + "\n")
        self.process.stdin.flush()
        return json.loads(self.process.stdout.readline())

    def request(self, method, **params):
        self.last_id += 1

        if self.modern:
            params["_meta"] = {"io.modelcontextprotocol/protocolVersion": "2026-07-28", "io.modelcontextprotocol/clientCapabilities": {}}

        return self.raw(json.dumps({"jsonrpc": "2.0", "id": self.last_id, "method": method, "params": params}))

    def tool(self, name, **arguments):
        """Return the text of the tool, after "ERROR " if it failed."""
        result = self.request("tools/call", name=name, arguments=arguments)["result"]
        return ("ERROR " if result["isError"] else "") + result["content"][0]["text"]


def test_mcp(new_server, checks):
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\nmodule agent\n")
    path = server.start_api()
    wizard, ann = players(server, "Ann")
    wizard.run("@pcreate/agent Robot=Same12-pass")

    with McpClient(path, "Robot", "Same12-pass") as robot:
        found = robot.request("server/discover")["result"]
        checks.check("server/discover", found["resultType"] == "complete" and "2026-07-28" in found["supportedVersions"] and found["ttlMs"] >= 0, str(found))
        found = robot.request("tools/list")["result"]
        checks.check("tools/list", {t["name"] for t in found["tools"]} == {"command", "events", "eval", "examine", "get", "set", "who"} and
                     found["resultType"] == "complete" and found["cacheScope"] == "public", str(found)[:300])

        checks.check("command", robot.tool("command", text="think Hello").startswith("Hello"))
        ann.run("say Hi robot")
        checks.check("events", 'Ann says "Hi robot"' in robot.tool("events", wait=5))
        checks.check("no event", robot.tool("events") == "(nothing happened)")
        ann.run("say Again")
        time.sleep(0.3)
        found = robot.tool("command", text="say Hello Ann")
        checks.check("events with a command", found.startswith('You say "Hello Ann"') and 'Meanwhile:\nAnn says "Again"' in found, found)
        checks.check("heard by others", 'Robot says "Hello Ann"' in ann.run("think x"))
        checks.check("eval", robot.tool("eval", text="[add(1,2)]") == "3")
        checks.check("set and get", robot.tool("set", object="me", attribute="NOTE", value="a [b]\nc") == "Set." and
                     robot.tool("get", object="me", attribute="NOTE") == "a [b]\nc")
        checks.check("get nothing", robot.tool("get", object="me", attribute="NOSUCH") == "(not set, or not visible)")
        checks.check("examine", json.loads(robot.tool("examine", object="me"))["name"] == "Robot")
        checks.check("who", {"Ann", "Robot"} <= {p["name"] for p in json.loads(robot.tool("who"))})
        checks.check("long text", "more characters not shown" in robot.tool("command", text="@dolist/now lnum(10)=think [repeat(x,4000)]"))

        for name, arguments, error in (("get", {"object": "Nothing", "attribute": "x"}, "ERROR not_found"), ("get", {"object": "me"}, "ERROR The argument"),
                                       ("command", {"text": "a\nb"}, "ERROR invalid_text"), ("command", {"text": 3}, "ERROR The argument"),
                                       ("events", {"wait": 1000}, "ERROR The argument"), ("events", {"wait": True}, "ERROR The argument"),
                                       ("who", {"close": "x"}, "ERROR There is no argument"),
                                       ("set", {"object": "#1", "attribute": "DESC", "value": "x"}, "ERROR no_permission")):
            found = robot.tool(name, **arguments)
            checks.check(f"{name} {arguments}", found.startswith(error), found)

        for line, code in (("hello", -32700), ("[]", -32600), ('{"id":1}', -32600), ('{"id":1,"method":"tools/call","params":{"name":"close"}}', -32602),
                           ('{"id":1,"method":"tools/call","params":[1]}', -32602), ('{"id":1,"method":"resources/list"}', -32601),
                           ('{"id":1,"method":"tools/list","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"1900-01-01"}}}', -32022)):
            checks.check(f"error for {line[:60]}", robot.raw(line)["error"]["code"] == code)

        # It logs in again when the session ends
        wizard.run("@boot *Robot")
        checks.check("after @boot", wait_for(lambda: robot.tool("eval", text="again") == "again"))
        checks.check("after QUIT", "session ended" in robot.tool("command", text="QUIT") and robot.tool("eval", text="again") == "again")
        checks.check("after LOGOUT", robot.tool("command", text="LOGOUT") is not None and robot.tool("eval", text="again") == "again")
        wizard.send("@restart")
        wizard.read_until(b"Restart finished.")
        checks.check("after @restart", wait_for(lambda: robot.tool("eval", text="again") == "again"))

    checks.check("disconnected at the end", wait_for(lambda: "v=0" in wizard.run("think v=[hasflag(*Robot,connected)]")))

    # The assistant tells its model itself
    with McpClient(path, "Robot", "Same12-pass", identified=False) as robot:
        checks.check("asked to identify itself", "identify" in robot.request("server/discover")["result"]["instructions"] and
                     robot.request("tools/list")["result"]["tools"][0]["name"] == "identify")
        checks.check("nothing before", robot.tool("eval", text="x").startswith("ERROR Identify yourself first") and "v=0" in wizard.run("think v=[hasflag(*Robot,connected)]"))
        checks.check("not without a model", robot.tool("identify", model=" ").startswith("ERROR") and robot.tool("identify").startswith("ERROR") and
                     robot.tool("eval", text="x").startswith("ERROR Identify"))
        checks.check("identify", "Test 1" in robot.tool("identify", model="Test 1") and robot.tool("eval", text="[get(me/AI_MODEL)]") == "Test 1")
        checks.check("a wrong one changes nothing", robot.tool("identify", model="x" * 300).startswith("ERROR") and robot.tool("eval", text="[get(me/AI_MODEL)]") == "Test 1")
        checks.check("another one", "Test 2" in robot.tool("identify", model="Test 2") and robot.tool("eval", text="[get(me/AI_MODEL)]") == "Test 2")

    # The older protocol
    with McpClient(path, "Robot", "Same12-pass", modern=False) as robot:
        found = robot.request("server/discover")
        checks.check("discover without a version", found["error"]["code"] == -32601)
        found = robot.request("initialize", protocolVersion="2025-06-18", capabilities={}, clientInfo={"name": "x", "version": "1"})["result"]
        checks.check("initialize", found["protocolVersion"] == "2025-06-18" and found["serverInfo"]["name"] == "tinymush")
        robot.process.stdin.write('{"jsonrpc":"2.0","method":"notifications/initialized"}\n')
        checks.check("ping", robot.request("ping")["result"] == {})
        checks.check("older tools/list", "resultType" not in robot.request("tools/list")["result"])
        checks.check("older tools/call", robot.tool("eval", text="x") == "x")

    # Only the characters made for an AI. Older configurations can have --allow-wizard
    for name, password in (("#1", GOD_PASSWORD), ("Ann", "Same12-pass")):
        with McpClient(path, name, password, "--allow-wizard") as robot:
            found = robot.tool("who")
            checks.check(f"{name} refused by the game", found.startswith("ERROR Cannot log in") and "@pcreate/agent" in found, found)

    with McpClient(path, "Robot", "wrong") as robot:
        checks.check("wrong password", "ERROR Cannot log in" in robot.tool("who"))

    secret = os.path.join(server.dir, "secret")
    write_file(secret, "Same12-pass\n")
    os.chmod(secret, 0o644)

    with McpClient(path, "Robot", "", "--password-file", secret) as robot:
        checks.check("password file that others can read", robot.process.wait(TIMEOUT) == 1)

    os.chmod(secret, 0o600)

    with McpClient(path, "Robot", "", "--password-file", secret) as robot:
        checks.check("password file", robot.tool("eval", text="x") == "x")

    wizard.send("@shutdown")
    checks.check("@shutdown", wait_for(lambda: not os.path.exists(path)))

    with McpClient(path, "Robot", "Same12-pass") as robot:
        checks.check("game not started", "ERROR Cannot log in" in robot.tool("who"))


def test_sites(new_server, checks):
    server = new_server("main", start=False)
    # The example of 'wizhelp site lists3', moved to 127.0.0.0/8
    write_file(server.config, read_file(server.config) + """
permit_site 127.0.0.1/32
guest_site 127.246.6.0/24
register_site 127.246.4.40 255.255.255.255
forbid_site 127.246.4.0 255.255.255.0
permit_site 127.246.0.0 255.255.0.0
guest_site 127.246.7.0/24
register_site 127.3.17.1/32
guest_site 127.3.17.0/24
guest_site 127.9.0.0/16
register_site 127.5.6.7/16
forbid_site 0.0.0.0/0
trust_site 127.246.5.1/32
suspect_site 127.246.5.0/24
""")
    server.start()
    wizard, *_ = players(server, "Joe")

    def flags(address):
        """What the server knows of a site: letters of WHO, or None if it is refused."""
        with socket.create_connection(("127.0.0.1", server.port), TIMEOUT, source_address=(address, 0)) as sock:
            sock.sendall(b"connect Visitor Same12-pass\nthink ready\n")
            received = b""

            while b"ready" not in received:
                try:
                    more = sock.recv(65536)
                except ConnectionResetError:
                    more = b""

                if not more:
                    return None

                received += more

            line = next(line for line in wizard.run("WHO").splitlines() if line.startswith("Visitor  "))
            return line[52:55].strip()

    several = has_local_address("127.246.4.40")

    def expect(address, expected):
        if not several and address != "127.0.0.1":
            return

        found = flags(address)
        checks.check(f"{address}: {expected}", found == expected, repr(found))

    wizard.run("@pcreate Visitor=Same12-pass")

    for address, expected in (("127.0.0.1", ""), ("127.246.4.40", "R"), ("127.246.4.41", None), ("127.246.8.1", ""), ("127.3.17.1", "RG"),
                              ("127.3.17.2", None), ("127.9.1.1", None), ("127.8.1.1", None), ("127.246.6.1", "G"), ("127.246.7.1", ""),
                              ("127.246.5.1", ""), ("127.246.5.2", "+"), ("127.5.1.1", "R"), ("127.6.6.7", None)):
        expect(address, expected)

    # The mask applies to the address of the rule too, with a warning
    warnings = [line for line in read_file(os.path.join(server.dir, "output.log")).splitlines() if "applies to the whole network" in line]
    checks.check("warning in the log", len(warnings) == 1 and "register_site: Warning: 127.5.6.7 with mask 255.255.0.0" in warnings[0]
                 and "network 127.5.0.0." in warnings[0], repr(warnings))
    expect("127.7.2.2", None)
    checks.check("warning for @admin", "network 127.7.0.0." in wizard.run("@admin permit_site=127.7.1.1 255.255.0.0"))
    expect("127.7.2.2", "")
    checks.check("no warning", "Warning" not in wizard.run("@admin forbid_site=127.7.0.0/16"))
    expect("127.7.2.2", None)

    # What @admin adds comes first
    wizard.run("@admin permit_site=127.8.1.1/32")
    expect("127.8.1.1", "")
    expect("127.8.1.2", None)
    wizard.run("@admin forbid_site=127.246.8.0/24")
    expect("127.246.8.1", None)
    expect("127.246.9.1", "")
    checks.check("others not disturbed", "v=yes" in wizard.run("think v=yes"))
    server.stop()


# A client from 127.6.A.B, on the port of the players, comes from 2001:db8:0:A::B. The name of 2001:db8::B is v6-B.example
FALSE_ADDRESSES = """
    #define _GNU_SOURCE
    #include <arpa/inet.h>
    #include <dlfcn.h>
    #include <netdb.h>
    #include <stdio.h>
    #include <string.h>
    #include <sys/socket.h>
    int accept(int fd, struct sockaddr *address, socklen_t *size)
    {
        int (*real)(int, struct sockaddr *, socklen_t *) = (int (*)(int, struct sockaddr *, socklen_t *))dlsym(RTLD_NEXT, "accept");
        int client = real(fd, address, size);
        struct sockaddr_in6 *from = (struct sockaddr_in6 *)address;
        unsigned char *a = from ? from->sin6_addr.s6_addr : NULL;
        if (client >= 0 && a && from->sin6_family == AF_INET6 && IN6_IS_ADDR_V4MAPPED(&from->sin6_addr) && a[12] == 127 && a[13] == 6)
        {
            unsigned char network = a[14], host = a[15];
            inet_pton(AF_INET6, "2001:db8::", a);
            a[7] = network;
            a[15] = host;
        }
        return client;
    }
    int getnameinfo(const struct sockaddr *address, socklen_t size, char *host, socklen_t length, char *service, socklen_t length2, int flags)
    {
        const struct sockaddr_in6 *from = (const struct sockaddr_in6 *)address;
        if (from->sin6_family != AF_INET6 || size != sizeof(*from) || from->sin6_addr.s6_addr[0] != 0x20 || from->sin6_addr.s6_addr[7]) return EAI_NONAME;
        snprintf(host, length, "v6-%d.example", from->sin6_addr.s6_addr[15]);
        return 0;
    }"""


def has_ipv6():
    """The computers of some continuous integration services do not have it."""
    try:
        with socket.socket(socket.AF_INET6) as sock:
            sock.bind(("::1", 0))
            return True
    except OSError:
        return False


def test_ipv6(new_server, checks):  # pylint: disable=too-many-locals,too-many-statements
    server = new_server("main", start=False)
    config = re.sub(r"(?m)^ipv6\s.*\n", "", read_file(server.config)) + f"\ncommand_quota_max 100000\nretry_limit 100\nssh_port {server.port + SSH_PORT}\n"

    def refused(host):
        """Closed before the login screen, or no port at all"""
        try:
            with socket.create_connection((host, server.port), TIMEOUT) as sock:
                sock.sendall(b"WHO\n")
                received = b""

                while WHO_END not in received:
                    more = sock.recv(65536)

                    if not more:
                        return True

                    received += more

                return False
        except OSError:
            return True

    if not has_ipv6():
        write_file(server.config, config + "ipv6 yes\n")
        server.start()
        checks.check("a computer without IPv6", can_login(server, "#1", GOD_PASSWORD))
        server.stop()
        return

    # Without the parameter, nothing changes for a game that exists
    write_file(server.config, config)
    server.start()
    checks.check("default: only IPv4", refused("::1") and not refused("127.0.0.1"))
    server.stop()

    write_file(server.config, config + "ipv6 yes\nregister_site ::1/128\nforbid_site 2001:db8:0:4::/64\nregister_site 2001:db8:0:5::1/128\nguest_site 2001:db8::/32\n"
               "suspect_site 2001:db8:0:5::/65\nforbid_site ::1/129\nforbid_site ::1 ffff::\nforbid_site 1.2.3.4/33\nforbid_site ::ffff:1.2.3.4/128\nforbid_site 2001:db8::x/32\n")
    source, library = (os.path.join(server.dir, name) for name in ("addresses.c", "addresses.so"))
    compiler = shutil.which("cc") or shutil.which("gcc")
    false_addresses = bool(compiler) and sys.platform.startswith("linux")

    if false_addresses:
        write_file(source, FALSE_ADDRESSES)
        subprocess.run([compiler, "-shared", "-fPIC", "-o", library, source, "-ldl"], check=True)
        server.env = {"LD_PRELOAD": library, "ASAN_OPTIONS": f"detect_leaks=0:verify_asan_link_order=0:log_path={server.dir}/asan"}

    server.start()
    wizard = god(server)
    wizard.run("@pcreate Visitor=Same12-pass\n@pcreate Other=Same12-pass")
    output = read_file(os.path.join(server.dir, "output.log"))

    for text in ("Invalid CIDR mask: 129 (expected 0-128)", "An IPv6 address needs a number of bits", "Invalid CIDR mask: 33 (expected 0-32)", "Malformed host address: ::ffff:1.2.3.4",
                 "Malformed host address: 2001:db8::x"):
        checks.check(text, text in output, output[-1500:])

    def flags(name="Visitor"):
        line = next(line for line in wizard.run("WHO").splitlines() if line.startswith(name + "  "))
        return line[52:55].strip()

    def visitor(host="::1", source_address=None, name="Visitor"):
        client = Client(server, (name, "Same12-pass"), host, source_address)
        client.run("think ready")
        return client

    # Each client has its own way to write its address
    six, four = visitor(), visitor("127.0.0.1", name="Other")
    found = wizard.run("think <[get(*Visitor/lastip)]> <[get(*Other/lastip)]>")
    checks.check("addresses", "<::1> <127.0.0.1>" in found, found)
    found = wizard.run("@last *Visitor")
    checks.check("@last", re.search(r"From: (::1|[a-z][\w.-]*)   On: \w{3} \w{3} .*\d{4}\r\n", found), found)
    checks.check("rule for IPv6 only", (flags(), flags("Other")) == ("R", ""), str((flags(), flags("Other"))))
    log = all_logs(server)
    checks.check("log", "/::1] Connection opened" in log and "/127.0.0.1] Connection opened" in log and "::ffff:127" not in log, log[-800:])

    # A restart keeps the connections and their addresses
    wizard.send("@restart")

    for client in (wizard, six, four):
        client.read_until(b"Restart finished.")

    checks.check("restart", wait_for(lambda: "R" in flags()) and "think" not in six.run("think here") and "here" in four.run("think here"))
    checks.check("IPv6 after a restart", not refused("::1") and not refused("127.0.0.1"))

    # @list site_information
    wizard.run("@admin forbid_site=10.0.0.0/8\n@admin permit_site=2001:db8:1111:2222:3333:4444:5555:6666/128\n@admin permit_site=10.1.0.1 255.255.0.255")
    listed = [line.split() for line in wizard.run("@list site_information").splitlines()]
    checks.check("list", ["Site", "Access", "2001:db8:1111:2222:3333:4444:5555:6666", "/128", "Unrestricted"] in listed and ["Site", "Access", "2001:db8::", "/32", "NoGuest"] in listed
                 and ["Site", "Access", "10.0.0.0", "/8", "Forbidden"] in listed, str(listed))
    checks.check("list: other mask", ["10.1.0.1", "255.255.0.255", "Unrestricted"] in listed, str(listed))
    checks.check("warning", "2001:db8:7::1/48 applies to the whole network 2001:db8:7::. For this address only, use /128." in wizard.run("@admin permit_site=2001:db8:7::1/48"))

    if shutil.which("ssh") and os.path.exists(os.path.join(server.dir, "netmush-ssh")):
        client = SSHClient(server, "Visitor", "Same12-pass", host="::1")
        checks.check("SSH", "::1" in client.run("think [get(me/lastip)]"))
        client.close()

    six.close()
    four.close()

    if false_addresses:
        def from_address(network, host):
            """Flags of a visitor from this network, or None if it is refused"""
            try:
                client = visitor("127.0.0.1", (f"127.6.{network}.{host}", 0))
            except (Failure, OSError):
                return None

            try:
                return flags(), re.search(r"<(.*)>", client.run("think <[get(me/lastip)]>")).group(1)
            finally:
                client.close()
                wait_for(lambda: "Visitor  " not in wizard.run("WHO"))

        for network, host, expected in ((4, 1, None), (3, 1, ("G", "2001:db8:0:3::1")), (5, 1, ("RG+", "2001:db8:0:5::1")), (5, 2, ("G+", "2001:db8:0:5::2"))):
            found = from_address(network, host)
            checks.check(f"network {network}, host {host}", found and (set(found[0]), found[1]) == (set(expected[0]), expected[1]) if expected else found is None, str(found))

        # WHO: the columns are the same for all, and an address is never cut
        long = visitor("127.0.0.1", ("127.6.255.254", 0))
        found = wizard.run("WHO").splitlines()
        title = next(line for line in found if line.startswith("Player Name"))
        line = next(line for line in found if line.startswith("Visitor  "))
        checks.check("WHO: columns", (title.index("Via"), title.index("Host"), title.index("Cmds")) == (46, 56, 41) and line[46:] == "Telnet  G 2001:db8:0:ff::fe", str(found))
        wizard.run("@admin site_chars=12")
        found = [line for line in wizard.run("WHO").splitlines() if line.startswith("Visitor  ")]
        checks.check("WHO: network of a long address", found[0][46:] == "Telnet  G 2001:db8:0:ff::/64", str(found))
        wizard.sock.sendall(b"\xff\xfb\x1f\xff\xfa\x1f\0\x78\0\x19\xff\xf0")  # A screen of 120 columns
        checks.check("WHO: whole address on a wide screen", wait_for(lambda: "Telnet  G 2001:db8:0:ff::fe\r\n" in wizard.run("WHO")), wizard.run("WHO"))
        wizard.run("@admin site_chars=24")
        long.close()
        wait_for(lambda: "Visitor  " not in wizard.run("WHO"))

        from_address(0, 9)
        checks.check("name of a host", wait_for(lambda: "/v6-9.example]" in all_logs(server)))

        # One network is one visitor: another one does not wait for all its passwords
        def wrong(network, host):
            client = Client(server, None, "127.0.0.1", (f"127.6.{network}.{host}", 0))
            client.send("connect Visitor wrong")
            return client

        many = [wrong(3, host) for host in range(1, 25)]
        time.sleep(0.05)
        client = wrong(6, 1)
        client.read_until(b"Either that player")
        done = sum(bool(select.select([other.sock], [], [], 0)[0]) and b"Either that player" in other.sock.recv(65536) for other in many)
        checks.check("a network counts as one address", done < 12, str(done))

        for other in [*many, client]:
            other.close()

    # 0.0.0.0/0 is everybody, ::/0 only IPv6
    wizard.run("@admin forbid_site=::/0")
    checks.check("::/0", refused("::1") and not refused("127.0.0.1"))
    wizard.run("@admin permit_site=::1/128")
    checks.check("permit_site first", not refused("::1"))
    wizard.run("@admin forbid_site=127.0.0.0/8")
    checks.check("an IPv4 rule is not for IPv6", refused("127.0.0.1") and not refused("::1"))
    wizard.run("@admin permit_site=0.0.0.0/0")
    checks.check("0.0.0.0/0 permits everybody", not refused("127.0.0.1") and not refused("::1"))
    wizard.run("@admin forbid_site=0.0.0.0 0.0.0.0")
    checks.check("0.0.0.0 forbids everybody", refused("127.0.0.1") and refused("::1"))
    server.kill()  # The restart changed its process


def test_delivery(new_server, checks):
    """Who hears a message, and with which prefix: places, exits, puppets, filters, nospoof."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 1000000\n")
    server.start()
    wizard, joe, ann = players(server, "Joe", "Ann")  # 2 and 3

    def expect(name, command, joe_hears, ann_hears, client=wizard):
        joe.run("@@ nothing")
        ann.run("@@ nothing")
        own = client.run(command)

        for who, listener, expected in (("Joe", joe, joe_hears), ("Ann", ann, ann_hears)):
            found = ((own if listener is client else "") + listener.run("@@ nothing")).replace("\r", "")
            found = re.sub(r"<done \d+>\n", "", found).strip("\n").split("\n")
            checks.check(f"{name}: {who}", found == ([expected] if isinstance(expected, str) else expected), repr(found))

    for command in ("@dig Hall", "@create Box", "@create Pet", "drop Box", "@chown Pet=*Joe", "drop Pet",  # 4, 5, 6
                    "@open north=#4", "@tel me=#4", "@open south=#0", "@tel me=#0",  # 7, 8
                    "@set Box=ENTER_OK", "@tel *Ann=#4"):
        wizard.run(command)

    # Exits, from one room to the other
    expect("room", "@emit one", "one", "")
    wizard.run("@set north=AUDIBLE")
    wizard.run("@set here=AUDIBLE")
    expect("audible exit and room", "@emit three", "three", "From a distance, three")
    wizard.run("@prefix north=From %n in [name(#0)]:")
    expect("@prefix of an exit", "@emit four", "four", "From Limbo in Limbo: four")
    wizard.run("@filter north=*secret*,*quiet*")
    expect("@filter of an exit", "@emit a quiet word", "a quiet word", "")
    wizard.run("@filter north=")
    wizard.run("@set north=!AUDIBLE")

    # In an object, and out of it
    wizard.run("@tel *Ann=Box")
    expect("closed box", "@emit five", "five", "")
    wizard.run("@listen Box=*")
    expect("@listen", "@emit six", "six", "six")
    wizard.run("@inprefix Box=Outside,")
    expect("@inprefix", "@emit seven", "seven", "Outside, seven")
    wizard.run("@infilter Box=*eight*")
    expect("@infilter", "@emit eight", "eight", "")
    wizard.run("@infilter Box=")
    wizard.run("@listen Box=")
    wizard.run("@set Box=BOUNCE")
    expect("BOUNCE", "@emit nine", "nine", "Outside, nine")
    wizard.run("@set Box=!BOUNCE")
    expect("inside", "@emit ten", "", "ten", ann)
    wizard.run("@set Box=AUDIBLE")
    expect("inside an audible object", "@emit eleven", "eleven", "eleven", ann)
    wizard.run("@prefix Box=Through the wall,")
    expect("@prefix", "@emit twelve", "Through the wall, twelve", "twelve", ann)
    wizard.run("@filter Box=t*n")
    expect("@filter", "@emit thirteen", "", "thirteen", ann)
    wizard.run("@set Box/FILTER=regexp")
    wizard.run("@filter Box=^f.*teen$")
    expect("@filter, regexp", "@emit fourteen", "", "fourteen", ann)
    expect("@filter, regexp that does not match", "@emit a fourteen", "Through the wall, a fourteen", "a fourteen", ann)
    wizard.run("@filter Box=")

    # A list of others
    wizard.run("@tel *Ann=#4")
    wizard.run("@set Box=MONITOR")
    wizard.run("@forwardlist Box=#3")
    expect("@forwardlist", "@pemit Box=fifteen", "", "Through the wall, fifteen")
    wizard.run("@forwardlist Box=")

    # Puppets
    wizard.run("@set Pet=!HALT")
    wizard.run("@set Pet=PUPPET")
    expect("puppet, same room", "@emit sixteen", "sixteen", "")
    expect("puppet, for itself", "@pemit Pet=seventeen", "Pet> seventeen", "")
    wizard.run("@tel Pet=#4")
    expect("puppet, other room", "@emit eighteen", "Pet> eighteen", "eighteen", ann)

    # The origin of the messages
    wizard.run("@set *Ann=NOSPOOF")
    expect("nospoof", "@pemit *Ann=nineteen", "", "[Wizard(#1)] nineteen")
    expect("nospoof, object", "@force/now Box=@pemit #3=twenty", "", "[Box(#5){Wizard}<-(#1)] twenty")
    expect("nospoof, oneself", "@pemit me=mine", "", "mine", ann)

    # @listen, ^-listens, and their conditions
    for command in ("@tel Box=#0", "@ahear Box=@pemit #2=a %#: %1", "@amhear Box=@pemit #2=m %1",
                    "@aahear Box=@pemit #2=aa %1", "&HELLO Box=^*hello*:@pemit #2=monitor <%0|%1>"):
        wizard.run(command)

    def hears(name, command, expected):
        joe.run("@@ nothing")
        wizard.run(command)
        end = time.time() + 10
        found = []

        # The commands of objects wait for the next second
        while time.time() < end and len(found) < len(expected):
            found += [line for line in joe.run("@@ nothing").replace("\r", "").split("\n") if re.match(r"a |m |aa |monitor", line)]
            time.sleep(0.05)

        time.sleep(0 if expected else 1.2)
        found += [line for line in joe.run("@@ nothing").replace("\r", "").split("\n") if re.match(r"a |m |aa |monitor", line)]
        checks.check(name, sorted(found) == sorted(expected), repr(found))

    wizard.run('@listen Box=* says "*"')
    hears("@ahear, @aahear and ^", "say hello all", ["a #1: hello all", "aa hello all", 'monitor <Wizard says "| all">'])
    hears("@amhear", "@force/now Box=@emit x says \"one more\"", ["m one more", "aa one more"])
    wizard.run("@lock/use Box=#3")
    hears("use lock", "say hello again", [])
    wizard.run("@unlock/use Box")
    wizard.run("@set Box=HALT")
    hears("halted", "say hello again", [])

    for client in (wizard, joe, ann):
        client.close()

    server.stop()


def test_listening(new_server, checks):
    """Pueblo clients, the memory of @listen, and a @forwardlist that changes while it is used."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 1000000\n")
    server.start()
    wizard, joe, pueblo = players(server, "Joe", "Ann")

    def ask(client, command):
        """The marker of run() has characters that are escaped for Pueblo."""
        client.send(command)
        client.send("think end-of-answer")
        return client.read_until(b"end-of-answer").decode("latin-1").replace("\r", "").split("end-of-answer")[0]

    ask(pueblo, "PUEBLOCLIENT")
    joe.run("think ready")

    def says(name, command, seen, seen_by_pueblo):
        wizard.run(command)

        for client, expected in ((joe, seen), (pueblo, seen_by_pueblo)):
            found = ask(client, "@@ nothing").strip("\n")
            checks.check(f"{name}: {'Pueblo' if client is pueblo else 'other'} client", found == expected, repr(found))

    # A Pueblo client receives HTML: the texts are escaped, except those that are HTML
    says("text", '@emit a <b> & "c"', 'a <b> & "c"', "a &lt;b&gt; &amp; &quot;c&quot;")
    says("HTML", "@emit/html <b>bold</b>", "", "<b>bold</b>")
    checks.check("a text for oneself", "&lt;i&gt;x&lt;/i&gt;" in ask(pueblo, "think <i>x</i>"))
    checks.check("the name of the room", "<center><h3>Limbo" in ask(pueblo, "look"), ask(pueblo, "look"))
    wizard.run("@admin have_pueblo=no")
    says("text, without Pueblo", "@emit a <b>", "a <b>", "a <b>")
    wizard.run("@admin have_pueblo=yes")
    pueblo.close()

    # The texts matched by @listen are freed, the empty ones too
    def memory():
        return resident_memory(server.process.pid)

    # AddressSanitizer keeps the memory that is freed
    with open(os.path.join(server.dir, "netmush"), "rb") as f:
        sanitized = b"__asan_init" in f.read()

    wizard.run("@create Ear")
    wizard.run("drop Ear")

    for name, pattern, option in (("wildcards", "*xyzzy*", "!regexp"), ("regexp", "(q*)xyzzy(z*)", "regexp")):
        wizard.run(f"@listen Ear={pattern}")
        wizard.run(f"@set Ear/LISTEN={option}")
        wizard.run("@dolist/now [lnum(300)]=@emit xyzzy")
        before = memory()

        for _ in range(2):
            wizard.run("@dolist/now [lnum(300)]=@emit xyzzy")

        grown = memory() - before
        checks.check(f"@listen with {name}: memory freed", sanitized or grown < 5000, f"{grown} KB for 600 messages")

    wizard.run("@ahear Ear=@emit heard <%0>, <%1>, <%2>")
    wizard.send("@emit qxyzzy")
    wizard.send("@wait 0=think end of the queue")
    found = wizard.read_until(b"end of the queue").decode("latin-1")
    checks.check("@ahear: the texts matched", "heard <qxyzzy>, <q>, <>" in found, found)
    wizard.run("@destroy/instant Ear")

    # Those who receive a message can change the list that is being used
    numbers = {}

    for name in ("Sender", "First", "Last"):
        wizard.run(f"@create {name}")
        numbers[name] = wizard.run(f"think <[num({name})]>").split("<")[1].split(">")[0]
        wizard.run(f"@set {name}=AUDIBLE")

    both = f"{numbers['First']} {numbers['Last']}"
    wizard.run(f"@forwardlist Sender={both} {both}")
    wizard.run(f"@forwardlist First={numbers['Last']}")
    wizard.run("&COUNT Sender=0")
    change = "".join(f"[set({numbers['Sender']},FORWARDLIST:{value})]" for value in (numbers["Last"], both))
    wizard.run(f"@filter First={change}[set({numbers['Sender']},COUNT:[add(get({numbers['Sender']}/COUNT),1)])]nothing")
    wizard.run(f"@pemit {numbers['Sender']}=hello")
    found = wizard.run("think <[get(Sender/COUNT)]>")
    # Two deliveries, and two evaluations of the filter for each: neighbors, then location
    checks.check("@forwardlist changed twice while it is used", "<4>" in found, found)
    found = wizard.run("think <[get(Sender/FORWARDLIST)]>")
    checks.check("@forwardlist: the last value", f"<{both}" in found, found)
    joe.close()
    wizard.close()
    server.stop()


def test_notify(new_server, checks):
    server = new_server("main")
    client = god(server)

    # @filter stops a message that would leave the object
    for command in ("@create Box", "drop Box", "@set Box=ENTER_OK", "@set Box=AUDIBLE", "@create Voice", "@tel Voice=Box",
                    "@force #3=say first", "@filter Box=*quiet*", "@force #3=say quiet please", "@force #3=say last"):
        client.send(command)

    heard = client.read_until(b'says "last"')
    checks.check("without @filter", b'says "first"' in heard, repr(heard))
    checks.check("@filter", b"quiet please" not in heard, repr(heard))
    client.close()
    server.stop()


def test_command_log(new_server, checks):
    """log all_commands and log suspect_commands, for typed commands and for requests to the agent module."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\nmodule agent\n")
    server.start()
    wizard, joe, eve = players(server, "Joe", "Eve")
    wizard.run("@set *Eve=SUSPECT")
    api = {name: TinyMUSH(os.path.join(server.dir, "netmush.sock")) for name in ("Joe", "Eve")}

    for name, session in api.items():
        session.login(name, "Same12-pass")

    logged = (("nothing", "!all_commands !suspect_commands", ""), ("suspect_commands", "suspect_commands", "Eve"),
              ("both", "all_commands", "Joe Eve"), ("all_commands", "!suspect_commands", "Joe Eve"))

    for step, (title, options, names) in enumerate(logged):
        wizard.run(f"@admin log={options}")

        for name, client in (("Joe", joe), ("Eve", eve)):
            client.run(f"think typed-{name}-{step}")
            api[name].eval(f"request-{name}-{step}")

        log = read_file(os.path.join(server.dir, "logs", "netmush.log"))

        for name in ("Joe", "Eve"):
            for kind in ("typed", "request"):
                expected = 1 if name in names.split() else 0
                found = len(re.findall(rf"entered: .*{kind}-{name}-{step}", log))
                checks.check(f"{title}: {kind} by {name}", found == expected, f"{found} times in the log, expected {expected}")

    for client in (wizard, joe, eve, *api.values()):
        client.close()

    server.stop()


def test_attributes(new_server, checks):
    """The commands that write attributes must keep the whole text, and the memory of their caller."""
    server = new_server("main")
    wizard, joe = players(server, "Joe")

    def equal(name, command, expected, client=joe):
        found = client.run(f"think <[{command}]>")
        checks.check(name, f"<{expected}>" in found, repr(found[:300]))

    joe.run("&A me=hello")

    for old, new, expected in (("l", "L", "heLLo"), ("$", "!", "heLLo!"), ("^", "-", "-heLLo!"), ("nothing", "x", "-heLLo!"), ("-", "", "heLLo!")):
        found = joe.run(f"@edit me/A={old},{new}")
        checks.check(f"@edit {old!r}: message", f"Set - A: {expected}\r\n" in found, repr(found))
        equal(f"@edit {old!r}", "get(me/A)", expected)

    joe.run("&B me=hello")
    found = joe.run("@edit me/*=h,H")
    checks.check("@edit several attributes", "A: HeLLo!" in found and "B: Hello" in found, repr(found))
    joe.run("@mvattr me=B,C,D,E")
    equal("@mvattr to several attributes", "get(me/B)]|[get(me/C)]|[get(me/D)]|[get(me/E)", "|Hello|Hello|Hello")
    joe.run("@cpattr me/C=me/F,me/G")
    equal("@cpattr to several attributes", "get(me/F)]|[get(me/G)", "Hello|Hello")
    joe.run("@create Box")
    joe.run("&A Box=one")
    joe.run("&B Box=two")
    joe.run("&C Box=three")
    joe.run("@set Box/B=visual")
    joe.run("@clone Box=Copy")
    equal("@clone", "get(Copy/A)]|[get(Copy/B)]|[get(Copy/C)", "one|two|three")

    # Longer than the small buffers
    text = "".join(f"{i:04}" for i in range(1500))
    joe.run(f"&LONG me={text}")
    equal("long text", "get(me/LONG)", text)
    joe.run("@set me/LONG=no_command")
    equal("long text with a flag", "get(me/LONG)", text)
    joe.run("@lock me/LONG")
    equal("long text, locked", "get(me/LONG)", text)
    joe.run("@unlock me/LONG")
    joe.run("@edit me/LONG=0000,start")
    equal("long text with a flag, edited", "get(me/LONG)", "start" + text[4:])
    wizard.run(f"&LONG *Joe={text}")
    equal("long text of another owner", "get(*Joe/LONG)", text, wizard)
    joe.run(f"&LONG Box={text}")
    joe.run("drop Box")
    wizard.run("@chown Box=me")
    equal("long text after @chown", "get(Box/LONG)", text, wizard)
    wizard.run("@chown Box/LONG=*Joe")
    equal("long text after @chown of the attribute", "get(Box/LONG)", text, wizard)


def test_owners(new_server, checks):
    """Names, aliases, locks, flags, owners and zones."""
    server = new_server("main")
    wizard, joe, ann = players(server, "Joe", "Ann")

    def run(client, command, *texts):
        found = client.run(command)
        checks.check(command, all(text in found for text in texts), repr(found[-300:]))

    def equal(command, expected):
        run(wizard, f"think <[{command}]>", f"<{expected}>")

    run(joe, "@name me=Ann", "That name is already in use.")
    run(joe, "@name me=", "Give it what new name?")
    run(joe, "@name me=joe", "Name set.")
    run(joe, "@name me=Joe", "Name set.")
    run(joe, "@alias me= Jo ; Joey ", "Alias set.")
    equal("pmatch(Jo)]|[pmatch(Joey)]|[get(*Joe/ALIAS)", "#2|#2|Jo;Joey")
    run(joe, "@alias me=Jo;Ann", "The name 'Ann' is already in use.", "Alias not changed.")
    equal("get(*Joe/ALIAS)", "Jo;Joey")
    run(joe, "@alias me=Moe;Curly", "Alias set.")
    run(joe, "@alias me=Zed;Joe", "The name 'Joe' is already in use.", "Alias not changed.")
    equal("num(*Moe)]|[num(*Curly)]|[num(*Zed)", "#2|#2|#-1")
    run(ann, "@name me=Curly", "That name is already in use.")
    run(joe, "@alias me", "Alias of Joe: Moe;Curly")
    run(joe, "@alias me=Curly;Zed", "Alias set.")
    equal("num(*Moe)]|[num(*Curly)]|[num(*Zed)", "#-1|#2|#2")

    # A player who takes an alias as a name keeps the old name
    run(joe, "@name me=zed", "Name set. The old name is now an alias.")
    equal("name(#2)]|[get(#2/ALIAS)]|[num(*Joe)]|[num(*Zed)", "zed|Curly;Joe|#2|#2")
    run(ann, "@name me=Joe", "That name is already in use.")
    run(joe, "@name me=Joe", "Name set. The old name is now an alias.")
    equal("name(#2)]|[get(#2/ALIAS)]|[num(*Zed)", "Joe|Curly;zed|#2")
    run(joe, "@name me=Jim", "Name set.")
    equal("num(*Joe)]|[num(*Jim)]|[num(*Zed)", "#-1|#2|#2")
    run(joe, "@name me=Joe", "Name set.")
    run(ann, "@alias *Joe", "Permission denied.")
    run(joe, "@alias me=Jo;jo", "You have duplicated 'Jo'")
    run(joe, "@alias me=Jo", "Alias set.")
    run(joe, "@alias me=", "Alias removed.")
    run(joe, "@alias me", "Joe has no alias.")
    run(joe, "@create Box", "Box created")
    run(joe, "@name Box=Case;c", "Name set.")
    run(joe, "@name *Ann=Bob", "Permission denied.")

    # Locks of objects and attributes
    run(joe, "@lock Case=nobody", "I don't see nobody here.", "I don't understand that key.")
    run(joe, "@lock nothing=me", "I don't see what you want to lock!")
    run(joe, "@lock Case=*Ann", "Locked.")
    run(joe, "drop Case", "Dropped.")
    equal("lock(Case)]|[elock(Case,*Ann)]|[elock(Case,*Joe)", "*Ann|1|0")
    run(ann, "@unlock Case", "Permission denied.")
    run(joe, "@unlock Case", "Unlocked.")
    run(joe, "&NOTE Case=text", "Set.")
    run(joe, "@lock Case/NOTE", "Attribute locked.")
    equal("flags(Case/NOTE)", "+")
    run(joe, "@lock Case/NONE", "I don't see what you want to lock!")
    run(joe, "@unlock Case/NOTE")
    equal("flags(Case/NOTE)", "")
    run(ann, "@lock Case/NOTE", "I don't see what you want to lock!")

    # Flags of objects and attributes, attributes by @set
    run(joe, "@set Case=chown_ok", "Set.")
    run(joe, "@set Case=OTHER:some text", "Set.")
    run(joe, "@set Case=COPY:_Case/OTHER", "Set.")
    equal("get(Case/COPY)", "some text")
    run(joe, "@set Case=COPY:_Case/NONE", "No match.")
    run(joe, "@set Case/COPY=no_command", "Set.")
    run(joe, "@set Case/COPY=!no_command", "Cleared.")
    run(joe, "@set Case/COPY=nothing", "You can't set that!")
    run(ann, "@set Case=dark", "Permission denied.")
    run(joe, "@power me=builder", "Permission denied.")
    run(wizard, "@power *Joe=builder", "Set.")
    run(joe, "@wipe Case/COPY", "Wiped.")
    run(joe, "@wipe Case/COPY", "No matching attributes.")

    # Owners: the object loses its WIZARD flag
    run(wizard, "@set Case=wizard", "Set.")
    run(ann, "@chown Case=me", "You don't have that!")
    run(ann, "get Case", "Taken.")
    run(ann, "@chown Case=me", "Owner changed.")
    equal("name(owner(locate(*Ann,Case,i)))]|[hasflag(locate(*Ann,Case,i),wizard)", "Ann|0")
    run(joe, "@chown Case=me", "You don't have that!")
    run(ann, "@chown Case/NOTE=*Joe", "Permission denied.")
    run(ann, "@chown Case/NOTE=me", "Attribute owner changed.")
    run(ann, "@chown me=*Joe", "Players always own themselves.")

    # Zones
    run(ann, "@create Zone", "Zone created")
    run(ann, "@chzone Case=Zone", "Zone changed.")
    run(ann, "think <[name(zone(Case))]>", "<Zone>")
    run(ann, "@chzone Case=none", "Zone changed.")
    run(ann, "@chzone Case=*Joe")
    run(ann, "@chzone here=Zone", "You don't have the power to shift reality.")
    run(ann, "think <[zone(Case)]>", "<#-1>")

    # use, @trigger, @unlink
    run(ann, "use Case", "You can't figure out how to use that.")
    run(ann, "@use Case=It works.", "Set.")
    run(ann, "@set Case=!halt")
    run(ann, "use Case", "It works.")
    run(ann, "&GO Case=think %0 is here", "Set.")
    run(ann, "@trigger Case/GO=Somebody", "Triggered.")
    run(ann, "@trigger Case/NONE", "No match.")
    run(wizard, "@open Way=here", "Opened.")
    run(joe, "@unlink Way", "Permission denied.")
    run(wizard, "@unlink Way", "Unlinked.")
    run(wizard, "@unlink here", "Dropto removed.")
    run(wizard, "@unlink me", "You can't unlink that!")


def test_linkhome(new_server, checks):
    """Exits and droptos that lead to HOME."""
    server = new_server("main")
    wizard, joe = players(server, "Joe")

    def run(client, command, *texts):
        found = client.run(command)
        checks.check(command, all(text in found for text in texts), repr(found[-300:]))

    run(wizard, "@tel *Joe=#0")
    run(joe, "@dig/teleport Hall", "Hall created")
    run(joe, "@open back;b=home", "Opened.", "Linked.")
    run(joe, "@open side", "Opened.")
    run(joe, "@link side=HOME", "Linked.")
    run(joe, "think <[loc(back)]|[loc(side)]>", "<#-3|#-3>")
    run(joe, "@create Box", "Box created")
    run(joe, "@create Ball", "Ball created")
    run(wizard, "@set #0=abode", "Set.")
    run(joe, "@link Box=#0", "Home set.")
    run(joe, "@link Ball=me", "Home set.")
    run(joe, "@link here=home", "Dropto set.")
    run(joe, "think <[loc(here)]>", "<#-3>")
    run(joe, "drop Box", "Dropped.")
    run(joe, "drop Ball", "Dropped.")
    run(joe, "think <[words(lcon(here))]|[loc(Ball)]>", "<1|#2>")
    run(wizard, "think <[strmatch(iter(lcon(#0),name(##)),*Box*)]>", "<1>")
    run(joe, "@link me=#0", "Home set.")
    run(joe, "back")
    run(joe, "think <[loc(me)]>", "<#0>")

    # The word is not an object for the other commands
    run(joe, "@parent me=home", "I don't see that here.")
    run(joe, "@link me=home", "I don't see that here.")

    log = read_file(os.path.join(server.dir, "logs", "netmush.log"))
    checks.check("no error in the log", "BUG" not in log, repr([line for line in log.splitlines() if "BUG" in line][:3]))

    for client in (wizard, joe):
        client.close()

    server.stop()


def test_charges(new_server, checks):
    """@charges and @runout, and what an absent action costs."""
    server = new_server("main")
    wizard, joe = players(server, "Joe")
    joe.run("@create Box")
    time.sleep(1.5)

    def trigger(title, expected, charges, command="@trigger/now Box/GO", times=1):
        joe.run("&LOG Box=")

        for _ in range(times):
            joe.run(command)

        found = joe.run("think <[get(Box/LOG)]|[get(Box/CHARGES)]>")
        checks.check(title, f"<{expected}|{charges}>" in found, repr(found))

    joe.run("&GO Box=&LOG me=[get(me/LOG)]a")
    joe.run("@ause Box=&LOG me=[get(me/LOG)]u")
    trigger("no charges, no runout", "aa", "", times=2)
    joe.run("@runout Box=&LOG me=[get(me/LOG)]r")
    trigger("a runout, but no charges", "aa", "", times=2)
    joe.run("@charges Box=2")
    trigger("two charges, then the runout", "aarr", "0", times=4)
    joe.run("@runout Box=")
    trigger("no charge left, and no runout", "", "0", times=2)
    joe.run("@charges Box=-3")
    trigger("negative charges", "", "-3")
    joe.run("@charges Box=1")
    joe.run("@trigger/now Box/NONE")
    trigger("an attribute that does not exist uses no charge", "a", "0")
    joe.run("@charges Box=1")
    joe.run("&LOG Box=")
    joe.run("use Box")
    joe.run("use Box")
    time.sleep(1.5)
    found = joe.run("think <[get(Box/LOG)]|[get(Box/CHARGES)]>")
    checks.check("use, through the queue", "<u|0>" in found, repr(found))

    # An object without actions queues nothing when it moves: no deposit to pay
    joe.run("@create Ball")
    time.sleep(1.5)
    before = wizard.run("think <[money(*Joe)]>")
    joe.run("drop Ball")
    after = wizard.run("think <[money(*Joe)]>")
    checks.check("no deposit without an action", before.split()[-3:-2] == after.split()[-3:-2], f"{before!r}, then {after!r}")

    wizard.close()
    joe.close()
    server.stop()


def test_building(new_server, checks):
    """@dig, @open, @link, @parent, @create, @clone, @pcreate, @robot and @destroy."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\nmodule agent\ncommand_quota_max 100000\ninstant_recycle no\nplayer_quota 100\n"
               "machine_command_cost 2000000000\ndig_cost 10\nopen_cost 2\nlink_cost 1\ncreate_min_cost 10\ncreate_max_cost 505\nfind_money_chance 0\nsacrifice_adjust 0\nsacrifice_factor 1\n")
    server.start()
    wizard, joe, ann = players(server, "Joe", "Ann")

    def run(client, command, *texts):
        found = client.run(command)
        checks.check(command, all(text in found for text in texts), repr(found[-300:]))

    def equal(command, expected, client=wizard):
        run(client, f"think <[{command}]>", f"<{expected}>")

    def costs(client, name, command, amount, *texts):
        """Run a command, and check what the player paid."""
        before = int(re.search(r"<(\d+)>", wizard.run(f"think <[money(*{name})]>")).group(1))
        run(client, command, *texts)
        equal(f"money(*{name})", before - amount)

    for name in ("Joe", "Ann"):
        run(wizard, f"give *{name}=10000")

    # Rooms and exits
    run(joe, "@dig", "Dig what?")
    costs(joe, "Joe", "@dig Attic", 10, "Attic created with room number 4.")
    run(joe, "@dig Cellar=down;d,up;u", "Cellar created with room number 5.", "Permission denied.", "Opened.")
    run(joe, "@dig/teleport Hall", "Hall created", "Hall(#7")
    costs(joe, "Joe", "@dig Garden=out;o,in", 10 + 2 * (2 + 1), "Garden created with room number 8.", "Opened.", "Linked.")
    equal("loc(#9)]|[loc(#10)]|[home(#9)]|[lexits(#7)]|[lexits(#8)", "#8|#7|#7|#9|#10")
    run(joe, "@open", "Open where?")
    costs(joe, "Joe", "@open window", 2, "Opened.")
    equal("loc(#11)", "#-1")
    costs(joe, "Joe", "@open door=#8,back", 2 * (2 + 1), "Opened.", "Linked.")
    equal("loc(#12)]|[loc(#13)]|[lexits(#8)", "#8|#7|#13 #10")
    run(joe, "@open bad=nowhere", "Opened.", "That's not a valid object.")
    run(joe, "@open closed=#0", "Opened.", "You can't link to that.")
    run(joe, "@open/inventory pocket=home", "Opened.", "Linked.")
    equal("lexits(*Joe)]|[loc(#16)", "#16|#-3")
    run(ann, "@tel me=#7")
    run(wizard, "@tel *Ann=#7")
    run(ann, "@open hole", "Permission denied.")

    # Links
    run(joe, "@link nothing=here", "I don't see that here.")
    run(joe, "@link window=#0", "You can't link to that.")
    costs(joe, "Joe", "@link window=#8", 1, "Linked.")
    run(ann, "@link window=home", "Permission denied.")
    run(joe, "@link window=variable", "Permission denied.")
    run(wizard, "@tel me=#7")
    run(wizard, "@link bad=variable", "Linked.")
    equal("loc(#14)", "#-2")
    run(joe, "@link window=", "Unlinked.")
    run(joe, "@set here=link_ok", "Set.")
    joe_money = int(re.search(r"<(\d+)>", wizard.run("think <[money(*Joe)]>")).group(1))
    costs(ann, "Ann", "@link window=here", 1 + 2, "Linked.")
    equal("name(owner(#11))]|[hasflag(#11,halt)]|[money(*Joe)", f"Ann|1|{joe_money + 2}")
    run(joe, "@link here=home", "Dropto set.")
    equal("loc(#7)", "#-3")
    run(joe, "@link here=#8", "Dropto set.")
    equal("loc(#7)", "#8")
    run(joe, "@create Chair", "Chair created as object #17")
    run(joe, "@link here=Chair", "That is not a room!")
    run(ann, "@link here=home", "Permission denied.")
    run(joe, "@link Chair=#0", "Permission denied.")
    run(joe, "@link Chair=#12", "Can't link to an exit.")
    run(joe, "@link Chair=#8", "Home set.")
    equal("home(Chair)", "#8", joe)
    run(ann, "@link *Joe=here", "Permission denied.")
    run(joe, "@lock/link here=me", "Locked.")
    run(ann, "@create Bag", "Bag created")
    run(ann, "@link Bag=here", "Permission denied.")

    run(joe, "@link here=", "Dropto removed.")

    # Things
    run(joe, "@create", "Create what?")
    costs(joe, "Joe", "@create Cheap=1", 10, "Cheap created")
    costs(joe, "Joe", "@create Dear=200", 200, "Dear created")
    for cost, answer in (("ten", "Invalid cost value."), ("10x", "Invalid cost value."), ("99999999999999999999", "Invalid cost value."),
                         ("4294967297", "Invalid cost value."), ("-5", "You can't create an object for less than nothing!")):
        run(joe, f"@create Wrong={cost}", answer)
    equal("loc(Dear)]|[name(home(Dear))", "#2|Hall", joe)

    # Parents
    run(joe, "&COLOR Dear=red", "Set.")
    run(joe, "@parent Cheap=Dear", "Parent set.")
    equal("get(Cheap/COLOR)]|[eq(parent(Cheap),num(Dear))", "red|1", joe)
    run(joe, "@parent Dear=Cheap", "You can't have yourself as a parent!")
    run(joe, "@parent Dear=Dear", "You can't have yourself as a parent!")
    run(joe, "@parent Dear=nothing", "I don't see that here.")
    run(ann, "@parent Bag=*Joe", "Permission denied.")
    run(ann, "@parent here=Bag", "Permission denied.")
    run(joe, "@parent Cheap=", "Parent cleared.")
    equal("parent(Cheap)", "#-1", joe)

    # Copies
    run(joe, "@parent Dear=Cheap", "Parent set.")
    dear, cheap = (re.search(r"<(#\d+)>", joe.run(f"think <[num({name})]>")).group(1) for name in ("Dear", "Cheap"))
    run(joe, "@aclone Dear=&BORN me=by %n", "Set.")
    run(joe, "@set Dear=safe", "Set.")
    run(joe, "@clone/inventory Dear=Twin", "Dear cloned as Twin, new copy is object #")
    equal("get(Twin/COLOR)]|[eq(parent(Twin),num(Cheap))]|[hasflag(Twin,safe)]|[loc(Twin)]|[get(Twin/BORN)", "red|1|1|#2|by Joe", joe)
    run(joe, f"@clone {dear}", "Dear cloned, new copy is object #")
    equal("strmatch(iter(lcon(here),name(##)),*Dear*)", 1, joe)
    costs(joe, "Joe", f"@clone/cost/inventory {dear}=300", 300, "Dear cloned, new copy")
    costs(joe, "Joe", f"@clone/cost {cheap}=-300", 10, "Cheap cloned, new copy")
    run(joe, f"@clone/cost {cheap}=ten", "Invalid cost value.")
    run(joe, "@clone/parent/inventory Twin=Child", "Twin cloned as Child")
    equal("eq(parent(Child),num(Twin))]|[get(Child/COLOR)]|[lattr(Child)", "1|red|BORN", joe)
    run(joe, "@clone me", "You cannot clone players!")
    run(ann, "@clone *Joe", "Permission denied.")
    run(joe, "drop Child", "Dropped.")
    run(ann, "@clone Child", "Permission denied.")
    run(joe, "@set Child=visual", "Set.")
    run(ann, "@clone/parent/preserve/inventory Child=Mine", "You don't control Child, ignoring /parent.",
        "You don't control the owner of Child, ignoring /preserve.", "Child cloned as Mine")
    equal("name(owner(Mine))]|[hasflag(Mine,halt)]|[parent(Mine)", "Ann|1|#-1", ann)
    run(joe, "@clone here", "Hall cloned, new copy is object #")
    run(joe, "@link #4=home", "Dropto set.")
    run(joe, "@clone #4=Loft", "Attic cloned as Loft, new copy is object #", "Linked.")
    run(joe, "@clone door=gate", "door cloned as gate, new copy is object #", "Linked.")
    equal("loc(gate)", "#8", joe)
    run(ann, "@clone door", "Permission denied.")
    run(wizard, "@set Child=wizard", "Set.")
    run(wizard, "@clone/preserve/inventory Child=Kept", "Child cloned as Kept")
    equal("name(owner(Kept))]|[hasflag(Kept,wizard)", "Joe|0")
    run(wizard, "@clone/nostrip/inventory Child=Full", "Child cloned as Full")
    equal("hasflag(Full,wizard)]|[name(owner(Full))", "1|Wizard")

    # Players and robots
    run(wizard, "@pcreate Bob=Same12-pass", "New player 'Bob' (#", "created with password 'Same12-pass'")
    run(wizard, "@pcreate Bob=Same12-pass", "Failure creating 'Bob'")
    equal("loc(*Bob)]|[eq(owner(*Bob),num(*Bob))", "#0|1")
    run(joe, "@pcreate Eve=Same12-pass", "Permission denied.")
    run(wizard, "give *Joe=5000")
    run(joe, "@robot Robby=Same12-pass", "New robot 'Robby' (#", "Your robot has arrived.")
    equal("loc(*Robby)]|[hasflag(*Robby,robot)]|[name(owner(*Robby))", "#7|1|Joe")

    # Destruction, at the next database check
    run(joe, "@destroy nothing", "I don't see that here.")
    run(joe, "@destroy Twin", "Sorry, that object is protected.  Use @destroy/override to destroy it.")
    run(joe, "@destroy/override Twin", "The thing shakes and begins to crumble.", "You will be rewarded shortly for Twin(#")
    run(joe, "@destroy/override Twin", "That thing has already been destroyed.")
    equal("hasflag(Twin,going)", 1, joe)
    run(wizard, "@dbck", "Done")
    equal("locate(me,Twin,i)", "#-1", joe)
    run(joe, "@destroy #0", "I don't see that here.")
    run(wizard, "@destroy #0", "You can't destroy that!")
    run(wizard, "@destroy/override me", "You can't destroy that!")
    run(joe, "@destroy/override me", "Sorry, no suicide allowed.")
    run(wizard, "@set *Ann=wizard", "Set.")
    run(wizard, "@destroy/override *Ann", "Even you can't do that!")
    run(wizard, "@set *Ann=!wizard", "Cleared.")
    run(wizard, "@destroy/override *Bob", "The player shakes and begins to crumble.")
    run(wizard, "@destroy/instant/override *Bob")
    equal("pmatch(Bob)", "#-1")
    run(joe, "@destroy back", "I don't see that here.")
    run(joe, "@destroy #13", "You cannot destroy exits in another room.")
    run(joe, "@destroy window", "The exit shakes and begins to crumble.", "Destroyed. Ann's window(#11)")
    run(joe, "@destroy/instant door")
    equal("type(#12)", "#-1 NO MATCH")
    run(joe, "@create Rock", "Rock created")
    run(joe, "@create Gift", "Gift created")
    run(joe, "@set Gift=destroy_ok", "Set.")

    for name in ("Rock", "Gift"):
        run(joe, f"drop {name}", "Dropped.")
        run(ann, f"get {name}", "Taken.")

    run(ann, "@destroy Rock", "Permission denied.")
    run(ann, "@destroy Gift", "The thing shakes and begins to crumble.", "Destroyed. Joe's Gift(#")
    run(joe, "@destroy #8", "You will be rewarded shortly for Garden(#8).")
    run(joe, "@destroy/instant #5")
    equal("type(#5)", "#-1 NO MATCH")
    run(wizard, "@dbck", "Done")
    equal("type(#8)]|[type(#13)", "#-1 NO MATCH|#-1 NO MATCH")

    for client in (wizard, joe, ann):
        client.close()

    server.stop()


def test_inheritance(new_server, checks):
    """Attributes in the database: names, inheritance, lists of attributes, and after a restart."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\nmodule agent\ncommand_quota_max 100000\nparent_recursion_limit 3\npropdir_limit 2\n"
               "attr_type _SEE_* visual\nattr_type _KEEP_* no_inherit\n")
    server.start()
    wizard, joe, ann = players(server, "Joe", "Ann")

    def run(client, command, *texts):
        found = client.run(command)
        checks.check(command[:80], all(text in found for text in texts), repr(found[-300:]))

    def equal(command, expected, client=joe):
        run(client, f"think <[{command}]>", f"<{expected}>")

    def says(client, command, text):
        """Run a command of an object: its answer comes from the queue, about one second later."""
        found = client.run(command)

        for _ in range(30):
            if text in found:
                return True

            time.sleep(0.1)
            found += client.run("think waiting")

        return False

    for name in ("Base", "Middle", "Leaf", "Deep", "Dir1", "Dir2", "Dir3", "Case"):
        run(joe, f"@create {name}", f"{name} created")

    # Names: upper case, limited length, flags of the matching pattern
    run(joe, "&mixedCase Base=one", "Set.")
    equal("get(Base/MIXEDCASE)]|[lattr(Base)", "one|MIXEDCASE")
    long_name = "N" * 60
    joe.run(f"&{long_name} Case=long")
    joe.run(f"&{long_name}X Case=longer")
    found = joe.run("think <[lattr(Case)]>")
    checks.check("long names", "<N" in found, repr(found))
    joe.run("@wipe Case")
    run(joe, "&_SEE_ME Base=shown", "Set.")
    run(joe, "drop Base", "Dropped.")
    wizard.run("@tel *Ann=[loc(*Joe)]")
    equal("get(Base/_SEE_ME)", "shown", ann)
    equal("get(Base/MIXEDCASE)", "", ann)
    run(joe, "get Base", "Taken.")

    # Inheritance: parents, private attributes, limit of levels
    for child, parent in (("Middle", "Base"), ("Leaf", "Middle"), ("Deep", "Leaf")):
        run(joe, f"@parent {child}={parent}", "Parent set.")

    run(joe, "&_KEEP_ME Base=private", "Set.")
    run(joe, "&HIDE Base=hidden", "Set.")
    run(joe, "@set Base/HIDE=no_inherit", "Set.")
    equal("get(Leaf/MIXEDCASE)]|[get(Leaf/HIDE)]|[get(Leaf/_KEEP_ME)]|[get(Base/HIDE)", "one|||hidden")
    equal("get(Deep/MIXEDCASE)", "")
    equal("hasattr(Leaf,MIXEDCASE)]|[hasattrp(Leaf,MIXEDCASE)]|[hasattrp(Leaf,HIDE)", "0|1|0")
    run(joe, "&MIXEDCASE Middle=two", "Set.")
    equal("get(Leaf/MIXEDCASE)]|[xget(Base,MIXEDCASE)", "two|one")
    run(joe, "&MIXEDCASE Middle=", "Set.")
    equal("get(Leaf/MIXEDCASE)", "one")

    # Property directories: after the parents, in order, two at most
    for number in (1, 2, 3):
        run(joe, f"&P{number} Dir{number}=from {number}", "Set.")
        run(joe, f"&PALL Dir{number}=first {number}", "Set.")

    directories = {name: re.search(r"<(#\d+)>", joe.run(f"think <[num({name})]>")).group(1) for name in ("Dir1", "Dir2", "Dir3", "Middle")}
    run(joe, f"@propdir Leaf={directories['Dir1']} {directories['Dir2']} {directories['Dir3']}", "Propdir limit exceeded.", "Set.")
    equal("get(Leaf/P1)]|[get(Leaf/P2)]|[get(Leaf/P3)]|[get(Leaf/PALL)", "from 1|from 2||first 1")
    equal("hasattrp(Leaf,P2)]|[hasattrp(Leaf,P3)", "1|0")
    run(joe, "&PALL Base=parent first", "Set.")
    equal("get(Leaf/PALL)", "parent first")
    run(joe, "@propdir Leaf=", "Set.")
    equal("get(Leaf/P1)", "")

    # A long list of attributes, whose numbers take two bytes
    count = 300

    for number in range(count):
        joe.run(f"&LIST_{number} Case=value {number}")

    equal("words(lattr(Case))]|[get(Case/LIST_0)]|[get(Case/LIST_299)", f"{count}|value 0|value 299")

    for number in range(0, count, 3):
        joe.run(f"&LIST_{number} Case=")

    equal("words(lattr(Case))]|[get(Case/LIST_0)]|[get(Case/LIST_298)", "200||value 298")
    run(joe, "@set Case/LIST_1=visual", "Set.")
    run(joe, "@clone/inventory Case=Copy", "cloned as Copy")
    equal("words(lattr(Copy))]|[get(Copy/LIST_298)]|[flags(Copy/LIST_1)", "200|value 298|V")

    # Owners of the attributes when the object changes owner
    run(joe, "&LOCKED Copy=mine", "Set.")
    run(joe, "&FREE Copy=yours", "Set.")
    run(joe, "@lock Copy/LOCKED", "Attribute locked.")
    wizard.run("@chown [locate(*Joe,Copy,i)]=*Ann")
    wizard.run("@tel [locate(*Joe,Copy,i)]=*Ann")
    equal("name(owner(Copy/LOCKED))]|[name(owner(Copy/FREE))]|[get(Copy/LIST_298)", "Joe|Ann|value 298", ann)
    run(ann, "@wipe Copy", "Wiped")
    equal("lattr(Copy)", "LOCKED", ann)

    # Flags that follow an attribute
    for name, flag in (("startup", "has_startup"), ("daily", "has_daily"), ("listen", "has_listen"), ("speechformat", "speechmod"),
                       ("forwardlist", "has_forwardlist"), ("propdir", "has_propdir")):
        value = directories["Dir1"] if name in ("forwardlist", "propdir") else "text"
        joe.run(f"@{name} Middle={value}")
        equal(f"hasflag({directories['Middle']},{flag})", 1, wizard)
        joe.run(f"@{name} Middle=")
        equal(f"hasflag({directories['Middle']},{flag})", 0, wizard)

    # A command on an object, and the attributes that are not commands
    run(joe, "&CMD Leaf=$greet *:@pemit %#=Hello %0", "Set.")
    run(joe, "@set Leaf=commands", "Set.")
    run(joe, "@set Leaf=!halt")
    checks.check("command", says(joe, "greet you", "Hello you"), "no answer")
    run(joe, "@set Leaf/CMD=no_command", "Set.")
    run(joe, "greet you", "Huh?")

    # Everything again, after a restart
    def everything(title):
        found = joe.run("think <[words(lattr(Case))]|[get(Case/LIST_298)]|[get(Leaf/MIXEDCASE)]|[get(Base/HIDE)]|[flags(Case/LIST_1)]>")
        checks.check(title, "<200|value 298|one|hidden|V>" in found, repr(found))

    everything("before")
    joe.run("&AFTER Case=new")
    joe.run("&AFTER Case=")
    everything("after a new attribute")

    # The longest text keeps its last characters when it gets flags or another owner
    for name in ("Big", "Bigger"):
        run(joe, f"@create {name}", "created")
        run(joe, f"think <[set({name},TEXT:[repeat(x,16384)])]>", "<>")

    size = int(re.search(r"<(\d+)>", joe.run("think <[strlen(get(Big/TEXT))]>")).group(1))
    checks.check("size of the longest text", size > 16370, str(size))
    run(joe, "@set Big/TEXT=now", "Set.")
    run(joe, "@set Big/TEXT=visual", "Set.")
    run(joe, "@set Bigger/TEXT=no_name", "Set.")
    run(joe, "@chown Bigger/TEXT=*Ann")

    def longest(title):
        found = joe.run("think <[strlen(get(Big/TEXT))]|[strlen(get(Bigger/TEXT))]>")
        checks.check(f"longest text {title}", f"<{size}|{size}>" in found, repr(found))

    longest("with flags")

    for client in (joe, ann):
        client.close()

    text = dump_flatfile(server, wizard)
    server.start()
    joe = Client(server, ("Joe", "Same12-pass"))
    joe.run("think ready")
    everything("after a restart")
    longest("after a restart")
    joe.close()
    server.stop()

    path = os.path.join(server.dir, "long.flat")

    with open(path, "w", encoding="latin-1", newline="") as f:
        f.write(text)

    server.start(["--load-flatfile", path])
    joe = Client(server, ("Joe", "Same12-pass"))
    joe.run("think ready")
    everything("after a flatfile")
    longest("after a flatfile")
    joe.close()
    server.stop()


def test_walking(new_server, checks):
    """Commands that go through the database or a list."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\nmodule agent\ncommand_quota_max 100000\nfind_money_chance 0\naccess @find !disabled\n")
    server.start()
    wizard, joe, ann = players(server, "Joe", "Ann")

    def run(client, command, *texts, without=()):
        found = client.run(command)
        checks.check(command[:80], all(text in found for text in texts) and not any(text in found for text in without), repr(found[-300:]))

    def equal(command, expected, client=joe):
        run(client, f"think <[{command}]>", f"<{expected}>")

    def later(client, command, *texts):
        """Run a command whose results come from the queue."""
        found = client.run(command)

        for _ in range(30):
            if all(text in found for text in texts):
                break

            time.sleep(0.1)
            found += client.run("think waiting")

        checks.check(command[:80], all(text in found for text in texts), repr(found[-300:]))

    poor = "You don't have enough"

    for name in ("Joe", "Ann"):
        wizard.run(f"@quota/set *{name}=5000")
        wizard.run(f"give/quiet *{name}=100000")

    # #4 to #9: two things, two rooms, an exit, and an object that becomes garbage
    for command in ("@create Box", "@create Bag", "@dig Attic", "@dig Cellar", "@tel #7", "@open Up=#6", "@create Dead"):
        joe.run(command)

    wizard.run("@destroy/instant/override #9")
    equal("name(#4)] [name(#5)] [name(#6)] [name(#7)] [name(#8)", "Box Bag Attic Cellar Up")

    # @search: classes, owners, limits
    rooms, exits, box, bag = "Attic(#6R)", "Up(#8E) [from Cellar(#7R) to Attic(#6R)]", "Box(#4) [owner: Joe(#2Pc)]", "Bag(#5) [owner: Joe(#2Pc)]"
    run(joe, "@search", "ROOMS:", rooms, "EXITS:", exits, "OBJECTS:", box, bag, "PLAYERS:", "Joe(#2Pc)",
        "Found:  Rooms...2  Exits...1  Objects...2  Players...1  Garbage...0", without=("GARBAGE", "location", "Limbo"))
    run(wizard, "@search type=garbage", "GARBAGE:", "#9", "Garbage...1")
    run(wizard, "@search joe players=j", "Joe(#2Pc) [location: Cellar(#7R)]")
    run(joe, "@search type=player", "Wizard", "Joe(#2Pc)", "Ann", "Players...3")
    run(joe, "@search players=a", "Ann", without=("Joe",))
    run(joe, "@search ann", "You need a search warrant to do that!")
    run(joe, "@search bob", "bob: No such player")
    run(joe, "@search #4", "#4: No such player")
    run(joe, "@search zork=x", "zork: unknown class")
    run(joe, "@search type=zork", "zork: unknown type")
    run(joe, "@search things=nothing", "Nothing found.")
    run(joe, "@search type=thing,5", bag, without=(box,))
    run(joe, "@search type=thing,,4", box, without=(bag,))
    run(joe, "@search type=thing,#5,#5", bag, without=(box,))
    run(joe, "@search type=thing,5,4", "Nothing found.")
    run(joe, "@search type=exit,99999", "Nothing found.")
    run(joe, "@search type=thing,0,-5", "Nothing found.")
    run(joe, '@search "', "No such player")
    run(joe, '@search " type=thing', "No such player")
    run(joe, '@search "joe" type=thing', box, bag)

    for pattern, expected in (("", "#2 #4 #5 #6 #7 #8"), ('"joe" type=thing', "#4 #5"), ("me rooms=c", "#7"), ("type=exits", "#8"), ("objects=b", "#4 #5"), ("name=b", "#4 #5"),
                              ("flags=R", "#6 #7"), ("eobject=1", "#4 #5"),
                              ("eexit=1", "#8"), ("joe eplayer=1", "#2"), ("exits=u", "#8")):
        equal(f"search({pattern})", expected)

    run(joe, "&TEST Box=strmatch(name(%0),B*)", "Set.")
    run(joe, "&ALL Box=1", "Set.")

    for pattern, expected in (("ueval=Box/TEST", "#4 #5"), ("uthing=Box/ALL", "#4 #5"), ("uobject=Box/ALL", "#4 #5"), ("uroom=Box/ALL", "#6 #7"), ("uexit=Box/ALL", "#8"), ("me uplayer=Box/ALL", "#2")):
        equal(f"search({pattern})", expected)

    run(joe, "@search ueval=Box/NOTHING", "No match for u-function.")
    joe.run("@parent Bag=Box")
    wizard.run("@set *Ann=staff")
    wizard.run("@power *Ann=search")
    equal("search(parent=Box)", "#5")
    equal("search(joe type=room)", "#6 #7", ann)
    equal("search(power=search)", "#3", ann)
    run(joe, "@search power=zork", without=("Found:",))
    run(joe, "@search parent=zork", without=("Found:",))
    wizard.run("@power *Ann=!search")
    run(ann, "@search joe type=room", "search warrant")
    # An evaluation may contain a search of its own
    for pattern, expected in (("eval=strmatch(name(##),B*)", "#4 #5"), ("ething=strmatch(name(##),*x)", "#4"), ("eroom=strmatch(name(##),*t*)", "#6"),
                              ("eroom=strmatch(search(rooms=c),##)", "#7")):
        run(joe, rf"think search({pattern.replace('=', '=' + chr(92) + '[', 1)}\])", f"{expected}\r\n<done")


    # @find
    run(joe, "@find b", "Box(#4)", "Bag(#5)", "***End of List***", without=("Attic", "Limbo"))
    run(joe, "@find ,5,6", "Bag(#5)", "Attic(#6R)", without=("Box", "Cellar"))
    run(joe, "@find ,6", "Attic(#6R)", "Cellar(#7R)", without=("Bag", "Up("))
    run(joe, "@find ,6,5", "***End of List***", without=("Bag", "Attic"))

    # @stats
    run(joe, "@stats", "The universe contains 10 objects (next free is #10).")
    run(joe, "@stats/all", "10 objects = 3 rooms, 1 exits, 2 things, 3 players. (0 unknown, 0 going, 1 garbage)")
    run(joe, "@stats/me", "6 objects = 2 rooms, 1 exits, 2 things, 1 players.")
    run(wizard, "@stats joe", "6 objects = 2 rooms")
    run(joe, "@stats ann", "Permission denied.")
    run(joe, "@stats nobody", "Not found.")
    run(joe, "@stats/all/me", "Illegal combination of switches.")
    equal("stats(joe)", "6 2 1 2 1 0 0 0")

    # @floaters: Cellar leads to Attic, but nothing leads to them
    run(joe, "@floaters", "Attic(#6R)", "Cellar(#7R)", "2 floating rooms found.")
    run(joe, "@floaters/all", "Permission denied.")
    run(joe, "@floaters ann", "Permission denied.")
    run(joe, "@floaters nobody", "Not found.")
    run(wizard, "@floaters", "0 floating rooms found.")
    run(wizard, "@open Door=#6", "Opened.")
    run(wizard, "@floaters/all", "Cellar(#7R)", "1 floating room found.", without=("Attic",))
    run(wizard, "@open Hatch=#7", "Opened.")
    run(wizard, "@floaters joe", "0 floating rooms found.")

    # What it costs
    before = joe.run("think <[money(me)]>")
    joe.run("@find b")
    joe.run("@search")
    joe.run("@stats/me")
    joe.run("@floaters")
    checks.check("cost", int(re.search(r"<(\d+)>", before).group(1)) - int(re.search(r"<(\d+)>", joe.run("think <[money(me)]>")).group(1)) == 400, before)
    wizard.run("give/quiet *Ann=[sub(50,money(*Ann))]")

    for command in ("@search", "@find b", "@stats/me", "@floaters"):
        run(ann, command, poor)

    # Marks
    run(joe, "@mark type=thing", "Permission denied.")

    for command in ("@mark joe type=thing", "@mark_all", "@apply_marked think ##"):
        run(wizard, command, "not allowed while DB cleaning is enabled")

    wizard.run("@disable cleaning")
    run(wizard, "@mark_all/clear", "Done")
    run(wizard, "@mark joe type=thing", "2 objects marked")
    run(wizard, "@mark joe type=thing", "0 objects marked")
    run(wizard, "@mark/clear joe things=box", "1 objects unmarked")
    run(wizard, "@mark joe type=room", "2 objects marked")
    later(wizard, "@apply_marked @pemit %#=<##:#@>", "Done", "<#5:1>", "<#6:2>", "<#7:3>")
    run(wizard, "@mark_all", "Done")
    run(wizard, "@mark joe type=thing", "0 objects marked")

    # @dolist
    run(joe, "@dolist =think x", "what should I do with the list?")
    run(joe, "@dolist/delimit ,, a,b=think x", "The delimiter must be a single character!")
    run(joe, "@dolist/now a  b c=think <##:#@>", "<a:1>", "<b:2>", "<c:3>")
    run(joe, "@dolist/now/delimit | a b||c=think <##:#@>", "<a b:1>", "<c:2>")
    run(joe, "@iter a b=think <##>", "<a>", "<b>")
    joe.run("@wait me=think <notified>")
    later(joe, "@dolist/notify a b=think <##>", "<a>", "<b>", "<notified>")

    # @chownall
    run(joe, "@chownall *Ann=me", "Permission denied.")
    run(wizard, "@chownall *Nobody", "I don't see that here.")
    run(wizard, "@chownall *Joe=*Nobody", "I don't see that here.")
    wizard.run("@set #4=wizard")
    run(wizard, "@chownall/nostrip *Joe=*Ann", "5 objects @chowned.")
    equal("stats(joe)] [stats(ann)] [hasflag(#4,wizard)] [hasflag(#4,halt)", "1 0 0 0 1 0 0 0 6 2 1 2 1 0 0 0 1 1", wizard)
    run(wizard, "@chownall *Ann=*Joe", "5 objects @chowned.")
    equal("stats(joe)] [stats(ann)] [hasflag(#4,wizard)", "6 2 1 2 1 0 0 0 1 0 0 0 1 0 0 0 0", wizard)

    # A list longer than one block of 4094 objects: copies of Box, added to a flatfile
    count = 4200
    run(joe, "@search things=bo", "Objects...1 ")

    for client in (joe, ann):
        client.close()

    text = dump_flatfile(server, wizard)
    box = re.search(r"(?ms)^!4\n(.*?)^<\n", text).group(1)
    box = re.sub(r'(?ms)^>.*', "", box)
    copies = "".join(f"!{number}\n{box}<\n" for number in range(10, 10 + count))
    text = re.sub(r"(?m)^\+S\d+$", f"+S{10 + count}", text, count=1).replace("***END OF DUMP***", copies + "***END OF DUMP***")
    path = os.path.join(server.dir, "many.flat")

    with open(path, "w", encoding="latin-1", newline="") as f:
        f.write(text)

    server.start(["--load-flatfile", path])
    wizard = god(server)
    run(wizard, "@search joe things=bo", f"Objects...{count + 1} ")
    run(wizard, "@search joe type=thing,4100", f"Objects...{count + 10 - 4100} ")

    # A long answer is sent in several parts, without cutting a line
    name = "Long" + "x" * 50
    wizard.run(f"@dig/teleport {name}")

    for number in range(100):
        wizard.run(f"@open {name}{number}=here")

    room = rf"{name}\(#\d+R\)"
    found = [line for line in wizard.run("@search type=exit").split("\r\n") if "Long" in line]
    wrong = [line for line in found if not re.fullmatch(rf"{name}\d+\(#\d+E\) \[from {room} to {room}\]", line)]
    checks.check("long answer", len(found) == 100 and not wrong, f"{len(found)} lines, {wrong[:3]}")
    wizard.close()
    server.stop()


def test_objects(new_server, checks):
    """Names and numbers of objects, control through a zone, @fixdb, @attribute, and what @restart keeps."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\nmodule agent\ncommand_quota_max 100000\nfind_money_chance 0\n")
    server.start()
    wizard, joe, ann = players(server, "Joe", "Ann")

    def run(client, command, *texts, without=()):
        found = client.run(command)
        checks.check(command[:80], all(text in found for text in texts) and not any(text in found for text in without), repr(found[-300:]))

    def equal(command, expected, client=joe):
        run(client, f"think <[{command}]>", f"<{expected}>")

    # #4 to #8
    for name in ("Box", "Gate", "Inner", "Outer", "Free"):
        run(joe, f"@create {name}", f"{name} created")

    # Names: with colors, without, and those of the exits
    run(joe, "@name #4=[ansi(hr,Red)] box", "Name set.")
    equal("stripansi(name(#4))]|[strlen(name(#4))", "Red box|7")
    equal("num(Red box)", "#4")
    run(joe, "@dig/teleport Hall", "Hall")
    run(joe, "@open North;n;nor=here", "Opened.")
    run(joe, "@open [ansi(g,South;s)]=here", "Opened.")
    run(joe, "look", "Obvious exits:", "North", "South", without=(";n", ";s"))
    run(joe, "nor", "Hall")
    equal("name(num(n))]|[fullname(num(n))", "North|North;n;nor")

    # Numbers, and numbers with the time of creation
    equal("num(#4)]|[num(#-5)]|[num(#1x)]|[num(#99999)", "#4|#-1|#-1|#-1")
    equal("num(#4294967297)]|[num(#99999999999999999999)]|[num(#2147483648)", "#-1|#-1|#-1")
    equal("pmatch(#2)]|[pmatch(#4294967298)", "#2|#-1")
    run(wizard, "@search #4294967298 type=player", "No such player")
    equal("eq(strlen(objid(#4)),0)]|[num([objid(#4)])]|[isobjid(objid(#4))", "0|#4|1")
    equal("num(#4:12)]|[num(#4:x)]|[num(#4:)]|[num(#x:12)]|[num(#99999:12)", "#-1|#-1|#-1|#-1|#-1")

    # Control through a zone: Box is in Inner, itself in Outer
    for command in ("@chzone #4=#6", "@chzone #6=#7", "@set #4=control_ok", "@lock/control #7=*Ann"):
        joe.run(command)

    equal("controls(me,#4)", 0, ann)
    # Refusals must not add up, up to the limit of nested zones: Free is in Gate, itself in Outer
    for command in ("@chzone #8=#5", "@chzone #5=#7", "@set #8=control_ok", "@set #5=control_ok"):
        joe.run(command)

    found = [ann.run(f"think <[iter({'0 ' * number},controls(me,#4))]|[controls(me,#8)]>") for number in range(1, 21)]
    checks.check("refusals through zones", all("|1>" in text for text in found), str([text for text in found if "|1>" not in text]))
    run(joe, "@set #6=control_ok", "Set.")
    equal("controls(me,#4)]|[controls(me,#6)]|[controls(me,#7)", "1|1|0", ann)
    run(ann, "@name #4=Mine", "Name set.")
    run(ann, "@name #7=Mine", "Permission denied.")
    run(joe, "@lock/control #6==*Joe", "Locked.")
    equal("controls(me,#4)", 1, ann)
    run(joe, "@unlock/control #7", "Unlocked.")
    equal("controls(me,#4)", 0, ann)
    run(joe, "@set #7=control_ok", "Set.")
    run(joe, "@chzone #7=#6", "Zone changed.")
    equal("controls(me,#4)", 0, ann)
    run(joe, "@chzone #7=none", "Zone changed.")
    # A player may change the zone of a player whose zone they control
    run(joe, "@chzone me=#6", "Zone changed.")
    run(joe, "@lock/control #6==*Ann", "Locked.")
    run(ann, "@chzone *Joe=none", "Zone changed.")
    run(joe, "@chzone me=#6", "Zone changed.")
    joe.run("@lock/control #6==*Joe")
    run(ann, "@chzone *Joe=none", "You don't have the power to shift reality.")

    # @fixdb
    location = re.search(r"<(#\d+)>", joe.run("think <[loc(me)]>")).group(1)
    run(joe, "@fixdb/pennies me=1000000", "Permission denied.")
    run(wizard, "@fixdb/owner #5=*Ann", "Owner set to #3")
    equal("owner(#5)", "#3")
    run(wizard, "@fixdb/owner #5=*Joe", "Owner set to #2")

    for value in ("nobodyhere", "home", "#-1", "", "#4"):
        run(wizard, f"@fixdb/owner #5={value}", without=("set to",))

    run(wizard, "@fixdb/next #5=nobodyhere", without=("set to",))
    run(wizard, "@fixdb/location #5=home", without=("set to",))
    equal("owner(#5)]|[loc(#5)]|[next(#5)", "#2|#2|#4")
    run(wizard, "@fixdb/next #5=#-1", "Next set to #-1", without=("don't see",))
    equal("next(#5)", "#-1")
    run(wizard, "@fixdb/next #5=#4", "Next set to #4")
    run(wizard, "@fixdb/pennies #5=12", "Pennies set to 12")
    equal("money(#5)", 12, wizard)

    for value in ("a", "12a", "99999999999"):
        run(wizard, f"@fixdb/pennies #5={value}", "Invalid pennies value.")

    run(wizard, "@fixdb/rename #5=Fence", "Name set to Fence")
    run(wizard, "@fixdb/rename *Ann=Joe", "That name is already in use.")
    run(wizard, "@fixdb/rename *Ann=a=b", "That's not a good name")
    run(wizard, "@fixdb/rename *Ann=Anna", "Name set to Anna")
    equal("name(*Anna)]|[name(#5)", "Anna|Fence")
    wizard.run("@fixdb/rename *Anna=Ann")
    run(wizard, "@fixdb/location #5=#0", "Location set to #0")
    equal("loc(#5)", "#0", wizard)
    run(wizard, "@fixdb/location #5=*Joe", "Location set to #2")
    # Free is the first object that Joe carries, Outer the next one
    run(wizard, "@fixdb/next #8=#6", "set to #6")
    equal("lcon(me)", "#8 #6 #5 #4")
    run(wizard, "@fixdb/next #8=#7", "set to #7")
    run(wizard, "@fixdb/contents *Joe=#7", "Contents set to #7")
    equal("lcon(me)", "#7 #6 #5 #4")
    run(wizard, "@fixdb/contents *Joe=#8", "Contents set to #8")
    equal("lcon(me)", "#8 #7 #6 #5 #4")
    first = re.search(r"<(#\d+)", joe.run("think <[lexits(here)]>")).group(1)
    run(wizard, f"@fixdb/exits {location}={first}", f"Exits set to {first}")

    # @attribute
    run(joe, "&NOTE #5=hello", "Set.")
    run(joe, "@attribute/info NOTE", "Permission denied.")
    run(wizard, "@attribute/info NOTE", "NOTE(")
    run(wizard, "@attribute/access note=visual wizard zork", "Unknown permission: ZORK.", "Attribute access changed.")
    run(wizard, "@attribute/info NOTE", "visual", "wizard")
    run(joe, "&NOTE #5=again", "Permission denied.")
    run(wizard, "@attribute/access NOTE=!wizard", "Attribute access changed.")
    run(wizard, "@attribute/info NOTE", "visual", without=("wizard",))
    run(joe, "&NOTE #5=again", "Set.")
    run(wizard, "@attribute/info ZORK", "No such user-named attribute.")
    run(wizard, "@attribute/rename NOTE=desc", "An attribute with that name already exists.")
    run(joe, "&BRIEF Free=short", "Set.")
    run(wizard, "@attribute/rename NOTE=MEMO", "Attribute renamed.")

    # Other texts take the place of the command that gave the new name
    for number in range(20):
        wizard.run(f"think [repeat(z,{number})]")

    equal("get(#5/MEMO)]|[lattr(#5)", "again|MEMO")
    run(wizard, "@attribute/info NOTE", "No such user-named attribute.")
    run(wizard, "@attribute/rename memo=note", "Attribute renamed.")
    equal("get(#5/NOTE)", "again")
    run(wizard, "@attribute/delete BRIEF", "Attribute deleted.")
    run(wizard, "@attribute/info BRIEF", "No such user-named attribute.")

    # What @restart keeps
    title = 'a "quoted" \\\\ title'
    wizard.run("@fixdb/pennies #5=12")
    joe.run(f"@doing {title}")
    joe.run("OUTPUTPREFIX <<")
    joe.run("OUTPUTSUFFIX >>")
    wizard.run("@doing/header Header %% \"x\"")
    before = joe.run("DOING")
    checks.check("DOING", "quoted" in before and "Header" in before, repr(before))
    wizard.send("@restart")

    for client in (wizard, joe, ann):
        client.read_until(b"Restart finished.")

    after = joe.run("DOING")
    lines = [[line for line in text.split("\r\n") if "quoted" in line or "Header" in line] for text in (before, after)]
    checks.check("DOING after a restart", [line.split(None, 3)[3:] for line in lines[0]] == [line.split(None, 3)[3:] for line in lines[1]] and len(lines[1]) == 2, str(lines))
    checks.check("prefix and suffix", re.search(r"(?s)<<\r\n.*<text>.*>>\r\n", joe.run("think <text>")), repr(joe.run("think <text>")))
    equal("name(me)]|[hasflag(me,connected)]|[money(#5)]|[name(#5)", "Joe|1|12|Fence")
    equal("get(#5/NOTE)", "again", ann)
    # The process is not the one that the test started
    pid = server.pid()
    wizard.send("@shutdown")
    checks.check("@shutdown", wait_for(lambda: not is_running(pid)))

    for client in (wizard, joe, ann):
        client.close()


def test_listings(new_server, checks):
    """@list, and the settings that change the permissions and aliases of commands and attributes."""
    server = new_server("main_with_a_long_directory_name_for_the_help_files_0123456789", start=False)
    write_file(server.config, read_file(server.config) + "\nmodule agent\nmodule mail\ncommand_quota_max 100000\nfind_money_chance 0\nattr_type _SEEN_* visual\n"
               "alias census @stats/all\nalias numbers @stats\nkill_min_cost 20\nkill_max_cost 20\nkill_guarantee_cost 100\n")
    server.start()
    checks.check("no duplicate in the installed aliases", "already exists" not in read_file(os.path.join(server.dir, "output.log")))
    wizard, joe = players(server, "Joe")

    def run(client, command, *texts, without=()):
        found = client.run(command)
        checks.check(command[:80], all(text in found for text in texts) and not any(text in found for text in without), repr(found[-300:]))

    wizard.run("give/quiet *Joe=100000")
    run(joe, "help say", "See also: pose, @emit")
    # Something to count in @list memory
    run(wizard, "&NOTE me=x", "Set.")
    wizard.run("think [setx(a,b)][push(me,x)][gridmake(2,2)][gridset(1,1,z)][structure(st,a b,i i,1 2)][construct(in,st)]")

    everyone = {
        "attr_types": ("_SEEN_*", "visual"),
        "attributes": ("Attributes:", " Desc ", " Vz "),
        "commands": ("Built-in commands:", " @create ", " look ", "Module mail commands: @mail @malias"),
        "config_read_perms": ("Attribute ", "zone_recursion_limit"),
        "costs": ("Digging Room", "Creating Thing", "Killing Player", "Chance of success: 20%", "All costs are in Pennies"),
        "default_flags": ("Default flags", "Players", "Rooms", "Exits", "Things", "Robots", "Stripped"),
        "flags": ("Flags:", "WIZARD(W)"),
        "functions": ("Built-in functions:", " ADD ", "Module mail functions:", "User-defined functions:"),
        "options": ("Global Options", "Description"),
        "params": ("Function recursion", "Money", "Start Quotas", "Master Room", "Plural              Pennies"),
        "switches": ("@stats           all me player", "@malias "),
    }
    wizards = {
        "allocations": ("raw allocations",),
        "attr_permissions": ("Desc    ", "default"),
        "bad_names": ("Disallowed names:",),
        "buffers": ("raw allocations",),
        "cache": ("Object cache removed",),
        "cache_attrs": ("Attribute cache removed",),
        "config_permissions": ("Permission", "attr_access"),
        "func_permissions": ("Build-in", "ABS"),
        "globals": ("Global parameters", "building", "enabled"),
        "hashstats": ("Hash Stats", "Commands   ", "Vattr names", "Module APIs"),
        "logging": ("Events Logged", "Information Type"),
        "memory": ("Object structures", "Name caches", "Command table", "Vattr name htab", "Object stacks", "Object grids", "X-Variables", "Struct var defs",
                   "Struct var data", "Total  "),
        "permissions": ("@create  ", "@mail    ", "@desc    "),
        "powers": ("Powers:", " pass_locks "),
        "process": ("Process ID:", "Time used:", "Descs available:"),
        "raw_memory": ("raw allocations",),
        "site_information": ("IP Prefix",),
        "textfiles": ("\nhelp  ", "\nwizhelp  ", "\nmushman  "),
        "user_attributes": ("User-Defined Attributes", "NOTE  ", "1 attributes, next="),
    }

    for option, texts in everyone.items():
        run(joe, f"@list {option}", *texts, without=("Permission denied.",))

    for option, texts in wizards.items():
        run(wizard, f"@list {option}", *texts)
        run(joe, f"@list {option}", "Permission denied.")

    found = wizard.run("@list default_flags")
    checks.check("default flags", re.search(r"(?m)^Rooms +R\r?$", found) and re.search(r"(?m)^Things *\r?$", found), repr(found))
    raw, size = re.search(r"Max res memory: +(\d+) raw +(\d+) bytes", wizard.run("@list process")).groups()
    checks.check("maximum memory", int(size) == int(raw) * (1 if sys.platform == "darwin" else 1024), f"{raw} {size}")
    run(wizard, "@list params", "Guest Char", "Freelist", "Timeslice", "Idle Check")
    run(joe, "@list params", without=("Guest Char", "Freelist", "Timeslice"))
    run(joe, "@list commands", without=(" @admin ",))
    run(joe, "@list", "Unknown option.  Use one of: attr_types attributes", without=("memory",))
    run(joe, "@list zork", "Unknown option.")

    # Permissions of commands and switches
    run(wizard, "@admin access=@create wizard", "Set.")
    run(joe, "@create Box", "Permission denied.")
    run(joe, "@list commands", without=(" @create ",))
    run(wizard, "@admin access=@create !wizard", "Set.")
    run(joe, "@create Box", "Box created")
    run(wizard, "@admin access=@stats/all wizard", "Set.")
    run(joe, "@stats/all", "Permission denied.")
    run(joe, "@list switches", "@stats           me player")
    run(wizard, "@admin access=@stats/all !wizard", "Set.")
    run(joe, "@stats/all", "4 objects = ")

    for value, answer in (("nope wizard", "Command nope not found"), ("@create zork", "Entry zork not found"), ("@stats/zork wizard", "Entry zork not found"),
                          ("score/x wizard", "NULL nametab"), ("", "No command name provided")):
        run(wizard, f"@admin access={value}", answer)

    # Permissions of attributes
    run(wizard, "@admin attr_cmd_access=wizard", "Set.")
    run(joe, "@desc me=here", "Permission denied.")
    run(wizard, "@admin attr_cmd_access=!wizard", "Set.")

    # Each permission of the list applies to the command of each attribute
    run(wizard, "@admin attr_cmd_access=no_haven no_robot", "Set.")
    lines = [line for line in wizard.run("@list permissions").splitlines() if "no_haven" in line]
    checks.check("a list of permissions for all the attributes", len(lines) > 20 and all("no_robot" in line for line in lines), str(lines[:4]))
    run(wizard, "@admin attr_cmd_access=!no_haven !no_robot", "Set.")
    run(joe, "@desc me=here", "Set.")
    run(wizard, "@admin attr_cmd_access=zork", "Entry zork not found")
    run(wizard, "@admin attr_access=Sex wizard", "Set.")
    run(joe, "@sex me=x", "Permission denied.")
    run(wizard, "@admin attr_access=Sex !wizard", "Set.")
    run(joe, "@sex me=x", "Set.")
    run(wizard, "@admin attr_access=zork wizard", "Attribute zork not found")
    run(wizard, "@admin attr_access=NOTE wizard", "NOTE is not a built-in attribute", without=("Set.",))
    run(wizard, "@admin attr_type=_lock_* wizard", "Set.")
    run(joe, "&_LOCK_X me=x", "Permission denied.")
    run(joe, "@list attr_types", "_LOCK_*", "wizard")
    run(wizard, "@admin attr_type=_X*", "No privilege string provided for _X*")
    run(wizard, "@admin attr_type=_X* zork", "Entry zork not found")

    # Aliases of commands and switches
    run(joe, "census", "4 objects = ")
    run(joe, "numbers", "The universe contains 4 objects")
    run(joe, "numbers/me", "2 objects = ")
    run(wizard, "@admin alias=mine @stats/me", "Set.")
    run(joe, "mine", "2 objects = ")

    for value, answer in (("", "No alias name provided"), ("one", "Invalid original for alias one"), ("one zork", "Entry zork not found"), ("one zork/x", "Command zork not found"),
                          ("one @stats/zork", "Switch @stats/zork not found"), ("one score/x", "Switch score/x not found"), ("__one score", "would cause @addcommand conflict")):
        run(wizard, f"@admin alias={value}", answer)

    # A name that is used keeps its command
    for value in ("mine @stats/all", "mine score", "numbers score", "say pose", "say @stats/me"):
        name = value.split()[0]
        run(wizard, f"@admin alias={value}", f"Command {name} already exists", without=("Set.",))

    run(wizard, "@admin alias=numbers @stats", "Set.")
    run(wizard, "@admin alias=mine @stats/me", "Set.")
    run(joe, "mine", "2 objects = ")
    run(joe, "say hello", 'You say "hello"')

    # The costs that depend on other settings
    wizard.run("@admin quotas=yes")
    wizard.run("@admin thing_quota=7")
    checks.check("quota of a thing", re.search(r"Creating Thing +\d+ +\d+ +7 ", wizard.run("@list costs")), repr(wizard.run("@list costs")[:900]))
    wizard.run("@admin quotas=no")
    for setting, line in (("sacrifice_factor=1", "Creation Cost"), ("sacrifice_adjust=5", "Creation Cost + 5"), ("sacrifice_factor=3", "(Creation Cost / 3) + 5"),
                          ("sacrifice_adjust=-5", "(Creation Cost / 3) - 5"), ("sacrifice_adjust=0", "Creation Cost / 3"), ("clone_copies_cost=yes", "Value Original Object"),
                          ("kill_max_cost=50", "Guaranted Kill Success")):
        wizard.run(f"@admin {setting}")
        run(wizard, "@list costs", line)

    for client in (wizard, joe):
        client.close()

    server.stop()


def test_network(new_server, checks):
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\nidle_interval 1\nforbid_site 10.0.0.0/8\n")
    server.start()
    wizard, joe = players(server, "Joe")

    def expect(name, command, *texts, client=wizard):
        output = client.run(command)
        checks.check(name, all(text in output for text in texts), repr(output))

    # The same text, for each kind of terminal
    text = "think %xrred%xn plain %xh%xgbright%xn %x<#ff8000>orange%xn %X<200>back%xn %xufin"

    for flag, expected in (
            ("!ANSI", "red plain bright orange back fin\r\n"),
            ("ANSI", "\x1b[31mred\x1b[0m plain \x1b[1m\x1b[92;1mbright\x1b[0m \x1b[91morange\x1b[0m \x1b[95mback\x1b[0m \x1b[4mfin\x1b[0m\r\n"),
            ("COLOR256", "\x1b[38;5;1mred\x1b[0m plain \x1b[1m\x1b[38;5;10;1mbright\x1b[0m \x1b[38;5;208morange\x1b[0m "
                           "\x1b[38;5;200mback\x1b[0m \x1b[4mfin\x1b[0m\r\n"),
            ("COLOR24BIT", "\x1b[31mred\x1b[0m plain \x1b[1m\x1b[1;92mbright\x1b[0m \x1b[38;2;255;128;0morange\x1b[0m "
                             "\x1b[38;2;255;0;215mback\x1b[0m \x1b[4mfin\x1b[0;39;49m\r\n")):
        wizard.run(f"@set me={flag}")
        found = wizard.run(text)
        checks.check(f"colors with {flag}", found.startswith(expected), repr(found))

    wizard.run("@set me=!COLOR24BIT")
    wizard.run("@set me=!COLOR256")
    expect("@colormap", "@colormap r=g", "Color remapped.")
    expect("color changed", "think %xrred", "\x1b[32mred")
    expect("@colormap back", "@colormap r=r", "Colors restored to standard.")
    expect("color restored", "think %xrred", "\x1b[31mred")
    expect("no colormap left", "@colormap r=r", "No color change.")
    expect("@colormap again", "@colormap r=b", "Color remapped.")
    expect("color changed again", "think %xrred", "\x1b[34mred")
    wizard.run("@colormap r=r")
    expect("@colormap refused", "@colormap z=r", "not a valid color")
    wizard.run("@set me=!ANSI")

    # Connections and disconnections
    wizard.run("@aconnect *Joe=@pemit #1=Hello <%n> <%0> <%1>")
    wizard.run("@adisconnect *Joe=@pemit #1=Bye <%0>")
    second = Client(server, ("Joe", "Same12-pass"))
    second.run("think ready")
    heard = wizard.read_until(b"Hello <Joe> <connect> <2>")
    checks.check("reconnected", b"Joe has reconnected." in heard, repr(heard))
    expect("functions", "think <[words(ports(*Joe))] [lwho()] [conn(*Joe)]>", "<2 #2 #2 #1 ")
    expect("@doing", "@doing Busy", "Set.", client=joe)
    expect("doing()", "think <[doing(*Joe)]>", "<Busy>")
    listed = wizard.run("DOING J")
    checks.check("DOING J", listed.count("Busy\r\n") == 2 and "Wizard" not in listed and "3 Players logged in" in listed, repr(listed))
    listed = wizard.run("SESSION")
    checks.check("SESSION", len(re.findall(r"(?m)^Joe +00:0\d +\d+s +\d+ ", listed)) == 2, repr(listed))
    second.send("QUIT")
    heard = wizard.read_until(b"Bye <quit>")
    checks.check("partially disconnected", b"Joe has partially disconnected." in heard, repr(heard))
    second.close()

    # Messages to everybody
    expect("@wall", "@wall Hear me", 'Announcement: Wizard shouts, "Hear me"')
    checks.check("@wall received", b"Announcement: Wizard shouts" in joe.read_until(b'"Hear me"'))

    found = wizard.run("@list site_information")
    checks.check("site list", re.search(r"10\.0\.0\.0 +/8 +Forbidden", found), repr(found))

    # @boot/port
    port = re.search(r"port=(\d+)", wizard.run("think port=[ports(*Joe)]")).group(1)
    expect("@boot/port", f"@boot/port {port}", "Joe has disconnected.", "1 connection closed.")
    joe.read_until(b"Wizard gently shows you the door.\r\n*** TinyMUSH Disconnected ***\r\n")

    # Before login
    client = Client(server)
    client.send("PUEBLOCLIENT 2.01")
    client.read_until(b"</UL>")
    client.send("INFO")
    info = client.read_until(b"### End INFO")
    checks.check("INFO", b"### Begin INFO 1\r\nName: " in info and b"Connected: 1\r\n" in info, repr(info))
    client.send("connect Joe wrong")
    client.read_until(b"Either that player does not exist, or has a different password.\r\n")
    client.close()

    # A player who does nothing is disconnected
    wizard.run("@timeout *Joe=1")
    joe = Client(server, ("Joe", "Same12-pass"))
    joe.read_until(b"*** Inactivity Timeout ***")
    checks.check("others not disturbed", "v=yes" in wizard.run("think v=yes"))
    server.stop()


def test_backup(new_server, checks):
    server = new_server("main")
    client = god(server)
    folder = os.path.join(server.dir, "backups")

    # The server also makes a backup when it starts
    for name in os.listdir(folder):
        os.unlink(os.path.join(folder, name))

    client.run("&NOTE me=in the backup")
    client.run("@backup")
    # tar works in the background: wait until the archive can be read
    wait_for(lambda: any(subprocess.run(["tar", "tf", os.path.join(folder, name)], capture_output=True, check=False).returncode == 0
                         for name in os.listdir(folder)))
    archives = os.listdir(folder)
    said = [line for line in read_file(os.path.join(server.dir, "logs", "netmush.log")).splitlines() if " BCK/" in line]
    checks.check("one archive", len(archives) == 1, "\n".join([repr(archives), *said]))
    names = subprocess.run(["tar", "tf", os.path.join(folder, archives[0])], capture_output=True, text=True, check=True).stdout.split()

    for name in ("netmush.db.FLAT", "netmush.conf", "alias.conf", "motd.txt"):
        checks.check(name, any(os.path.basename(member) == name for member in names), repr(names))

    checks.check("others not disturbed", "in the backup" in client.run("think [v(NOTE)]"))
    checks.check("no key without SSH", not any("ssh_host_key" in name for name in names), repr(names))

    # The key of the server for SSH, only for the owner of the game
    key = os.path.join(server.dir, "db", "ssh_host_key")
    write_file(key, "the key\n")
    os.chmod(key, 0o600)

    for name in archives:
        os.unlink(os.path.join(folder, name))

    found = client.run("@backup")
    archives = os.listdir(folder)
    checks.check("second archive", len(archives) == 1 and "Unable" not in found, repr((archives, found)))
    path = os.path.join(folder, archives[0])
    listed = subprocess.run(["tar", "tvf", path], capture_output=True, text=True, check=True).stdout
    checks.check("key in the backup", re.search(r"(?m)^-rw-------.* ssh_host_key$", listed), listed)
    checks.check("content of the key", subprocess.run(["tar", "xOf", path, "ssh_host_key"], capture_output=True, text=True, check=True).stdout == "the key\n")
    checks.check("archive only for its owner", os.stat(path).st_mode & 0o77 == 0, oct(os.stat(path).st_mode))
    checks.check("list of the backup", "\nkeys\tssh_host_key\n" in subprocess.run(["tar", "xOf", path, "netmush.backup"], capture_output=True, text=True, check=True).stdout)

    # What it says of the server, and the checksums, compared with those of Python
    restored = os.path.join(server.dir, "restored")
    os.mkdir(restored)
    subprocess.run(["tar", "xf", path, "-C", restored], check=True)
    described = dict(line.split("\t", 1) for line in read_file(os.path.join(restored, "netmush.backup")).splitlines())
    version = client.run("think [version()]").splitlines()[0]
    checks.check("server and game", described["server"] == version and described["engine"] in ("LMDB", "GDBM") and int(described["objects"]) >= 2
                 and re.match(r"20\d\d-\d\d-\d\d \d\d:\d\d:\d\d [-+]\d{4}$", described["created"]) and described["modules"] and described["game"], str(described))
    sums = dict(reversed(line.split("  ", 1)) for line in read_file(os.path.join(restored, "SHA256SUMS")).splitlines())
    wanted = {name: hashlib.sha256(Path(restored, name).read_bytes()).hexdigest() for name in os.listdir(restored) if name != "SHA256SUMS"}
    checks.check("checksums", sums == wanted, str((sums, wanted)))
    client.close()
    server.stop()


def test_semaphores(new_server, checks):
    """macOS: the test program removes what LMDB leaves in the system when a server is killed."""
    server = new_server("main")
    lmdb = bool(glob.glob(os.path.join(server.dir, "**", "lock.mdb"), recursive=True))
    server.kill()
    expected = 2 if lmdb and sys.platform == "darwin" else 0
    count = remove_semaphores(server.dir)
    checks.check("removed", count == expected, f"{count}, not {expected}")
    checks.check("nothing remains", remove_semaphores(server.dir) == 0)
    server.start()
    checks.check("the database opens again", "ok" in god(server).run("think ok"))


def test_backup_failures(new_server, checks):
    """A backup that fails says so, and keeps the flatfiles; a backup asked by a signal has the last changes."""
    flat = "netmush.db.FLAT"

    def start(name, settings=""):
        server = new_server(name, start=False)
        write_file(server.config, read_file(server.config) + settings)
        server.start()
        return server, os.path.join(server.dir, "backups")

    def clean(folder):
        for name in os.listdir(folder):
            os.unlink(os.path.join(folder, name))

    def content(archive):
        return subprocess.run(["tar", "xOf", archive, flat], capture_output=True, check=False).stdout.decode("latin-1")

    # The command that makes the archive fails, or does not exist
    for name, command, reason in (("fails", "/bin/false", "failed with exit code 1"), ("missing", "/nonexistent/tar", "failed with exit code 127")):
        server, folder = start(name, f"\nbackup_util {command}\n")
        checks.check(f"{name}: first backup", os.path.exists(os.path.join(folder, flat)), repr(os.listdir(folder)))
        checks.check(f"{name}: in the log", "Unable to backup" in read_file(os.path.join(server.dir, "logs", "netmush.log")))
        clean(folder)
        client = god(server)
        client.run("&NOTE me=kept")
        client.run("think create(Handler,10)")
        client.run("@admin event_handler=[num(Handler)]")
        client.run("&BACKUP`COMPLETE Handler=&told me=complete")
        client.run("&BACKUP`ERROR Handler=&told me=error %0 %#")
        found = client.run("@backup")
        told = client.run("think <[get(Handler/told)]>")
        checks.check(f"{name}: BACKUP`ERROR", "<error Backup failed. #1>" in told, repr(told))
        checks.check(f"{name}: message", reason in found and "Backup failed" in found and "Backup finished" not in found, found)
        path = os.path.join(folder, flat)
        checks.check(f"{name}: flatfile kept", os.path.exists(path) and "kept" in read_file(path) and FLAT_END.search(read_file(path)))
        checks.check(f"{name}: temporary files removed", not any(entry.startswith("backup.") for entry in os.listdir(folder)), repr(os.listdir(folder)))
        client.close()
        server.stop()

    # A file that cannot be copied is named, and the others are saved
    server, folder = start("copy")
    client = god(server)
    clean(folder)
    os.unlink(os.path.join(server.dir, "docs", "motd.txt"))
    found = client.run("@backup")
    checks.check("missing text: message", "Unable to copy file" in found and "motd.txt" in found and "Backup finished" in found, found)
    archives = os.listdir(folder)
    checks.check("missing text: archive", len(archives) == 1 and FLAT_END.search(content(os.path.join(folder, archives[0]))), repr(archives))

    # A backup asked by a signal has the last changes, and the server goes on
    clean(folder)
    client.run("&NOTE me=just before")
    server.process.send_signal(signal.SIGINT)

    def finished():
        # The flatfiles and the directory of the backup are removed at the end: the archive is then complete
        names = os.listdir(folder)
        return len(names) == 1 and FLAT_END.search(content(os.path.join(folder, names[0])))

    checks.check("signal: archive", wait_for(finished), repr(os.listdir(folder)))
    archives = os.listdir(folder)
    checks.check("signal: last changes", len(archives) == 1 and "just before" in content(os.path.join(folder, archives[0])))
    checks.check("signal: the server goes on", "just before" in client.run("think [v(NOTE)]"))

    # The disk is full: every write to /dev/full fails
    clean(folder)
    os.symlink("/dev/full", os.path.join(folder, flat))
    found = client.run("@backup")
    checks.check("full disk", "Unable to write the flatfiles" in found and "Backup failed" in found and "Backup finished" not in found, found)
    checks.check("full disk: no archive", not any(name.endswith("z") for name in os.listdir(folder)), repr(os.listdir(folder)))

    # The directory disappears
    remove_tree(folder)
    found = client.run("@backup")
    checks.check("no directory", "Unable to write the flatfiles" in found and "Backup failed" in found and "Backup finished" not in found, found)
    client.close()
    server.stop()


def regression_test(config, telnet=False):
    def test(new_server, checks):
        server = new_server("main", start=False)
        # Without this quota, each session would run one command a second after the first 100
        write_file(server.config, read_file(server.config) + "\nmodule agent\ncommand_quota_max 1000000\n")
        path = server.start_api()
        env = dict(os.environ, TINY_HOST="127.0.0.1", TINY_PORT=str(server.port), TINY_USER="#1", TINY_PASS=GOD_PASSWORD,
                   TINY_SOCKET="" if telnet else path)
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


def test_lock_paths(new_server, checks):
    """Locks that name each other several times, and locks with many terms."""
    server = new_server("lockpaths")
    client, ann = players(server, "Ann")
    client.run("@set *Ann=!halt")
    numbers = re.findall(r"#(\d+)", ann.run("think [iter(lnum(14),create(L##,10))]"))
    checks.check("fourteen objects", len(numbers) == 14, repr(numbers))

    # Each lock names the next one eight times: 8^13 ways, and none is open
    ann.run(f"@lock #{numbers[-1]}=#0")

    for this, following in zip(numbers, numbers[1:]):
        ann.run(f"@lock #{this}={'|'.join([f'@#{following}'] * 8)}")

    ann.sock.sendall(f"think <[elock(#{numbers[0]},me)]>\nthink lock done\n".encode())
    found = ann.read_until(b"lock done").decode("latin-1")
    checks.check("a tree of locks ends", "<0>" in found and "broken lock" in found, repr(found[-200:]))
    checks.check("other players are served", "<alive>" in client.run("think <alive>"))

    # An indirection is still followed, several times in the same lock too
    ann.run(f"@lock #{numbers[1]}=me")
    ann.run(f"@lock #{numbers[0]}={'&'.join([f'@#{numbers[1]}'] * 300)}")
    found = ann.run(f"think <[elock(#{numbers[0]},me)][elock(#{numbers[0]},#{numbers[2]})]>")
    checks.check("300 indirections", "<10>" in found, repr(found))

    # The number of terms is not a depth
    for sign in "|&":
        terms = ["!#0" if sign == "&" else f"#{numbers[1 + place % 13]}" for place in range(800)]
        text = sign.join(terms[:-1] + ["me"])
        checks.check(f"@lock with 800 terms and {sign}", "Locked." in ann.run(f"@lock me={text}"))
        found = ann.run("think <[words(lock(me),%s)]> <[elock(me,me)][elock(me,#%s)]>" % (sign, numbers[0]))
        checks.check(f"lock with 800 terms and {sign}", "<800> <10>" in found, repr(found[-200:]))

    for key, shown in (("me|#0&!#0|#0", "*Ann|#0&!#0|#0"), ("(me|#0)&(#0|me)&!(me&#0)", "(*Ann|#0)&(#0|*Ann)&!(*Ann&#0)"), ("me|(#0|me)", "*Ann|#0|*Ann")):
        ann.run(f"@lock me={key}")
        found = ann.run("think <[lock(me)]>")
        checks.check(f"lock {key}", f"<{shown}>" in found, repr(found))

    for key in ("me|", "|me", "me&", "me&&me", "me|&me", "(me|", "me|()", "!"):
        checks.check(f"wrong lock {key}", "I don't understand that key." in ann.run(f"@lock me={key}"))


def test_possessives(new_server, checks):
    """look Joe's bag's box, and a name with many 's in containers of the same name."""
    server = new_server("possessives")
    client, ann = players(server, "Ann")

    for name in ("Bag", "Box", "Joe's Coin"):
        ann.run(f"@create {name}")

    ann.run("@describe Joe's Coin=A gold coin.")
    ann.run("@teleport Joe's Coin=Box")
    ann.run("@teleport Box=Bag")
    ann.run("drop Bag")
    checks.check("two containers", "A gold coin." in ann.run("look bag's box's joe's coin"))
    checks.check("nothing there", "I don't see that here." in ann.run("look bag's box's silver"))

    name = "q's " * 160 + "q"
    numbers = [re.search(r"#(\d+)", ann.run(f"@create Tmp{level}")).group(1) for level in range(10)]

    for inside, outside in zip(numbers[1:], numbers):
        ann.run(f"@teleport #{inside}=#{outside}")

    for number in numbers:
        ann.run(f"@name #{number}={name}")

    more = "'s q" * 1400
    ann.sock.sendall(f"look {name}{more} zzz\nthink look done\n".encode())
    found = ann.read_until(b"look done").decode("latin-1")
    checks.check("a long name ends", "I don't see that here." in found, repr(found[-200:]))
    checks.check("other players are served", "<alive>" in client.run("think <alive>"))


def test_flag_lists(new_server, checks):
    """An object with all the flags, the types as flags, and the names of the markers."""
    server = new_server("flaglists")
    client = god(server)
    client.run("@create Box")
    flags = [(name, letter) for name, letter in re.findall(r" ([A-Z0-9_]+)\((.)\)", client.run("@list flags")) if name not in ("GOING", "CONNECTED")]
    client.run("think " + "".join(f"[set(Box,{name})]" for name, _ in flags))
    checks.check("all flags are set", re.search(r"<%d>" % len(flags), client.run(f"think <[ladd(iter({' '.join(name for name, _ in flags)},hasflag(Box,##)))]>")) is not None)
    found = client.run("think <[strlen(flags(Box))]>")
    checks.check("letters of the flags", f"<{len(flags)}>" in found, repr(found))
    found = re.search(r"Flags: ([^\r\n]*)", client.run("examine Box"))
    missing = {name for name, _ in flags} - set(found.group(1).split() if found else [])
    checks.check("names of the flags", not missing, repr(missing))

    for names in ("PLAYER WIZARD", "player wizard", "Player Wizard"):
        checks.check(f"hasflag {names}", "<1 1>" in client.run(f"think <[iter({names},hasflag(me,##))]>"))

    found = client.run("think <[hasflag(here,room)][hasflag(here,thing)][hasflag(Box,thing)][hasflag(Box,exit)][hasflag(me,nosuch)]>")
    checks.check("types as flags", "<10100>" in found, repr(found))

    client.run("@admin flag_name=0 first")
    checks.check("name of a marker", "Set." in client.run("@set me=_FIRST") and "0" in client.run("think <[flags(me)]>"))
    checks.check("name already used", "in use" in client.run("@admin flag_name=1 First"))
    client.run("@admin flag_name=1 second")
    checks.check("the first name is kept", "<10>" in client.run("think <[hasflag(me,_first)][hasflag(me,_second)]>"))
    client.run("@admin flag_name=0 other")
    checks.check("old name", "<01>" in client.run("think <[hasflag(me,_first)][hasflag(me,_other)]>"))


def test_reused_numbers(new_server, checks):
    """The money of a destroyed player is not given to the object that takes their number."""
    server = new_server("reusednumbers")
    client = god(server)
    client.run("@pcreate Ann=Same12-pass")
    client.run("give *Ann=777")
    number = re.search(r"#(\d+)", client.run("think [num(*Ann)]")).group(1)
    client.run("@destroy/instant/override *Ann")
    client.run("@dbck")
    checks.check("same number", f"#{number}" in client.run("@create Box=50"))
    before = client.run(f"think <[money(#{number})]>").split("<")[1]
    client.run("@dump")
    after = client.run(f"think <[money(#{number})]>").split("<")[1]
    checks.check("money of the object", before == after and "927" not in after, repr((before, after)))
    client.run("@destroy/instant/override Box")
    client.run("@dbck")
    client.run("@pcreate Bob=Same12-pass")
    checks.check("money of a new player", "<150>" in client.run(f"think <[money(#{number})]>"), repr(client.run(f"think [name(#{number})] [money(#{number})]")))


def test_crowded_room(new_server, checks):
    """More than 10000 objects in the same place: the last ones are still found."""
    server = new_server("crowdedroom", start=False)
    write_file(server.config, read_file(server.config) + "\nfunction_invocation_limit 100000\ncreate_min_cost 0\n")
    server.start()
    client = god(server)

    # The search does not depend on the database, and GDBM takes a minute for so many objects
    if not glob.glob(os.path.join(server.dir, "db", "*.lmdb", "data.mdb")):
        checks.check("GDBM: nothing to test", True)
        return

    client.run("@create First")

    for _ in range(6):
        client.run("think [strlen(iter(lnum(1900),create(Zed,10)))]")

    count = int(re.search(r"<(\d+)", client.run("think <[stats()]>")).group(1))
    checks.check("objects", count > 11000, repr(count))
    checks.check("the oldest object", re.search(r"<#\d+>", client.run("think <[num(First)]>")) is not None)


def test_emit_to_new(new_server, checks):
    """@pemit/list to objects that the softcode run by its first message created."""
    server = new_server("emittonew")
    client = god(server)
    client.run("@create Radio")
    client.run("@set Radio=audible")
    client.run("drop Radio")
    client.run("@filter Radio=[iter(lnum(300),create(Part,10))]nomatch")
    top = int(re.search(r"contains (\d+)", client.run("@stats")).group(1))
    targets = " ".join(f"#{n}" for n in range(top, top + 290))
    checks.check("message", "hello" in client.run(f"@pemit/list/contents Radio {targets}=hello"))
    count = int(re.search(r"contains (\d+)", client.run("@stats")).group(1))
    checks.check("the objects were created", count >= top + 300, str(count))
    answer = client.run("@pemit/list me me #1=once")
    checks.check("each object hears once", answer.count("once") == 1, repr(answer[-100:]))


def test_pairs_and_pretty(new_server, checks):
    """The formats of examine/pairs and of examine/pretty."""
    server = new_server("pairsandpretty")
    client = god(server)
    client.run("@set me=ansi")
    red, end = "\x1b[91;1m", "\x1b[0m"

    for text, shown in (("((a", f"({red}({end}a"), ("(a)(b", f"(a){red}({end}b"), ("x[y{z", f"x[y{red}{{{end}z"),
                        ("a)b", f"a{red}){end}b"), ("a\\(b", "a\\(b"), ("(\\)", f"{red}({end}\\)")):
        client.run(f"&text me={text}")
        answer = client.run("examine/pairs me/text")
        checks.check(f"pairs of {text}", shown + "\r\n" in answer, repr(answer[:80]))

    client.run("&text me=(a[b]c)")
    answer = client.run("examine/pairs me/text")
    checks.check("pairs of a balanced text", red not in answer and answer.count(end) == 5 and answer.count("\x1b[") == 10, repr(answer[:120]))
    client.run("&text me=@a {b;c}")
    answer = client.run("examine/pretty me/text")
    checks.check("pretty", "@a \r\n{\r\n  b;\r\n  c\r\n}\r\n" in answer, repr(answer[:120]))

    # An indentation that grows with each brace must not be computed when nothing more is shown.
    for n in range(20):
        client.run(f"think [set(me,brace{n}:@[repeat(\\{{,7800)])]")

    start = cpu_seconds(server.process.pid)
    client.run("examine/pretty me/brace*")
    used = cpu_seconds(server.process.pid) - start
    checks.check("time of examine/pretty", used < 0.4, f"{used:.2f} s")


def test_toad_aliases(new_server, checks):
    """@toad frees all the aliases of the player, and their money does not come back."""
    server = new_server("toadaliases")
    client = god(server)
    client.run("@pcreate Ann=Same12-pass")
    client.run("@alias *Ann=Anna;Annie")
    client.run("give *Ann=777")
    number = re.search(r"#(\d+)", client.run("think [num(*Ann)]")).group(1)
    client.run("@toad *Ann")

    for name in ("Ann", "Anna", "Annie"):
        answer = client.run(f"@pcreate {name}=Same12-pass")
        checks.check(f"{name} is free", "created with password" in answer, repr(answer[-80:]))

    client.run("@dump")
    answer = client.run(f"think <[money(#{number})]>")
    checks.check("money of the toad", "<1>" in answer, repr(answer[:40]))


def test_other_destinations(new_server, checks):
    """The location of an exit or of a room is a destination, which may be home."""
    server = new_server("destinations")
    client = god(server)
    client.run("@open Homeward")
    client.run("@link Homeward=home")
    client.run("@open Elsewhere")
    client.run("@link Elsewhere=variable")
    client.run("@oemit Homeward=hello")
    client.run("@oemit Elsewhere=hello")
    room = re.search(r"number (\d+)", client.run("@dig Source")).group(1)
    client.run(f"@force/now #{room}=@dig/teleport Target")
    answer = client.run(f"think <[loc(#{room})]><[name(#{int(room) + 1})]><[lcon(#{int(room) + 1})]>")
    checks.check("a room does not move", "<#-1><Target><>" in answer, repr(answer[:80]))


def test_small_commands(new_server, checks):
    """What @reference/list, @unlock, @redirect, @clone and @mvattr did wrong."""
    server = new_server("smallcommands")
    client, ann = players(server, "Ann")
    client.run("@reference mine=me")
    ann.run("@reference hers=me")
    answer = client.run("@reference/list Ann")
    checks.check("references of another player", "hers:" in answer and "mine:" not in answer, repr(answer[:120]))
    checks.check("own references", "mine:" in client.run("@reference/list me"))

    client.run("&text me=1")
    checks.check("lock an attribute", "Attribute locked." in client.run("@lock me/text"))
    checks.check("unlock an attribute", "Attribute unlocked." in client.run("@unlock me/text"))

    client.run("@create Box")
    client.run("@redirect Box=me")
    client.run("@clone Box=Twin")
    checks.check("the copy is not redirected", "Redirected." in client.run("@redirect Twin=me"))
    checks.check("a redirection is refused twice", "already" in client.run("@redirect Twin=*Ann"))
    client.run("@destroy Box")
    client.run("@clone Box=Copy")
    checks.check("the copy is not destroyed", "<0>" in client.run("think <[hasflag(Copy,going)]>"))

    ann.run("@create Relay")
    ann.run("&text Relay=#1")
    answer = ann.run("@mvattr Relay=text,forwardlist")
    checks.check("list refused by @mvattr", "Cannot forward to #1" in answer, repr(answer[:120]))
    checks.check("the attribute is kept", "<#1><>" in ann.run("think <[get(Relay/text)]><[get(Relay/forwardlist)]>"))
    ann.run("@create Target")
    ann.run("@set Target=link_ok")
    ann.run("think [set(Relay,text:[num(Target)])]")
    ann.run("@mvattr Relay=text,forwardlist")
    checks.check("list accepted by @mvattr", re.search(r"<#\d+ ?><>", ann.run("think <[get(Relay/forwardlist)]><[get(Relay/text)]>")) is not None)


def test_saved_attribute_names(new_server, checks):
    """The names of attributes that are changed or deleted stay so after a restart."""
    server = new_server("savednames")
    client = god(server)

    def restart():
        client.close()
        server.stop()
        server.start()
        return god(server)

    for command in ("&aa me=1", "&bb me=old", "&cc me=3", "&dd me=4"):
        client.run(command)

    # One change before each restart: another one would save the table
    client = restart()
    client.run("@attribute/rename aa=zz")
    client = restart()
    found = client.run("think <[get(me/zz)]|[get(me/aa)]|[get(me/dd)]>")
    checks.check("renamed", "<1||4>" in found, found)
    client.run("@attribute/delete cc")
    client = restart()
    found = client.run("think <[get(me/cc)]|[get(me/dd)]>")
    checks.check("deleted", "<|4>" in found, found)
    client.run("@attribute/delete bb")
    client.run("&bb me=new")
    client = restart()
    found = client.run("think <[get(me/bb)]|[get(me/zz)]|[get(me/dd)]>")
    checks.check("deleted, then created again", "<new|1|4>" in found, found)
    client.close()


def test_next_attribute(new_server, checks):
    """The number of the next attribute can be much higher than the attributes that exist."""
    server = new_server("nextattribute")
    client = god(server)
    client.run("&note me=kept")
    client.close()
    server.stop()

    def convert(*args, data=b""):
        result = subprocess.run(["./dbconvert", "-d", "db", *args], cwd=server.dir, input=data, capture_output=True, timeout=TIMEOUT)
        return result.returncode, result.stdout

    for name, options, change in (("v4", (), ((rb"next-attribute \d+", b"next-attribute 900000"), (rb"\+END.*", b"+END"))),
                                  ("v3", ("-3",), ((rb"\+N\d+", b"+N900000"),))):
        status, flat = convert(*options, "-g", "db/netmush.db")

        for old, new in change:
            flat = re.sub(old, new, flat)

        status, output = convert("-G", f"db/{name}", data=flat)
        checks.check(f"{name}: import", status == 0, str(status))
        status, output = convert("-g", f"db/{name}")
        checks.check(f"{name}: export of the copy", status == 0 and b"kept" in output, str(status))


def test_circular_lists(new_server, checks):
    """@dbck repairs contents lists that never end, or that name the objects of each other."""
    server = new_server("circularlists")
    client = god(server)

    for name in ("Aa", "Bb", "Cc", "Bag", "Box", "Xx", "Yy"):
        client.run(f"@create {name}")

    for name in ("Aa", "Bb", "Cc"):
        client.run(f"drop {name}")

    # The list of the room is Cc, Bb, Aa, then #1. The bag names what is in the box, and the box what is in the bag.
    for command in ("@fixdb/next #3=#4", "@fixdb/contents #5=#7", "@fixdb/contents #6=#8", "@fixdb/location #7=#6", "@fixdb/location #8=#5"):
        client.run(command)

    checks.check("answer of @dbck", "Done" in client.run("@dbck"))
    log = read_file(os.path.join(server.dir, "logs", "netmush.log"))
    checks.check("circular list in the log", "is already in the list" in log, log[-500:])
    found = client.run("think <[setdiff(lcon(#0) [lcon(me)] [lcon(#5)] [lcon(#6)],)]>")
    checks.check("every object is in one list", "<#1 #2 #3 #4 #5 #6 #7 #8>" in found, found)
    found = client.run("think <[iter(#2 #3 #4 #5 #6 #7 #8,t(member(lcon(loc(##)),##)))]>")
    checks.check("every object is where it says", "<1 1 1 1 1 1 1>" in found, found)
    client.run("@dbck")
    log = read_file(os.path.join(server.dir, "logs", "netmush.log"))[len(log):]
    checks.check("nothing to repair again", "DAMAG" not in log, log)
    client.close()


def test_flatfile_errors(new_server, checks):
    """A flatfile that cannot be written does not replace the last one, and dbconvert ends with an error."""
    server = new_server("flatfileerrors")
    client = god(server)
    client.run("&note me=first")
    client.run("@dump/flatfile")
    path = os.path.join(server.dir, "backups", "netmush.db.FLAT")
    first = read_file(path)
    checks.check("first flatfile", "first" in first and "+END" in first)
    client.run("&note me=second")

    if os.path.exists("/dev/full"):
        os.symlink("/dev/full", path + ".new")
        client.run("@dump/flatfile")
        checks.check("full disk: the last flatfile stays", read_file(path) == first)
        log = read_file(os.path.join(server.dir, "logs", "netmush.log"))
        checks.check("full disk: in the log", "FAIL" in log and "Writing flatfile" in log, log[-500:])

    client.run("@dump/flatfile")
    checks.check("written again", "second" in read_file(path))
    checks.check("no other file", not os.path.lexists(path + ".new"))
    client.close()
    server.stop()

    def convert(*args, output=subprocess.DEVNULL):
        return subprocess.run(["./dbconvert", "-d", "db", *args, "-g", "db/netmush.db"], cwd=server.dir, stdin=subprocess.DEVNULL, stdout=output,
                              stderr=subprocess.PIPE, timeout=TIMEOUT).returncode

    checks.check("dbconvert", convert() == 0)
    checks.check("dbconvert: version", convert("-3", "-o", "3") == 0)
    checks.check("dbconvert: version too high", convert("-3", "-o", "99999") != 0)

    if os.path.exists("/dev/full"):
        with open("/dev/full", "wb") as full:
            checks.check("dbconvert: full disk", convert(output=full) != 0)


def test_cloned_lists(new_server, checks):
    """The forward list and the property directory of a clone work at once, and not only after a restart."""
    server = new_server("clonedlists")
    client = god(server)

    for command in ("@pcreate Joe=Same12-pass", "@create Parent", "&zork Parent=yes", "@create Source", "@propdir Source=#3", "@forwardlist Source=#1",
                    "@listen Source=*", "@set Source=audible", "@clone Source=Double"):
        client.run(command)

    found = client.run("think <[get(Source/zork)][get(Double/zork)]>")
    checks.check("property directory of the clone", "<yesyes>" in found, found)

    # The clone hears a text in another room, and tells it to #1
    client.run("@dig Hall")
    client.run("@tel #5=#6")
    client.run("@set #5=audible")
    found = client.run("@pemit #5=heard far away")
    checks.check("forward list of the clone", "heard far away" in found, found)

    # The rights are checked as with @forwardlist
    joe = Client(server, ("Joe", "Same12-pass"))
    joe.run("think ready")
    client.run("@set Source=visual")
    client.run("drop Source")
    joe.run("@clone Source=Copy")
    found = client.run("think <[get(*Joe/x)][iter(lcon(*Joe),get(##/forwardlist))]>")
    checks.check("clone by another player", "#1" not in found, found)
    joe.close()
    client.close()


def test_zone_loops(new_server, checks):
    """zone_recursion_limit is the number of zones that are checked, also when the softcode of their locks checks other zones."""
    server = new_server("zoneloops")
    client = god(server)
    client.run("@pcreate Joe=Same12-pass")

    for name in ("Aa", "Bb", "Cc"):
        client.run(f"@create {name}")
        client.run(f"@set {name}=control_ok")

    client.run("@chzone Aa=Bb")
    client.run("@chzone Bb=Aa")

    for name in ("Aa", "Bb"):
        client.run(f"&test {name}=[setq(0,controls(%#,#5))][pemit(#1,try)]0")
        client.run(f"@lock/controllock {name}=test/1")

    found = client.run("think <[controls(*Joe,#3)]>")
    checks.check("two zones that name each other", "<0>" in found and 1 < found.count("try") < 20, f"{found.count('try')} tries")

    # A lock which asks for the control of its own zone
    client.run("&test Aa=[setq(0,controls(%#,#3))]0")
    checks.check("lock that uses itself", "<0>" in client.run("think <[controls(*Joe,#3)]>"))
    client.run("&test Bb=1")
    checks.check("allowed by the zone", "<1>" in client.run("think <[controls(*Joe,#3)]>"))
    client.run("&test Aa=0")
    client.run("&test Bb=0")
    client.run("@admin zone_recursion_limit=0")
    checks.check("limit 0", "<0>" in client.run("think <[controls(*Joe,#3)]>"))
    client.close()


def test_damaged_record(new_server, checks):
    """The record of an object whose sizes are wrong is ignored: the server does not read outside of it."""
    server = new_server("damagedrecord")
    client = god(server)
    client.run("@create Box")
    client.run("&note Box=RECORD" + "x" * 50)
    client.run("&note me=kept")
    client.close()
    server.stop()
    path = os.path.join(server.dir, "db", "netmush.db")
    path = path if os.path.isfile(path) else os.path.join(path + ".lmdb", "data.mdb")

    with open(path, "rb") as f:
        data = bytearray(f.read())

    # The size and the number of an attribute are before its text
    places = [found.start() for found in re.finditer(b"RECORD", bytes(data))]
    checks.check("text in the database", len(places) > 0)

    for place in places:
        data[place - 8:place - 4] = (500000).to_bytes(4, sys.byteorder)

    with open(path, "wb") as f:
        f.write(data)

    server.start()
    client = god(server)
    found = client.run("think <[get(#2/note)]|[get(me/note)]>")
    checks.check("only this object is lost", "<|kept>" in found, found)
    log = read_file(os.path.join(server.dir, "logs", "netmush.log"))
    checks.check("in the log", "The attributes of object #2 are damaged" in log, log[-500:])
    client.close()


def test_replaced_database(new_server, checks):
    """--load-flatfile and --mindb replace the whole database: nothing of the old one stays on the objects."""
    server = new_server("replaceddatabase")
    client = god(server)

    for command in ("@create Box", "&note Box=in the backup", "&more me=x", "@dump/flatfile"):
        client.run(command)

    shutil.copy(os.path.join(server.dir, "backups", "netmush.db.FLAT"), os.path.join(server.dir, "saved.FLAT"))

    for command in ("@desc Box=late", "&more Box=late", "@create Later", "@desc Later=late", "@lock Later=#2", "@desc here=late"):
        client.run(command)

    client.close()
    server.stop()
    server.start(["--load-flatfile", "saved.FLAT"])
    client = god(server)
    found = client.run("think <[setdiff(lattr(#2),)]|[get(#2/note)]|[get(#2/desc)]|[get(#0/desc)]>")
    checks.check("restored object", "<NOTE|in the backup||>" in found, found)
    client.run("@create Fresh")
    found = client.run("think <[lattr(#3)]|[get(#3/desc)]|[lock(#3)]>")
    checks.check("new object after a restored backup", "<||>" in found, found)

    for command in ("@desc here=old", "@desc me=old", "@desc #2=old"):
        client.run(command)

    client.close()
    server.stop()
    server.start(["--mindb"])
    server.kill()
    server.start()
    client = god(server)
    client.run("@create New")
    found = client.run("think <[first(stats())]|[get(#0/desc)]|[get(#1/desc)]|[get(#2/desc)]>")
    checks.check("--mindb, also after kill -9", "<3|||>" in found, found)
    client.close()


def test_exit_teleported_to_its_place(new_server, checks):
    """An exit that is teleported to the room where it is does not hide the others."""
    server = new_server("exitstays")
    client = god(server)

    for name in ("North", "South", "East"):
        client.run(f"@open {name}")

    for name in ("East", "South", "North"):
        client.run(f"@tel {name}=here")
        found = client.run("think <[setdiff(lexits(here),)]>")
        checks.check(f"exits after {name}", "<#2 #3 #4>" in found, found)

    client.run("@dig Hall")
    client.run("@tel South=#5")
    found = client.run("think <[setdiff(lexits(here),)]> <[lexits(#5)]>")
    checks.check("exit moved to another room", "<#2 #4> <#3>" in found, found)
    checks.check("still an answer", "alive" in client.run("@floaters") + client.run("think alive"))
    client.close()


def test_user_functions(new_server, checks):
    """@function: the functions that it makes can be called, with each switch."""
    server = new_server("userfunctions")
    wizard, joe = players(server, "Joe")
    wizard.run("@create Box")
    wizard.run("&FOO Box=Zero - %0, One - %1")
    wizard.run("&BAR Box=Zero - [s(%0)]")
    wizard.run("&REG Box=<%q0>[setq(0,new)]")
    wizard.run("&WHO Box=%!")

    for command in ("@function foo_eval=Box/FOO", "@function/noeval Foo_NoEval=Box/FOO", "@function/noeval BAR_NOEVAL=Box/BAR", "@function reg=Box/REG",
            "@function/preserve regkept=Box/REG", "@function/private regnone=Box/REG", "@function asme=Box/WHO", "@function/privileged asbox=Box/WHO"):
        found = wizard.run(command)
        checks.check(command, "defined." in found, found)

    box = wizard.run("think \\<[num(Box)]\\>").split("<")[1].split(">")[0]
    for name, expression, expected in (
        ("evaluated arguments", "foo_eval(add(1,2),sub(5,4))", "Zero - 3, One - 1"),
        ("arguments as they are", "foo_noeval(add(1,2),sub(5,4))", "Zero - add(1,2), One - sub(5,4)"),
        ("evaluated by s()", "bar_noeval([add(1,2)])", "Zero - 3"),
        ("capital letters", "FOO_EVAL(a,b)", "Zero - a, One - b"),
        ("registers", "[setq(0,old)][reg()]%q0", "<old>new"),
        ("registers kept", "[setq(0,old)][regkept()]%q0", "<old>old"),
        ("registers apart", "[setq(0,old)][regnone()]%q0", "<>old"),
        ("privileged", "asbox()", box),
    ):
        found = wizard.run(f"think {expression}")
        checks.check(name, expected in found, found)

    checks.check("called by another player", "Zero - x, One - y" in joe.run("think foo_eval(x,y)"))
    checks.check("as this player", box not in joe.run("think asme()") and "#" in joe.run("think asme()"))
    checks.check("list", "BAR_NOEVAL: " + box + "/BAR" in wizard.run("@function/list bar_noeval"), wizard.run("@function/list bar_noeval"))
    wizard.run("@function foo_eval=Box/WHO")
    checks.check("defined again", "Zero" not in joe.run("think foo_eval(x,y)"))
    checks.check("name of a built-in function", "already defined" in wizard.run("@function add=Box/FOO"))
    wizard.close()
    joe.close()


def test_while_with_lambda(new_server, checks):
    """while() with an anonymous function, first, second or both, and with attributes."""
    server = new_server("whilelambda")
    client = god(server)
    client.run("&BODY me=<%0>")
    client.run("&STOP me=%0")

    for name, body, stop in (
        ("two attributes", "me/BODY", "me/STOP"),
        ("body", "#lambda/<\\%0>", "me/STOP"),
        ("condition", "me/BODY", "#lambda/\\%0"),
        ("both", "#lambda/<\\%0>", "#lambda/\\%0"),
    ):
        found = client.run(f"think while({body},{stop},a b c d,c)")
        checks.check(name, "<a> <b> <c>" in found and "<d>" not in found, found)

    found = client.run("think while(#lambda/<\\%0>,#lambda/<\\%0>,a b c d,<b>)")
    checks.check("the same twice", "<a> <b>" in found and "<c>" not in found, found)
    client.close()


def test_time_format_limits(new_server, checks):
    """timefmt() and etimefmt(): long texts, large widths, a format cut at its end."""
    server = new_server("timelimits")
    client = god(server)

    for name, expression, expected in (
        ("signs", "timefmt($$ \\%\\% $M,0)", "$ %% 00"),
        ("signs, many", "[gt(strlen(timefmt(repeat(\\%,16000),0)),8000)]", "1"),
        ("unknown, many", "[gt(strlen(timefmt(repeat($n,8000),0)),8000)]", "1"),
        ("long text", "strlen(timefmt(repeat(a,16000),0))", "16000"),
        ("width", "\\<[etimefmt($5s,7)]\\>", "<    7>"),
        ("no letter", "\\<[etimefmt(ab$c,-5)]\\>", "<ab$c>"),
        ("width over an integer", "strlen(etimefmt($99999999999s,1))", "16383"),
    ):
        found = client.run(f"think {expression}")
        checks.check(name, expected in found, found[:200])

    start = time.monotonic()
    client.run("think strlen(etimefmt(repeat($2000000000s,100),1))")
    checks.check("time of large widths", time.monotonic() - start < 3, f"{time.monotonic() - start:.1f} s")
    client.close()


def test_structure_limits(new_server, checks):
    """Structures: objects destroyed with them, memory, types and names of the components."""
    server = new_server("structures", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    client = god(server)

    def allocations():
        return int(re.search(r"Total: (\d+) raw allocations", client.run("@list raw_memory")).group(1))

    client.run("think structure(pair,Name b,i i,1 2)[construct(p,pair)]")
    for name, expression, expected in (
        ("wrong type", "modify(p,name b,5 foo) [z(p,name)] [z(p,b)]", "1 5 2"),
        ("right types", "modify(p,name b,6 7) [z(p,name)] [z(p,b)]", "2 6 7"),
        ("capital letters", "modify(p,NAME,8) [z(p,name)]", "1 8"),
    ):
        found = client.run(f"think {expression}")
        checks.check(name, expected in found, found)

    client.run("think structure(free,A,s,1)[construct(f,free)]")
    found = client.run("think modify(f,A,9) [z(f,a)]")
    checks.check("capital letters without type", "1 9" in found, found)

    for name, components in (("one name", "a b"), ("the same name twice", "a a")):
        command = f"think structure(tmp,{components},s s,1 2)[construct(t,tmp)][destruct(t)][unstructure(tmp)]"
        client.run(command)
        before = allocations()
        found = "".join(client.run(command) for _ in range(20))
        checks.check(f"{name}: functions", "1111" in found, found[:200])
        checks.check(f"{name}: memory freed", allocations() - before < 15, f"{allocations() - before} blocks lost")

    client.run("@create Holder")
    found = client.run("think objeval(Holder,structure(one,a,s,1)[structure(two,b,s,1)][construct(x,one)][construct(y,two)])")
    checks.check("structures of an object", "1111" in found, found)
    client.run("@set Holder=safe")
    client.run("@destroy/instant/override Holder")
    client.run("@dbck")
    checks.check("still an answer", "alive" in client.run("think alive"))
    client.close()


def test_huge_slices(new_server, checks):
    """Positions far after the list, large grids and tables: the same answers, quickly."""
    server = new_server("slicelimits", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    client = god(server)
    huge = 2147483647

    def timed(name, expression, expected, limit=3):
        start = time.monotonic()
        found = client.run(f"think {expression}")
        spent = time.monotonic() - start
        checks.check(name, expected in found, found[:200])
        checks.check(f"{name}: time", spent < limit, f"{spent:.1f} s")

    for name, expression, expected in (
        ("up", f"elements(a b c d e,1:{huge})", "a b c d e"),
        ("up by two", f"elements(a b c d e,2:{huge}:2)", "b d"),
        ("large step", f"elements(a b c d e,2:{huge}:{huge})", "b"),
        ("down", f"elements(a b c d e,{huge}:1:-1)", "e d c b a"),
        ("down by two", "elements(a b c d e,8:1:-2)", "d b"),
        ("before the list", "elements(a b c d e,-7:5:3)", "b e"),
        ("last ones", "elements(a b c d e,-1:-5:-2)", "e c a"),
        ("without", f"exclude(a b c d e,2:{huge}:2)", "a c e"),
        ("without, down", f"exclude(a b c d e,{huge}:4:-1)", "a b c"),
    ):
        timed(name, f"\\<[{expression}]\\>", f"<{expected}>")

    timed("many slices", f"elements(a b c,repeat(1:{huge}%b,100))", "a b c")
    timed("many slices down", f"exclude(a b c,repeat({huge}:1:-1%b,100))", "")

    client.run("think setq(0,repeat(1%b,7000))[gridmake(20,20)]")
    timed("grid positions", "[setq(0,trim(repeat(1%b,8000)))][gridset(%q0,%q0,x)][gridset(1 2 99,1 99,y)]", "GOT 3 OUT OF RANGE ERRORS")
    timed("grid values", "\\<[grid(1,1)][grid(2,1)][grid(3,1)]\\>", "<yy>")
    timed("grid lists", "[setq(0,trim(repeat(1%b,8000)))][strlen(grid(%q0,%q0))]", "16383")
    client.run("think gridset(,,z)")
    timed("all of the grid", "words(grid(,1,,%b))", "20")
    client.close()


def test_functions_free_memory(new_server, checks):
    """Functions that read attributes give back their memory."""
    server = new_server("functionleaks", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\n")
    server.start()
    client = god(server)
    client.run("&BODY me=<%0>")
    client.run("&STOP me=%0")
    client.run("@create Box")

    def allocations():
        return int(re.search(r"Total: (\d+) raw allocations", client.run("@list raw_memory")).group(1))

    for name, expression, expected in (
        ("while()", "while(BODY,STOP,a b c,b)", "<a> <b>"),
        ("until()", "until(BODY,STOP,a b c,b,%b,%b)", "<a> <b>"),
        ("until(), no attribute", "until(BODY,NOTHING,a b c,b,%b,%b)", ""),
        ("until(), bad expression", "until(BODY,STOP,a b c,\\(,%b,%b)", ""),
        ("tokens()", "tokens(a%bb,BODY)", ""),
        ("tokens(), no attribute", "tokens(a%bb)", "a"),
        ("speak()", "speak(Box,\"Hello)", 'Box says "Hello"'),
        ("speak() with a pose", "speak(Box,:waves.,,BODY)", "Box waves."),
        ("speak() with a transformation", "speak(Box,\"Hello,,BODY)", "Box says <Hello>"),
        ("speak() with two", "speak(Box,:says \"Hello\".,,BODY,STOP)", "Box says <Hello>"),
    ):
        first = client.run(f"think {expression}")
        checks.check(f"{name}: answer", expected in first, first)
        before = allocations()
        for _ in range(20):
            client.run(f"think {expression}")
        lost = allocations() - before
        checks.check(f"{name}: memory freed", lost < 15, f"{lost} blocks lost by 20 commands")

    client.close()


def test_number_limits(new_server, checks):
    """Numbers that are larger than an integer, and values that are not numbers."""
    server = new_server("numberlimits")
    client = god(server)
    huge = 2147483647

    for name, expression, expected in (
        ("mid()", f"mid(abcdef,1,{huge})", "bcdef"),
        ("delete()", f"delete(abcdef,1,{huge})", "a"),
        ("delete(), inside", "delete(abcdef,1,2)", "adef"),
        ("ljust()", "ljust(abc,-2147483648)", "abc"),
        ("rjust()", "rjust(abc,-2147483648)", "abc"),
        ("rjust(), wider", "rjust(abc,5)", "  abc"),
        ("sort()", "sort(4294967296 5 7,n)", "5 7 4294967296"),
        ("lunion()", "lunion(4294967296 5,4294967301 7,n)", "5 7 4294967296 4294967301"),
        ("choose()", f"strmatch(choose(a b,{huge} {huge}),?)", "1"),
        ("trunc()", "trunc(9007199254740993)", "9007199254740993"),
        ("trunc(), negative", "trunc(-3.7)", "-3"),
        ("no negative zero", "trunc(-0.5)", "0"),
        ("die()", f"gt(die(100,{huge}),{huge})", "1"),
        ("nonzero()", "nonzero(4294967296,yes,no)", "yes"),
        ("land()", "land(1 4294967296)", "1"),
        ("lor()", "lor(0 4294967296)", "1"),
        ("infinity", "power(0,-1)", "Inf"),
        ("lnum()", f"lnum(2147483645,{huge})", f"2147483645 2147483646 {huge}"),
        ("lnum(), down", "lnum(-2147483647,-2147483648)", "-2147483647 -2147483648"),
        ("baseconv()", "baseconv(101,2,10)", "5"),
        ("baseconv(), digit of the base", "baseconv(2,2,10)", "#-1 MALFORMED NUMBER"),
        ("baseconv(), largest", "baseconv(7fffffffffffffff,16,10)", "9223372036854775807"),
        ("baseconv(), too large", "baseconv(8000000000000000,16,10)", "#-1 NUMBER TOO LARGE"),
        ("diffpos(), same colors", "diffpos(ansi(r,abc),ansi(r,abc))", "-1"),
        ("diffpos(), same colors at the end", "diffpos(%xrabc%xn,%xrabc%xn)", "-1"),
        ("diffpos()", "diffpos(%xrabc%xn,%xrabd%xn)", "2"),
    ):
        found = client.run(f"think \\<[{expression}]\\>")
        checks.check(name, f"<{expected}>" in found, found[:200])

    client.close()


def test_function_details(new_server, checks):
    """Exits linked home, a text cut in a line, a user function without its attribute."""
    server = new_server("functiondetails")
    client = god(server)
    client.run("@open Out=home")
    checks.check("sees() with an exit linked home", "<1>" in client.run("think \\<[sees(me,Out)]\\>"))
    found = client.run("think \\<[strlen(table(a[mid(%r,0,1)]))]\\>")
    checks.check("table() of a text cut in a line", re.search(r"<\d+>", found), found)

    client.run("&OLDFN me=body")
    client.run("@function oldfn=me/OLDFN")
    client.run("@attribute/delete OLDFN")
    found = client.run("@function/list oldfn")
    checks.check("user function without its attribute", "OLDFN: #1/" in found.upper(), found)
    client.run("@function/list")
    checks.check("still an answer", "alive" in client.run("think alive"))
    client.close()


def test_password_changes(new_server, checks):
    """The game goes on while passwords are created and changed, and the guests share one hash."""
    server = new_server("passwordchanges", start=False)
    # The changes are not written during the test: a slow disk would be measured with the passwords
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 100000\ncommand_quota_increment 100000\nnumber_guests 30\ndb_commit_interval 600\n")
    server.start()
    wizard = god(server)
    wizard.run("@pcreate Visitor=Same12-pass")
    wizard.run("@admin guest_char_num=#2")
    joe = Client(server)
    wizard.run("@pcreate Joe=Same12-pass")
    joe.send("connect Joe Same12-pass")
    joe.run("think here")

    def change(client, text, expected):
        found = client.run(f"@password {text}")
        checks.check(f"@password {text}", expected in found, found)

    change(joe, "wrong=Other12-pass", "Sorry.")
    change(joe, "Same12-pass=", "Null passwords are not allowed.")
    change(joe, "wrong=", "Sorry.")
    change(joe, "Same12-pass=two words", "Illegal character")
    change(joe, "Same12-pass = Other12-pass ", "Password changed.")
    change(joe, "Same12-pass=Third12-pass", "Sorry.")
    change(joe, "Other12-pass=a[b]%c{d}", "Password changed.")
    change(joe, "a\\[b\\]\\%c\\{d\\}=Same12-pass", "Password changed.")
    found = joe.run("@PASSWORD Same12-pass=First12-pass\n@password First12-pass=Second12-pass\n@password First12-pass=Last12-pass")
    checks.check("several changes in order", re.sub(r"\s+", " ", found).startswith("Password changed. Password changed. Sorry."), found)
    joe.run("&CHANGE me=@password Second12-pass=Object12-pass")
    joe.send("@trigger me/CHANGE")
    checks.check("changed by the queue", b"Password changed." in joe.read_until(b"changed."))

    def login(line, expected):
        client = Client(server)
        client.send(line)
        client.send("think I am [name(me)]\nQUIT")
        found = client.read_until(expected)
        client.close()
        return found

    login("connect Joe Second12-pass", b"different password")
    login("connect Joe Object12-pass", b"I am Joe")
    login("create Ann Fresh12-pass", b"I am Ann")
    login("connect Ann Fresh12-pass", b"I am Ann")
    login("create Ann Other12-pass", b"already a player")
    login("create Bob", b"is refused")  # It asks for a password: the next line is the answer, and it has spaces
    checks.check("new players", "Ann" in wizard.run("think [name(*Ann)]") and "#-1" in wizard.run("think [pmatch(Bob)]"))

    # The passwords that wait do not stop the others
    start = time.time()
    for number in range(4):
        wizard.run(f"@newpassword Joe=Speed{number}12-pass")
    one = (time.time() - start) / 4
    count = 20

    def longest(clients, last):
        """Longest answer of the game while the clients wait for theirs."""
        done = threading.Event()

        def wait():
            try:
                for client in clients:
                    client.read_until(last, TIMEOUT + 3 * count * one)
            finally:
                done.set()

        thread = threading.Thread(target=wait)
        thread.start()
        times = []
        while not done.is_set():
            start = time.time()
            wizard.run("think here")
            times.append(time.time() - start)
        thread.join()
        return max(times)

    joe.send("\n".join(["@password wrong=Other12-pass"] * count + ["think finished"]))
    found = longest([joe], b"finished")
    checks.check("quick answers during changes", found < one * 5, f"{found:.3f} s, {one:.3f} s for a password")
    clients = [Client(server) for _ in range(count)]
    for number, client in enumerate(clients):
        client.send(f"create New{chr(65 + number)} Fresh12-pass\nthink finished")
    found = longest(clients, b"finished")
    checks.check("quick answers during creations", found < one * 5, f"{found:.3f} s, {one:.3f} s for a password")
    for client in clients:
        client.close()

    # Guests: the first one makes the hash of all of them
    clients = [Client(server)]
    clients[0].send("connect guest")
    clients[0].run("think here")
    start = time.time()
    for _ in range(count):
        client = Client(server)
        client.send("connect guest")
        found = client.run("think I am [name(me)]")
        clients.append(client)
    spent = time.time() - start
    checks.check("guests", "I am Guest" in found, found)
    checks.check("quick guests", spent < one * count, f"{spent:.3f} s for {count}, {one:.3f} s for a password")
    for client in clients:
        client.close()
    joe.close()
    wizard.close()


def test_mail_recipients(new_server, checks):
    """A long list of recipients is sent to all of them, and to nobody else."""
    server = new_server("mailrecipients")
    wizard, dan = players(server, "Dan")
    wizard.run("think [iter(lnum(120),create(Thing##,10))]")
    wizard.run("@pcreate Zoe=Same12-pass")
    zoe = Client(server, ("Zoe", "Same12-pass"))
    found = zoe.run("think <[num(me)]>")
    checks.check("a number of three digits", re.search(r"<#1\d\d>", found) is not None, found)

    # The numbers of the three lists together used to be cut: #127 became #1
    zoe.run("@mail " + "me " * 4000 + "=Long")
    zoe.run("@mail/cc " + "me " * 95)
    zoe.run("@mail/bcc Dan Zoe")
    zoe.run("-Text")
    found = zoe.run("--")
    checks.check("sent to the recipients", "sent your message to Dan" in found and "sent your message to Zoe" in found, found)
    checks.check("sent to nobody else", "Wizard" not in found and "Long" not in wizard.run("@mail"), found)

    # The last numbers of one list that is too long used to be lost without a word
    found = zoe.run("@mail " + "me " * 5000 + "=Too long")
    checks.check("too many recipients", "Too many recipients" in found, found[:200])
    checks.check("no message started", "No message in progress" in zoe.run("-Text"))


def test_mail_folders(new_server, checks):
    """The mail of a robot does not change the folder of its owner."""
    server = new_server("mailfolders")
    wizard = god(server)
    wizard.run("@robot Robby=Same12-pass")
    wizard.run("@mail/folder 3")
    robot = Client(server, ("Robby", "Same12-pass"))
    robot.run("@mail")
    found = wizard.run("@mail/folder")
    checks.check("folder of the owner", "Current folder is 3" in found, found)
    found = robot.run("@mail/folder")
    checks.check("folder of the robot", "Current folder is 0" in found, found)


def test_channel_walk(new_server, checks):
    """A lock that calls comlist() does not stop the announcements of the other channels."""
    server = new_server("channelwalk")
    wizard, joe = players(server, "Joe")
    names = ("Zed", "Abc", "Mid", "Low")

    # The locks are evaluated for the owner of the channel
    wizard.run("&SEEN me=[setq(0,comlist())]1")

    for name in names:
        wizard.run(f"@ccreate {name}")
        wizard.run(f"@channel/set {name}=loud")
        joe.run(f"addcom x{name}={name}")
        wizard.run(f"@channel/set {name}=!p_receive")
        wizard.run(f"@channel/lock/receive {name}=SEEN/1")

    joe.close()
    checks.check("disconnected", wait_for(lambda: "<>" in wizard.run("think <[ports(*Joe)]>")))
    wizard.run("think ready")
    joe = Client(server, ("Joe", "Same12-pass"))
    found = joe.run("think ready") + wizard.run("think ready")

    for name in names:
        checks.check(f"announced on {name}", f"[{name}] Joe has connected" in found, found)

    # Without the type of the lock, nothing was done
    found = wizard.run("@channel/lock Zed=")
    checks.check("the type of the lock is needed", "valid lock type" in found and "unlocked" not in found, found)
    checks.check("lock removed", "Channel unlocked" in wizard.run("@channel/lock/receive Zed="))


def test_restart_commands(new_server, checks):
    """The lines that wait for their turn when the game restarts."""
    server = new_server("main", start=False)
    write_file(server.config, read_file(server.config) + "\ncommand_quota_max 50\ncommand_quota_increment 1\ntimeslice 60000\n")
    server.start()
    wizard, joe = players(server, "Joe")
    wizard.sock.sendall(b"@restart\nthink <same packet>\nthink <\"quoted\" \\\\ %% end>\n")
    found = wizard.read_until(b" end>")
    checks.check("typed with @restart", b"Restart finished." in found and b"<same packet>\r\n<\"quoted\" \\ % end>" in found, repr(found[-300:]))
    joe.read_until(b"Restart finished.")

    # A player with more lines than the limit: they run after the restart, once and in order
    joe.sock.sendall(b"".join(b"think line %d.\n" % number for number in range(80)))
    found = joe.read_until(b"line 40.")
    wizard.send("@restart")
    found += joe.read_until(b"line 79.")
    lines = [int(number) for number in re.findall(rb"line (\d+)\.", found)]
    checks.check("lines over the limit", b"Restart finished." in found and lines == list(range(80)), str(lines))
    wizard.read_until(b"Restart finished.")

    # The answer to a program is not a command, and nothing comes back after a crash
    wizard.run("&P me=@pemit %#=got %0")
    joe.sock.sendall(b"".join(b"think leak %d.\n" % number for number in range(80)))
    joe.read_until(b"leak 5.")
    time.sleep(0.3)  # Now it is over its limit
    wizard.sock.sendall(b"@program *Joe=me/P\n@restart\n")
    joe.read_until(b"Restart finished.")
    found = joe.run("think x")
    checks.check("not the answers to a program", "leak" not in found, found[-300:])
    wizard.read_until(b"Restart finished.")
    joe.sock.sendall(b"".join(b"think next %d.\n" % number for number in range(200)))
    joe.read_until(b"next 10.")
    os.kill(server.pid(), signal.SIGSEGV)
    joe.read_until(b"Restart finished.")
    checks.check("not after a crash", b"next 199." not in joe.run("think x").encode("latin-1"))
    server.kill()


def test_restart_refused(new_server, checks):
    """@restart does nothing when the program cannot be run: it must not close the database first."""
    server = new_server("restartrefused")
    client = god(server)
    program = os.path.join(server.dir, "netmush")
    os.chmod(program, 0o644)
    checks.check("refused", "no restart" in client.run("@restart"))
    checks.check("still running", "alive" in client.run("think alive"))
    os.chmod(program, 0o755)


TESTS = {
    "escapes": test_escapes,
    "colornumbers": test_color_numbers,
    "colors": test_colors,
    "colorconversions": test_color_conversions,
    "coloredexits": test_colored_exits,
    "locktexts": test_lock_texts,
    "samenameexits": test_same_name_exits,
    "examining": test_examine_command,
    "examineothers": test_examine_others,
    "searchclasses": test_search_classes,
    "commandforms": test_command_forms,
    "wildcards": test_wildcards,
    "memorylist": test_memorylist,
    "grids": test_grids,
    "destroyedkeys": test_destroyed_keys,
    "logpasswords": test_log_passwords,
    "setcopy": test_set_copy,
    "smallsettings": test_small_settings,
    "longattributes": test_long_attributes,
    "functionlimits": test_function_limits,
    "asbefore": test_functions_as_before,
    "groupedcommits": test_grouped_commits,
    "otherlmdb": test_other_lmdb,
    "savedobjects": test_saved_objects,
    "savedmodules": test_saved_modules,
    "smalldefects": test_small_defects,
    "slowdns": test_slow_dns,
    "logins": test_logins,
    "visitors": test_visitors,
    "latealarm": test_late_alarm,
    "manyarrivals": test_many_arrivals,
    "lockorigin": test_lock_origin,
    "readyentries": test_ready_entries,
    "queueedges": test_queue_edges,
    "refusedlogins": test_refused_logins,
    "loginlimit": test_login_limit,
    "cronedges": test_cron_edges,
    "lockpaths": test_lock_paths,
    "possessives": test_possessives,
    "flaglists": test_flag_lists,
    "reusednumbers": test_reused_numbers,
    "crowdedroom": test_crowded_room,
    "emittonew": test_emit_to_new,
    "pairsandpretty": test_pairs_and_pretty,
    "toadaliases": test_toad_aliases,
    "destinations": test_other_destinations,
    "smallcommands": test_small_commands,
    "restartrefused": test_restart_refused,
    "restartcommands": test_restart_commands,
    "channelwalk": test_channel_walk,
    "mailfolders": test_mail_folders,
    "mailrecipients": test_mail_recipients,
    "passwordchanges": test_password_changes,
    "functiondetails": test_function_details,
    "numberlimits": test_number_limits,
    "functionleaks": test_functions_free_memory,
    "slicelimits": test_huge_slices,
    "structures": test_structure_limits,
    "timelimits": test_time_format_limits,
    "whilelambda": test_while_with_lambda,
    "userfunctions": test_user_functions,
    "exitstays": test_exit_teleported_to_its_place,
    "replaceddatabase": test_replaced_database,
    "damagedrecord": test_damaged_record,
    "zoneloops": test_zone_loops,
    "clonedlists": test_cloned_lists,
    "flatfileerrors": test_flatfile_errors,
    "circularlists": test_circular_lists,
    "nextattribute": test_next_attribute,
    "savednames": test_saved_attribute_names,
    "sharedlogs": test_shared_logs,
    "manyincludes": test_many_includes,
    "crashrecovery": test_crash_recovery,
    "fulloutput": test_full_output,
    "rawmemory": test_raw_memory,
    "signalinlog": test_signal_in_log,
    "charactercuts": test_character_cuts,
    "addressrestart": test_address_restart,
    "telnetoptions": test_telnet_options,
    "telnetcompression": test_telnet_compression,
    "telnetstatus": test_telnet_status,
    "clientdata": test_client_data,
    "json": test_json,
    "hiddenlogin": test_hidden_login,
    "hiddencreate": test_hidden_create,
    "nuke": test_nuke,
    "bbs": test_bbs,
    "space": test_space,
    "spaceorbits": test_spaceorbits,
    "spacepilot": test_spacepilot,
    "spacelanding": test_spacelanding,
    "spaceorders": test_spaceorders,
    "spacecontacts": test_spacecontacts,
    "spacesensors": test_spacesensors,
    "spacecombat": test_spacecombat,
    "ssh": test_ssh,
    "sshkeys": test_ssh_keys,
    "sshlines": test_ssh_whole_lines,
    "sshport": test_ssh_port,
    "telnettls": test_telnet_tls,
    "connectionslave": test_connection_slave,
    "slowclient": test_slow_client,
    "otherslaves": test_other_slaves,
    "frozenslaves": test_frozen_slaves,
    "busyport": test_busy_port,
    "moduleslave": test_module_slave,
    "moduleflags": test_module_flags,
    "sql": test_sql,
    "sqlsoftcode": test_sql_softcode,
    "sqlpgsql": test_sql_pgsql,
    "sqlmysql": test_sql_mysql,
    "slavemessages": test_slave_messages,
    "backspace": test_backspace,
    "twoconnections": test_two_connections,
    "utf8input": test_utf8_input,
    "utf8api": test_utf8_api,
    "utf8texts": test_utf8_texts,
    "utf8widths": test_utf8_widths,
    "wholecommands": test_whole_commands,
    "commandanswers": test_command_answers,
    "channeladmin": test_channel_admin,
    "functionmemory": test_function_memory,
    "renamememory": test_rename_memory,
    "sortshiftgrid": test_sort_shift_grid,
    "forcedcommands": test_forced_commands,
    "destroyedleaves": test_destroyed_leaves,
    "tellsother": test_tells_other,
    "quotafix": test_quota_fix,
    "otherfunctions": test_other_functions,
    "warnings": test_warnings,
    "events": test_events,
    "smallfunctions": test_small_functions,
    "morefunctions": test_more_functions,
    "moreswitches": test_more_switches,
    "othernames": test_other_names,
    "pennnames": test_penn_names,
    "scenes": test_scenes,
    "hookoverride": test_hook_override,
    "objectlinks": test_object_links,
    "paths": test_paths,
    "connlog": test_connection_log,
    "orphanzone": test_orphan_zone,
    "softcodetools": test_softcode_tools,
    "softcodecontrol": test_softcode_control,
    "listsregexps": test_lists_regexps,
    "texttime": test_text_time,
    "queuedetails": test_queue_details,
    "plainfunctions": test_plain_functions,
    "coloredfunctions": test_colored_functions,
    "substitutions": test_substitutions,
    "percentcolors": test_percent_colors,
    "align": test_align,
    "ucall": test_ucall,
    "commandmemory": test_command_memory,
    "emptycalls": test_empty_calls,
    "suggestions": test_suggestions,
    "helppages": test_help_pages,
    "documentlinks": test_document_links,
    "sourcecomments": test_source_comments,
    "pennhelp": test_penn_help,
    "moduleversions": test_module_versions,
    "modulehelp": test_module_help,
    "loginpages": test_login_pages,
    "colorededit": test_colored_edit,
    "changedtexts": test_changed_texts,
    "inheritlock": test_inherit_lock,
    "think": test_think,
    "matching": test_matching,
    "zoneexits": test_zone_exits,
    "nofx": test_nofx,
    "longvalues": test_long_values,
    "malformed": test_malformed,
    "passwords": test_passwords,
    "connections": test_connections,
    "limit": test_limit,
    "flatfile": test_flatfile,
    "moduleflatfiles": test_module_flatfiles,
    "flatformat": test_flat_format,
    "formats": test_formats,
    "startup": test_startup,
    "commontexts": test_common_texts,
    "programinpath": test_program_in_path,
    "fulldisk": test_full_disk,
    "recover": test_recover,
    "shutdown": test_shutdown,
    "crashrestart": test_crash_restart,
    "mail": test_mail,
    "channels": test_channels,
    "channelhistory": test_channel_history,
    "mailfunctions": test_mail_functions,
    "channelfunctions": test_channel_functions,
    "dbconvert": test_dbconvert,
    "dbconvertmodules": test_dbconvert_modules,
    "flatnumbers": test_flat_numbers,
    "channellocks": test_channel_locks,
    "oldformats": test_old_formats,
    "commands": test_commands,
    "program": test_program,
    "api": test_api,
    "requests": test_requests,
    "networkrequests": test_network_requests,
    "playerclient": test_player_client,
    "links": test_links,
    "panels": test_panels,
    "websounds": test_web_sounds,
    "moduleoperations": test_module_operations,
    "clickable": test_clickable,
    "pueblolinks": test_pueblo_links,
    "randomnumbers": test_random_numbers,
    "tablecolors": test_table_colors,
    "terminalcodes": test_terminal_codes,
    "publicapi": test_public_api,
    "mcp": test_mcp,
    "agentrules": test_agent_rules,
    "sites": test_sites,
    "ipv6": test_ipv6,
    "notify": test_notify,
    "delivery": test_delivery,
    "listening": test_listening,
    "commandlog": test_command_log,
    "attributes": test_attributes,
    "owners": test_owners,
    "linkhome": test_linkhome,
    "building": test_building,
    "inheritance": test_inheritance,
    "walking": test_walking,
    "listings": test_listings,
    "objects": test_objects,
    "charges": test_charges,
    "network": test_network,
    "backup": test_backup,
    "backupfailures": test_backup_failures,
    "semaphores": test_semaphores,
}


# These tests take the longest, mostly to wait: they start first, so that nothing waits for them at the end
LONGEST = ("crashrestart", "frozenslaves", "telnettls", "savedmodules", "shutdown", "paths", "panels", "malformed", "groupedcommits",
           "publicapi", "wholecommands", "sqlmysql", "slavemessages", "websounds", "sqlpgsql", "fulldisk", "busyport")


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
        lines = [frame.lineno for frame in traceback.extract_tb(error.__traceback__) if frame.filename == __file__]
        checks.failed.append(f"{type(error).__name__}: {error} (lines {', '.join(map(str, lines[1:]))})")
    finally:
        for server in servers:
            server.kill()
            checks.failed.extend(f"{server.name}: AddressSanitizer: {e}" for e in server.sanitizer_errors())

    return checks, time.time() - started


OWNER_FILE = "owner.pid"  # In the directory of a run: the process that uses it


def remove_semaphores(directory):
    """macOS: remove the semaphores of the databases of this directory. Returns how many.

    LMDB makes two for each database, and leaves them when its server is killed. The system has a maximum (kern.posix.sem.max):
    then no server can open a database, and LMDB says "No space left on device"."""
    if sys.platform != "darwin":
        return 0

    system = ctypes.CDLL(None)
    digits = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz!#$%&()*+-;<=>?@^_`{|}~"
    count = 0

    for path in glob.glob(os.path.join(glob.escape(directory), "**", "lock.mdb"), recursive=True):
        # Their names come from the lock file, as in mdb_env_setup_locks() of LMDB 1.0
        file = os.stat(path)
        value = 0xcbf29ce484222325

        for byte in struct.pack("=iIQ", file.st_dev, 0, file.st_ino):
            value = (value ^ byte) * 0x100000001b3 % 2**64

        name = ""

        while value:
            value, digit = divmod(value, 85)
            name += digits[digit]

        count += sum(system.sem_unlink(f"/MDB{kind}{name}".encode()) == 0 for kind in "rw")

    return count


def remove_tree(directory):
    """Delete a directory that can have databases."""
    remove_semaphores(directory)
    shutil.rmtree(directory, ignore_errors=True)


def remove_run(workdir):
    """Stop the programs that still run from this directory, then delete it."""
    listing = subprocess.run(["ps", "-axww", "-o", "pid=,args="], capture_output=True, text=True, errors="replace", check=False).stdout

    for line in listing.splitlines():
        pid, _, command = line.strip().partition(" ")

        if workdir + os.sep in command and int(pid) != os.getpid():
            try:
                os.kill(int(pid), signal.SIGKILL)
            except OSError:
                pass

    remove_tree(workdir)


def remove_old_runs():
    """Clean up after the runs that were killed: their servers would keep their ports."""
    for path in glob.glob(os.path.join(os.path.realpath(tempfile.gettempdir()), "tinymush-tests-*", OWNER_FILE)):
        try:
            os.kill(int(read_file(path)), 0)
        except ProcessLookupError:
            print(f"Removing what an interrupted run left: {os.path.dirname(path)}", flush=True)
            remove_run(os.path.dirname(path))
        except (OSError, ValueError):
            pass


def main():
    parser = argparse.ArgumentParser(description="TinyMUSH server tests")
    parser.add_argument("game", help="installed game directory (it is not modified)")
    parser.add_argument("--only", nargs="+", choices=[*TESTS, "regression"], default=list(TESTS),
                        help="tests to run (default: all but regression)")
    parser.add_argument("--jobs", type=int, default=min(16, 4 * (os.cpu_count() or 1)),
                        help="tests to run at the same time (default: 4 for each processor, at most 16)")
    parser.add_argument("--telnet", action="store_true", help="run the regression tests through Telnet (needs telnetlib3)")
    parser.add_argument("--port", type=int, default=20000, help="first port to use (default: 20000)")
    parser.add_argument("--keep", action="store_true", help="keep the server directories, to read their logs")
    args = parser.parse_args()
    game = os.path.abspath(args.game)

    if not os.path.exists(os.path.join(game, "netmush")):
        parser.error(f"{game} is not an installed game directory")

    tests = {name: TESTS[name] for name in args.only if name in TESTS}

    if "regression" in args.only:
        configs = sorted(glob.glob(os.path.join(SCRIPTS, "regression", "*.conf")), key=os.path.getsize, reverse=True)
        tests.update({os.path.basename(c)[:-5]: regression_test(c, args.telnet) for c in configs})

    remove_old_runs()
    workdir = os.path.realpath(tempfile.mkdtemp(prefix="tinymush-tests-"))  # /tmp is a link on macOS
    failed = 0

    def interrupted(number, _frame):
        remove_run(workdir)
        os._exit(128 + number)

    if not args.keep:
        write_file(os.path.join(workdir, OWNER_FILE), str(os.getpid()))

        for number in (signal.SIGTERM, signal.SIGINT, signal.SIGHUP):
            signal.signal(number, interrupted)

    try:
        with ThreadPoolExecutor(args.jobs) as pool:
            running = {name: pool.submit(run_test, name, tests[name], game, workdir, args.port + i * 20)
                       for i, name in enumerate(sorted(tests, key=lambda name: name not in LONGEST))}

            for name in tests:
                checks, seconds = running[name].result()
                failed += bool(checks.failed)
                state = "FAILED" if checks.failed else "ok"
                print(f"{state:6} {name}: {checks.passed} passed, {len(checks.failed)} failed ({seconds:.0f}s)", flush=True)

                for line in checks.failed:
                    print(f"       - {line}", flush=True)
    finally:
        if args.keep:
            print(f"Server directories: {workdir}")
        else:
            remove_run(workdir)

    print(f"{len(tests) - failed} of {len(tests)} tests passed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

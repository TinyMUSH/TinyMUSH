#!/usr/bin/env python3
"""Convert a flatfile of TinyMUSH 4 into one of TinyMUX, PennMUSH or RhostMUSH.

    python3 scripts/export_flatfile.py {tinymux|pennmush|rhostmush} game.FLAT new.flat [--channels FILE] [--mail FILE]

The original files are only read. What has no equivalent is listed at the end: see docs/CONVERTING.md. Any Python since
3.8 is enough, without other modules. The names and the numbers of the other servers are in import_flatfile.py, which does
the opposite and must be in the same directory. It also says with whose work the formats were studied: thanks to them.
"""

import argparse
import calendar
import hashlib
import os
import re
import secrets
import sys
import time
import unicodedata
import zlib

import import_flatfile as other
from import_flatfile import Channel, Game, ImportFailure, LockFailure, LockParser, NEVER, Object, Reader, Report, lock_text, one_line, pairs, to_text

ESCAPE = re.compile("\x1b\\[([0-9;]*)m")

# Attributes about a connection or a command that is not finished: another server has no use for them
INTERNAL = """
ACLIENTDATA BUILDWARNINGS DESTROYER LASTPAGE LOGINDATA MAILCURF MAILFLAGS MAILFOLDERS MAILMSG MAILSUB MAILSUCC MAILTO NEWOBJS PAGEGROUP PROGCMD
""".split()
# Attributes of the other servers that softcode cannot set there: an attribute of the players with this name must have another one
MUX_PROTECTED = "GETLOCK MAILLOCK VISIBLELOCK PRIVS MONIKER REASON CMDCHECK IDLETIMEOUT RLEVEL VLIST STRUCT LASTWHISPER PRONOUN GMCP PROTECTNAME".split()
PENN_PROTECTED = """
ADESTROY COMMENT FOLLOWERS FOLLOWING LASTFAILED LASTLOGOUT LASTPAGED MAILCURF MAILFILTERS MAILFOLDERS MAILQUOTA MONIKER QUEUE SEMAPHORE XYXXY
""".split()
RHOST_PROTECTED = """
ALTNAME AUTOREG BADSITE BCCMAIL CHANNELS CMDCHECK CONNINFO CONNRECORD CREATEDSTAMP DESTVATTRMAX EMAIL FLAGLEVEL GOODSITE GUILD IDENT INVTYPE LAMBDA
LASTCREATE LASTWHISPER LQUOTA LSTCMDS MAILCURRENT MAILPASS MAILSCUR MAILSET MAILSIG MAILSMAX MAILTIME MODIFIEDSTAMP MQUOTA PAYLIM PROGBUFFER
PROGPROMPT PROGPROMPTBUFFER PROTECTNAME RACE RECEIVELIM RECTIME RETURNPAGE RLEVEL RSRVDESC2 SAVESENDMAIL SPAMPROTECT TEMPBUFFER TOTCHARIN TOTCHAROUT
TOTCMDS TQUOTA WIREFUNCEVAL WIREQUEUEMAX ZONETOLOCK ZONEWIZLOCK
""".split()

# Flags that the server or another flag gives, or that only change what a client shows
SILENT_FLAGS = """
GOING CONNECTED HAS_DAILY HAS_STARTUP HAS_FORWARDLIST HAS_LISTEN HAS_PROPDIR HAS_REDIRECT HAS_DARKLOCK SPEECHMOD COMMANDS WATCHER CONTROL_OK ZONE
COLOR256 COLOR24BIT COST PRESENCE NOBLEED HTML HEAD
""".split()
ATTR_SILENT = {"ignore", "is_lock", "internal", "structure", "default", "deleted", "now", "rmatch", "no_name"}

# PennMUSH writes the flags of its own attributes on each object. These are not only 'no_command prefixmatch'
PENN_DEFAULTS = {
    "DESCRIBE": "no_command visual prefixmatch public nearby", "SEX": "no_command visual prefixmatch", "ALIAS": "no_command visual prefixmatch",
    "LAST": "no_clone wizard visual locked prefixmatch", "LASTSITE": "no_clone wizard locked prefixmatch", "LASTIP": "no_clone wizard locked prefixmatch",
    "XYXXY": "no_command no_clone wizard locked internal", "RQUOTA": "mortal_dark locked", "FORWARDLIST": "no_command no_inherit prefixmatch",
    "COMMENT": "no_command no_clone wizard mortal_dark prefixmatch", "SEMAPHORE": "no_inherit no_clone locked", "AMAIL": "wizard prefixmatch",
}
ACCESS = {"wizard", "god", "hidden", "dark", "visual", "locked", "no_inherit"}


def inverse(words):
    """name: number, from the number=name words of the importer. The first number has the priority"""
    result = {}

    for number, name in pairs(words, True).items():
        result.setdefault(name.upper(), number)

    return result


# ---------------------------------------------------------------- Colors

class Paint:
    """Styles, and colors: None, one of the 256 colors, or red, green and blue"""

    def __init__(self):
        self.styles, self.fg, self.bg = "", None, None

    def key(self):
        return self.styles, self.fg, self.bg

    def __bool__(self):
        return any(k not in ("", None) for k in self.key())

    def apply(self, codes):
        """Follow the numbers of an escape sequence"""
        numbers = [int(n or 0) for n in codes.split(";")]

        while numbers:
            n = numbers.pop(0)

            if n == 0:
                self.__init__()
            elif n in (1, 4, 5, 7):
                style = {1: "h", 4: "u", 5: "f", 7: "i"}[n]
                self.styles += "" if style in self.styles else style
            elif n in (22, 24, 25, 27):
                self.styles = self.styles.replace({22: "h", 24: "u", 25: "f", 27: "i"}[n], "")
            elif n in (38, 48):
                side, kind = "fg" if n == 38 else "bg", numbers.pop(0) if numbers else 0
                size = {5: 1, 2: 3}.get(kind, 0)
                value, numbers = numbers[:size], numbers[size:]

                if size and len(value) == size:
                    setattr(self, side, value[0] & 0xFF if size == 1 else tuple(v & 0xFF for v in value))
            elif 30 <= n <= 37 or 90 <= n <= 97:
                self.fg = n % 10 + (8 if n >= 90 else 0)
            elif 40 <= n <= 47 or 100 <= n <= 107:
                self.bg = n % 10 + (8 if n >= 100 else 0)
            elif n in (39, 49):
                setattr(self, "fg" if n == 39 else "bg", None)


def runs(text):
    """The parts of a text that have the same colors"""
    paint, i = Paint(), 0

    for found in ESCAPE.finditer(text):
        if found.start() > i:
            yield paint, text[i:found.start()]

        paint.apply(found.group(1))
        i = found.end()

    if i < len(text):
        yield paint, text[i:]


def plain(text):
    return ESCAPE.sub("", text)


def rgb(color):
    return color if isinstance(color, tuple) else tuple(other.palette(color))


def html(color):
    return "#%02x%02x%02x" % rgb(color)


def nearest(color):
    """The closest of the 240 colors of xterm that never change"""
    return min(range(16, 256), key=lambda n: sum((a - b) ** 2 for a, b in zip(other.palette(n), color)))


def named_color(word):
    """The color between < and > in softcode, or None"""
    word = word.strip()
    found = re.fullmatch(r"#([0-9A-Fa-f]{3}|[0-9A-Fa-f]{6})", word)

    if found:
        digits = found.group(1) if len(found.group(1)) == 6 else "".join(c * 2 for c in found.group(1))
    elif re.fullmatch(r"\d+", word):
        return int(word) if int(word) < 256 else None
    elif re.fullmatch(r"\d+[ ,]+\d+[ ,]+\d+", word):
        values = tuple(map(int, re.split("[ ,]+", word)))
        return values if max(values) < 256 else None
    else:
        digits = pairs(other.COLORS).get(word.lower().replace(" ", ""))

    return tuple(int(digits[i:i + 2], 16) for i in (0, 2, 4)) if digits else None


# What softcode must not change in: escaped characters, and registers or variables whose name can be a letter of a color
SKIP = r"(?s)(\\.|%%|%[qQvViIjJ=_](?:<[^>]*>|.))"
COLOR_CODE = SKIP + r"|%[xX](\+?)(<[^<>]*>)?(?:/(<[^<>]*>))?"


# ---------------------------------------------------------------- Passwords

def crypt_sha512(password, salt):
    """The method 6 of crypt(), as its specification describes it: Python has no crypt() since 3.13"""
    key, seed = password.encode(), salt.encode()
    alternate = hashlib.sha512(key + seed + key).digest()
    data = key + seed + (alternate * (len(key) // 64 + 1))[:len(key)]
    n = len(key)

    while n:
        data += alternate if n & 1 else key
        n >>= 1

    digest = hashlib.sha512(data).digest()
    p = (hashlib.sha512(key * len(key)).digest() * (len(key) // 64 + 1))[:len(key)]
    s = (hashlib.sha512(seed * (16 + digest[0])).digest() * (len(seed) // 64 + 1))[:len(seed)]

    for i in range(5000):
        digest = hashlib.sha512((p if i & 1 else digest) + (s if i % 3 else b"") + (p if i % 7 else b"") + (digest if i & 1 else p)).digest()

    letters, text = "./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz", ""
    a, b, c = 0, 21, 42

    for _ in range(21):
        value = digest[a] << 16 | digest[b] << 8 | digest[c]
        text += "".join(letters[value >> shift & 63] for shift in (0, 6, 12, 18))
        a, b, c = b + 1, c + 1, a + 1

    return f"$6${salt}${text}{letters[digest[63] & 63]}{letters[digest[63] >> 6]}"


def crypt_penn(password):
    salt = secrets.token_hex(1)
    return f"2:sha512:{salt}{hashlib.sha512((salt + password).encode()).hexdigest()}:{int(time.time())}"


# ---------------------------------------------------------------- Our files

def lines_of(path, first):
    """The text of one of our flatfiles, after its checksum was verified"""
    with open(path, "rb") as f:
        data = f.read()

    if not data.startswith(first):
        raise ImportFailure(f"{path} is not a flatfile of TinyMUSH 4. In the game, @dump/flatfile writes one in the directory of the backups")

    place = data.rfind(b"\n+END") + 1
    found = re.fullmatch(rb"\+END(?: (\d+) ([0-9a-f]{8}))?\n?", data[place:]) if place else None

    if not found:
        raise ImportFailure(f"{path} is not complete")

    if found.group(1) and (int(found.group(1)) != place or int(found.group(2), 16) != zlib.crc32(data[:place])):
        raise ImportFailure(f"{path} was changed or damaged. If you changed it, replace its last line with +END")

    return data[:place]


def unquoted(data):
    """A text between quotes, and what follows it"""
    names = {b"n": b"\n", b"r": b"\r", b"t": b"\t", b"e": b"\x1b"}
    found = re.match(rb'"((?:[^"\\]|\\.)*)"', data)

    if not found:
        raise ImportFailure(f"a text was expected, not {to_text(data[:40])!r}")

    text = re.sub(rb"\\(x[0-9A-Fa-f]{2}|.)", lambda m: bytes([int(m.group(1)[1:], 16)]) if len(m.group(1)) > 1 else names.get(m.group(1), m.group(1)), found.group(1))
    return to_text(text), data[found.end():]


def read_game(path, game):
    """The database: see docs/Code/FLATFILE_FORMAT.md"""
    header, _, body = lines_of(path, b"+TINYMUSH-DATABASE").partition(b"\n+ATTRIBUTES\n")

    if header.split(b"\n")[0] != b"+TINYMUSH-DATABASE 1" or b"\ncharset " in header and not re.search(rb"\ncharset (legacy|utf-8) *(\n|$)", header):
        raise ImportFailure("this version of the format is not known")

    found = re.search(rb"\nrecord-players (\d+)", header)
    game.record_players = int(found.group(1)) if found else 0
    names, obj, kind, number = {}, None, None, 0

    for line in body.split(b"\n"):
        word, _, rest = line.partition(b" ")

        if not line or line[:1] == b"+":
            continue

        if word == b"attribute":
            number, _, rest = rest.partition(b" ")
            name, rest = unquoted(rest)
            names[int(number)] = name
            game.definitions[name.upper()] = (int(number), name, [f for f in to_text(rest).strip().split(",") if f])
        elif word == b"object":
            obj, number = None, int(rest)
        elif word == b"type":
            kind = to_text(rest)
        elif word == b"name":
            obj = Object(number, "thing" if kind == "zone" else kind, unquoted(rest)[0])

            if kind != "garbage":
                game.objects[number] = obj
        elif word == b"end":
            obj = None
        elif line[:1] == b"&":
            found = re.match(rb'&([^" ]+)((?: [\w-]+=[^" ]*)*) ', line)
            name, text = to_text(found.group(1)), unquoted(line[found.end():])[0]
            details = dict(part.split("=", 1) for part in to_text(found.group(2)).split())

            if re.fullmatch(r"#\d+", name) and int(name[1:]) in names:
                name = names[int(name[1:])]
            elif re.fullmatch(r"#\d+", name):
                game.report.add("Attributes without a name, removed", f"{obj}/{name}")
                continue

            obj.attributes[name.upper()] = (name, int(details["owner"]) if "owner" in details else None, [f for f in details.get("flags", "").split(",") if f], text)
        elif word in (b"flags", b"powers"):
            setattr(obj, to_text(word), to_text(rest).split())
        elif word in (b"accessed", b"modified", b"created"):
            setattr(obj, to_text(word), seconds(to_text(rest)))
        else:
            setattr(obj, to_text(word), int(rest))

    if 0 not in game.objects or 1 not in game.objects:
        raise ImportFailure("the object #0 or the player #1 is missing")


def seconds(text):
    if text.isdigit():
        return int(text)

    found = re.fullmatch(r"(\d+)-(\d+)-(\d+)T(\d+):(\d+):(\d+)Z", text)
    return calendar.timegm((*map(int, found.groups()), 0, 0, 0)) if found else None


class OurLock(LockParser):
    """One of our locks. In the file of the channels, the numbers have no '#', and a condition ends with its line"""

    def condition(self, word):
        if re.fullmatch(r"\d+", word):
            return ("is", int(word))

        found = re.fullmatch(r"(?s)([^:/]+)([:/])(.*)", word)

        if not found:
            raise LockFailure

        return ("attr" if found.group(2) == ":" else "eval", self.attribute(found.group(1).strip()), found.group(3).strip("\n"))

    def one(self):
        # +(#1), and +1 or +(1) in the file of the channels
        found = re.compile(r"\s*([=+$@])(?:\(#?(\d+)\)|#?(\d+)(?![\w:/]))").match(self.text, self.i)

        if found:
            self.i = found.end()
            return {"=": "same", "+": "carry", "$": "owner", "@": "lock"}[found.group(1)], int(found.group(2) or found.group(3))

        return super().one()


# ---------------------------------------------------------------- What the three servers have in common

class Exporter:
    NAME = ""
    MAX_TEXT = 0
    PROTECTED = ()
    LOCKS = {}                          # Ours: theirs

    def __init__(self, game, options):
        self.game, self.report, self.options = game, game.report, options
        self.renamed, self.passwords = {}, []
        self.zones = {o.zone for o in game.objects.values() if o.zone in game.objects}
        self.reserved = set()           # Names of its own attributes that some of ours use

    def text(self, text, place):
        """The colors, and the characters that this server can have"""
        raise NotImplementedError

    def softcode(self, text, place):
        raise NotImplementedError

    def attribute_name(self, name):
        """The name there of one of our attributes, in capitals"""
        raise NotImplementedError

    def user_name(self, name):
        """The name there of an attribute of the players"""
        old = name.upper()

        if old not in self.renamed:
            new = self.valid_name(old)
            new = "EXPORTED_" + new if new in self.PROTECTED or new.endswith("LOCK") and new in map(str.upper, self.LOCKS.values()) else new
            taken, base, n = set(self.renamed.values()), new, 1

            while base in taken or base in self.reserved or base != old and base in self.game.definitions:
                n += 1
                base = f"{new}_{n}"

            if base != old:
                self.report.add(f"Attributes renamed, because {self.NAME} has one of this name, or does not accept it. Their softcode must be corrected", f"{old} -> {base}")

            self.renamed[old] = base

        return self.renamed[old]

    def valid_name(self, name):
        return name

    def cut(self, text, place, size):
        """A text of the size that the server can have"""
        if size(text) <= self.MAX_TEXT:
            return text

        self.report.add(f"Attributes cut, because {self.NAME} has at most {self.MAX_TEXT} bytes", place)

        while size(text) > self.MAX_TEXT:
            text = text[:len(text) - max(1, (size(text) - self.MAX_TEXT) // 4)]

        return text

    def tree(self, text, place):
        """The tree of one of our locks. A lock that cannot be read lets nobody pass"""
        try:
            return OurLock(text, self.attribute_name, None).parse()
        except LockFailure:
            self.report.add("Locks that could not be read: they are closed for all but the wizards. Set them again", place)
            return NEVER

    def lock(self, tree):
        return lock_text(tree)

    def password(self, obj):
        """What the server can check, or a new one"""
        found = obj.attributes.get("*PASSWORD")

        if not found:
            self.report.add("PLAYERS WITHOUT A PASSWORD: anybody can connect to them", f"{plain(obj.name)} ({obj})")
            return None

        if self.known_password(found[3]):
            return found[3]

        password = "".join(secrets.choice("abcdefghijkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789") for _ in range(12))

        if found[3][:1] == "*":
            self.report.add("Players who could not connect: they still cannot. @newpassword opens them", f"{plain(obj.name)} ({obj})")
        else:
            self.passwords.append((obj.number, plain(obj.name), password))

        return self.new_password(password)

    @staticmethod
    def new_password(password):
        return crypt_sha512(password, secrets.token_hex(8))

    def zone_locks(self):
        """In our zones, only the objects that are CONTROL_OK obey the ControlLock. The others do not have this flag"""
        for zone in self.zones:
            if "CONTROLLOCK" in self.game.objects[zone].attributes:
                for obj in self.game.objects.values():
                    if obj.zone == zone and "CONTROL_OK" not in obj.flags and obj.kind != "player":
                        self.report.add(f"OBJECTS THAT ARE NOT CONTROL_OK: {self.NAME} has no such flag, so who passes the lock of their zone now controls them", str(obj))

    def flag_words(self, obj, words, silent=SILENT_FLAGS):
        """The bits of the flags, for the servers that have words of bits"""
        result = [0] * len(words)

        for name in obj.flags:
            name = name.upper()

            for i, known in enumerate(words):
                if name in known:
                    result[i] |= known[name]
                    break
            else:
                if name not in silent:
                    self.report.add(f"Flags without equivalent, removed: {name}", str(obj))

        return result

    def attributes(self, obj):
        """The attributes to write: name here, owner, flags, text"""
        for name, owner, flags, text in obj.attributes.values():
            key = name.upper()

            if key in INTERNAL or key == "*PASSWORD" or key.startswith("*"):
                continue

            yield key, obj.owner if owner is None else owner, flags, text

    def lost_lock(self, obj, name):
        self.report.add(f"Locks without equivalent, removed: {name}", str(obj))

    def is_lock(self, key):
        return key.endswith("LOCK") and key not in self.game.definitions

    def signed(self, value):
        return value - (1 << 32) if value & 0x80000000 else value

    def quota(self, text):
        found = re.match(r"-?\d+", text)
        return found.group(0) if found else "0"


def their_date(when):
    """A date as the servers that descend from TinyMUSH 2 write it, in the time zone of this computer"""
    when = time.localtime(when)
    days = "Mon Tue Wed Thu Fri Sat Sun".split()
    return f"{days[when.tm_wday]} {other.MONTHS[when.tm_mon - 1]} {when.tm_mday:02d} {when.tm_hour:02d}:{when.tm_min:02d}:{when.tm_sec:02d} {when.tm_year}"


# ---------------------------------------------------------------- TinyMUX

class ToMux(Exporter):
    NAME = "TinyMUX"
    MAX_TEXT = 32768 - 64
    PROTECTED = MUX_PROTECTED
    FLAGS = [inverse(words) for words in (other.WORD1, other.WORD2, other.WORD3)]
    POWERS = inverse(other.MUX_POWERS)
    ATTR_FLAGS = inverse(other.ATTR_FLAGS)
    CREATED, MODIFIED = 218, 219

    def __init__(self, game, options):
        super().__init__(game, options)
        self.numbers = {name.upper(): number for number, name in self.known_attributes().items()}
        self.user_numbers = {}
        self.reserved = set(self.numbers)

    def known_attributes(self):
        known = {**pairs(other.MUX_SAME, True), **other.MUX_MOVED}
        self.LOCKS = {name: name for name in known.values() if name.endswith("Lock")}
        self.builtin = {name: number for number, name in pairs(other.MUX_OTHER, True).items()}
        return known

    def text(self, text, place=None):
        result, painted = "", False

        for paint, part in runs(text):
            result += "\uf500" if painted else ""
            painted = bool(paint)
            result += "".join(chr({"h": 0xF501, "u": 0xF504, "f": 0xF505, "i": 0xF507}[c]) for c in paint.styles)

            for color, base, side in ((paint.fg, 0xF600, 0xF0000), (paint.bg, 0xF700, 0xF2000)):
                if isinstance(color, tuple):
                    r, g, b = color
                    result += chr(base + nearest(color)) + chr(side | (r >> 4) << 8 | g) + chr(side | 0x1000 | (r & 15) << 8 | b)
                elif color is not None:
                    result += chr(base + color)

            result += part

        return result + ("\uf500" if painted else "")

    LETTER = "%x"

    def softcode(self, text, place):
        def change(found):
            if found.group(1):
                return found.group(1)

            if found.group(0)[1] in "cCmM":
                return "%x" if self.options.c_is_color and found.group(0)[1] in "cC" else "%m"

            colors = [named_color(part[1:-1]) if part else None for part in found.group(3, 4)]

            if not found.group(3) and not found.group(4) and not found.group(2):
                return found.group(0)

            return ("%xh" if found.group(2) else "") + "".join(f"%{letter}<{html(color)}>" for letter, color in zip("xX", colors) if color is not None)

        return re.sub(COLOR_CODE + "|%[cCmM]", change, text)

    @staticmethod
    def known_password(stored):
        return bool(re.match(r"\$(SHA1|1|5|6|2[abxy]|y|7|gy)\$|[12]:\w+:[0-9A-Za-z]+:\d+|XX.{11}$", stored))

    def password(self, obj):
        found = super().password(obj)
        return "$P6H$$" + found if found and re.match(r"[12]:\w+:", found) else found

    def attribute_name(self, name):
        key = name.upper()
        return key if key in self.numbers else self.user_name(name)

    def number(self, name):
        """The number of an attribute of the players, from its name there"""
        if name in self.builtin:
            return self.builtin[name]

        if name not in self.user_numbers:
            self.user_numbers[name] = other.FIRST_USER_ATTR + len(self.user_numbers)

        return self.user_numbers[name]

    def attr_flags(self, flags, place):
        result = 0

        for name in flags:
            if name.upper() in self.ATTR_FLAGS:
                result |= self.ATTR_FLAGS[name.upper()]
            elif name not in ATTR_SILENT and not name.startswith("0x"):
                self.report.add(f"Flags of attributes without equivalent, removed: {name}", place)

        return result

    def zone_control(self, obj, found):
        """The enter lock of a zone tells who controls its objects"""
        control = found.pop("CONTROLLOCK", None)

        if found.pop("ENTERLOCK", None):
            self.report.add("Zones that had an EnterLock: with TinyMUX, this lock tells who controls the objects of the zone. It is now the ControlLock, or none", str(obj))

        if control:
            found["ENTERLOCK"] = control

    def object_attributes(self, obj):
        """The numbers and the texts, with the owner and the flags"""
        found = {}

        for key, owner, flags, text in self.attributes(obj):
            place = f"{obj}/{key}"

            if self.is_lock(key):
                if key not in self.numbers:
                    self.lost_lock(obj, key)
                    continue

                tree = self.tree(text, place)

                if tree is not None:
                    found[key] = (self.numbers[key], None, 0, self.lock(tree))
            elif key in ("QUOTA", "RQUOTA"):
                found[key] = (self.numbers[key], None, 0, self.quota(text))
            else:
                if key in self.numbers:
                    number = self.numbers[key]
                else:
                    number = self.number(self.user_name(key))

                    if key not in self.game.definitions:
                        self.report.add(f"Attributes that do nothing with {self.NAME}. They are kept as attributes of the players", place)

                text = self.cut(self.text(self.softcode(text, place), place), place, lambda t: len(t.encode()))
                found[key] = (number, owner, self.attr_flags(flags, place), text)

        if obj.number in self.zones:
            self.zone_control(obj, found)

        if obj.kind == "player":
            password = self.password(obj)

            if password:
                found["*PASSWORD"] = (5, None, 0, password)

        for number, when in ((self.CREATED, obj.created), (self.MODIFIED, obj.modified)):
            if when:
                found[f"*{number}"] = (number, None, 0, their_date(when))

        return [value for _, value in sorted(found.items(), key=lambda item: item[1][0])]

    def attribute_text(self, obj, owner, flags, text):
        owner = obj.owner if owner is None else owner
        return text if owner == obj.owner and not flags else f"\x01{owner}:{flags}:{text}"

    def flags(self, obj):
        words = self.flag_words(obj, self.FLAGS)
        words[0] |= {"room": 0, "thing": 1, "exit": 2, "player": 3}[obj.kind]

        if obj.kind == "player" and "WATCHER" in obj.flags:
            words[0] |= 0x8000

        if "COMMANDS" not in obj.flags and obj.kind != "exit":
            words[1] |= 0x2000

        powers = [0, 0]

        for name in obj.powers:
            if name == "builder":
                powers[1] |= 1
            elif name.upper() in self.POWERS:
                powers[0] |= self.POWERS[name.upper()]
            else:
                self.report.add(f"Power without equivalent, removed: {name}", str(obj))

        return words + powers

    @staticmethod
    def quoted(text):
        names = {"\n": "\\n", "\r": "\\r", "\t": "\\t", "\x1b": "\\e", '"': '\\"', "\\": "\\\\"}
        return '"' + "".join(names.get(c, c) for c in text) + '"'

    def output(self):
        self.zone_locks()
        body = ""

        for obj in self.game.objects.values():
            name = one_line(obj.name)
            attributes = self.object_attributes(obj)

            if name != plain(name):
                attributes.append((199, None, 0, self.text(name)))

            fields = [obj.location, obj.zone, obj.contents, obj.exits, obj.link, obj.next, obj.owner, obj.parent, obj.money, *map(self.signed, self.flags(obj))]
            body += f"!{obj.number}\n{self.quoted(plain(name))}\n" + "".join(f"{n}\n" for n in fields)
            body += "".join(f">{number}\n{self.quoted(self.attribute_text(obj, owner, flags, text))}\n" for number, owner, flags, text in attributes) + "<\n"

        # The flags of the definitions
        table = "".join(f"+A{number}\n{self.quoted(f'{self.definition(name)}:{name}')}\n" for name, number in self.user_numbers.items())
        head = f"+X996101\n+S{max(self.game.objects) + 1}\n+N{other.FIRST_USER_ATTR + len(self.user_numbers)}\n-R{self.game.record_players}\n"
        return (head + table + body + "***END OF DUMP***\n").encode("utf-8", "replace")

    def definition(self, name):
        for old, (_, _, flags) in self.game.definitions.items():
            if self.renamed.get(old) == name:
                return self.attr_flags(flags, old)

        return 0


# ---------------------------------------------------------------- RhostMUSH

class ToRhost(ToMux):
    NAME = "RhostMUSH"
    MAX_TEXT = 65536 - 64
    PROTECTED = RHOST_PROTECTED
    # ROYALTY and STAFF are not there: the ranks of RhostMUSH that look like them control other objects
    FLAGS = [{name: bit for name, bit in inverse(words.split()).items() if name not in ("ROYALTY", "STAFF")} for words in other.RHOST_WORDS]
    ATTR_FLAGS = inverse(other.RHOST_ATTR_FLAGS)
    CREATED, MODIFIED = 228, 227
    SMALLEST = 4000                     # LBUF_SIZE of RhostMUSH, if nobody chose another one
    COUNCILOR = 3                       # The level of a power that has no condition

    def known_attributes(self):
        known = {number: name for number, name in pairs(other.MUX_SAME, True).items() if number <= 125 and number not in (83, 96, 99)}
        known.update(pairs(other.RHOST_MOVED, True))
        self.LOCKS = {name: name for name in known.values() if name.endswith("Lock")}
        self.builtin = {name: number for number, name in pairs(other.RHOST_OTHER, True).items()}
        return known

    def characters(self, text):
        """RhostMUSH writes the characters that are not ASCII as softcode"""
        return re.sub("[^\0-\x7f]", lambda m: f"%<u{ord(m.group(0)):04x}>", text)

    def text(self, text, place=None):
        result, painted = "", False

        for paint, part in runs(text):
            result += "%xn" if painted else ""
            painted = bool(paint)
            result += "".join(f"%x{c}" for c in paint.styles)

            for color, letter, zero in ((paint.fg, "x", "0x"), (paint.bg, "X", "0X")):
                if isinstance(color, tuple):
                    result += f"%{letter}<{html(color)}>"
                elif color is not None and color < 8:
                    result += "%x" + ("xrgybmcw"[color] if letter == "x" else "XRGYBMCW"[color])
                elif color is not None:
                    result += f"%x{zero}{color:02X}"

            result += part

        text = self.characters(result + ("%xn" if painted else ""))

        if len(text) >= self.SMALLEST:
            size = next(n for n in (8, 16, 32, 64) if len(text) < n * 1024)
            self.report.add(f"Texts of 4000 bytes or more: RhostMUSH must be built with larger buffers (LBUF), of {size} KB at least", place)

        return text

    @staticmethod
    def known_password(stored):
        return bool(re.match(r"\$6\$|XX.{11}$", stored))

    def zone_control(self, obj, found):
        """A zone without a lock would be controlled by everybody"""
        control = found.pop("CONTROLLOCK", None)
        found["ZONEWIZLOCK"] = (188, None, 0, control[3] if control else self.lock(("same", obj.owner)))

    def flags(self, obj):
        words = self.flag_words(obj, self.FLAGS)
        words[0] |= {"room": 0, "thing": 1, "exit": 2, "player": 3}[obj.kind]
        toggles = [0] * 8
        powers = list(obj.powers)

        if "ROYALTY" in obj.flags:
            powers += ["see_all", "expanded_who", "see_queue", "find_unfindable"]
            self.report.add("ROYALTY: it is now some powers, because the councilors of RhostMUSH also control other objects", str(obj))

        if obj.kind == "player" and "WATCHER" in obj.flags:
            words[0] |= 0x8000

        if "COMMANDS" not in obj.flags and obj.kind != "exit":
            words[2] |= 0x8000

        words[3] &= ~0x8                # COMMANDS is the rule here: the flag says something else

        if obj.number in self.zones:
            words[2] |= 0x20

        if "COST" in obj.flags:
            toggles[0] |= 0x100

        if obj.kind == "exit" and obj.location == -2:
            toggles[1] |= 0x8000        # VARIABLE

        for name in powers:
            if name in ("guest", "free_money"):
                words[1] |= {"guest": 0x200000, "free_money": 0x100000}[name]
                continue

            found = False

            for i, known in enumerate(other.RHOST_POWERS):
                for shift, power in pairs(known.split(), True).items():
                    if power == name:
                        toggles[2 + i] |= self.COUNCILOR << shift
                        found = True

            if not found:
                self.report.add(f"Power without equivalent, removed: {name}", str(obj))

        return words + toggles

    @staticmethod
    def raw(text):
        """A newline in a text has a return before it, and a text does not end with one"""
        return re.sub("\r*\n", "\r\n", text).rstrip("\r") + "\n"

    def output(self):
        self.zone_locks()
        members, body = {}, ""

        for obj in self.game.objects.values():
            if obj.zone in self.zones and obj.number not in self.zones:
                members.setdefault(obj.zone, []).append(obj.number)
            elif obj.zone >= 0:
                self.report.add("Zones that are in another zone: they are not there any more", str(obj))

        for obj in self.game.objects.values():
            name = one_line(obj.name)
            attributes = self.object_attributes(obj)
            zones = members.get(obj.number, []) if obj.number in self.zones else [obj.zone] if obj.zone >= 0 else []

            if name != plain(name) or not name.isascii():
                self.report.add("Names with colors or accents: they lost them", plain(name))
                name = unicodedata.normalize("NFKD", plain(name)).encode("ascii", "ignore").decode() or f"Object{obj.number}"

            lock = next((text for number, _, _, text in attributes if number == 42), "")
            attributes = [a for a in attributes if a[0] != 42]
            fields = [obj.owner, obj.parent, obj.money, *map(self.signed, self.flags(obj)), *zones, -1]
            body += f"!{obj.number}\n{name}\n" + "".join(f"{n}\n" for n in (obj.location, obj.contents, obj.exits, obj.link, obj.next))
            body += self.header_lock(lock) + "\n" + "".join(f"{n}\n" for n in fields)
            body += "".join(f">{number}\n{self.raw(self.attribute_text(obj, owner, flags, text))}" for number, owner, flags, text in attributes) + "<\n"

        table = "".join(f"+A{number}\n{self.definition(name)}:{name}\n" for name, number in self.user_numbers.items())
        head = f"+V74247\n+S{max(self.game.objects) + 1}\n+N{other.FIRST_USER_ATTR + len(self.user_numbers)}\n"
        return (head + table + body + "***END OF DUMP***\n").encode("ascii", "replace")

    def header_lock(self, text):
        """The default lock: the numbers have no '#', and a condition on an attribute ends with a newline"""
        def write(tree):
            kind = tree[0]

            if kind == "is":
                return str(tree[1])

            if kind in other.LOCK_SIGNS:
                return f"({other.LOCK_SIGNS[kind]}{tree[1]})"

            if kind in ("and", "or"):
                return f"({write(tree[1])}{'&' if kind == 'and' else '|'}{write(tree[2])})"

            if kind == "not":
                return f"(!{write(tree[1])})"

            return f"{self.numbers.get(tree[1].upper()) or self.number(tree[1])}{':' if kind == 'attr' else '/'}{tree[2]}\n"

        # The names in this text are already those of RhostMUSH
        tree = OurLock(text, lambda name: name, None).parse() if text else None
        return write(tree) if tree else ""


# ---------------------------------------------------------------- PennMUSH

class ToPenn(Exporter):
    NAME = "PennMUSH"
    VERSION = -4199422                  # What PennMUSH 1.8.8 writes, for the format that has labels and names of flags
    MAX_TEXT = 8192 - 1
    PROTECTED = PENN_PROTECTED
    TYPES = {kind: number for number, kind in other.PENN_TYPES.items()}
    LOCKS = {ours: theirs.capitalize() for theirs, ours in pairs(other.PENN_LOCKS).items()}
    ATTRIBUTES = {}
    FLAGS = {"INHERIT": "TRUST", "HALTED": "HALT", "TRACE": "DEBUG", "VACATION": "ON-VACATION", "ANSI": "ANSI COLOR", "WATCHER": "MONITOR"}
    # Those that PennMUSH 1.8.8 has without being told
    SAME_FLAGS = """
    CHOWN_OK DARK HAVEN LINK_OK OPAQUE QUIET STICKY UNFINDABLE VISUAL WIZARD SAFE AUDIBLE ENTER_OK LIGHT ROYALTY TRANSPARENT VERBOSE MONITOR NOSPOOF GAGGED
    MYOPIC TERSE FIXED SUSPECT DESTROY_OK PUPPET ABODE JUMP_OK UNINSPECTED OPEN_OK
    """.split()
    POWERS = {ours.lower(): "_".join(word.capitalize() for word in theirs.split("_")) for theirs, ours in pairs(other.PENN_POWERS).items() if theirs != "SQL_OK"}
    ATTR_FLAGS = {"no_command": "no_command", "no_inherit": "no_inherit", "no_clone": "no_clone", "wizard": "wizard", "visual": "visual", "hidden": "mortal_dark",
                  "regexp": "regexp", "case": "case", "locked": "locked", "no_name": "no_name", "trace": "debug", "dark": "mortal_dark wizard", "god": "wizard locked"}

    for theirs, ours in pairs(other.PENN_ATTRIBUTES).items():
        ATTRIBUTES[ours] = theirs

    ATTRIBUTES.update({"DESC": "DESCRIBE", "EXITTO": "EXITTO", "SIGNATURE": "MAILSIGNATURE"}, **{f"V{c}": f"V{c}" for c in "ABCDEFGHIJKLMNOPQRSTUVWXYZ"})

    def __init__(self, game, options):
        super().__init__(game, options)
        self.reserved = set(self.ATTRIBUTES.values())

    @staticmethod
    def codes(paint):
        """The codes of the colors, as ansi() of PennMUSH has them"""
        def color(value, letters):
            return "" if value is None else letters[value] if isinstance(value, int) and value < 8 else f"+xterm{value}" if isinstance(value, int) else html(value)

        fg, bg = color(paint.fg, "xrgybmcw"), color(paint.bg, "XRGYBMCW")
        return paint.styles + fg + (f"/{bg}" if bg[:1] in ("#", "+") else bg)

    def characters(self, text, place):
        """PennMUSH has the characters of Latin-1"""
        if all(ord(c) < 256 for c in text):
            return text

        self.report.add("Characters that PennMUSH does not have: they lost their accent, or became '?'", place)
        return "".join(c if ord(c) < 256 else (unicodedata.normalize("NFKD", c).encode("ascii", "ignore").decode() or "?") for c in text)

    def text(self, text, place=None):
        text = "".join(f"\x02c{self.codes(paint)}\x03{part}\x02c/\x03" if paint else part for paint, part in runs(re.sub("[\x02\x03]", "", text)))
        return self.characters(text, place)

    def softcode(self, text, place):
        """A colored word becomes ansi(): PennMUSH has no %x"""
        def word(found):
            codes, content = found.group(2), found.group(3)

            if found.group(1) or content != content.strip():
                return found.group(0)

            letters = ""

            for plus, fg, bg, letter in re.findall(r"%[xX](\+?)(?:(<[^<>]*>)?(?:/(<[^<>]*>))?)?([a-zA-Z]?)", codes):
                colors = [named_color(part[1:-1]) if part else None for part in (fg, bg)]

                if not (fg or bg or letter):
                    return found.group(0)

                letters += ("h" if plus else "") + letter + ("" if colors[0] is None else html(colors[0]) + " ") + ("" if colors[1] is None else f"/{html(colors[1])} ")

            return f"[ansi({letters.strip()},{content})]"

        if self.options.c_is_color:
            text = re.sub(SKIP + "|%[cC]", lambda m: m.group(1) or "%x", text)

        code = r"%[xX](?:\+?<[^<>]*>(?:/<[^<>]*>)?|/<[^<>]*>|[a-mo-zA-MO-Z])"
        text = re.sub(SKIP + rf"|((?:{code})+)([^][(){{}},;\\%]+)%[xX][nN]", word, text)
        text = re.sub(SKIP + "|%[mM]", lambda m: m.group(1) or "%c", text)

        if any(not m.group(1) for m in re.finditer(SKIP + "|%[xX]", text)):
            self.report.add("Softcode with %x, which PennMUSH does not have, that could not become ansi()", place)

        return text

    @staticmethod
    def known_password(stored):
        return bool(re.match(r"[12]:\w+:[0-9A-Za-z]+:\d+|\$SHA1\$|XX.{11}$", stored))

    @staticmethod
    def new_password(password):
        return crypt_penn(password)

    def valid_name(self, name):
        name = re.sub("[%()]", "_", name)
        return re.sub("`{2,}", "`", name).strip("`") or "_"

    def attribute_name(self, name):
        return self.ATTRIBUTES.get(name.upper()) or self.user_name(name)

    def lock(self, tree):
        """A lock with the signs of PennMUSH"""
        kind = tree[0]

        if kind in ("and", "or"):
            return f"({self.lock(tree[1])}{'&' if kind == 'and' else '|'}{self.lock(tree[2])})"

        if kind == "not":
            return "!" + self.lock(tree[1])

        if kind == "is":
            return f"#{tree[1]}"

        if kind in other.LOCK_SIGNS:
            return f"{other.LOCK_SIGNS[kind]}#{tree[1]}"

        return f"{tree[1]}{':' if kind == 'attr' else '/'}{self.characters(tree[2], tree[1])}"

    @staticmethod
    def quoted(text):
        return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'

    def flags(self, obj):
        found = []

        for name in obj.flags:
            name = name.upper()

            if name in self.FLAGS:
                found += self.FLAGS[name].split()
            elif name in self.SAME_FLAGS:
                found.append(name)
            elif name not in SILENT_FLAGS:
                self.report.add(f"Flags without equivalent, removed: {name}", str(obj))

        if "COMMANDS" not in obj.flags and obj.kind != "exit":
            found.append("NO_COMMAND")

        powers = []

        for name in obj.powers:
            if name in self.POWERS:
                powers.append(self.POWERS[name])
            else:
                self.report.add(f"Power without equivalent, removed: {name}", str(obj))

        return " ".join(dict.fromkeys(found)), " ".join(powers)

    def attr_flags(self, theirs, flags, place):
        found = PENN_DEFAULTS.get(theirs, "no_command prefixmatch" if theirs in self.ATTRIBUTES.values() and not re.fullmatch("V[A-Z]", theirs) else "").split()

        for name in flags:
            if name in self.ATTR_FLAGS:
                found += self.ATTR_FLAGS[name].split()
            elif name not in ATTR_SILENT and not name.startswith("0x"):
                self.report.add(f"Flags of attributes without equivalent, removed: {name}", place)

        # The public attributes of PennMUSH that are hidden here stay hidden
        if "mortal_dark" in found:
            found = [f for f in found if f not in ("visual", "public", "nearby")]

        return " ".join(dict.fromkeys(found))

    def locks(self, obj):
        result = []

        for key, _, _, text in self.attributes(obj):
            if not self.is_lock(key):
                continue

            theirs = next((lock for ours, lock in self.LOCKS.items() if ours.upper() == key), None)

            if key == "SPEECHLOCK" and "AUDITORIUM" not in obj.flags:
                continue                # Our server only looks at it with this flag

            if not theirs:
                self.lost_lock(obj, key)
                continue

            tree = self.tree(text, f"{obj}/{key}")

            if tree is not None:
                result.append((theirs, self.lock(tree)))

        # Without this lock, everybody would control the objects of the zone
        if obj.number in self.zones and "Zone" not in [name for name, _ in result]:
            result.append(("Zone", f"=#{obj.owner}"))

        return sorted(result)

    def object_attributes(self, obj, aliases):
        found = {}

        for key, owner, flags, text in self.attributes(obj):
            place = f"{obj}/{key}"

            if self.is_lock(key) or key == "QUOTA":
                continue

            theirs = self.attribute_name(key)

            if key not in self.game.definitions and key not in self.ATTRIBUTES:
                self.report.add("Attributes that do nothing with PennMUSH. They are kept as attributes of the players", place)

            # Who had set an attribute with an access that is only for a wizard keeps it, and nobody gets more
            flags = list(flags) + [f for f in self.game.definitions.get(key, (0, "", []))[2] if f in ACCESS]
            text = self.quota(text) if key == "RQUOTA" else self.text(self.softcode(text, place), place)
            found[theirs] = (owner, self.attr_flags(theirs, flags, place), self.cut(text, place, len))

        if obj.kind == "player":
            password = self.password(obj)

            if password:
                found["XYXXY"] = (1, PENN_DEFAULTS["XYXXY"], password)

        if obj.kind == "exit" and aliases:
            found["ALIAS"] = (obj.owner, PENN_DEFAULTS["ALIAS"], self.characters(aliases, f"{obj}/ALIAS"))

        # The parts of a tree need all what is above them
        for name in list(found):
            parts = name.split("`")

            for i in range(1, len(parts)):
                found.setdefault("`".join(parts[:i]), (obj.owner, "", ""))

        return sorted(found.items())

    def output(self):
        self.zone_locks()
        text = f'+V{self.VERSION}\ndbversion 6\nsavedtime {self.quoted(time.strftime("%a %b %d %H:%M:%S %Y", time.gmtime()))}\n~{max(self.game.objects) + 1}\n'

        for number in range(max(self.game.objects) + 1):
            obj = self.game.objects.get(number)

            if not obj:
                # PennMUSH wants all the numbers
                text += f'!{number}\nname "Garbage"\nlocation #-1\ncontents #-1\nexits #-1\nnext #-1\nparent #-1\nlockcount 0\nowner #-1\nzone #-1\npennies 0\n'
                text += 'type 16\nflags ""\npowers ""\nwarnings ""\ncreated 0\nmodified 0\nattrcount 0\n'
                continue

            colored = one_line(obj.name)
            name, _, aliases = plain(colored).partition(";") if obj.kind == "exit" else (plain(colored), "", "")
            name = self.characters(name, f"{obj}, its name")
            attributes, locks = self.object_attributes(obj, aliases), self.locks(obj)

            if colored != plain(colored):
                attributes.append(("MONIKER", (1, "no_command wizard visual locked", self.text(colored.partition(";")[0] if obj.kind == "exit" else colored))))

            flags, powers = self.flags(obj)
            exits = obj.link if obj.kind in ("thing", "player") else obj.exits
            fields = (("location", obj.location), ("contents", obj.contents), ("exits", exits), ("next", obj.next), ("parent", obj.parent))
            text += f"!{number}\nname {self.quoted(name)}\n" + "".join(f"{field} #{value}\n" for field, value in fields) + f"lockcount {len(locks)}\n"
            text += "".join(f' type "{lock}"\n  creator #{obj.owner}\n  flags "no_inherit"\n  derefs 0\n  key {self.quoted(key)}\n' for lock, key in locks)
            text += f'owner #{obj.owner}\nzone #{obj.zone}\npennies {obj.money}\ntype {self.TYPES[obj.kind]}\nflags "{flags}"\npowers "{powers}"\nwarnings ""\n'
            text += f"created {obj.created or 0}\nmodified {obj.modified or 0}\nattrcount {len(attributes)}\n"
            text += "".join(f" name {self.quoted(attribute)}\n  owner #{owner}\n  flags \"{flags}\"\n  derefs 1\n  value {self.quoted(value)}\n" for attribute, (owner, flags, value) in attributes)

        return (text + "***END OF DUMP***\n").encode("latin-1", "replace")


# ---------------------------------------------------------------- Channels

class DataReader(Reader):
    """The content of the flatfile of a module"""

    def __init__(self, path, module):
        header, _, self.data = lines_of(path, b"+TINYMUSH-MODULE").partition(b"\n+DATA\n")
        self.path, self.i = path, 0

        if f"\nmodule {module}\n".encode() not in header:
            raise ImportFailure(f"{path} is not the flatfile of the module {module}")


class OurChannels:
    def __init__(self, path, game, exporter):
        self.game, self.exporter, self.report = game, exporter, game.report
        self.channels, self.members = [], {}        # members: channel: [(player, alias, title, listening)]
        reader = DataReader(path, "comsys")
        version = reader.line()

        if version not in (b"+V4", b"+V5"):
            reader.fail("this version of the channels is not known")

        while reader.peek() != b"+":
            channel = Channel(to_text(reader.string()))
            channel.owner, channel.flags, channel.charge, channel.collected, channel.sent = (reader.number() for _ in range(5))
            channel.description, channel.header = to_text(reader.string()), to_text(reader.string())
            channel.locks = [self.lock(reader, channel) for _ in range(3)]
            self.channels.append(channel)
            self.members[channel.name] = []

            if version == b"+V5":
                self.history(reader)

            if reader.line() != b"<":
                reader.fail()

        reader.line()

        while reader.peek() != b"*":
            player, name, alias, title, listening = reader.number(), *(to_text(reader.string()) for _ in range(3)), reader.number()
            reader.line()

            if name in self.members and player in game.objects:
                self.members[name].append((player, alias, title, listening))

    def lock(self, reader, channel):
        """Its tree, or None. It ends with a line that only has -"""
        lines = []

        while reader.peek(2) != b"-\n":
            lines.append(to_text(reader.line()))

        reader.line()
        text = "\n".join(lines).strip()
        return self.exporter.tree(text, f"channel {channel.name}") if text else None

    def history(self, reader):
        """The last messages of the channel, that no other server can load: they are only passed over"""
        reader.number()

        while reader.peek() != b"<":
            reader.number(), reader.number(), reader.string()

    def output_mux(self):
        kinds = {ours: theirs for theirs, ours in other.Channels.FLAGS.items()}
        aliases, text = {}, f"*** Begin COMSYS ***\n{len(self.channels)}\n"

        for channel in self.channels:
            members, kind = self.members[channel.name], sum(theirs for ours, theirs in kinds.items() if channel.flags & ours)
            holder = self.holder(channel)
            text += f"{channel.name}\n{self.exporter.text(one_line(channel.header))}\n{kind} 0 0 {channel.charge} {channel.owner} {channel.collected} {channel.sent} {holder}\n{len(members)}\n"

            for player, alias, title, listening in members:
                aliases.setdefault(player, []).append(f"{alias} {channel.name}\n")
                text += f"{player} {1 if listening else 0} 1 0\nt:{self.exporter.text(one_line(title))}\n"

        names = "".join(f"{player} {len(found)}\n{''.join(found)}" for player, found in sorted(aliases.items()))
        return f"+V5\n*** Begin CHANNELS ***\n{len(aliases)}\n{names}{text}".encode("utf-8", "replace")

    def holder(self, channel):
        """TinyMUX keeps the locks and the description of a channel on an object: a new one, that #1 carries"""
        if not channel.description and not any(channel.locks):
            return -1

        god, number = self.game.objects[1], max(self.game.objects) + 1
        obj = self.game.objects[number] = Object(number, "thing", f"Channel {channel.name}")
        obj.owner = channel.owner if channel.owner in self.game.objects else 1
        obj.location, obj.link, obj.next, god.contents = 1, 1, god.contents, number
        texts = [("Desc", channel.description)] + [(name, lock_text(tree)) for name, tree in zip(("DefaultLock", "UseLock", "EnterLock"), channel.locks) if tree]
        obj.attributes = {name.upper(): (name, None, [], text) for name, text in texts if text}
        self.report.add("Objects made for the locks and the descriptions of the channels. #1 carries them: do not destroy them", f"{obj.name} (#{number})")
        return number

    def output_penn(self):
        penn = self.exporter
        text = f'+V1\nsavedtime {penn.quoted(time.strftime("%a %b %d %H:%M:%S %Y", time.gmtime()))}\nchannels {len(self.channels)}\n'

        for channel in self.channels:
            def key(players, objects, lock):
                """Here, a flag or the lock opens a channel. PennMUSH only looks at the lock, so it must say both"""
                if channel.flags & players and channel.flags & objects:
                    return "*UNLOCKED*"

                one = f"TYPE^{'PLAYER' if channel.flags & players else 'THING'}" if channel.flags & (players | objects) else ""
                return "|".join(part for part in (one, penn.lock(lock) if lock else "") if part) or "#FALSE"

            join, speak = key(0x40, 0x200, channel.locks[0]), key(0x80, 0x400, channel.locks[1])
            locks = (("join", join), ("speak", speak), ("modify", f"=#{channel.owner}"), ("see", "*UNLOCKED*" if channel.flags & 0x10 else join), ("hide", "#FALSE"))
            # Players and objects can join: the lock tells which ones
            kind = 0x3 | (0 if channel.flags & 0x20 else 0x8)
            members = self.members[channel.name]
            description = penn.text(one_line(channel.description), f"channel {channel.name}")
            text += f' name {penn.quoted(channel.name)}\n  description {penn.quoted(description)}\n  flags {kind}\n  creator #{channel.owner}\n  cost 0\n  buffer 0\n  mogrifier #-1\n'
            text += "".join(f'  lock "{name}"\n  key {penn.quoted(lock)}\n' for name, lock in locks) + f"  users {len(members)}\n"
            text += "".join(f"   dbref #{player}\n    flags {0 if listening else 4}\n    title {penn.quoted(penn.text(one_line(title), f'channel {channel.name}'))}\n" for player, _, title, listening in members)

        return (text + "***END OF DUMP***\n").encode("latin-1", "replace")


# ---------------------------------------------------------------- Mail

class OurMail:
    def __init__(self, path, game, exporter):
        self.game, self.exporter = game, exporter
        self.messages, self.texts, self.lists = [], {}, []
        reader = DataReader(path, "mail")

        if reader.line() != b"+V6":
            reader.fail("this version of the mail is not known")

        self.top = reader.number()

        while reader.peek() != b"*":
            to, sender, number = (reader.number() for _ in range(3))
            recipients, copies, hidden, date, subject = (to_text(reader.string()) for _ in range(5))
            self.messages.append((to, sender, number, " ".join(part for part in (recipients, copies) if part), date, subject, reader.number()))

        reader.line()

        while reader.peek() != b"+":
            number = reader.number()
            self.texts[number] = to_text(reader.string())

        reader.line()

        if not reader.end() and reader.line() == b"*** Begin MALIAS ***":
            for _ in range(reader.number()):
                owner, count = map(int, reader.line().split())
                name, description = to_text(reader.line())[2:], to_text(reader.line())[2:]
                self.lists.append((owner, name, description, [reader.number() for _ in range(count)]))

    def output_mux(self):
        mux = self.exporter
        text = f"+V6\n{self.top}\n"

        for to, sender, number, recipients, date, subject, status in self.messages:
            text += f"{to}\n{sender}\n{number}\n{mux.quoted(recipients)}\n{mux.quoted(date)}\n{mux.quoted(mux.text(subject))}\n{status}\n"

        text += "*** END OF DUMP ***\n" + "".join(f"{number}\n{mux.quoted(mux.text(content))}\n" for number, content in sorted(self.texts.items()))
        text += f"+++ END OF DUMP +++\n*** Begin MALIAS ***\n{len(self.lists)}\n"

        for owner, name, description, members in self.lists:
            text += f"{owner} {len(members)}\nN:{one_line(name)}\nD:{mux.text(one_line(description))}\n" + "".join(f"{n}\n" for n in members)

        return text.encode("utf-8", "replace")

    def output_penn(self):
        penn = self.exporter
        text = f"+15\n{len(self.lists)}\n"

        for owner, name, description, members in self.lists:
            text += f"{owner}\n{penn.quoted(name)}\n{penn.quoted(penn.text(description, 'the lists of the mail'))}\n0\n0\n{len(members)}\n" + "".join(f"{n}\n" for n in members)

        text += f'"*** End of MALIAS ***"\n{len(self.messages)}\n'

        # In the order of the players: PennMUSH looks for the first message of each one
        for to, sender, number, _, date, subject, status in sorted(self.messages, key=lambda message: message[0]):
            created = self.game.objects[sender].created if sender in self.game.objects else 0
            place = f"mail of #{to}"
            text += f"{to}\n{sender}\n{created or 0}\n{penn.quoted(date)}\n{penn.quoted(penn.text(subject, place))}\n"
            text += f"{penn.quoted(penn.cut(penn.text(self.texts.get(number, ''), place), place, len))}\n{status & ~0x30}\n"

        return (text + "***END OF DUMP***\n").encode("latin-1", "replace")


# ---------------------------------------------------------------- Main

SERVERS = {"tinymux": ToMux, "pennmush": ToPenn, "rhostmush": ToRhost}


ABOUT = """\
Convert a game of TinyMUSH 4 for another server: TinyMUX, PennMUSH or RhostMUSH.
Your files are only read, and the game can go on."""

GUIDE = """\
the files to convert:
  In the game, as #1, @dump/flatfile writes them in the directory backups. They
  must be complete: a file that was changed or damaged is refused.

the files that it writes, in the directory of the new database:
  server       database    --channels    --mail
  TinyMUX      <new>       comsys.db     mail.db
  PennMUSH     <new>       chatdb        maildb
  RhostMUSH    <new>       -             -
  <new>.passwords is added if the new server cannot check some passwords: it has
  the new ones, to give to the players.
  Nothing is written if one of these files exists.

examples, in the directory of the game:
  mkdir export
  python3 scripts/export_flatfile.py tinymux backups/netmush.db.FLAT \\
      export/new.flat --channels backups/netmush_mod_comsys.FLAT \\
      --mail backups/netmush_mod_mail.FLAT
  python3 scripts/export_flatfile.py rhostmush backups/netmush.db.FLAT \\
      export/new.flat

to load the result, with the new server stopped:
  TinyMUX      in game: data/db_load -f netmux new.flat -C comsys.db -m mail.db
  PennMUSH     compress the files with gzip, and copy them in game/data as
               indb.gz, chatdb.gz and maildb.gz
  RhostMUSH    in game: ./db_load data/netrhost.gdbm new.flat data/netrhost.db

before you open the game:
  - Read the list "To check" that the program prints, and keep it: it says
    what has no equivalent in the other server, with the objects.
  - Try the softcode: only the colors and the last command are translated.
  - Then delete the converted files: they have the passwords.

The exit status is 0 if the game was converted, 1 if it cannot be, and 2 if the
command is wrong. The whole procedure is in docs/CONVERTING.md. The program
import_flatfile.py, which does the opposite, must be in the same directory."""


def main():
    parser = argparse.ArgumentParser(description=ABOUT, epilog=GUIDE, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("server", choices=sorted(SERVERS), help="server that will load the result")
    parser.add_argument("old", help="flatfile of the game, such as backups/netmush.db.FLAT")
    parser.add_argument("new", help="database to write. It must not exist")
    parser.add_argument("--channels", metavar="FILE", help="also convert the channels, in this file: netmush_mod_comsys.FLAT. Not for RhostMUSH")
    parser.add_argument("--mail", metavar="FILE", help="also convert the mail, in this file: netmush_mod_mail.FLAT. Not for RhostMUSH")
    parser.add_argument("--c-is-color", action="store_true", help="in this game, %%c is a color, and not the last command: its configuration has 'c_is_command no'")
    options = parser.parse_args()
    report = Report()
    game = Game(report)
    penn = options.server == "pennmush"

    try:
        if options.server == "rhostmush" and (options.channels or options.mail):
            raise ImportFailure("the channels of RhostMUSH are softcode, and the format of its mail is not known")

        read_game(options.old, game)
        exporter = SERVERS[options.server](game, options)
        directory, files = os.path.dirname(options.new), {}

        # The channels come first: they can add objects to the game
        for path, what, name in ((options.channels, OurChannels, "chatdb" if penn else "comsys.db"), (options.mail, OurMail, "maildb" if penn else "mail.db")):
            if path:
                part = what(path, game, exporter)
                files[os.path.join(directory, name)] = part.output_penn() if penn else part.output_mux()

        files[options.new] = exporter.output()

        if exporter.passwords:
            files[options.new + ".passwords"] = "".join(f"#{number} {name} {password}\n" for number, name, password in exporter.passwords).encode()

        for place in files:
            if os.path.exists(place):
                raise ImportFailure(f"{place} already exists")

        # They have passwords: nobody else reads them
        for place, data in files.items():
            with os.fdopen(os.open(place, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), "wb") as f:
                f.write(data)
    except (ImportFailure, OSError) as problem:
        sys.exit(f"Cannot export: {problem}")
    except (ValueError, KeyError, IndexError, AttributeError) as problem:
        sys.exit(f"Cannot export: {options.old} or another file is damaged ({type(problem).__name__}: {problem})")

    counts = {kind: sum(1 for o in game.objects.values() if o.kind == kind) for kind in ("room", "thing", "exit", "player")}
    print("Converted: " + ", ".join(f"{n} {kind}{'s' * (n != 1)}" for kind, n in counts.items()) + ".")
    print("Written: " + ", ".join(sorted(files)))

    if exporter.passwords:
        print(f"\n{len(exporter.passwords)} players have a new password, because {exporter.NAME} cannot check the old one. They are in {options.new}.passwords: give them to the players, then delete this file.")

    if report.lines:
        print("\nTo check:\n" + report.text())


if __name__ == "__main__":
    main()

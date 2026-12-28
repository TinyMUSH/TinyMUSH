#!/usr/bin/env python3
"""Check the functions of core_characters.c on UTF-8 texts.

Usage: scripts/characters_test.py BUILD_DIRECTORY

Compiles this file alone, in a temporary directory, with the settings of the build.
"""

import ctypes
import functools
import os
import random
import re
import subprocess
import sys
import tempfile
import unicodedata

SOURCES = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "src", "netmush")

# What the player sees as one character, with its width
CHARACTERS = {
    "e": 1, " ": 1, "\x07": 1, "é": 1, "e\u0301": 1, "ñ": 1, "Ж": 1, "日": 2, "한": 2, "\u1112\u1161\u11ab": 2, "😀": 2,
    "👩\u200d🚀": 2, "👨\u200d👩\u200d👧\u200d👦": 2, "👍🏽": 2, "🇫🇷": 2, "🇨🇦": 2, "❤\ufe0f": 2, "❤": 1, "🏴\U000e0067\U000e0062\U000e007f": 2}


def load(build, directory):
    """Compile core_characters.c and load it."""
    with open(os.path.join(build, "CMakeCache.txt"), encoding="utf-8") as f:
        cache = dict(re.findall(r"^(\w+):\w+=(.*)$", f.read(), re.M))

    library = os.path.join(directory, "characters.so")
    subprocess.run([cache["CMAKE_C_COMPILER"], "-shared", "-fPIC", "-O1", "-Wall", "-Wextra", "-Wno-unused-parameter",
                    "-I", os.path.join(build, "include"), "-I", SOURCES, "-I", cache["UTF8PROC_INCLUDE_DIR"],
                    os.path.join(SOURCES, "core_characters.c"), cache["UTF8PROC_LIBRARY"], "-o", library], check=True)
    functions = ctypes.CDLL(library)

    for name in ("utf8_size", "utf8_count", "utf8_cut", "utf8_unfinished", "utf8_change_case"):
        getattr(functions, name).restype = ctypes.c_size_t

    for name in ("utf8_match", "utf8_contains", "utf8_is_ascii", "utf8_is_valid", "utf8_is_alpha", "utf8_is_alnum", "utf8_is_clean", "utf8_is_visible", "utf8_one_alphabet"):
        getattr(functions, name).restype = ctypes.c_bool

    for name in ("utf8_offset", "utf8_fit", "utf8_fold", "utf8_code_size", "utf8_clean", "utf8_to_client"):
        getattr(functions, name).restype = ctypes.c_size_t

    functions.utf8_match.argtypes = functions.utf8_contains.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_size_t]
    functions.utf8_offset.argtypes = [ctypes.c_char_p, ctypes.c_size_t]
    functions.utf8_fold.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_size_t]
    functions.utf8_clean.argtypes = [ctypes.c_char_p, ctypes.c_size_t, ctypes.c_bool]
    functions.utf8_to_client.argtypes = [ctypes.c_char_p, ctypes.c_int, ctypes.c_char_p]
    functions.utf8_order.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_bool]
    return functions


def clean(functions, data, room=None):
    """A text as the server keeps what a player types."""
    room = room or len(data) * 3 + 1
    out = ctypes.create_string_buffer(data, max(room, len(data) + 1))
    size = functions.utf8_clean(out, room, False)
    assert size == len(out.value) < room
    return out.value


def to_client(functions, data, charset):
    """A text as a client gets it: 0 for UTF-8, 1 for Latin-1, 2 for ASCII."""
    out = ctypes.create_string_buffer(len(data) * 3 + 2)
    out[len(data) * 3 + 1] = b"!"
    size = functions.utf8_to_client(data, charset, out)
    assert size == len(out.value) <= len(data) * 3 and out[len(data) * 3 + 1] == b"!"
    return out.value


def split(functions, data):
    """The characters of a text."""
    found = []

    while data:
        size = functions.utf8_size(data)
        found.append(data[:size])
        data = data[size:]

    return found


def change_case(functions, data, upper):
    """The text with another case."""
    buff = ctypes.create_string_buffer(data)
    text = ctypes.c_char_p(ctypes.addressof(buff))
    out = ctypes.create_string_buffer(4)
    found = b""

    while text.value:
        size = functions.utf8_change_case(ctypes.byref(text), ctypes.c_bool(upper), out)
        found += out.raw[:size]

    return found


def valid(data):
    """Tell if a text is valid UTF-8."""
    try:
        data.decode("utf-8")
        return True
    except UnicodeDecodeError:
        return False


def sign(number):
    """-1, 0 or 1"""
    return (number > 0) - (number < 0)


def main():
    """Run the checks."""
    if len(sys.argv) != 2:
        sys.exit(__doc__)

    failed = []
    passed = 0

    def check(name, good, detail=""):
        nonlocal passed
        passed += bool(good)

        if not good:
            failed.append(f"{name}: {detail}"[:300])

    with tempfile.TemporaryDirectory() as directory:
        functions = load(sys.argv[1], directory)
        rng = random.Random(7)

        for character, width in CHARACTERS.items():
            data = character.encode()
            check("one character", functions.utf8_count(data) == 1, ascii(character))
            check("width", functions.utf8_width(data, len(data)) == width, f"{ascii(character)} {functions.utf8_width(data, len(data))}")

        for _ in range(3000):
            # Nothing joins two of these characters, except two flags whose letters follow each other in pairs
            expected = [rng.choice(list(CHARACTERS)).encode() for _ in range(rng.randrange(1, 12))]
            data = b"".join(expected)
            check("limits", split(functions, data) == expected, ascii(data.decode()))
            limits = {len(b"".join(expected[:i])) for i in range(len(expected) + 1)}
            widths = [CHARACTERS[c.decode()] for c in expected]
            columns = rng.randrange(sum(widths) + 3)
            fit = max(i for i in range(len(expected) + 1) if sum(widths[:i]) <= columns)
            check("columns", functions.utf8_columns(data) == sum(widths), ascii(data.decode()))
            check("fit", functions.utf8_fit(data, columns) == len(b"".join(expected[:fit])), f"{columns} {ascii(data.decode())}")

            for cut in (True, False):
                field = functions.utf8_field(data, columns, ctypes.c_bool(cut))
                shown = data[:functions.utf8_fit(data, columns)] if cut else data
                shown += b" " * (field - len(shown))
                check("field", functions.utf8_columns(shown) == (columns if cut else max(columns, sum(widths))), f"{columns} {ascii(data.decode())}")

            count = rng.randrange(len(expected) + 3)
            check("offset", functions.utf8_offset(data, count) == len(b"".join(expected[:count])), f"{count} {ascii(data.decode())}")
            needle = rng.choice([b"".join(expected[:count]), data[:rng.randrange(len(data) + 1)], expected[-1]])
            check("match", functions.utf8_match(data, needle, len(needle)) == (data.startswith(needle) and len(needle) in limits), f"{needle} {data}")
            character = rng.choice(list(CHARACTERS)).encode()
            check("contains", functions.utf8_contains(data, character, len(character)) == (character in expected), f"{character} {data}")
            size = rng.randrange(len(data) + 1)
            check("cut", functions.utf8_cut(data, size) == max(limit for limit in limits if limit <= size), f"{size} {ascii(data.decode())}")

        for code in list(range(1, 0xD800)) + list(range(0xE000, 0x20000)):
            data = chr(code).encode()
            folded = chr(code).casefold()

            if len(folded) == 1 and code not in (0x130, 0x131):
                check("case ignored", functions.utf8_strcasecmp(data, folded.encode()) == 0, hex(code))

            out = ctypes.create_string_buffer(16)
            size = functions.utf8_fold(data, out, 16)
            check("copy without the case", size <= 2 * len(data) and valid(out.value) and functions.utf8_strcasecmp(data, out.value) == 0, hex(code))
            check("valid code", functions.utf8_is_valid(data) and functions.utf8_code_size(data) == len(data), hex(code))

            for size in range(1, len(data)):
                buff = ctypes.create_string_buffer(b"x" + data[:size])
                start = ctypes.addressof(buff)
                found = functions.utf8_unfinished(ctypes.c_void_p(start), ctypes.c_void_p(start + 1 + size))
                check("unfinished code", found == size, f"{hex(code)} {size} {found}")

            # The same as Python, for the codes that both know
            category = unicodedata.category(chr(code))

            if code >= 0xA0 and category not in ("Cn", "Cf", "Cc", "Co", "Zl", "Zp"):
                check("clean code", clean(functions, data) == unicodedata.normalize("NFC", chr(code)).encode(), hex(code))

            for charset in range(3):
                shown = to_client(functions, data, charset)
                check("shown", shown == data if charset == 0 else charset == 1 or shown.isascii(), f"{hex(code)} {charset} {shown}")

            if 0xA0 <= code < 0x100:
                check("shown in Latin-1", to_client(functions, data, 1) == chr(code).encode("latin-1") * (2 if code == 0xFF else 1), hex(code))

        for number in range(20000):
            # Any bytes give a clean text, which stays the same
            data = bytes(rng.choice(rng.choice([b"ae ", b"\xcc\x81\xe2\x80\xae\xed\xa0\xf0\x9f\x91\xa9\x8d", range(1, 256)])) for _ in range(rng.randrange(12)))
            found = clean(functions, data)
            check("clean text", valid(found) and clean(functions, found) == found and functions.utf8_is_clean(found), f"{data} {found}")
            room = len(data) + rng.randrange(1, 4)
            check("clean text in a small room", len(clean(functions, data, room)) < room and valid(clean(functions, data, room)), f"{data} {room}")

            for charset in range(3):
                shown = to_client(functions, data, charset)
                check("shown bytes", valid(shown) if charset == 0 else charset == 1 or shown.isascii(), f"{data} {charset} {shown}")

        for number in range(3000):
            # ASCII answers as the C library, and any byte is accepted
            texts = [bytes(rng.choice(b"aAbBzZ@[`{ ~\x01") for _ in range(rng.randrange(4))) for _ in range(2)]
            expected = sign((texts[0].lower() > texts[1].lower()) - (texts[0].lower() < texts[1].lower()))
            check("order of ASCII", sign(functions.utf8_strcasecmp(*texts)) == expected, str(texts))
            check("sort of ASCII", sign(functions.utf8_order(*texts, True)) == expected, str(texts))
            check("sort of ASCII with the case", sign(functions.utf8_order(*texts, False)) == sign((texts[0] > texts[1]) - (texts[0] < texts[1])), str(texts))
            letters = ["".join(rng.choice("aeéèEÉœoßs日\u0301") for _ in range(rng.randrange(4))).encode() + rng.choice([b"", b"\xe9"]) for _ in range(3)]

            for nocase in (True, False):
                first, second, third = sorted(letters, key=functools.cmp_to_key(lambda a, b, n=nocase: functions.utf8_order(a, b, n)))
                check("order", functions.utf8_order(first, third, nocase) <= 0 and functions.utf8_order(first, second, nocase) <= 0
                      and sign(functions.utf8_order(first, third, nocase)) == -sign(functions.utf8_order(third, first, nocase))
                      and (nocase or (functions.utf8_order(first, third, False) == 0) == (first == third)), str(letters))

            data = bytes(rng.randrange(1, 256) for _ in range(rng.randrange(1, 30)))
            check("any bytes", b"".join(split(functions, data)) == data and functions.utf8_cut(data, len(data)) == len(data), str(data))
            check("valid text", functions.utf8_is_valid(data) == valid(data), str(data))
            check("case of any bytes", len(change_case(functions, data, number % 2)) > 0, str(data))

        check("upper case", change_case(functions, "Éléonore été ÿ ж".encode(), True).decode() == "ÉLÉONORE ÉTÉ Ÿ Ж")
        check("lower case", change_case(functions, "ÉLÉONORE ÉTÉ Ÿ Ж İ".encode(), False).decode().startswith("éléonore été ÿ ж "))
        check("two lower cases", functions.utf8_strcasecmp("ΟΔΟΣ".encode(), "οδος".encode()) == 0)
        check("the letters i of Turkish", functions.utf8_strcasecmp("ı".encode(), b"i") != 0)
        check("accents count", functions.utf8_strcasecmp("été".encode(), b"ete") > 0)
        check("invalid bytes differ", functions.utf8_strcasecmp(b"\xe9", b"\xe8") > 0)
        words = ["zoo", "œuf", "Été", "ete", "été", "eté", "ouf", "eu", "Île", "ile", "日本"]
        expected = ["ete", "eté", "été", "Été", "eu", "ile", "Île", "œuf", "ouf", "zoo", "日本"]
        found = sorted(words, key=functools.cmp_to_key(lambda a, b: functions.utf8_order(a.encode(), b.encode(), True)))
        check("sorted words", [word.lower() for word in found] == [word.lower() for word in expected], str(found))
        check("letters", all(functions.utf8_is_alpha(text.encode()) for text in "aZéЖ日") and not any(functions.utf8_is_alpha(text.encode()) for text in "1-×😀٣"))
        check("letters and digits", all(functions.utf8_is_alnum(text.encode()) for text in "a1é日٣") and not any(functions.utf8_is_alnum(text.encode()) for text in " -×😀"))
        names = {"Zoé": True, "Ζωή": True, "Жанна": True, "さくら桜": True, "Zo-é 1": True, "Zоé": False, "Жoe": False, "é☺": False, "é×": False}
        check("alphabets", all(functions.utf8_one_alphabet(name.encode()) == good for name, good in names.items()))
        check("visible", functions.utf8_is_visible("Zoé 1".encode()) and not any(functions.utf8_is_visible(t.encode()) for t in ("a\u00a0b", "\u0301a", "a\n")))
        long = b"e" + "\u0301".encode() * 5000
        check("endless accents", functions.utf8_count(long) > 100 and valid(split(functions, long)[0]))

    for line in failed[:20]:
        print(f"FAILED {line}")

    print(f"{passed} passed, {len(failed)} failed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

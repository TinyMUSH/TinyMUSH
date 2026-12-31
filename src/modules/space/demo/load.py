#!/usr/bin/env python3
"""Load the demonstration of the space module into a game: load.py <socket or host:port> <name>

The character needs what a wizard has: space, and exits with a variable destination.
Use it in a new game first: nothing here removes what it creates.
"""

import getpass
import os
import pathlib
import re
import sys

HERE = pathlib.Path(__file__).resolve().parent


def read_sources():
    """The objects of the sources in their order, and the commands of the end."""
    objects, commands = {}, []

    for path in (HERE / "parents.mush", HERE / "world.mush"):
        thing = attribute = None

        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            if not line.strip() or line.startswith("#"):
                continue

            if line.startswith("> "):
                commands.append(line[2:])
            elif line.startswith("@object "):
                key, _, name = line[8:].partition(" ")
                thing = objects[key] = {"name": name.strip('"'), "type": "thing", "attributes": {}}
            elif line.startswith("@"):
                name, _, value = line[1:].partition(" ")
                thing[name] = value
            elif line.startswith("&"):
                attribute, _, value = line[1:].partition(" ")
                thing["attributes"][attribute] = value
            elif line[0] == " " and attribute:
                thing["attributes"][attribute] += line.strip() if not line.strip().startswith("%r") else line.strip().replace("  ", "%b%b")
            else:
                sys.exit(f"{path.name}:{number}: cannot read: {line}")

    return objects, commands


def load(run):
    """Create everything. `run` types a command and gives the answer. Returns the numbers, and what was refused."""
    objects, commands = read_sources()
    numbers, errors = {}, []

    def resolve(text):
        return re.sub(r"#\{([a-z0-9_]+)\}", lambda found: numbers[found[1]], text)

    def value(text):
        return run(f"think <<[{text}]>>").partition("<<")[2].partition(">>")[0]

    def must(command, wanted=""):
        answer = run(command)

        if command.startswith("@space/"):
            failed = not re.search(r"Done\.|in space|created|center", answer)
        else:
            failed = wanted not in answer or "#-1" in answer

        if failed:
            errors.append(f"{command[:120]}: {answer.strip()[:200]}")

    for key, thing in objects.items():
        kind = {"thing": "t", "room": "r", "exit": "e"}[thing["type"] if "from" not in thing else "exit"]
        numbers[key] = value(f"create({thing['name']},{'10,t' if kind == 't' else ',' + kind})")

        if not re.fullmatch(r"#\d+", numbers[key]):
            sys.exit(f"Cannot create {thing['name']}: {numbers[key]}")

    for key, thing in objects.items():
        number = numbers[key]

        for name, text in thing["attributes"].items():
            must(f"&{name} {number}={resolve(text)}", "Set")

        if "from" in thing:
            must(f"@tel {number}={numbers[thing['from']]}")
            must(f"@link {number}={thing['to'] if thing['to'] == 'variable' else numbers[thing['to']]}")

        if "in" in thing:
            must(f"@tel {number}={numbers[thing['in']]}")

        if "parent" in thing:
            must(f"@parent {number}={numbers[thing['parent']]}")

        if "zone" in thing:
            must(f"@chzone {number}={numbers[thing['zone']]}")

    for thing, number in zip(objects.values(), numbers.values()):
        if "ENTRANCE" in thing["attributes"]:
            must(f"@lock/use {number}=INSIDE/1")
            must(f"@set {number}=COMMANDS")
            must(f"@power {number}=space_builder")
            must(f"@trigger {number}/REFIT")

    for command in commands:
        must(resolve(command))

    return numbers, errors


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)

    sys.path.insert(0, str(HERE.parents[3] / "scripts"))
    from tinymush_client import TinyMUSH

    game = TinyMUSH(sys.argv[1])
    game.login(sys.argv[2], os.environ.get("MUSH_PASSWORD") or getpass.getpass())
    numbers, errors = load(lambda command: "\n".join(game.command(command)))
    print("\n".join(f"{number}\t{key}" for key, number in numbers.items()))
    print("\n".join(["", "Refused:"] + errors) if errors else "\nReady: @tel me=" + numbers["pad"])


if __name__ == "__main__":
    main()

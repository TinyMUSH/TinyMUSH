#!/usr/bin/env python3
"""Look for defects in the code without running it, and show those that a version adds.

    quality.py --install           put the tools in their directory (1.5 GB to download and unpack)
    quality.py                     the last commit, compared with origin/master
    quality.py REV --base OTHER    the same for two other versions
    quality.py REV --all           everything that the tools find in a version
    quality.py --only ruff ...     only some of the tools

Everything runs on this computer, and nothing is sent anywhere. The tools are CodeQL (the rules "code quality" of GitHub),
clang-tidy, cppcheck, the analyzer of GCC, ruff and shellcheck. A tool that is not there is skipped, and the script says so.
It only sees what is committed. The results of a commit are kept, so a second comparison is immediate.

The directory is ~/.cache/tinymush-quality, or the one of the variable TINYMUSH_QUALITY.
The status is 1 if the version adds something, 2 if a tool failed.
"""

import argparse
import collections
import concurrent.futures
import hashlib
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import time

HOME = os.path.abspath(os.environ.get("TINYMUSH_QUALITY") or os.path.expanduser("~/.cache/tinymush-quality"))
VENV = os.path.join(HOME, "venv", "bin")
CODEQL = os.path.join(HOME, "codeql-dist", "codeql", "codeql")
BUNDLE = "codeql-bundle-linux64.tar.gz"
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CPUS = os.cpu_count() or 2

# What is only a matter of style here, or a choice of this code, such as fargs[-1]
TIDY = ("-*", "bugprone-*", "clang-analyzer-*", "-clang-analyzer-security.insecureAPI.*", "-clang-analyzer-optin.performance.Padding",
        "-clang-analyzer-optin.core.EnumCastOutOfRange", "-bugprone-assignment-in-if-condition", "-bugprone-assignment-in-selection-statement",
        "-bugprone-branch-clone", "-bugprone-command-processor", "-bugprone-easily-swappable-parameters", "-bugprone-inc-dec-in-conditions",
        "-bugprone-macro-parentheses", "-bugprone-multi-level-implicit-pointer-conversion", "-bugprone-narrowing-conversions",
        "-bugprone-reserved-identifier", "-bugprone-signed-bitwise", "-bugprone-suspicious-string-compare", "-bugprone-switch-missing-default-case",
        "-bugprone-unchecked-string-to-number-conversion", "-bugprone-unhandled-code-paths", "-bugprone-unsafe-functions")
CPPCHECK = ("--enable=warning,performance,portability", "--suppress=negativeIndex", "--suppress=normalCheckLevelMaxBranches")
RUFF = "E9,F,B,PLE"
# B023: the functions made in the loops of the tests are called in the same turn
RUFF_IGNORED = "B023"

Finding = collections.namedtuple("Finding", "tool rule file line text")


class ToolFailed(Exception):
    """A tool gave no result: this is not the same as a result without defect."""


def run(command, **options):
    return subprocess.run(command, capture_output=True, text=True, errors="replace", stdin=subprocess.DEVNULL, check=False, **options)


def need(command, statuses=(0,), **options):
    """Run a command that must work."""
    result = run(command, **options)

    if result.returncode not in statuses:
        raise ToolFailed(f"{os.path.basename(command[0])}: status {result.returncode}: {(result.stderr or result.stdout)[-600:].strip()}")

    return result


def program(name):
    """The path of a tool: ours first."""
    ours = os.path.join(VENV, name)
    return ours if os.path.exists(ours) else shutil.which(name)


def install():
    """Everything goes in our directory, nothing in the system."""
    os.makedirs(HOME, exist_ok=True)
    need([sys.executable, "-m", "venv", os.path.join(HOME, "venv")])
    need([os.path.join(VENV, "pip"), "-q", "install", "-U", "ruff", "shellcheck-py", "clang-tidy"])
    address = "https://github.com/github/codeql-action/releases/latest/download/" + BUNDLE

    for suffix in ("", ".checksum.txt"):
        need(["curl", "-fsSL", "-o", os.path.join(HOME, BUNDLE + suffix), address + suffix])

    digest = hashlib.sha256()

    with open(os.path.join(HOME, BUNDLE), "rb") as f:
        while block := f.read(1 << 20):
            digest.update(block)

    with open(os.path.join(HOME, BUNDLE + ".checksum.txt"), encoding="ascii") as f:
        if digest.hexdigest() != f.read().split()[0]:
            raise ToolFailed("the checksum of CodeQL is wrong")

    shutil.rmtree(os.path.join(HOME, "codeql-dist"), ignore_errors=True)
    os.mkdir(os.path.join(HOME, "codeql-dist"))
    need(["tar", "xzf", os.path.join(HOME, BUNDLE), "-C", os.path.join(HOME, "codeql-dist")])
    os.unlink(os.path.join(HOME, BUNDLE))
    print("installed in", HOME)


class Version:
    """The source of a commit, compiled once for all the tools."""

    def __init__(self, commit):
        self.dir = os.path.join(HOME, "work", commit[:12])
        self.source = os.path.join(self.dir, "src")
        self.build = os.path.join(self.dir, "build")
        shutil.rmtree(self.dir, ignore_errors=True)
        os.makedirs(self.source)
        archive = os.path.join(self.dir, "src.tar")
        need(["git", "-C", ROOT, "archive", "-o", archive, commit])
        need(["tar", "xf", archive, "-C", self.source])

    def compile(self, with_codeql):
        """CodeQL reads the C code while it is compiled. The other tools need the files that the build writes."""
        need(["cmake", "-S", self.source, "-B", self.build, "-DCMAKE_BUILD_TYPE=Debug", "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON"])
        command = ["cmake", "--build", self.build, "-j", str(CPUS)]

        if with_codeql:
            need([CODEQL, "database", "create", os.path.join(self.dir, "cpp"), "--language=cpp", "--source-root=" + self.source, "--command=" + shlex.join(command)])
        else:
            need(command)

    def commands(self):
        """The command that compiles each C file."""
        with open(os.path.join(self.build, "compile_commands.json"), encoding="utf-8") as f:
            return {entry["file"]: entry for entry in json.load(f)}

    def finding(self, tool, rule, path, line, text):
        """With a path that does not depend on the directory, or None for a file that is not ours."""
        path = os.path.relpath(os.path.join(self.source, path), self.source)
        return None if path.startswith("..") else Finding(tool, rule, path, int(line), text.replace(self.source + "/", ""))

    def line(self, finding):
        """The text of a line: its number changes when something is added before it."""
        try:
            with open(os.path.join(self.source, finding.file), encoding="utf-8", errors="replace") as f:
                return " ".join(f.read().split("\n")[finding.line - 1].split())
        except (OSError, IndexError):
            return ""


def parse(version, tool, text, pattern):
    return [version.finding(tool, m["rule"], m["file"], m["line"], m["text"]) for m in re.finditer(pattern, text, re.M)]


GCC_LINE = r"^(?P<file>[^\s:][^:\n]*):(?P<line>\d+):(?:\d+:)? (?:warning|error|note|style|performance|portability): (?P<text>.*) \[(?P<rule>[^\]\n]+)\]$"


def codeql(version, language):
    database = os.path.join(version.dir, language)

    if language != "cpp":
        need([CODEQL, "database", "create", database, "--language=" + language, "--source-root=" + version.source])

    output = database + ".sarif"
    suite = f"codeql/{language}-queries:codeql-suites/{language}-code-quality-extended.qls"
    need([CODEQL, "database", "analyze", database, suite, "--format=sarif-latest", "--output=" + output, "-j", str(CPUS // 2 or 1)])
    found = []

    with open(output, encoding="utf-8") as f:
        for result in (result for each in json.load(f)["runs"] for result in each["results"]):
            place = result["locations"][0]["physicalLocation"]
            found.append(version.finding("codeql-c" if language == "cpp" else "codeql-" + language, result["ruleId"], place["artifactLocation"]["uri"], place.get("region", {}).get("startLine", 1),
                                         result["message"]["text"].split("\n")[0]))

    return found


def each_file(version, function):
    """Run a tool on each C file, several at the same time."""
    with concurrent.futures.ThreadPoolExecutor(max(CPUS * 2 // 3, 1)) as pool:
        return "\n".join(pool.map(function, version.commands().values()))


def clang_tidy(version):
    def check(entry):
        result = run([program("clang-tidy"), "-p", version.build, "--quiet", "--checks=" + ",".join(TIDY), entry["file"]])

        if "clang-diagnostic-error" in result.stdout or result.returncode < 0:
            raise ToolFailed(f"clang-tidy: {entry['file']}: {(result.stdout or result.stderr)[:400]}")

        return result.stdout

    return parse(version, "clang-tidy", each_file(version, check), GCC_LINE)


def gcc_analyzer(version):
    def check(entry):
        command = shlex.split(entry["command"])
        command[command.index("-o") + 1] = os.devnull
        return need([*command, "-fanalyzer"], cwd=entry["directory"], env=dict(os.environ, LC_ALL="C")).stderr

    return parse(version, "gcc", each_file(version, check), GCC_LINE)


def cppcheck(version):
    result = need([program("cppcheck"), "--project=" + os.path.join(version.build, "compile_commands.json"), "-j", str(CPUS // 2 or 1), "--quiet", "--inline-suppr",
                   *CPPCHECK, "--template={file}:{line}: warning: {message} [{id}]"])
    return parse(version, "cppcheck", result.stderr, GCC_LINE)


def ruff(version):
    result = need([program("ruff"), "check", "--isolated", "--no-cache", "--select", RUFF, "--ignore", RUFF_IGNORED, "--output-format=json", version.source], (0, 1))
    return [version.finding("ruff", item["code"] or "syntax", item["filename"], item["location"]["row"], item["message"]) for item in json.loads(result.stdout)]


def shellcheck(version):
    files = []

    for directory, _, names in os.walk(version.source):
        for name in names:
            with open(os.path.join(directory, name), "rb") as f:
                if re.match(rb"#!.*\b(ba|da)?sh\b", f.readline(200)):
                    files.append(os.path.join(directory, name))

    return parse(version, "shellcheck", need([program("shellcheck"), "-S", "warning", "-f", "gcc", *sorted(files)], (0, 1)).stdout, GCC_LINE)


C_FILES = r"\.(c|h|in|cmake)$|CMakeLists\.txt$"
# The function of each tool, and the files that it reads: the results are the same as long as these files do not change
TOOLS = {
    "codeql-c": (lambda version: codeql(version, "cpp"), C_FILES),
    "codeql-python": (lambda version: codeql(version, "python"), r"\.py$"),
    "codeql-javascript": (lambda version: codeql(version, "javascript"), r"\.(js|html)$"),
    "codeql-actions": (lambda version: codeql(version, "actions"), r"^\.github/"),
    "clang-tidy": (clang_tidy, C_FILES),
    "gcc": (gcc_analyzer, C_FILES),
    "cppcheck": (cppcheck, C_FILES),
    "ruff": (ruff, r"\.py$"),
    "shellcheck": (shellcheck, r"(\.sh|/[^.]+)$"),
}


def analyze(commit, tools):
    """What the tools find in a commit: the findings, with the text of their lines."""
    with open(os.path.abspath(__file__), "rb") as f:
        rules = f.read()

    files = need(["git", "-C", ROOT, "ls-tree", "-r", commit]).stdout.splitlines()

    def kept(tool):
        read = "\n".join(line for line in files if re.search(TOOLS[tool][1], line.split("\t")[1]))
        return os.path.join(HOME, "results", f"{tool}-{hashlib.sha256(rules + read.encode()).hexdigest()[:24]}.json")

    missing = [tool for tool in tools if not os.path.exists(kept(tool))]

    if missing:
        version = Version(commit)

        if any(TOOLS[tool][1] == C_FILES for tool in missing):
            version.compile("codeql-c" in missing)

        os.makedirs(os.path.join(HOME, "results"), exist_ok=True)

        with concurrent.futures.ThreadPoolExecutor(3) as pool:
            jobs = {tool: pool.submit(TOOLS[tool][0], version) for tool in missing}

            for tool, job in jobs.items():
                # A header is seen once for each file that includes it
                found = sorted({finding for finding in job.result() if finding})

                with open(kept(tool), "w", encoding="utf-8") as f:
                    json.dump([[finding, version.line(finding)] for finding in found], f)

        shutil.rmtree(version.dir)

    found = []

    for tool in tools:
        with open(kept(tool), encoding="utf-8") as f:
            found += [(Finding(*finding), line) for finding, line in json.load(f)]

    return found


def added(new, old):
    """What is in the new version and not in the old one. The same rule on the same text is the same defect, where it is now."""
    def key(item):
        return (item[0].tool, item[0].rule, item[0].file, item[1])

    left = collections.Counter(map(key, old))
    result = []

    for item in new:
        if left[key(item)]:
            left[key(item)] -= 1
        else:
            result.append(item)

    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("version", nargs="?", default="HEAD")
    parser.add_argument("--base", default="origin/master")
    parser.add_argument("--all", action="store_true")
    parser.add_argument("--only", nargs="+", choices=TOOLS, default=list(TOOLS))
    parser.add_argument("--install", action="store_true")
    options = parser.parse_args()

    if options.install:
        install()
        return 0

    there = {tool: os.path.exists(CODEQL) if tool.startswith("codeql") else bool(program(tool)) for tool in options.only}
    tools = [tool for tool in options.only if there[tool]]

    for tool in options.only:
        if not there[tool]:
            print(f"SKIPPED {tool}: not installed")

    def commit(name):
        return need(["git", "-C", ROOT, "rev-parse", "--verify", name + "^{commit}"]).stdout.strip()

    start = time.monotonic()
    new, old = commit(options.version), None if options.all else commit(options.base)
    found = analyze(new, tools)
    shown = found if options.all else added(found, analyze(old, tools))

    for finding, _ in shown:
        print(f"{finding.file}:{finding.line}: {finding.text} [{finding.tool}: {finding.rule}]")

    counts = collections.Counter(finding.tool for finding, _ in shown)
    print(f"{'found' if options.all else 'added'}:", ", ".join(f"{tool} {counts[tool]}" for tool in tools), f"({new[:8]}{'' if options.all else ' against ' + old[:8]}, {time.monotonic() - start:.0f} s)")
    return 1 if shown else 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except ToolFailed as error:
        print(error, file=sys.stderr)
        sys.exit(2)

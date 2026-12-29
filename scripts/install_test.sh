#!/bin/sh
# Check that an upgrade keeps the configuration of the game, and backs it up.
#
# Usage: scripts/install_test.sh [cmake options]
#
# Configures, builds and installs a copy of the sources in a temporary directory.
# The game directory of these sources is not touched.

set -eu
export LC_ALL=C

src=$(cd "$(dirname "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
game="$work/a game"
log="$work/log"

fail()
{
	echo "FAILED: $1"
	tail -n 40 "$log"
	exit 1
}

upgrade()
{
	cmake --build "$work/build" --target install-upgrade >"$log" 2>&1 || fail "the installation"
}

mkdir "$work/src"
(cd "$src" && tar cf - --exclude=./build --exclude=./game --exclude=./.git .) | tar xf - -C "$work/src"
cmake -S "$work/src" -B "$work/build" -DCMAKE_INSTALL_PREFIX="$game" "$@" >"$log" 2>&1 || fail "the configuration"
cmake --build "$work/build" -j "$(getconf _NPROCESSORS_ONLN)" >"$log" 2>&1 || fail "the build"

upgrade
for f in netmush.conf alias.conf compat.conf netmush.conf.example; do
	[ -s "$game/configs/$f" ] || fail "the first installation has no $f"
done
[ -z "$(ls "$game/backups")" ] || fail "the first installation made a backup"
for f in netmush-telnet netmush-dns netmush-password; do
	[ -x "$game/$f" ] || fail "the first installation has no $f"
done
grep -q "^\[TinyMUSH\]" "$game/ufw/tinymush" || fail "the first installation has no profile for UFW"
for f in recover dbconvert; do
	[ "$(readlink -f "$game/$f")" = "$(readlink -f "$game/netmush")" ] || fail "$f is not a link to netmush"
done
echo "ok     first installation"

for f in netmush alias compat mine; do
	echo "# changed by the test: $f" >>"$game/configs/$f.conf"
done
rm "$game/configs/netmush.conf.example"
cp -R "$game/configs" "$work/expected"

upgrade
for f in netmush alias compat mine; do
	cmp "$work/expected/$f.conf" "$game/configs/$f.conf" || fail "$f.conf was changed"
	cmp "$work/expected/$f.conf" "$game"/backups/upgrade-[0-9]*/$f.conf || fail "$f.conf is not in the backup"
done
[ -s "$game/configs/netmush.conf.example" ] || fail "netmush.conf.example was not installed"
echo "ok     upgrade: configuration kept and backed up"

rm "$game/configs/alias.conf"
upgrade
cmp "$src/src/configs/alias.conf" "$game/configs/alias.conf" || fail "the missing alias.conf was not installed"
cmp "$work/expected/netmush.conf" "$game/configs/netmush.conf" || fail "netmush.conf was changed"
echo "ok     upgrade: missing file installed"

# install-fresh only erases the directory of a game
rm "$game/netmush"
if cmake --build "$work/build" --target install-fresh >"$log" 2>&1; then
	fail "install-fresh erased a directory that is not a game"
fi
cmp "$work/expected/mine.conf" "$game/configs/mine.conf" || fail "install-fresh erased a file before it refused"
upgrade
cmake --build "$work/build" --target install-fresh >"$log" 2>&1 || fail "install-fresh"
[ ! -e "$game/configs/mine.conf" ] && [ -x "$game/netmush" ] || fail "install-fresh did not replace the game"
echo "ok     install-fresh"

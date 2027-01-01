#!/bin/sh
# Install a TinyMUSH game, then keep it up to date.
#
#   curl -fsSL https://raw.githubusercontent.com/TinyMUSH/TinyMUSH/master/install.sh | sh
#
# The script asks what it needs, then makes a directory with everything: sources, game,
# and a copy of itself, named "tinymush". This copy starts, stops, changes and updates
# the game: see "tinymush help". It is in INSTALL.md.
#
# It is written for any sh (dash, bash 3.2...). Everything is in functions, and the last
# line calls the first one: a download that is cut does nothing.

# A higher number replaces the copies already installed, at their next update
INSTALLER_VERSION=3

REPOSITORY=https://github.com/TinyMUSH/TinyMUSH.git
MUDCORE_REPOSITORY=https://github.com/TinyMUSH/MudCore.git
SCRIPT_URL=https://raw.githubusercontent.com/TinyMUSH/TinyMUSH/master/install.sh
MODULES="mail comsys bbs space sql agent"
PACKAGES_APT="git build-essential cmake python3 ca-certificates tar xz-utils libcrypt-dev liblmdb-dev libgdbm-dev libpcre2-dev libutf8proc-dev libssh-dev libsqlite3-dev zlib1g-dev libssl-dev"
PACKAGES_BREW="git cmake python3 xz lmdb gdbm pcre2 utf8proc libxcrypt libssh openssl"

# Texts that belong to the game: an update keeps those that were changed
TEXTS="badsite connect connect_telnet connect_ssh connect_tls connect_api create_reg down full guest htmlconn motd news newuser plushelp quit register wizmotd wiznews"

# ----------------------------------------------------------------------------
# Messages and questions
# ----------------------------------------------------------------------------

say()
{
	printf '%s\n' "$*"
}

title()
{
	printf '\n%s== %s%s\n' "$BOLD" "$*" "$PLAIN"
}

warn()
{
	printf '%s! %s%s\n' "$BOLD" "$*" "$PLAIN" >&2
}

fail()
{
	printf '%sError: %s%s\n' "$BOLD" "$*" "$PLAIN" >&2
	exit 1
}

# read_answer VARIABLE: one line from the person, not from the pipe that has the script
read_answer()
{
	IFS= read -r "$1" <&3 || fail "no answer: the terminal is closed."
}

# ask NAME QUESTION DEFAULT [CHECK]: the answer is in the variable NAME. It is not asked if
# --set gave it. CHECK is a function that refuses a wrong answer, and says why.
ask()
{
	eval "answer=\${SET_$1-}; given=\${SET_$1+yes}"

	while :; do
		if [ -z "$given" ]; then
			answer=

			if [ -z "$YES" ]; then
				if [ -n "$3" ]; then
					printf '%s [%s]: ' "$2" "$3"
				else
					printf '%s: ' "$2"
				fi

				read_answer answer
			fi

			[ -n "$answer" ] || answer=$3
		fi

		if [ -z "${4-}" ] || "$4" "$answer"; then
			break
		fi

		[ -z "$given$YES" ] || fail "wrong value for $1: $answer"
	done

	eval "$1=\$answer"
}

is_yes_or_no()
{
	case $1 in
	[yY] | [yY][eE][sS] | [nN] | [nN][oO]) return 0 ;;
	esac

	say "  Please answer y or n."
	return 1
}

# confirm NAME QUESTION y|n: true for yes. NAME keeps the answer, y or n
confirm()
{
	ask "$1" "$2 (y/n)" "$3" is_yes_or_no

	case $answer in
	[yY]*) eval "$1=y" ;;
	*) eval "$1=n"; return 1 ;;
	esac
}

is_choice()
{
	case $1 in
	'' | *[!0-9]* | ????*) ;;
	*) if [ "$1" -ge 1 ] && [ "$1" -le "$choices" ]; then return 0; fi ;;
	esac

	say "  Please answer with a number from 1 to $choices."
	return 1
}

# ----------------------------------------------------------------------------
# The computer
# ----------------------------------------------------------------------------

have()
{
	command -v "$1" >/dev/null 2>&1
}

as_root()
{
	if [ "$(id -u)" -eq 0 ]; then
		(umask 022 && "$@")
	elif have sudo; then
		(umask 022 && sudo "$@")
	else
		warn "This needs the administrator, and there is no sudo. As root, type: $*"
		return 1
	fi
}

missing_packages()
{
	for package in $1; do
		case $2 in
		apt) dpkg-query -W -f '${Status}' "$package" 2>/dev/null | grep -q 'ok installed' ;;
		brew) brew list --versions "$package" >/dev/null 2>&1 ;;
		esac || printf '%s ' "$package"
	done
}

install_packages()
{
	if have apt-get && have dpkg-query; then
		missing=$(missing_packages "$PACKAGES_APT" apt)
		[ -n "$missing" ] || return 0
		say "TinyMUSH needs these packages: $missing"
		confirm PACKAGES "Install them now?" y || fail "install them, then start again."
		as_root apt-get update -q >>"$LOG" 2>&1 || warn "apt-get update failed: trying with the lists of this computer."
		# shellcheck disable=SC2086
		as_root env DEBIAN_FRONTEND=noninteractive apt-get install -qy $missing >>"$LOG" 2>&1 || show_log "the packages could not be installed."
	elif have brew; then
		missing=$(missing_packages "$PACKAGES_BREW" brew)

		# Those of Apple are enough, when its tools are installed
		for program in git python3; do
			! "$program" --version >/dev/null 2>&1 || missing=$(printf '%s' "$missing" | sed "s/$program //")
		done

		[ -n "$missing" ] || return 0
		say "TinyMUSH needs these packages: $missing"
		confirm PACKAGES "Install them now with Homebrew?" y || fail "install them, then start again."
		# shellcheck disable=SC2086
		brew install $missing >>"$LOG" 2>&1 || show_log "the packages could not be installed."
	else
		wanted=

		for program in git cmake python3 cc make tar xz; do
			have "$program" || wanted="$wanted $program"
		done

		[ -z "$wanted" ] || fail "please install:$wanted, and the libraries lmdb, pcre2, utf8proc, crypt, and also libssh, sqlite3, zlib, openssl if you can."
		say "I do not know the packages of this system. If a library is missing, the build will say which one."
	fi
}

show_log()
{
	warn "The last lines of $LOG:"
	tail -n 25 "$LOG" >&2
	fail "$1"
}

# As many compilers as the processors and the memory allow
build_jobs()
{
	jobs=$(getconf _NPROCESSORS_ONLN 2>/dev/null) || jobs=1

	if [ -r /proc/meminfo ]; then
		memory=$(awk '/^MemAvailable:/ { print int($2 / 1024 / 500) }' /proc/meminfo)
		[ -z "$memory" ] || [ "$memory" -ge "$jobs" ] || jobs=$memory
	fi

	[ "$jobs" -ge 1 ] || jobs=1
	echo "$jobs"
}

port_is_free()
{
	python3 -I - "$1" <<'PYTHON'
import socket, sys
for family, address in ((socket.AF_INET, "0.0.0.0"), (socket.AF_INET6, "::")):
    try:
        with socket.socket(family, socket.SOCK_STREAM) as s:
            s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            if family == socket.AF_INET6:
                s.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_V6ONLY, 1)
            s.bind((address, int(sys.argv[1])))
    except OSError as problem:
        if family == socket.AF_INET or "in use" in str(problem):
            sys.exit(1)
PYTHON
}

is_port()
{
	case $1 in
	'' | *[!0-9]* | ??????*) say "  A port is a number."; return 1 ;;
	esac

	if [ "$1" -lt 1024 ] || [ "$1" -gt 65535 ]; then
		say "  Choose a port from 1024 to 65535."
		return 1
	fi

	if [ "$1" = "${PORT_TAKEN-}" ]; then
		say "  The game already uses this port for Telnet."
		return 1
	fi

	# When the settings change, the game itself uses its ports
	case " ${PORTS_OF_GAME-} " in
	*" $1 "*) return 0 ;;
	esac

	if ! port_is_free "$1"; then
		say "  Another program uses the port $1."
		return 1
	fi
}

is_ssh_port()
{
	[ "$1" = no ] || is_port "$1"
}

is_line()
{
	case $1 in
	'') say "  Please write something."; return 1 ;;
	*'
'* | *'#'*) say "  This cannot have a # sign."; return 1 ;;
	esac
}

# ----------------------------------------------------------------------------
# What the script remembers: DIRECTORY/install.conf, one NAME=value for each line. The
# settings of the game are not there: configs/netmush.conf is the only place for them.
# ----------------------------------------------------------------------------

REMEMBERED="directory repository branch version mudcore origin boot game storage service"

save_state()
{
	{
		say "# Written by $DIR/tinymush. The settings of the game are in $GAME/configs/netmush.conf"

		for name in $REMEMBERED; do
			eval "printf '%s=%s\n' \"\$name\" \"\${STATE_$name-}\""
		done
	} >"$DIR/install.conf.new" && mv "$DIR/install.conf.new" "$DIR/install.conf" || fail "cannot write $DIR/install.conf"
}

# The file is read, not run
load_state()
{
	[ -r "$DIR/install.conf" ] || fail "$DIR/install.conf is missing: this is not a directory made by the installer."

	while IFS='=' read -r name value; do
		case " $REMEMBERED " in
		*" $name "*) eval "STATE_$name=\$value" ;;
		esac
	done <"$DIR/install.conf"

	[ -z "$REPOSITORY_GIVEN" ] || STATE_repository=$REPOSITORY
	REPOSITORY=$STATE_repository
	# A game that was installed by hand stays in its own directory
	GAME=${STATE_game:-$DIR/game}
	CONF=$GAME/configs/netmush.conf
}

# The list of the games of this account, to find them again
games_list()
{
	echo "${XDG_CONFIG_HOME:-$HOME/.config}/tinymush/installations"
}

register_game()
{
	list=$(games_list)
	mkdir -p "$(dirname "$list")" || return 0

	{
		[ ! -r "$list" ] || grep -vxF -e "$DIR" -e "${1:-$DIR}" "$list"
		say "$DIR"
	} >"$list.new"

	mv "$list.new" "$list"
}

known_games()
{
	list=$(games_list)
	[ -r "$list" ] || return 0

	while IFS= read -r place; do
		[ ! -r "$place/install.conf" ] || say "$place"
	done <"$list"
}

# ----------------------------------------------------------------------------
# netmush.conf
# ----------------------------------------------------------------------------

# conf_get FILE NAME...: value of the first line that has one of these names, without its comment
conf_get()
{
	file=$1
	shift
	[ -r "$file" ] || return 0
	awk -v names=" $* " '
		index(names, " " $1 " ") && !/^#/ {
			sub(/^[ \t]*[^ \t]+[ \t]+/, "")
			sub(/[ \t]#([^0-9].*)?$/, "")
			sub(/[ \t\r]+$/, "")
			print
			exit
		}' "$file"
}

# conf_set FILE NAME VALUE: change the line, or the example in a comment, or add one at the end
conf_set()
{
	CONF_VALUE=$3 awk -v name="$2" '
		{ line[NR] = $0 }
		!/^#/ && $1 == name && !active { active = NR }
		!example && $0 ~ ("^#[ \t]*" name "[ \t]") && $0 !~ /^# --/ { example = NR }
		END {
			new = name "\t" (length(name) < 8 ? "\t" : "") ENVIRON["CONF_VALUE"]
			at = active ? active : example
			for (i = 1; i <= NR; i++) print (i == at ? new : line[i])
			if (!at) print new
		}' "$1" >"$1.new" && cat "$1.new" >"$1" && rm "$1.new" || fail "cannot change $1"
}

# conf_unset FILE NAME [VALUE]: turn the lines into comments
conf_unset()
{
	awk -v name="$2" -v value="${3-}" '
		!/^#/ && $1 == name && (value == "" || $2 == value) { print "# " $0; next }
		{ print }' "$1" >"$1.new" && cat "$1.new" >"$1" && rm "$1.new" || fail "cannot change $1"
}

conf_has_module()
{
	awk -v module="$2" '!/^#/ && $1 == "module" && ($2 == module || $2 == "db_" module) { found = 1 } END { exit !found }' "$1"
}

conf_module()
{
	if [ "$3" = y ]; then
		conf_has_module "$1" "$2" && return 0
		# The settings of a module come after its line: an example in a comment is at the right place
		awk -v module="$2" '
			!done && $0 ~ ("^#[ \t]*module[ \t]+" module "[ \t]*$") { print "module\t\t" module; done = 1; next }
			{ print }
			END { if (!done) print "module\t\t" module }' "$1" >"$1.new" && cat "$1.new" >"$1" && rm "$1.new" || fail "cannot change $1"
	else
		conf_unset "$1" module "$2"
		conf_unset "$1" module "db_$2"
	fi
}

# The places of the game in its configuration, which has complete paths
conf_places()
{
	conf_set "$CONF" backup_home "$GAME/backups"
	conf_set "$CONF" database_home "$GAME/db"
	conf_set "$CONF" log_home "$GAME/logs"
	conf_set "$CONF" pid_home "$GAME"
	conf_set "$CONF" text_home "$GAME/docs"
	conf_set "$CONF" binary_home "$GAME"
	conf_set "$CONF" modules_home "$GAME/modules"
	conf_set "$CONF" scripts_home "$GAME/scripts"
	conf_unset "$CONF" common_text_home
}

# ----------------------------------------------------------------------------
# The game
# ----------------------------------------------------------------------------

# game_running DIRECTORY: number of the process of a game that runs there. A file .pid can be
# old, and its number belong to another program: /proc tells, where it exists
game_running()
{
	if [ -d /proc/self/cwd ]; then
		for process in /proc/[0-9]*; do
			[ "$(readlink "$process/cwd" 2>/dev/null)" = "$1" ] || continue

			case $(cat "$process/comm" 2>/dev/null) in
			netmush | netmux | netrhost) echo "${process#/proc/}"; return 0 ;;
			esac
		done

		return 1
	fi

	for file in "$1"/*.pid; do
		[ -r "$file" ] || continue
		number=$(sed 1q "$file")

		case $number in
		'' | *[!0-9]*) continue ;;
		esac

		case $(ps -p "$number" -o comm= 2>/dev/null) in
		*netmush* | *netmux* | *netrhost*) echo "$number"; return 0 ;;
		esac
	done

	return 1
}

# start_game CONFIGURATION [OPTIONS...]: true when the game is ready
start_game()
{
	conf=$1
	shift
	pidfile=$(conf_get "$conf" mush_shortname)
	pidfile=$GAME/${pidfile:-netmush}.pid
	rm -f "$pidfile"

	# The server writes this file when it is ready
	if [ $# -gt 0 ] || [ "$conf" != "$CONF" ] || [ -z "$STATE_service" ]; then
		(cd "$GAME" && umask 077 && ./netmush "$@" "$conf") >>"$LOG" 2>&1 </dev/null 3<&- || return 1
	elif ! service_do start; then
		warn "The service ${STATE_service#* } could not start the game: starting it without its service."
		(cd "$GAME" && umask 077 && ./netmush "$conf") >>"$LOG" 2>&1 </dev/null 3<&- || return 1
	fi

	waited=0

	while [ ! -s "$pidfile" ]; do
		sleep 1
		waited=$((waited + 1))

		if [ "$waited" -gt 5 ] && ! game_running "$GAME" >/dev/null || [ "$waited" -gt 600 ]; then
			return 1
		fi
	done

	sleep 1
	game_running "$GAME" >/dev/null
}

# stop_process PID: ask the server to save and stop, and wait
stop_process()
{
	kill -QUIT "$1" 2>/dev/null || return 1
	waited=0

	while kill -0 "$1" 2>/dev/null; do
		sleep 1
		waited=$((waited + 1))
		[ "$waited" -lt 120 ] || return 1
	done
}

# service_do ACTION: with the service that somebody made for this game
service_do()
{
	case $STATE_service in
	"user "*) systemctl --user "$1" "${STATE_service#* }" >>"$LOG" 2>&1 ;;
	"system "*) as_root systemctl "$1" "${STATE_service#* }" ;;
	esac
}

# The command to type for this service: service_command ACTION
service_command()
{
	say "systemctl $([ "${STATE_service%% *}" != user ] || echo "--user ")$1 ${STATE_service#* }"
}

stop_game()
{
	game_running "$GAME" >/dev/null || return 0

	# Without its service, systemd could start the game again in the middle of an update
	if [ -n "$STATE_service" ] && ! service_do stop; then
		case $($(service_command "show -p Restart") 2>/dev/null) in
		*=no | *=on-failure | *=on-abnormal | *=on-abort | *=on-watchdog) ;;
		*) fail "the service of the game must be stopped first, with: $(service_command stop)" ;;
		esac
	fi

	pid=$(game_running "$GAME") || return 0
	stop_process "$pid" || fail "the game (process $pid) does not stop. Nothing was changed."
}

why_not_started()
{
	warn "The game did not start. The last lines of its log:"
	name=$(conf_get "$CONF" mush_shortname)
	tail -n 15 "$GAME/logs/${name:-netmush}.log" >&2 2>/dev/null || tail -n 15 "$LOG" >&2
}

# ----------------------------------------------------------------------------
# Sources and build
# ----------------------------------------------------------------------------

# The version to install: the last one that was published, or the end of a branch
newest_version()
{
	if [ -n "$STATE_branch" ]; then
		git -C "$DIR/source" rev-parse --verify -q "refs/remotes/origin/$STATE_branch^{commit}"
	else
		git -C "$DIR/source" tag --list 'v[0-9]*' --sort=-v:refname | sed 1q
	fi
}

get_sources()
{
	if [ ! -d "$DIR/source/.git" ]; then
		say "Downloading the sources of TinyMUSH..."
		rm -rf "$DIR/source"
		git clone -q --filter=blob:none --no-checkout "$REPOSITORY" "$DIR/source" >>"$LOG" 2>&1 || show_log "the sources could not be downloaded."
	else
		git -C "$DIR/source" remote set-url origin "$REPOSITORY"
		git -C "$DIR/source" fetch -q --tags --force --prune origin >>"$LOG" 2>&1 || show_log "the new versions could not be downloaded."
	fi
}

use_version()
{
	# The version of a server that was built by hand can be unknown
	[ -n "$1" ] || return 0
	git -C "$DIR/source" checkout -q --force --detach "$1" >>"$LOG" 2>&1 || show_log "the version $1 could not be found."
}

version_name()
{
	[ -n "$1" ] || { say "unknown version"; return 0; }
	git -C "$DIR/source" describe --tags --always "$1" 2>/dev/null
}

build_server()
{
	say "Building the server. This takes a few minutes..."

	# A build directory that was moved cannot be used again
	if [ -r "$DIR/build/CMakeCache.txt" ] && ! grep -qxF "CMAKE_HOME_DIRECTORY:INTERNAL=$DIR/source" "$DIR/build/CMakeCache.txt"; then
		rm -rf "$DIR/build"
	fi

	# A server only reads the database that it was built for
	storage=
	[ "$STATE_storage" != gdbm ] || storage="-DUSE_LMDB=OFF -DUSE_GDBM=ON"
	[ "$STATE_storage" != memory ] || storage="-DUSE_LMDB=OFF -DUSE_MEMORY=ON"
	# shellcheck disable=SC2086
	cmake -S "$DIR/source" -B "$DIR/build" $storage -DCMAKE_BUILD_TYPE=Release -DTINYMUSH_INSTALL=personal -DCMAKE_INSTALL_PREFIX="$GAME" >>"$LOG" 2>&1 &&
		cmake --build "$DIR/build" -j "$(build_jobs)" >>"$LOG" 2>&1
}

install_server()
{
	cmake --build "$DIR/build" --target install-upgrade >>"$LOG" 2>&1
}

# The script of the sources replaces this copy, if it is newer or if there is none
install_script()
{
	latest_script=$DIR/source/install.sh

	if [ ! -r "$latest_script" ]; then
		[ -x "$DIR/tinymush" ] || download "$SCRIPT_URL" "$DIR/tinymush.new" || return 1
	elif [ -x "$DIR/tinymush" ] && [ "$(script_version "$latest_script")" -le "$(script_version "$DIR/tinymush")" ]; then
		return 1
	else
		cp "$latest_script" "$DIR/tinymush.new"
	fi

	[ -s "$DIR/tinymush.new" ] && sh -n "$DIR/tinymush.new" && chmod 700 "$DIR/tinymush.new" && mv "$DIR/tinymush.new" "$DIR/tinymush"
}

script_version()
{
	number=$(sed -n 's/^INSTALLER_VERSION=\([0-9][0-9]*\)$/\1/p' "$1" | sed 1q)
	echo "${number:-0}"
}

download()
{
	if have curl; then
		curl -fsSL "$1" -o "$2"
	else
		wget -qO "$2" "$1"
	fi
}

# ----------------------------------------------------------------------------
# Talk to the game as God, from this computer
# ----------------------------------------------------------------------------

# god_commands PORT: the first line of the input is the password, the others are the
# commands. True if the last command was run
god_commands()
{
	python3 -I -c '
import socket, sys, time

password, *commands = sys.stdin.read().splitlines()

with socket.create_connection(("127.0.0.1", int(sys.argv[1])), 20) as game:
    game.settimeout(20)

    def until(text):
        seen = b""
        while text not in seen:
            data = game.recv(65536)
            if not data:
                break
            seen += data
        return text in seen

    game.sendall(f"connect #1 {password}\r\n".encode())
    for command in commands:
        game.sendall(command.encode() + b"\r\n")
    # The answer is not in the command: an echo cannot be taken for it
    game.sendall(b"think INSTALLER-[add(40,2)]\r\n")
    done = until(b"INSTALLER-42")
    game.sendall(b"QUIT\r\n")
    until(b"\0")
    sys.exit(0 if done else 1)
' "$1"
}

# ----------------------------------------------------------------------------
# Questions about the game
# ----------------------------------------------------------------------------

module_text()
{
	case $1 in
	mail) echo "mail: messages between the players (@mail)" ;;
	comsys) echo "comsys: channels to talk to everybody (addcom, comlist)" ;;
	bbs) echo "bbs: bulletin board (@bbread, @bbpost)" ;;
	space) echo "space: ships that fly in space, for your softcode" ;;
	sql) echo "sql: SQL databases for your softcode (SQLite)" ;;
	agent) echo "agent: lets AI assistants and programs of this computer play a character" ;;
	esac
}

ask_modules()
{
	title "Modules"
	say "The modules add commands to the game. You can change them later."

	for module in $MODULES; do
		default=n
		! conf_has_module "$CONF" "$module" || default=y

		if confirm "MODULE_$module" "  $(module_text "$module")" "$default"; then
			conf_module "$CONF" "$module" y
		else
			conf_module "$CONF" "$module" n
		fi
	done
}

ask_settings()
{
	title "Settings"
	ask NAME "Name of the game" "$(conf_get "$CONF" mush_name mud_name)" is_line
	conf_set "$CONF" mush_name "$NAME"
	old=$(conf_get "$CONF" mush_owner)
	[ "$old" != mush_admin@tinymush.net ] || old=
	ask OWNER "Address of the administrator, shown to clients and lists of games (empty: none)" "$old"

	if [ -n "$OWNER" ] && is_line "$OWNER"; then
		conf_set "$CONF" mush_owner "$OWNER"
	fi

	PORT_TAKEN=
	default=$(conf_get "$CONF" port)
	default=${default:-6250}

	# Propose a port that works
	while [ "$default" -lt 65000 ] && ! is_port "$default" >/dev/null; do
		default=$((default + 10))
	done

	ask PORT "Port for the players, by Telnet" "$default" is_port
	conf_set "$CONF" port "$PORT"
	PORT_TAKEN=$PORT

	if [ -x "$GAME/netmush-ssh" ]; then
		default=$(conf_get "$CONF" ssh_port)

		# A game that has no SSH yet: the usual port, unless it is taken
		if [ -z "$default" ] && [ -z "${PORTS_OF_GAME-}" ]; then
			default=6222
			is_ssh_port 6222 >/dev/null || default=no
		fi

		say "Telnet does not hide the passwords on the network. SSH does."
		ask SSH_PORT "Port for the players, by SSH (no: without SSH)" "${default:-no}" is_ssh_port

		if [ "$SSH_PORT" = no ]; then
			conf_unset "$CONF" ssh_port
		else
			conf_set "$CONF" ssh_port "$SSH_PORT"
		fi
	fi

	default=y
	[ "$(conf_get "$CONF" ipv6)" = yes ] || default=n
	confirm IPV6 "Accept the players by IPv6 too" "$default" && conf_set "$CONF" ipv6 yes || conf_set "$CONF" ipv6 no

	# Two lines, that the script recognizes. The other rules of the sites are not its business
	default=y
	! grep -q '^register_site[[:space:]]*0\.0\.0\.0/0$' "$CONF" || default=n
	awk '!($1 == "register_site" && ($2 == "0.0.0.0/0" || $2 == "::/0"))' "$CONF" >"$CONF.new" && cat "$CONF.new" >"$CONF" && rm "$CONF.new" || fail "cannot change $CONF"

	if ! confirm VISITORS_CREATE "Can the visitors create their character themselves? With n, a wizard creates them" "$default"; then
		printf 'register_site\t0.0.0.0/0\nregister_site\t::/0\n' >>"$CONF"
	fi
}

has_no_space()
{
	case $1 in
	'') return 0 ;;
	*[!!-~]*) say "  Use only letters, digits and signs without accents, and no space."; return 1 ;;
	esac

	if [ "${#1}" -lt 8 ]; then
		say "  Use at least 8 characters."
		return 1
	fi
}

# The password of God, typed twice and not shown. Empty: the script makes one
hide_typing()
{
	HIDDEN=y
	stty -echo <&3 2>/dev/null
}

# Only after hide_typing: in the background, the system suspends a program that changes the terminal
show_typing()
{
	[ -z "$HIDDEN" ] || stty echo <&3 2>/dev/null
	HIDDEN=
}

ask_password()
{
	PASSWORD=${TINYMUSH_PASSWORD-}
	PASSWORD_MADE=

	while [ -z "$YES$PASSWORD" ]; do
		printf 'Password of God, the first administrator (empty: I make one): '
		hide_typing
		read_answer PASSWORD
		say
		[ -n "$PASSWORD" ] || { show_typing; break; }
		printf 'Again: '
		read_answer again
		show_typing
		say

		if ! has_no_space "$PASSWORD"; then
			PASSWORD=
		elif [ "$PASSWORD" != "$again" ]; then
			say "  They are different."
			PASSWORD=
		fi
	done

	[ -z "$PASSWORD" ] || has_no_space "$PASSWORD" || fail "wrong password."

	if [ -z "$PASSWORD" ]; then
		PASSWORD=$(LC_ALL=C tr -dc 'a-km-zA-HJ-NP-Z2-9' </dev/urandom | dd bs=16 count=1 2>/dev/null)
		PASSWORD_MADE=y
	fi
}

# ----------------------------------------------------------------------------
# Games to import
# ----------------------------------------------------------------------------

kind_name()
{
	case $1 in
	tinymush4) echo "TinyMUSH 4" ;;
	tinymush3) echo "TinyMUSH 3" ;;
	tinymux) echo "TinyMUX" ;;
	pennmush) echo "PennMUSH" ;;
	rhostmush) echo "RhostMUSH" ;;
	backup) echo "backup of TinyMUSH 4" ;;
	flatfile) echo "flatfile" ;;
	esac
}

# identify PATH: sets KIND, OLD (its directory, or the file) and OLD_CONF
identify()
{
	KIND=
	OLD_CONF=

	if [ -f "$1" ]; then
		OLD=$(cd "$(dirname "$1")" && pwd -P)/$(basename "$1")

		case $1 in
		*.txz | *.tgz | *.tbz | *.tar | *.tar.*) KIND=backup ;;
		*) KIND=flatfile ;;
		esac

		return 0
	fi

	for place in "$1" "$1/game" "$1/mux/game" "$1/Server/game"; do
		[ -d "$place" ] || continue
		OLD=$(cd "$place" && pwd -P) || continue

		if [ -f "$OLD/configs/netmush.conf" ]; then
			KIND=tinymush4
			OLD_CONF=$OLD/configs/netmush.conf
		elif [ -f "$OLD/netmush.conf" ] && [ -d "$OLD/data" ]; then
			KIND=tinymush3
			OLD_CONF=$OLD/netmush.conf
		elif [ -f "$OLD/netmux.conf" ]; then
			KIND=tinymux
			OLD_CONF=$OLD/netmux.conf
		elif [ -f "$OLD/netrhost.conf" ]; then
			KIND=rhostmush
			OLD_CONF=$OLD/netrhost.conf
		elif [ -f "$OLD/mush.cnf" ]; then
			KIND=pennmush
			OLD_CONF=$OLD/mush.cnf
		else
			continue
		fi

		return 0
	done

	return 1
}

# Directories that look like a game, one for each line
find_games()
{
	for root in "$HOME" /home /opt /srv /usr/local/games /var/lib/tinymush /Users; do
		[ ! -d "$root" ] || find "$root" -maxdepth 6 \
			\( -name .git -o -name node_modules -o -name build -o -name src -o -name backups -o -name Library \) -prune -o \
			-type f \( -name netmush.conf -o -name netmux.conf -o -name netrhost.conf -o -name mush.cnf \) -print 2>/dev/null
	done | while IFS= read -r file; do
		place=$(cd "$(dirname "$file")" 2>/dev/null && pwd -P) || continue
		[ "${place##*/}" != configs ] || place=${place%/*}

		case $place/ in
		"$DIR"/*) ;;
		*) say "$place" ;;
		esac
	done | sort -u | head -n 30
}

wait_until_stopped()
{
	while pid=$(game_running "$OLD"); do
		say "This game is running: what it does from now on would be lost, and a database in use cannot be read safely."

		if [ "$KIND" = tinymush4 ] && [ -z "$STOP_ASKED" ] && kill -0 "$pid" 2>/dev/null; then
			STOP_ASKED=y

			if confirm STOP_OLD "Stop it now? Its players will be disconnected" n; then
				stop_process "$pid" || warn "It does not stop."
				continue
			fi
		fi

		[ -z "$YES" ] || fail "the game of $OLD is running: stop it first."
		printf 'Stop it (@shutdown in the game), then press Enter. Type q to give up: '
		read_answer reply
		[ "$reply" != q ] || fail "the game of $OLD is running. It was not changed."
	done
}

first_file()
{
	for file; do
		if [ -s "$file" ]; then
			say "$file"
			return 0
		fi
	done

	return 1
}

# Write the files of the old game in $WORK/old, with its own programs. They can change the
# database that they read, so they work on a copy
export_old()
{
	mkdir -p "$WORK/old" "$WORK/new" "$WORK/copy"
	flat=$WORK/old/netmush.db.FLAT
	channels=
	mail=

	case $KIND in
	tinymush4)
		[ -x "$OLD/dbconvert" ] && program=$OLD/dbconvert || program="netmush --dbconvert"
		short=$(conf_get "$OLD_CONF" mush_shortname)
		short=${short:-netmush}
		place=$(conf_get "$OLD_CONF" database_home)

		# An old game that was moved still has its previous places in its configuration
		[ ! -d "$OLD/db" ] || place=$OLD/db

		if [ ! -d "$place/$short.db.lmdb" ] && [ ! -s "$place/$short.db.mem" ] && [ ! -s "$place/$short.db" ]; then
			refuse "there is no database $short.db in $place."
			return 1
		fi

		if ! cp -Rp "$place" "$WORK/copy/db" || ! cp -Rp "${OLD_CONF%/*}" "$WORK/copy/configs"; then
			refuse "$OLD cannot be read by this account."
			return 1
		fi

		copy=$WORK/copy/configs/netmush.conf
		conf_set "$copy" database_home "$WORK/copy/db"
		conf_set "$copy" log_home "$WORK/copy"
		[ ! -d "$OLD/modules" ] || conf_set "$copy" modules_home "$OLD/modules"
		# shellcheck disable=SC2086
		(cd "$OLD" && $program -f "$copy" --file "$flat" "$WORK/copy/db/$short.db") >>"$LOG" 2>&1 </dev/null || :
		;;
	tinymush3)
		database=$(first_file "$OLD"/data/*.gdbm) || { refuse "there is no database in $OLD/data."; return 1; }
		cp "$database" "$WORK/copy/" || { refuse "$database cannot be read by this account."; return 1; }
		(cd "$OLD" && ./bin/dbconvert -c "${OLD_CONF##*/}" -x "$WORK/copy/${database##*/}") >"$flat" 2>>"$LOG" </dev/null || :
		;;
	tinymux)
		name=$(conf_get "$OLD_CONF" input_database)
		name=${name##*/}
		name=${name:-netmux.db}

		if [ -r "$OLD/data/db_unload" ] && first_file "$OLD/data/${name%.db}".sqlite "$OLD/data/${name%.db}".dir >/dev/null; then
			cp -RL "$OLD/bin" "$OLD/data" "$WORK/copy/" 2>>"$LOG" || { refuse "$OLD cannot be read by this account."; return 1; }
			channels=$WORK/old/comsys.db
			mail=$WORK/old/mail.db
			(cd "$WORK/copy/data" && sh ./db_unload "${name%.db}" "$flat" -C "$channels" -m "$mail") >>"$LOG" 2>&1 </dev/null || :
		elif [ -s "$OLD/data/$name" ]; then
			# A game that was never started has its database in text
			flat=$OLD/data/$name
			channels=$OLD/data/comsys.db
			mail=$OLD/data/mail.db
		fi
		;;
	pennmush)
		if ! flat=$(first_file "$OLD"/data/outdb "$OLD"/data/outdb.gz); then
			refuse "there is no data/outdb or data/outdb.gz: only these forms can be read. See compress_program in mush.cnf."
			return 1
		fi

		channels=$(first_file "$OLD"/data/chatdb "$OLD"/data/chatdb.gz) || :
		mail=$(first_file "$OLD"/data/maildb "$OLD"/data/maildb.gz) || :
		;;
	rhostmush)
		if ! flat=$(first_file "$OLD"/data/netrhost.db.flat "$OLD"/data/*.flat); then
			refuse "there is no flatfile in $OLD/data. Type @dump/flat in this game, then start again."
			return 1
		fi
		;;
	backup)
		mkdir "$WORK/archive"

		if ! tar -xf "$OLD" -C "$WORK/archive" >>"$LOG" 2>&1 || ! flat=$(find "$WORK/archive" -type f -name '*.db.FLAT' | sed 1q) || [ -z "$flat" ]; then
			refuse "this archive is damaged, or is not a backup of TinyMUSH 4."
			return 1
		fi

		OLD_CONF=$(find "$WORK/archive" -type f -name netmush.conf | sed 1q)
		;;
	flatfile)
		flat=$OLD
		;;
	esac

	if [ ! -s "$flat" ] || [ ! -r "$flat" ]; then
		tail -n 5 "$LOG" >&2
		refuse "its database could not be exported. If you can make a flatfile with this game, start again and give me the file."
		return 1
	fi

	if [ "$KIND" = flatfile ]; then
		# TinyMUX and PennMUSH write their channels and mail apart
		place=$(dirname "$flat")
		channels=$(first_file "$place/comsys.db" "$place/chatdb" "$place/chatdb.gz") || :
		mail=$(first_file "$place/mail.db" "$place/maildb" "$place/maildb.gz") || :
	fi

	[ -s "$channels" ] || channels=
	[ -s "$mail" ] || mail=
}

# The reason for choose_old_game
refuse()
{
	REFUSED=$1
}

# Convert the files, or check that this server reads them. The result is in $WORK/new
check_old()
{
	new=$WORK/new/netmush.db.FLAT

	if [ "$(gunzip -c "$flat" 2>/dev/null | dd bs=1 count=2 2>/dev/null)" = +T ]; then
		gunzip -c "$flat" >"$WORK/old/plain.flat"
		flat=$WORK/old/plain.flat
	fi

	if [ "$(dd if="$flat" bs=1 count=2 2>/dev/null)" = +T ]; then
		# TinyMUSH 3 or 4: the server reads it. A file without its end was cut
		if ! tail -n 1 "$flat" | grep -qE '^(\+END|\*\*\*END OF DUMP\*\*\*)'; then
			refuse "this flatfile is not complete: its last line is missing."
			return 1
		fi

		if ! grep -qE '^(!|object )1$' "$flat"; then
			refuse "there is no #1 in this database: the game was never started, or it could not be read."
			return 1
		fi

		cp "$flat" "$new"

		# Mail, channels... next to it, under any name of game
		for file in "$(dirname "$flat")"/*_mod_*.FLAT; do
			[ ! -f "$file" ] || cp "$file" "$WORK/new/netmush_mod_${file##*_mod_}"
		done

		say "This game does not need a conversion."
		return 0
	fi

	set -- "$flat" "$new"
	[ -z "$channels" ] || set -- "$@" --channels "$channels"
	[ -z "$mail" ] || set -- "$@" --mail "$mail"
	[ "$SET_TINYMUX1" != y ] || set -- "$@" --tinymux1

	if ! python3 "$DIR/source/src/scripts/import_flatfile.py" "$@" >"$DIR/import-report.txt" 2>&1; then
		refuse "$(tail -n 1 "$DIR/import-report.txt")"
		return 1
	fi

	CONVERTED=y
	grep '^Converted: ' "$DIR/import-report.txt"
	lines=$(sed -n '/^To check:/,$p' "$DIR/import-report.txt" | wc -l)

	if [ "$lines" -gt 1 ]; then
		say "Some things have no equivalent, or must be checked. The list is in $DIR/import-report.txt"
		confirm SHOW_REPORT "Show it now?" n && cat "$DIR/import-report.txt"
	fi

	return 0
}

choose_old_game()
{
	title "The game to import"
	SET_TINYMUX1=${SET_TINYMUX1-n}

	while :; do
		if [ -n "${SET_OLD+yes}" ]; then
			path=$SET_OLD
		else
			[ -z "$YES" ] || fail "give the path of the old game with --set OLD=<path>"
			say "Looking for games on this computer..."
			found=$(find_games)
			choices=0

			if [ -n "$found" ]; then
				while IFS= read -r place; do
					choices=$((choices + 1))
					identify "$place" || :
					printf '  %d) %s (%s)\n' "$choices" "$place" "$(kind_name "$KIND")"
				done <<LIST
$found
LIST
			else
				say "I found none."
			fi

			choices=$((choices + 1))
			printf '  %d) another directory, a flatfile or a backup\n' "$choices"
			ask CHOICE "Which one" 1 is_choice

			if [ "$CHOICE" -eq "$choices" ]; then
				ask OLD_PATH "Path of the directory or of the file" ""
				path=$OLD_PATH

				# shellcheck disable=SC2088
				case $path in
				'~/'*) path=$HOME/${path#"~/"} ;;
				esac
			else
				path=$(printf '%s\n' "$found" | sed -n "${CHOICE}p")
			fi
		fi

		REFUSED=
		STOP_ASKED=
		CONVERTED=

		if ! identify "$path"; then
			REFUSED="there is no game that I know in $path"
		else
			say "$(kind_name "$KIND"): $OLD"
			[ -f "$OLD" ] || wait_until_stopped
			rm -rf "$WORK"
			mkdir -p "$WORK"

			if export_old && check_old; then
				say "This game can be imported. It stays where it is, unchanged."
				return 0
			fi
		fi

		warn "Cannot import: $REFUSED"
		[ -z "${SET_OLD+yes}" ] || exit 1
		say
	done
}

# Take the configuration of the old game: all of it from TinyMUSH 4, else only the name and the port
import_settings()
{
	[ -n "$OLD_CONF" ] || return 0

	if [ "$KIND" != tinymush4 ] && [ "$KIND" != backup ]; then
		# The modules of TinyMUSH 3 keep their data in text, and those of TinyMUSH 4 still read it
		for name in mail comsys; do
			[ "$KIND" != tinymush3 ] || [ ! -s "$OLD/data/mod_$name.db" ] || cp "$OLD/data/mod_$name.db" "$GAME/db/netmush_mod_$name.db"
		done

		value=$(conf_get "$OLD_CONF" mush_name mud_name)
		[ -z "$value" ] || conf_set "$CONF" mush_name "$value"
		value=$(conf_get "$OLD_CONF" port)
		value=${value%%[!0-9]*}
		[ -z "$value" ] || conf_set "$CONF" port "$value"
		return 0
	fi

	for file in "$(dirname "$OLD_CONF")"/*.conf; do
		cp "$file" "$GAME/configs/"
	done

	conf_places
	conf_set "$CONF" mush_shortname netmush
	place=$OLD
	texts=$OLD/docs
	[ -d "$texts" ] || texts=$(conf_get "$OLD_CONF" text_home)

	if [ "$KIND" = backup ]; then
		place=$WORK/archive
		texts=$(dirname "$(find "$WORK/archive" -type f -name connect.txt | sed 1q)")
	fi

	# Texts, key of the SSH server, certificate, SQL data
	for name in $TEXTS; do
		[ ! -f "$texts/$name.txt" ] || cp "$texts/$name.txt" "$GAME/docs/"
	done

	for name in ssh_host_key netmush.sqlite netmush.sqlite-wal; do
		file=$(first_file "$place/db/$name" "$place/$name") || continue
		cp -p "$file" "$GAME/db/"
	done

	[ ! -d "$place/tls" ] || cp -Rp "$place/tls" "$GAME/"
	say "The configuration, the texts and the key for SSH come from the old game."
}

# ----------------------------------------------------------------------------
# First start
# ----------------------------------------------------------------------------

# Only this computer can connect while the game is loaded, and has the password that
# everybody knows
private_configuration()
{
	private=$GAME/configs/install.conf

	{
		printf 'permit_site\t127.0.0.1/32\nforbid_site\t0.0.0.0/0\n'
		awk '$1 !~ /^(ssh_port|tls_port|api_port|ipv6|permit_site|forbid_site|register_site)$/' "$CONF"
	} >"$private"
}

# has_old_passwords FLATFILE: is there a password of 13 characters, made by the oldest crypt()?
has_old_passwords()
{
	awk '
		function old(text) { return length(text) == 15 && text ~ /^"[.\/0-9A-Za-z]*"$/ }
		password && old($0) || $1 == "&*Password" && old($NF) { found = 1; exit }
		{ password = ($0 == ">5") }
		END { exit !found }' "$1"
}

# set_password CONFIGURATION [OPTIONS]: write $PASSWORD in the database of the game, which must be stopped
set_password()
{
	conf=$1
	shift
	say "$PASSWORD" | (cd "$GAME" && umask 077 && ./netmush "$@" --reset-password "$conf") >>"$LOG" 2>&1 3<&-
}

# ----------------------------------------------------------------------------
# A game that was installed by hand
# ----------------------------------------------------------------------------

# can_adopt DIRECTORY: say why not in REFUSED. It changes nothing.
can_adopt()
{
	if ! identify "$1" || [ "$KIND" != tinymush4 ]; then
		REFUSED="there is no game of TinyMUSH 4 in $1. The others can be imported."
		return 1
	fi

	owner=$(ls -ld "$OLD" | awk '{ print $3 }')

	if [ "$owner" != "$(id -un)" ]; then
		REFUSED="this game belongs to $owner. $([ "$owner" = root ] && echo "Give it to an ordinary account first: a game must not run as root." || echo "Start again with this account.")"
		return 1
	fi

	if known_games | while IFS= read -r place; do ! grep -qxF "game=$OLD" "$place/install.conf" || say "$place"; done | grep -q . ||
		{ [ -r "${OLD%/*}/install.conf" ] && [ -x "${OLD%/*}/tinymush" ]; }; then
		REFUSED="this game already has its command tinymush."
		return 1
	fi

	if [ ! -x "$OLD/netmush" ] || [ ! -x "$OLD/dbconvert" ]; then
		REFUSED="it has no server of its own. If several games share one, see \"Upgrade All the Games\" in INSTALL.md."
		return 1
	fi

	# The update works with the usual places
	for setting in "database_home db" "modules_home modules" "text_home docs" "binary_home ."; do
		value=$(conf_get "$OLD_CONF" "${setting% *}")
		[ -n "$value" ] || continue

		if [ "$(cd "$OLD" && cd "$value" 2>/dev/null && pwd -P)" != "$(cd "$OLD/${setting#* }" 2>/dev/null && pwd -P)" ] || [ -L "$OLD/${setting#* }" ]; then
			REFUSED="${setting% *} is $value, and not $OLD/${setting#* }: an update would not find its files."
			return 1
		fi
	done

	for module in $(awk '$1 == "module" { print $2 }' "$OLD_CONF"); do
		case " $MODULES " in
		*" $module "*) ;;
		*) REFUSED="its module $module is not in the present version of TinyMUSH: an update would remove it."; return 1 ;;
		esac
	done

	if grep -q "Using LMDB database" "$OLD/netmush"; then
		STATE_storage=
		[ -d "$OLD/db/$(conf_get "$OLD_CONF" mush_shortname | grep . || echo netmush).db.lmdb" ] || REFUSED="it has no database."
	elif grep -q "Using memory database" "$OLD/netmush"; then
		STATE_storage=memory
		[ -s "$OLD/db/$(conf_get "$OLD_CONF" mush_shortname | grep . || echo netmush).db.mem" ] || REFUSED="it has no database."
	elif grep -q "Using GDBM database" "$OLD/netmush"; then
		STATE_storage=gdbm
		[ -s "$OLD/db/$(conf_get "$OLD_CONF" mush_shortname | grep . || echo netmush).db" ] || REFUSED="it has no database."
	else
		REFUSED="its server is not one that I know."
	fi

	[ -z "$REFUSED" ]
}

choose_game_to_adopt()
{
	title "The game to manage"

	while :; do
		if [ -n "${SET_OLD+yes}" ]; then
			path=$SET_OLD
		else
			[ -z "$YES" ] || fail "give the directory of the game with --set OLD=<path>"
			say "Looking for games on this computer..."
			DIR=/nonexistent
			found=$(find_games | while IFS= read -r place; do REFUSED=; ! can_adopt "$place" || say "$place"; done)
			choices=$(($(printf '%s' "$found" | grep -c .) + 1))
			printf '%s\n' "$found" | grep . | awk '{ print "  " NR ") " $0 }'
			say "  $choices) another directory"
			ask CHOICE "Which one" 1 is_choice
			path=$(printf '%s\n' "$found" | sed -n "${CHOICE}p")
			[ -n "$path" ] || { ask OLD_PATH "Directory of the game, with netmush in it" ""; path=$OLD_PATH; }

			# shellcheck disable=SC2088
			case $path in
			'~/'*) path=$HOME/${path#"~/"} ;;
			esac
		fi

		REFUSED=
		! can_adopt "$path" || break
		warn "Cannot manage this game: $REFUSED"
		[ -z "${SET_OLD+yes}" ] || exit 1
		say
	done

	STATE_game=$OLD
	say "$OLD: this game can be managed. It is not changed, nor stopped."
}

# The sources are there, and nothing was written in the directory of the game
adopt_game()
{
	STATE_origin=adopted
	CONF=$GAME/configs/netmush.conf
	STATE_service=$(service_of "$GAME") || STATE_service=
	CUSTOM=
	number=$("$GAME/netmush" --help 2>&1 </dev/null | sed -n 's/.*Revision [0-9]* (\([0-9a-f]\{7,40\}\) .*/\1/p' | sed 1q)
	STATE_version=
	[ -z "$number" ] || STATE_version=$(git -C "$DIR/source" rev-parse --verify -q "$number^{commit}") || STATE_version=
	say "Version of the game: $(version_name "$STATE_version")"

	if [ -z "$STATE_version" ]; then
		warn "The server was not built from a published version. If somebody changed its sources, an update loses these changes."
	elif [ -n "$(GIT_OPTIONAL_LOCKS=0 git -C "$GAME" status --porcelain --untracked-files=no 2>/dev/null)" ]; then
		warn "Somebody changed the sources around $GAME: an update loses these changes, because it uses the published sources."
	else
		CUSTOM=y
	fi

	if [ "$CUSTOM" != y ]; then
		confirm CUSTOM "Continue?" n || fail "nothing was changed."
	fi

	install_script
	[ -x "$DIR/tinymush" ] || show_log "the script could not be installed."
	save_state
	register_game
	UNFINISHED=

	if [ -z "$STATE_service" ] && in_crontab; then
		say "Your crontab has this game: I leave it as it is."
	elif [ -z "$STATE_service$FROM_ROOT" ] && confirm BOOT "Start the game with the computer?" n; then
		boot_on "$(id -un)" && save_state || warn "The game will not start with the computer. To try again: $DIR/tinymush boot on"
	fi

	title "The game has its command"
	show_status
	say
	say "To start, stop, change or update it: $DIR/tinymush help"

	if [ "$(git -C "$DIR/source" rev-parse "$version^{commit}")" != "$STATE_version" ] && confirm UPDATE_NOW "Look for an update now?" n; then
		trap - EXIT
		exec "$DIR/tinymush" update <&3
	fi
}

# prepare_database [FLATFILE]
prepare_database()
{
	say "Making the database..."
	private_configuration

	if [ -n "$PASSWORD" ]; then
		# The password is in the database before the game opens its port for the first time
		if [ $# -gt 0 ]; then
			set_password "$private" --load-flatfile "$1"
		else
			set_password "$private" --mindb
		fi && start_game "$private" && {
			say "$PASSWORD"
			[ "$DAILY_BACKUP" != y ] || say "@daily me=@backup"
		} | god_commands "$PORT"
	else
		start_game "$private" --load-flatfile "$1"
	fi || { why_not_started; stop_game; rm -f "$private"; return 1; }

	stop_game
	rm -f "$private"
}

get_mudcore()
{
	if [ -d "$DIR/mudcore/.git" ]; then
		git -C "$DIR/mudcore" pull -q --ff-only >>"$LOG" 2>&1
	else
		git clone -q "$MUDCORE_REPOSITORY" "$DIR/mudcore" >>"$LOG" 2>&1
	fi
}

mudcore_version()
{
	sed 1q "$DIR/mudcore/VERSION" 2>/dev/null
}

# ----------------------------------------------------------------------------
# Start with the computer
# ----------------------------------------------------------------------------

# The whole path: two accounts can each have a directory with the same name. The first version of this script only used its last part
service_name()
{
	name=tinymush-$(basename "$DIR" | tr -c 'A-Za-z0-9\n' '-')

	grep -qxF "# Made by $DIR/tinymush" "/etc/systemd/system/$name.service" 2>/dev/null ||
		name=tinymush$(printf '%s' "$DIR" | tr -c 'A-Za-z0-9' '-')

	printf '%s' "$name"
}

# boot_on ACCOUNT. The service only runs "start" and "stop": an update needs no administrator
boot_on()
{
	if [ -n "$STATE_service" ]; then
		say "The service ${STATE_service#* } already starts this game."
		return 0
	fi

	if [ -d /run/systemd/system ]; then
		name=$(service_name)
		unit=$(mktemp) || return 1
		cat >"$unit" <<UNIT
# Made by $DIR/tinymush
[Unit]
Description=TinyMUSH game of $DIR
After=network-online.target
Wants=network-online.target

[Service]
Type=oneshot
RemainAfterExit=yes
User=$1
ExecStart=$DIR/tinymush start
ExecStop=$DIR/tinymush stop
TimeoutStartSec=660
TimeoutStopSec=150

[Install]
WantedBy=multi-user.target
UNIT
		as_root install -m 644 "$unit" "/etc/systemd/system/$name.service" &&
			as_root systemctl daemon-reload && as_root systemctl enable -q "$name.service"
		done=$?
		rm -f "$unit"
		[ "$done" -eq 0 ] && STATE_boot=systemd
	elif have crontab; then
		{ crontab -l 2>/dev/null | grep -vF "$DIR/tinymush start"; say "@reboot $DIR/tinymush start"; } | crontab - && STATE_boot=cron
	else
		warn "There is neither systemd nor cron here."
		return 1
	fi
}

boot_off()
{
	if [ -n "$STATE_service" ]; then
		warn "This command did not make the service ${STATE_service#* }. To stop using it: $(service_command disable)"
		return 1
	fi

	case $STATE_boot in
	systemd)
		service=$(service_name).service

		# "disable" does not stop the game
		if [ -f "/etc/systemd/system/$service" ] && ! { as_root systemctl disable -q "$service" && as_root rm -f "/etc/systemd/system/$service" && as_root systemctl daemon-reload; }; then
			warn "An administrator must type this. Then type again: $DIR/tinymush boot off"
			say "systemctl disable $service; rm /etc/systemd/system/$service; systemctl daemon-reload"
			return 1
		fi
		;;
	cron) crontab -l 2>/dev/null | grep -vF "$DIR/tinymush start" | crontab - ;;
	esac && STATE_boot=no
}

# ----------------------------------------------------------------------------
# Commands
# ----------------------------------------------------------------------------

is_new_directory()
{
	case $1 in
	/*) ;;
	*) say "  Write the complete path, from /."; return 1 ;;
	esac

	case $1 in
	*[!A-Za-z0-9_./+@-]*) say "  The server does not accept a space or another special character in this path."; return 1 ;;
	esac

	if [ -e "$1" ] && { [ ! -d "$1" ] || [ -n "$(ls -A "$1" 2>/dev/null)" ]; }; then
		say "  $1 exists, and is not empty."
		return 1
	fi

	if ! mkdir -p "$1" 2>/dev/null || [ ! -w "$1" ]; then
		say "  You cannot write in $1."
		return 1
	fi
}

# An installation that did not end leaves nothing, except its log
abandon()
{
	status=$?
	trap - EXIT
	show_typing

	if [ "$status" -ne 0 ] && [ -n "$UNFINISHED" ]; then
		# DIR is new. An adopted game is somewhere else, and nothing touched it
		[ -n "$STATE_game" ] || { pid=$(game_running "$GAME") && stop_process "$pid"; }
		keep=$(mktemp "${TMPDIR:-/tmp}/tinymush-install-XXXXXX") && cat "$LOG" >"$keep"
		rm -rf "$DIR"
		warn "The installation did not end. $DIR is removed. The log is $keep"
	fi

	exit "$status"
}

install_game()
{
	say "${BOLD}TinyMUSH${PLAIN}: installation of a game."
	say "Press Enter to accept the answer between [ ]."
	games=$(known_games)

	if [ -n "$games" ] && [ -z "$YES" ]; then
		title "This account already has a game"
		choices=$(($(say "$games" | wc -l) + 1))
		number=0

		say "$games" | while IFS= read -r place; do
			number=$((number + 1))
			outside=$(sed -n 's/^game=//p' "$place/install.conf")
			say "  $number) update ${outside:-$place}"
		done

		say "  $choices) install another game"
		ask EXISTING "Your choice" 1 is_choice

		# The script of the game knows its settings. It updates itself first
		[ "$EXISTING" = "$choices" ] || exec "$(say "$games" | sed -n "${EXISTING}p")/tinymush" update <&3
	fi

	title "What do you want?"
	say "  1) a new game"
	say "  2) import a game that exists: TinyMUSH 2, 3 or 4, TinyMUX, PennMUSH, RhostMUSH"
	say "  3) manage a TinyMUSH 4 game that was installed by hand: it stays where it is"
	choices=3
	ask ACTION "Your choice" 1 is_choice
	default=$HOME/tinymush
	number=2

	while [ -e "$default" ] && [ -n "$(ls -A "$default" 2>/dev/null)" ]; do
		default=$HOME/tinymush$number
		number=$((number + 1))
	done

	STATE_game=
	STATE_storage=
	STATE_service=

	if [ "$ACTION" = 3 ]; then
		choose_game_to_adopt
		say "The command, the sources and the build need a new directory, apart from the game."
	fi

	ask DIRECTORY "Directory of the installation" "$default" is_new_directory
	DIR=$(cd "$DIRECTORY" && pwd -P)
	GAME=${STATE_game:-$DIR/game}
	chmod 700 "$DIR"
	LOG=$DIR/install.log
	: >"$LOG"
	UNFINISHED=y
	trap abandon EXIT
	trap 'exit 130' HUP INT TERM

	title "Tools and sources"
	install_packages
	get_sources
	version=$(newest_version)
	[ -n "$version" ] || fail "no version was found in $REPOSITORY"
	use_version "$version"
	say "Version: $(version_name HEAD)"

	STATE_directory=$DIR
	STATE_repository=$REPOSITORY
	STATE_mudcore=
	STATE_origin=new
	STATE_boot=no
	WORK=$DIR/import
	KIND=

	if [ "$ACTION" = 3 ]; then
		adopt_game
		return 0
	fi

	# Everything that can refuse the old game comes before the build
	if [ "$ACTION" = 2 ]; then
		choose_old_game
		STATE_origin="$KIND $OLD"
	fi

	title "Server"
	build_server && install_server || show_log "the server could not be built."
	CONF=$GAME/configs/netmush.conf
	chmod 700 "$GAME"
	conf_places
	[ "$ACTION" != 2 ] || import_settings
	ask_modules
	ask_settings
	PASSWORD=
	DAILY_BACKUP=n
	flatfile=

	if [ "$ACTION" = 2 ]; then
		flatfile=$WORK/new/netmush.db.FLAT

		if [ -n "$CONVERTED" ] && [ -f "$WORK/new/netmush_mod_mail.FLAT" ] && conf_has_module "$CONF" mail; then
			conf_set "$CONF" mail_expiration -1
			say "The old mail is kept. By default, the server deletes it after 14 days: see mail_expiration in netmush.conf."
		fi
	else
		title "First world"

		if python3 -c 'import sys; sys.exit(sys.version_info < (3, 10))'; then
			say "MudCore has rooms and commands that most games need: places, groups, doors, wardrobe..."
			say "Without it, the game has one empty room. Its license, by Lydia Leong: free, not for profit."

			if confirm MUDCORE "Start with MudCore?" y; then
				get_mudcore || show_log "MudCore could not be downloaded."
				mkdir -p "$WORK"
				flatfile=$WORK/mudcore.flat
				python3 "$DIR/mudcore/build.py" flatfile "$flatfile" >"$WORK/settings" 2>>"$LOG" || show_log "MudCore could not be built."
				STATE_mudcore=$(mudcore_version)

				while read -r name value; do
					case $name in
					master_room | player_starting_room | player_starting_home | default_home) conf_set "$CONF" "$name" "$value" ;;
					esac
				done <"$WORK/settings"
			fi
		else
			say "MudCore, a set of rooms and commands to start with, needs Python 3.10: the game starts with one empty room."
		fi

		title "Administrator"
		ask_password
		confirm DAILY_BACKUP "Make a backup each day? They are not deleted by themselves" y || :
	fi

	title "Installation"
	prepare_database ${flatfile:+"$flatfile"} || fail "the server refused this database."
	short_passwords=
	[ "$ACTION" != 2 ] || ! has_old_passwords "$flatfile" || short_passwords=y
	# These files have the passwords of the players
	rm -rf "$WORK"
	install_script
	[ -x "$DIR/tinymush" ] || show_log "the script could not be installed."
	STATE_version=$(git -C "$DIR/source" rev-parse HEAD)
	save_state
	register_game
	UNFINISHED=

	# A converted game must be checked before somebody can connect
	default=y
	[ "$ACTION" != 2 ] || [ -z "$CONVERTED" ] || default=n

	if [ "$ACTION" = 2 ] && grep -q 'PLAYERS WITHOUT A PASSWORD' "$DIR/import-report.txt" 2>/dev/null; then
		warn "Some players have no password: anybody can connect to them."
		grep 'PLAYERS WITHOUT A PASSWORD' "$DIR/import-report.txt"
		say "Start the game when nobody else can reach it, and give them one with @newpassword."
	fi

	if [ -n "$short_passwords" ]; then
		warn "The old game only kept the first 8 characters of the passwords. Who has a longer one must type"
		say "its first 8 characters, then choose a new one with @password. For #1: $DIR/tinymush password"
	fi

	if [ -z "$FROM_ROOT" ] && confirm BOOT "Start the game with the computer?" "$default"; then
		boot_on "$(id -un)" && save_state || warn "The game will not start with the computer. To try again: $DIR/tinymush boot on"
	fi

	[ "$ACTION" != 2 ] || [ ! -d "$OLD" ] || say "Do not run the old game at the same time on the same ports."

	if confirm START "Start the game now?" "$default"; then
		start_game "$CONF" || { why_not_started; fail "the game is installed in $DIR, but did not start."; }
	fi

	title "Your game is ready"
	show_status
	say
	[ "$ACTION" = 2 ] || say "To log in: connect #1 <the password of God>"
	[ -z "$PASSWORD_MADE" ] || say "Password of God: ${BOLD}$PASSWORD${PLAIN}  Write it down: it is not kept anywhere."
	[ "$ACTION" != 2 ] || [ ! -f "$DIR/import-report.txt" ] || say "Before you open the game, read $DIR/import-report.txt"
	say "To start, stop, change or update it: $DIR/tinymush help"
	say "The players come from outside only if your firewall accepts the ports: $DIR/source/INSTALL.md explains it,"
	say "and also TLS and the web client."
}

show_status()
{
	port=$(conf_get "$CONF" port)
	ssh=$(conf_get "$CONF" ssh_port)
	say "Game:      $(conf_get "$CONF" mush_name)"
	say "Directory: $DIR"
	[ -z "$STATE_game" ] || say "Game in:   $GAME"
	[ "$STATE_storage" != gdbm ] || say "Database:  GDBM, at the end of its life. $DIR/source/INSTALL.md explains how to change it"
	[ "$STATE_storage" != memory ] || say "Database:  in memory"
	say "Version:   $(version_name "$STATE_version")"
	[ -z "$STATE_mudcore" ] || say "MudCore:   $STATE_mudcore"
	modules=

	for module in $MODULES; do
		! conf_has_module "$CONF" "$module" || modules="$modules $module"
	done

	say "Modules:  ${modules:- none}"

	if pid=$(game_running "$GAME"); then
		say "State:     running (process $pid)"
	else
		say "State:     stopped"
	fi

	say "Connect:   telnet localhost ${port:-6250}${ssh:+, or ssh -p $ssh <player>@localhost}"

	if [ -n "$STATE_service" ]; then
		say "At boot:   see the service ${STATE_service#* }"
	elif [ -n "$STATE_game" ] && [ "$STATE_boot" = no ] && in_crontab; then
		say "At boot:   see your crontab"
	else
		say "At boot:   $([ "$STATE_boot" = no ] && echo "not started" || echo "started by $STATE_boot")"
	fi
}

# One change of the game at a time
lock()
{
	if ! mkdir "$DIR/.lock" 2>/dev/null; then
		owner=$(cat "$DIR/.lock/pid" 2>/dev/null)

		if [ -n "$owner" ] && kill -0 "$owner" 2>/dev/null; then
			fail "another command works on this game (process $owner)."
		fi

		rm -rf "$DIR/.lock"
		mkdir "$DIR/.lock" || exit 1
	fi

	echo $$ >"$DIR/.lock/pid"
	trap 'status=$?; show_typing; rm -rf "$DIR/.lock"; exit $status' EXIT
	trap 'exit 130' HUP INT TERM
}

# Everything that an update can change, to go back. The game is stopped
keep_previous()
{
	rm -rf "$DIR/previous"
	mkdir "$DIR/previous" || return 1

	for entry in "$GAME"/*; do
		case ${entry##*/} in
		backups | logs) ;;
		*) cp -Rp "$entry" "$DIR/previous/" || return 1 ;;
		esac
	done
}

restore_previous()
{
	warn "Going back to the previous version."

	for entry in "$DIR/previous"/*; do
		rm -rf "$GAME/${entry##*/}"
		mv "$entry" "$GAME/"
	done

	rm -rf "$DIR/previous"
	use_version "$STATE_version"
}

# service_of GAME: "user NAME" or "system NAME", for the service that starts this game
service_of()
{
	[ -d /run/systemd/system ] || return 1

	# The service of a game that runs, which can be tinymush@name.service
	if pid=$(game_running "$1"); then
		unit=$(sed -n 's|.*/\([^/]*\.service\)$|\1|p' "/proc/$pid/cgroup" 2>/dev/null | sed 1q)

		if [ -n "$unit" ]; then
			! systemctl --user show -p ExecStart -p WorkingDirectory "$unit" 2>/dev/null | names_place "$1" || { say "user $unit"; return 0; }
			! systemctl show -p ExecStart -p WorkingDirectory "$unit" 2>/dev/null | names_place "$1" || { say "system $unit"; return 0; }
		fi
	fi

	for file in "${XDG_CONFIG_HOME:-$HOME/.config}"/systemd/user/*.service "$HOME"/.config/systemd/user/*.service /etc/systemd/system/*.service; do
		[ -r "$file" ] && sed "s|%h|$HOME|g" "$file" | grep '^\(ExecStart\|WorkingDirectory\)=' | names_place "$1" || continue

		case $file in
		/etc/*) say "system ${file##*/}" ;;
		*) say "user ${file##*/}" ;;
		esac

		return 0
	done

	return 1
}

in_crontab()
{
	crontab -l 2>/dev/null | grep '^@reboot' | names_place "$GAME"
}

# names_place DIRECTORY: is this very directory in the input, and not only another one that starts with the same name?
names_place()
{
	PLACE=$1 awk '
		{
			line = $0
			while (at = index(line, ENVIRON["PLACE"])) {
				line = substr(line, at + length(ENVIRON["PLACE"]))
				if (line == "" || line ~ /^[\/ ;"]/) { found = 1; exit }
			}
		}
		END { exit !found }'
}

update_game()
{
	: >"$LOG"
	say "Looking for a new version..."
	get_sources
	new=$(newest_version)
	[ -n "$new" ] || fail "no version was found in $REPOSITORY"
	new=$(git -C "$DIR/source" rev-parse "$new^{commit}")
	mudcore_notice

	if [ "$new" = "$STATE_version" ] && [ -z "$FORCE" ]; then
		say "The game has the last version, $(version_name "$new")."
		return 0
	fi

	if [ -n "$STATE_version" ] && [ -z "$FORCE" ] && [ "$new" != "$STATE_version" ] && git -C "$DIR/source" merge-base --is-ancestor "$new" "$STATE_version" 2>/dev/null; then
		say "The game has $(version_name "$STATE_version"), which is newer than the last version, $(version_name "$new")."
		return 0
	fi

	say "$(version_name "$STATE_version") -> $(version_name "$new")"
	say "What changed: $(printf '%s' "$REPOSITORY" | sed 's/\.git$//')/blob/master/CHANGELOG.md"
	confirm UPDATE "Update the game? Its players are disconnected for a moment" y || return 0

	# The texts that are not those of the present version were changed by somebody
	changed=

	for name in $TEXTS; do
		file=$GAME/docs/$name.txt
		[ ! -f "$file" ] || git -C "$DIR/source" show "$STATE_version:src/docs/$name.txt" 2>/dev/null | cmp -s - "$file" || changed="$changed $name"
	done

	use_version "$new"

	# The new script does the update: it knows what the new version needs
	if [ -z "$UPDATED_SCRIPT" ] && install_script; then
		say "The installer updated itself."
		use_version "$STATE_version"
		rm -rf "$DIR/.lock"
		trap - EXIT
		set -- update --yes --updated-script
		[ -z "$FORCE" ] || set -- "$@" --force
		exec "$DIR/tinymush" "$@"
	fi

	install_packages

	if ! build_server; then
		use_version "$STATE_version"
		show_log "the new version could not be built. The game was not touched."
	fi

	running=
	! game_running "$GAME" >/dev/null || running=y
	say "Saving the game, then installing..."
	stop_game
	short=$(conf_get "$CONF" mush_shortname)
	short=${short:-netmush}
	saved=$GAME/backups/before-$(git -C "$DIR/source" rev-parse --short=8 "$new")-$(date +%Y%m%d%H%M%S)

	if ! mkdir -p "$saved" || ! (cd "$GAME" && ./dbconvert -f "$CONF" --file "$saved/$short.db.FLAT" "db/$short.db") >>"$LOG" 2>&1 </dev/null || ! keep_previous; then
		[ -z "$running" ] || start_game "$CONF"
		use_version "$STATE_version"
		show_log "the game could not be saved. It still has its old version."
	fi

	cp -p "$GAME/configs"/*.conf "$saved/"

	if install_server && for name in $changed; do cp -p "$DIR/previous/docs/$name.txt" "$GAME/docs/" || exit 1; done && start_game "$CONF"; then
		[ -n "$running" ] || stop_game
		rm -rf "$DIR/previous"
		STATE_version=$new
		save_state
		say "The game now has the version $(version_name "$new"). The one before is saved in $saved"
		return 0
	fi

	why_not_started
	pid=$(game_running "$GAME") && stop_process "$pid"
	restore_previous
	[ -z "$running" ] || start_game "$CONF" || warn "The old version does not start either."
	fail "the update did not work. The game has its old version and its data. The log is $LOG"
}

# MudCore is softcode: its own program changes it in the game, with a character
mudcore_notice()
{
	[ -n "$STATE_mudcore" ] && get_mudcore || return 0
	last=$(mudcore_version)

	if [ "$last" != "$STATE_mudcore" ]; then
		say "MudCore $last is available, and the game started with $STATE_mudcore. $DIR/mudcore/docs/INSTALL.md explains how to install it in a game that exists."
	fi
}

configure_game()
{
	PORTS_OF_GAME="$(conf_get "$CONF" port) $(conf_get "$CONF" ssh_port)"
	cp -p "$CONF" "$CONF.before"
	ask_modules
	ask_settings

	if cmp -s "$CONF" "$CONF.before"; then
		say "Nothing changed."
		return 0
	fi

	say "The configuration is changed. The one before is $CONF.before"

	if game_running "$GAME" >/dev/null && confirm RESTART "Restart the game now? Its players are disconnected for a moment" y; then
		stop_game

		if ! start_game "$CONF"; then
			why_not_started
			cp -p "$CONF.before" "$CONF"
			start_game "$CONF" || :
			fail "the game does not start with these settings. The old ones are back."
		fi

		say "The game is running."
	fi
}

# For a lost password
change_password()
{
	ask_password
	running=
	! game_running "$GAME" >/dev/null || running=y
	[ -z "$running" ] || confirm RESTART "The game must stop for a moment. Continue?" y || return 0
	stop_game
	changed=y
	set_password "$CONF" || changed=
	[ -z "$running" ] || start_game "$CONF" || why_not_started
	[ -n "$changed" ] || show_log "the password is not changed."
	say "The password of God (#1) is changed, and its SSH keys are removed."
	[ -z "$PASSWORD_MADE" ] || say "Password of God: ${BOLD}$PASSWORD${PLAIN}  Write it down: it is not kept anywhere."
}

# The directory was moved: the configuration has complete paths
check_place()
{
	[ "$STATE_directory" != "$DIR" ] || return 0
	say "This directory was moved from $STATE_directory to $DIR: correcting the configuration."

	if [ -z "$STATE_game" ]; then
		! game_running "$GAME" >/dev/null || fail "stop the game first: kill -QUIT $(game_running "$GAME")"
		conf_places
	fi

	register_game "$STATE_directory"
	STATE_directory=$DIR

	if [ "$STATE_boot" != no ]; then
		warn "It started with the computer from the old place. Remove this, then type: $DIR/tinymush boot on"
		STATE_boot=no
	fi

	save_state
}

usage()
{
	cat <<USAGE
Usage: ${0##*/} [COMMAND] [OPTIONS]

For the game of the directory of this script:
  status           version, modules, ports, and if it runs (this is the default)
  start, stop, restart
  configure        ask again for the modules and the settings
  password         give a new password to God (#1), when it is lost
  update           install the last version, and update this script. The game and its
                   configuration are saved first, and come back if the update fails
  boot on|off      start the game with the computer, or not

  install          install another game (the default when there is none)
  help             this text

Options:
  --yes            do not ask: take the usual answers
  --set NAME=VALUE answer a question in advance. INSTALL.md has the names
  --branch NAME    follow a branch of the sources, and not the published versions
  --repository URL take the sources of TinyMUSH from here
  --force          build and install again, even without a new version
USAGE
}

# As root: install the tools, then do the rest with an ordinary account
install_from_root()
{
	[ "$(uname -s)" = Linux ] || fail "do not install as root: use your own account."
	say "The game must not run as root: it gets its own account."
	ask ACCOUNT "Account for the game" tinymush is_account
	LOG=$(mktemp) || exit 1
	install_packages

	if ! id "$ACCOUNT" >/dev/null 2>&1; then
		as_root useradd -m -s /bin/bash "$ACCOUNT" || fail "the account $ACCOUNT could not be made."
	fi

	script=$(mktemp) || exit 1

	if [ -f "$0" ] && [ "$(script_version "$0")" -gt 0 ]; then
		cat "$0" >"$script"
	else
		download "$SCRIPT_URL" "$script" || fail "the installer could not be downloaded."
	fi

	chmod 644 "$script"
	home=$(getent passwd "$ACCOUNT" | cut -d: -f6)
	before=$(cat "$home/.config/tinymush/installations" 2>/dev/null)
	(cd / && runuser -u "$ACCOUNT" -- env HOME="$home" USER="$ACCOUNT" LOGNAME="$ACCOUNT" XDG_CONFIG_HOME= sh "$script" install --from-root "$@") <&3
	done=$?
	rm -f "$script" "$LOG"
	[ "$done" -eq 0 ] || exit "$done"
	# The same games as before: one of them was updated
	[ "$before" != "$(cat "$home/.config/tinymush/installations" 2>/dev/null)" ] || return 0
	DIR=$(tail -n 1 "$home/.config/tinymush/installations" 2>/dev/null)

	# This line belongs to the account of the game, and root is about to use it
	case $DIR in
	/*) ;;
	*) return 0 ;;
	esac

	case $DIR in
	*[!A-Za-z0-9_./+@-]*) return 0 ;;
	esac

	# The game was there before, with its own service
	STATE_service=$(sed -n 's/^service=//p' "$DIR/install.conf" 2>/dev/null)

	if [ -z "$STATE_service" ] && [ -d /run/systemd/system ] && confirm BOOT "Start the game with the computer?" y && boot_on "$ACCOUNT"; then
		runuser -u "$ACCOUNT" -- env HOME="$home" "$DIR/tinymush" boot remember
	fi

	say "Use the commands of the game with its account: runuser -u $ACCOUNT -- $DIR/tinymush help"
}

is_account()
{
	case $1 in
	root | '' | -* | *[!a-z0-9_-]*) say "  Choose the name of an ordinary account, in lower case."; return 1 ;;
	esac
}

main()
{
	umask 077
	LC_ALL=C
	export LC_ALL
	BOLD=
	PLAIN=
	YES=
	FORCE=
	FROM_ROOT=
	UNFINISHED=
	HIDDEN=
	UPDATED_SCRIPT=
	REPOSITORY_GIVEN=
	STATE_branch=
	STATE_game=
	STATE_storage=
	STATE_service=
	BRANCH_GIVEN=
	command=
	argument=

	if [ -t 1 ]; then
		BOLD=$(printf '\033[1m')
		PLAIN=$(printf '\033[0m')
	fi

	# Homebrew is not always in the path
	if [ "$(uname -s)" = Darwin ] && ! have brew; then
		PATH=$PATH:/opt/homebrew/bin:/usr/local/bin
	fi

	# install_from_root gives them again to the script of the account
	for option; do
		[ "$option" != --from-root ] || FROM_ROOT=y
	done

	if [ "$(id -u)" -ne 0 ]; then
		:
	elif [ -n "$FROM_ROOT" ]; then
		fail "wrong account."
	fi

	parse "$@"

	# The answers come from the terminal: with "curl | sh", the standard input is the script
	if [ -t 0 ]; then
		exec 3<&0
	# In parentheses: a redirection that fails on ":" ends the shell
	elif (: </dev/tty) 2>/dev/null; then
		exec 3</dev/tty
	else
		exec 3</dev/null

		case ${command:-status} in
		status | start | stop | restart | boot | help) ;;
		*) [ -n "$YES" ] || fail "there is no terminal to ask the questions. Use --yes." ;;
		esac
	fi

	DIR=
	[ ! -f "$0" ] || DIR=$(cd "$(dirname "$0")" && pwd -P)
	[ -n "$DIR" ] && [ -f "$DIR/install.conf" ] || DIR=

	if [ -z "$command" ]; then
		[ -n "$DIR" ] && command=status || command=install
	fi

	case $command in
	help) usage; return 0 ;;
	install)
		if [ "$(id -u)" -eq 0 ]; then
			install_from_root "$@"
		else
			install_game
		fi

		return 0
		;;
	esac

	[ -n "$DIR" ] || fail "this command is for the script of a game. $(known_games | sed 's|$|/tinymush|')"
	# shellcheck disable=SC2012
	owner=$(ls -ld "$DIR" | awk '{ print $3 }')
	[ "$owner" = "$(id -un)" ] || fail "this game belongs to $owner. Type: sudo -u $owner $DIR/tinymush $command"
	LOG=$DIR/install.log
	branch=$STATE_branch
	load_state
	[ -f "$CONF" ] || fail "the game is no longer in $GAME. If you moved it, write its new place after \"game=\" in $DIR/install.conf"
	[ -z "$BRANCH_GIVEN" ] || STATE_branch=$branch

	case $command in
	status) show_status; return 0 ;;
	esac

	lock
	check_place

	case $command in
	start | restart)
		[ "$command" = start ] || stop_game

		if game_running "$GAME" >/dev/null; then
			say "The game already runs."
		else
			start_game "$CONF" || { why_not_started; exit 1; }
			say "The game is running."
		fi
		;;
	stop)
		stop_game
		say "The game is stopped."
		;;
	configure) configure_game ;;
	password) change_password ;;
	update) update_game ;;
	boot)
		case $argument in
		on) boot_on "$(id -un)" ;;
		off) boot_off ;;
		remember) STATE_boot=systemd ;;
		*) fail "type: boot on, or boot off" ;;
		esac || fail "nothing was changed."
		save_state
		show_status
		;;
	esac
}

parse()
{
	while [ $# -gt 0 ]; do
		case $1 in
		-y | --yes) YES=y ;;
		--force) FORCE=y ;;
		--from-root) ;;
		--updated-script) UPDATED_SCRIPT=y ;;
		--set | --branch | --repository)
			[ $# -ge 2 ] || fail "$1 needs a value."

			case $1 in
			--branch) STATE_branch=$2; BRANCH_GIVEN=y ;;
			--repository) REPOSITORY=$2; REPOSITORY_GIVEN=y ;;
			--set)
				name=${2%%=*}

				case $2 in
				[A-Z]*=*) ;;
				*) fail "write --set NAME=VALUE" ;;
				esac

				case $name in
				*[!A-Za-z0-9_]*) fail "wrong name: $name" ;;
				esac

				eval "SET_$name=\${2#*=}"
				;;
			esac

			shift
			;;
		-h | --help) command=help ;;
		install | status | start | stop | restart | configure | password | update | help) command=$1 ;;
		boot) command=boot; argument=${2-}; [ $# -lt 2 ] || shift ;;
		*) usage >&2; fail "unknown command or option: $1" ;;
		esac

		shift
	done
}

main "$@"
exit

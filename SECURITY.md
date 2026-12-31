# Security Policy

## Supported Versions

TinyMUSH 4.0 is currently in active development (alpha). Security updates and bug fixes are provided for:

| Version | Status | Support |
|---------|--------|---------|
| 4.0.x (alpha) | Active development | :white_check_mark: Full support |
| 3.3.x | Discontinued | :x: No longer maintained |
| 3.2.x | Legacy | :x: No longer maintained |
| 3.1.x and older | Legacy | :x: No longer maintained |

**Recommendation**: Always run the latest version from the master branch for current security fixes.

## Reporting a Vulnerability

**DO NOT report security vulnerabilities through public GitHub issues.**

Security vulnerabilities should be reported privately to allow time for fixes before public disclosure.

### How to Report

[Report it on GitHub](https://github.com/TinyMUSH/TinyMUSH/security/advisories/new): only the maintainers see it.

Include:
- **Description**: Clear explanation of the vulnerability
- **Impact**: What could an attacker do with this vulnerability?
- **Reproduction**: Step-by-step instructions to reproduce the issue
- **Affected Versions**: Which versions are vulnerable
- **Proof of Concept**: Code or commands demonstrating the vulnerability (if applicable)
- **Suggested Fix**: If you have ideas for fixing it (optional)

### What to Expect

1. **Acknowledgment**: We will acknowledge receipt within 72 hours
2. **Assessment**: We will investigate and assess the severity
3. **Fix Development**: We will work on a fix for confirmed vulnerabilities
4. **Disclosure Timeline**: We aim to release fixes within 90 days
5. **Credit**: You will be credited in the security advisory (unless you prefer to remain anonymous)

### Disclosure Policy

- We follow responsible disclosure practices
- We will coordinate with you on the disclosure timeline
- Public disclosure will occur after a fix is available
- Security advisories will be published on GitHub

## Run a Game Safely

### Passwords and Characters

- Change the password of God (#1) before you open the game: everybody knows `potrzebie`.

  ```
  connect #1 potrzebie
  @password potrzebie=<new password>
  ```

  You can also do it before the first start, with `./netmush --mindb --reset-password`, which creates a **new** database. For a game that exists, see [how to recover a lost password](docs/FAQ.md#how-do-i-recover-a-lost-password-for-god-1).

- Have few wizards. A wizard can read and change almost everything.
- There are no guests unless `guest_char_num` and `number_guests` are set in `netmush.conf`. The permission `no_guest` of the `access` parameter keeps a command from them.
- `@quota` limits the number of objects that each player can create.
- `log suspect_commands` in `netmush.conf` records the commands of the characters set `SUSPECT`, and `log all_commands` those of everybody. The log does not show the passwords given to `@password` and the similar commands, but it has the private messages of the players: protect it.

### Account and Files

Never run the server as root. Give it its own account, which owns the game and is the only one to read it:

```bash
sudo useradd -r -s /usr/sbin/nologin tinymush
sudo chown -R tinymush:tinymush /path/to/game
sudo chmod 700 /path/to/game
```

[INSTALL.md](INSTALL.md#with-systemd) explains how to start it with systemd.

The databases, the flatfiles, the backups and the logs contain private messages and encrypted passwords: also protect the copies that you make.

### Network

- Only open the ports of the game in the firewall: 6250 by default, and those of `ssh_port`, `tls_port` and `api_port` if you use them.
- `forbid_site` in `netmush.conf` refuses connections from an address, and `register_site` keeps it from creating characters. With `ipv6 yes`, write rules for IPv6 too: those for IPv4 addresses do not stop it.
- `forbid_site_file` does the same for a long list of addresses in a file, such as a public one, and `create_limit` limits the new characters of each address: see `wizhelp forbid_site_file` and `wizhelp create_limit`.
- Telnet is not encrypted: passwords cross the network as they are. [SSH](INSTALL.md#ssh) encrypts them. Keep `db/ssh_host_key` and the backups, which have a copy, secret: who has this key can pretend to be your game.
- [TLS](INSTALL.md#telnet-with-tls) encrypts Telnet and the public API, on their own ports. Only the account of the game must be able to read the key of the certificate.

### Modules

A module can do everything that the server does. Only load those that you trust and use, with the `module` lines of `netmush.conf`.

### Backups and Updates

- Make [backups](INSTALL.md#backup-and-recovery) each day, keep copies elsewhere, and try to restore one from time to time.
- Update the server, and the libraries of the system: LMDB or GDBM, PCRE2, libcrypt.
- To learn about new versions, watch the repository on GitHub. [CHANGELOG.md](CHANGELOG.md#versions) has the security fixes of each version.

## What to Report in Private

**Report in private:**
- Code that runs on the server, or memory that is damaged
- A login without the password, or a player who gets the rights of a wizard
- A crash, or a server that stops answering, that a player or a visitor can cause
- A player who can read or change what the permissions protect
- A database damaged by what a player does

**Open an [issue](https://github.com/TinyMUSH/TinyMUSH/issues) for the rest**: wrong results, commands that do not work, slow operations, errors in the documentation.

If you are not sure, report it in private.

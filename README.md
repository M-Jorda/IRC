*This project has been created as part of the 42 curriculum by jjorda, alearroy.*

# ft_irc

## Description

`ircserv` is an IRC server written in C++98. Real IRC clients (our reference client is
[irssi](https://irssi.org/)) can connect to it, authenticate with a password, pick a nickname,
join channels and exchange public and private messages, just as they would on an official
IRC network. Channel operators can use `KICK`, `INVITE`, `TOPIC` and `MODE` (`i`, `t`, `k`, `o`, `l`).

The goal of the project is to understand how a network server works at a low level: TCP
sockets, non-blocking I/O, multiplexing many clients with a **single** `poll()`, and the
text protocol of IRC ([RFC 1459](https://datatracker.ietf.org/doc/html/rfc1459),
[RFC 2812](https://datatracker.ietf.org/doc/html/rfc2812)). There is no `fork`, no thread,
and no server-to-server communication.

The code is split into two halves with a small interface between them:

| Half | Folder | Role |
|---|---|---|
| **Network** (jjorda) | `src/network/`, `include/network/` | sockets, the `poll()` loop, receive / send buffers, client lifecycle, signals |
| **IRC logic** (alearroy) | `src/irc/`, `include/irc/` | parsing, registration (`PASS` / `NICK` / `USER`), channels, commands, numeric replies |

The network half moves bytes and knows nothing about IRC commands; the IRC half understands
IRC and never touches a socket. Design decisions shared by both halves are recorded in
[`docs/DECISIONS.md`](docs/DECISIONS.md).

### Network layer

- **Listening socket**: one IPv6 socket in dual-stack mode (`IPV6_V6ONLY` set to 0), so it
  accepts both IPv4 and IPv6 clients on every interface; falls back to IPv4 only if the
  machine has no IPv6. `SO_REUSEADDR` lets the server restart immediately on the same port.
- **One `poll()` for everything**: every loop turn rebuilds the list of watched file
  descriptors from the client registry (listening socket + all clients), calls `poll()` once,
  then handles the ready descriptors. A client is watched for writing (`POLLOUT`) only when it
  has data waiting to be sent, so the server uses no CPU when idle.
- **Non-blocking I/O**: every descriptor is set with `fcntl(fd, F_SETFL, O_NONBLOCK)`.
  `accept`, `recv` and `send` are only called after `poll()` reported the descriptor as ready,
  and `errno` is never read after `recv` / `send`.
- **Receiving**: bytes are appended to a per-client buffer; complete lines (ending in `\r\n`,
  or `\n` alone for `nc`) are extracted and handed to the IRC half. Partial packets stay in the
  buffer until the rest arrives.
- **Sending**: the IRC half calls `Client::queue(msg)`; the message waits in a per-client
  output buffer and is sent when `poll()` reports `POLLOUT`. Partial sends are handled: only
  the bytes actually sent are removed. A line longer than 512 bytes is cut (a relayed text
  gets the sender's `nick!user@host` in front of it, so it can grow past the limit).
- **Disconnections**: a client leaves when it closes the connection, on a socket error, when
  the IRC half asks for it (`QUIT`, wrong password…), or when it misbehaves (a pending line
  over 4 KiB, or more than 1 MiB waiting to be sent because it stopped reading). Removal is
  deferred to the end of the loop turn: the IRC half is notified while the client is still
  valid, then the descriptor is closed. A client asked to leave, or one that closed only its
  writing side (`printf '...' | nc -N`), first receives what is left in its output buffer (for
  example the `ERROR` message after `QUIT`), unless it has stopped reading: then the rest is
  dropped so that it cannot keep its descriptor and nickname forever.
- **Out of file descriptors**: the server keeps one spare descriptor. When `accept` fails, it
  releases the spare one, accepts the pending connection, closes it at once and takes the
  spare one back. Without this, the connection would stay in the listening queue and `poll()`
  would report it on every turn, burning a full CPU core.
- **Clients registry**: `std::map<int, Client>` keyed by file descriptor. A `Client` never
  moves in memory while connected, so channels can safely keep `Client*` pointers.
- **Signals**: `SIGINT`, `SIGTERM` and `SIGQUIT` stop the server cleanly (every descriptor
  closed, no leak); `SIGPIPE` is ignored so writing to a vanished client cannot kill the server.

### IRC logic

The network half hands every complete line to `CommandHandler::handleLine`. The line is split
into a `Message`, the matching `cmdXxx` method runs (one command per file in
`src/irc/commands/`), and the answers are queued with `Client::queue`.

- **Parsing** (`Message`): an optional `:prefix` is skipped, the command is upper-cased
  (`join` and `JOIN` are the same), and the parameters are split on spaces. A parameter that
  starts with `:` takes the rest of the line, spaces included. Anything after a stray `\r` or
  `\n` is dropped, so one line can never hide a second command. A line longer than 510
  characters (the RFC 2812 limit of 512 bytes with `\r\n`) is cut.
- **Registration**: `PASS` comes first, then `NICK` and `USER` in either order. As soon as the
  client has a nickname and a username the password is checked: if it is correct the client receives
  the welcome numerics (`001` to `004`) and the MOTD; if it is wrong or missing it receives
  `464`, an `ERROR` line, and is disconnected. Until then every command other than `PASS`,
  `NICK`, `USER` and `QUIT` is answered with `451`. `CAP` and `PONG` are silently ignored.
- **Names**: a nickname is 1 to 30 characters (letters, digits, `-` and ``[]\`_^{|}``; no digit
  or `-` first); a channel name starts with `#` and is at most 50 characters, without space,
  comma or control character. Both are compared without case: `Alice` and `alice` are the same
  nickname, `#Chan` and `#chan` the same channel. The username given by `USER` is 1 to 30
  characters, without `!`, `@`, space or control character.
- **Channels** (`Channel`): a channel is created by the first `JOIN` and its creator becomes
  A nickname is reserved only once its owner is registered: a client that never gives the
  password cannot block a nickname, and if someone registered with the same nickname in the
  meantime it receives `433` and must send another `NICK`.
  operator; it is deleted when its last member leaves. A channel keeps `Client*` pointers to
  its members, operators and invited clients, and a client is removed from all of them before
  it is destroyed.
- **A client that vanishes** without `QUIT` (closed terminal, `kill -9`, network error) leaves
  all its channels: the clients that shared a channel with it receive one `QUIT` line.
- **Numeric replies** follow RFC 2812 and are named in `include/irc/Replies.hpp`. An unknown
  command is answered with `421`.

| Command | What it does |
|---|---|
| `PASS <password>` | gives the connection password |
| `NICK <nickname>` | chooses or changes the nickname |
| `USER <user> 0 * :<real name>` | gives the username and real name |
| `PING <token>` | answered with `PONG` |
| `JOIN <#chan>{,<#chan>} [<key>{,<key>}]` | enters (or creates) one or several channels |
| `PART <#chan>{,<#chan>} [:<reason>]` | leaves channels |
| `PRIVMSG <target>{,<target>} :<text>` | sends a message to a nickname or to a channel |
| `TOPIC <#chan> [:<topic>]` | shows or changes the topic (an empty topic clears it) |
| `INVITE <nickname> <#chan>` | invites a client into a channel |
| `KICK <#chan> <nickname> [:<reason>]` | operator only: removes a member from a channel |
| `MODE <#chan> [<modes> [<params>]]` | shows the channel modes, or changes them (operator only) |
| `WHO <#chan>` | lists the members of a channel (irssi sends it after every `JOIN`) |
| `QUIT [:<reason>]` | leaves the server |

| Mode | Parameter | Effect |
|---|---|---|
| `i` | none | invite-only: `JOIN` needs an `INVITE`, and only operators may invite |
| `t` | none | only operators may change the topic |
| `k` | `+k <key>` | `JOIN` needs the key |
| `o` | `+o` / `-o <nickname>` | gives or takes channel operator status |
| `l` | `+l <number>` | at most `<number>` members |

Several modes can be given at once, for example `MODE #chan +k-l+o secret bob`.

**Not supported**: `NOTICE`, `NAMES`, `LIST`, `WHOIS`, `AWAY`, `OPER`, user modes, bans,
`JOIN 0`, several targets in one `KICK`, and the bonus part (bot, file transfer).

## Instructions

### Requirements

A Linux or macOS machine with a C++ compiler (`c++`) and `make`. No external library.

### Build

```sh
make        # builds ./ircserv
make clean  # removes object files (obj/)
make fclean # removes object files and the executable
make re     # rebuilds everything
```

The code is compiled with `-Wall -Wextra -Werror -std=c++98`.

### Run

```sh
./ircserv <port> <password>
```

- `port`: an integer between 1 and 65535 (ports below 1024 usually require root).
- `password`: the connection password clients must send with `PASS`. It must not be empty,
  must not start with `:` and must not contain spaces or control characters.

The server prints connections and disconnections on standard output. Stop it with `Ctrl+C`.

### Connect with irssi (reference client)

```sh
irssi
/connect 127.0.0.1 6667 <password> <nickname>
/join #channel
/msg <nickname> hello
```

### Quick test with nc

```sh
nc -C 127.0.0.1 6667
```

Typing `com`, `Ctrl+D`, `man`, `Ctrl+D`, `d`, `Enter` sends the command in three packets; the
server rebuilds `command` before handing it to the IRC half.

## Resources

### References

- [RFC 1459 — Internet Relay Chat Protocol](https://datatracker.ietf.org/doc/html/rfc1459)
- [RFC 2812 — Internet Relay Chat: Client Protocol](https://datatracker.ietf.org/doc/html/rfc2812)
- [Modern IRC Client Protocol](https://modern.ircdocs.horse/) — readable, up-to-date description of IRC messages and numeric replies
- [Beej's Guide to Network Programming](https://beej.us/guide/bgnet/) — sockets, `poll()`, IPv4 / IPv6
- Linux man pages: `socket(2)`, `bind(2)`, `listen(2)`, `accept(2)`, `poll(2)`, `recv(2)`,
  `send(2)`, `fcntl(2)`, `setsockopt(2)`, `ipv6(7)`, `inet_ntop(3)`, `sigaction(2)`
- `bircd`, the small `select()`-based chat server provided by 42, read as a starting point
  for the structure of the main loop
- [irssi documentation](https://irssi.org/documentation/)

### Use of AI

**Network half (jjorda).** Claude (Anthropic) was used throughout this half:

- **Planning and learning**: splitting the project into two halves and blocks, explaining the
  concepts (sockets, dual-stack IPv6, byte order, non-blocking I/O, `poll()`, partial reads
  and writes, signals), and discussing each design choice before writing code. The decisions
  (password rules, port validation, IPv4/IPv6, client registry, error handling, deferred
  disconnection) were made by the student and are written in `docs/DECISIONS.md`.
- **Code**: the argument validation and the `Server` skeleton were written with step-by-step
  guidance; the listening socket, the `poll()` loop, the `Client` buffers, the disconnection
  logic and the signal handling were then generated by Claude following that plan, and
  merged by the student through pull requests.
- **Testing**: Claude wrote and ran the test scripts (`strace` with injected failures,
  `valgrind`, a Python script simulating many clients, partial packets, slow readers and
  abrupt disconnections).
- **Documentation**: help writing `docs/` and this README.

Every generated part is tested, and the student goes through it with Claude block by block
to be able to explain it during the evaluation.

**IRC half (alearroy).** An AI assistant (Claude, Anthropic) was used throughout this half:

- **Design**: the student decided how the half is organised (one file per command, a plain
  `if` chain rather than a table of function pointers, which commands are supported) and used
  the assistant to understand the protocol (RFC 2812, what irssi sends on its own) and to
  split the work into small tasks.
- **Code and tests**: the code was produced with the assistant from that plan, one task at a
  time, each with its tests written first, then read and merged through pull requests.
- **Checks**: `valgrind`, a scripted scenario on raw sockets, a session with two real irssi
  clients, and a review pass that led to several fixes.
- **Documentation**: help writing the "IRC logic" section of this README.

Every part is tested, and the student goes through the code command by command to be able
to explain it during the evaluation.

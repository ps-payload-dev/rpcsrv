# rpcsrv

This is a small Discord RPC server that can be executed on a PS4 or PS5 that
has been jailbroken and is running an ELF loader. The server accepts
connections on port 8000 and tells each connected client which game is
running on the console.

When a client connects, and then every ten seconds, the server sends one line
of text: the title ID of the game in the foreground (for example `CUSA00001`),
or `No game running.` when the console is on the home screen. Up to eight
clients can be connected at the same time.

It is meant to be used with a PC client that turns this information into a
Discord status, such as [PlayStationDiscordRPC][client]. Such a client needs to
connect to port 8000 of your console instead of fetching the status from the
PlayStation Network.

It was created by referencing [etaHEN][etahen] by [LightningMods][lightningmods] and builds with the unified [payload SDK][sdk].

## Building for the PS4

Assuming you have the [payload SDK][sdk] installed on a POSIX machine, the
server can be compiled using the following commands:

```console
export PS4_PAYLOAD_SDK=/opt/ps-payload-sdk/ps4
make PLATFORM=ps4
```

The payload is written to `build/ps4/rpcsrv-ps4.elf`.

## Building for the PS5

Assuming you have the [payload SDK][sdk] installed on a POSIX machine, the
server can be compiled using the following commands:

```console
export PS5_PAYLOAD_SDK=/opt/ps-payload-sdk/ps5
make PLATFORM=ps5
```

The payload is written to `build/ps5/rpcsrv-ps5.elf`.

Object files are placed under `build/<platform>/objects/`. Clean with
`make PLATFORM=ps5 clean` and format the sources with
`make PLATFORM=ps5 format`. One GitHub Actions workflow builds both consoles
with the [payload SDK][sdk] and uploads separate `rpcsrv-ps4` and `rpcsrv-ps5` artifacts.

## Usage

Start an ELF loader on your console, then send the matching ELF to its host and
port (9021 by default). For PS5:

```console
PS5_HOST=ps5
PS5_PORT=9021
nc -q0 "$PS5_HOST" "$PS5_PORT" < build/ps5/rpcsrv-ps5.elf
```

For PS4, use `build/ps4/rpcsrv-ps4.elf`. Once the server is running, anything
that can open a TCP connection can read the status:

```console
nc ps5 8000
```

The payload accepts these options:

- `-p PORT` binds the socket server to PORT instead of 8000.
- `-q` skips the on-screen notification when the server starts.

## Reporting Bugs

If you encounter problems with rpcsrv, please [file a github issue][issues].
If you plan on sending pull requests which affect more than a few lines of
code, please file an issue before you start to work on your changes. This will
allow us to discuss the solution properly before you commit time and effort.

## License

rpcsrv is licensed under the GPLv3+.

[sdk]: https://github.com/ps-payload-dev/sdk
[issues]: https://github.com/ps-payload-dev/rpcsrv/issues/new
[client]: https://github.com/flok/PlayStationDiscordRPC
[etahen]: https://github.com/etaHEN/etaHEN
[lightningmods]: https://github.com/LightningMods

# Anteater Poker

A networked multiplayer poker game written in C++ with a GTK3 GUI, built as a class project (EECS 22L, UC Irvine — Team 17, "Collan's Angels").

Supports up to 7 players over TCP, four game modes, four AI bot personalities, and a custom 67-card "Anteater Mode" variant with wildcards.

![choose player mode](docs/screenshots/choose%20player%20mode.jpg)

## Features

- Up to 7 players over TCP, with automatic bot fill for empty seats
- Four game modes: Texas Hold'em, Omaha, Seven-Card Stud, and Anteater Mode
- GTK3 graphical interface with custom card art for both server and client
- Four AI bot personalities: Zotty (random), Anita (strategic), Aldrich (Monte Carlo expert), Antsy (all-in gambler)
- Server control room: per-seat kick, start/end game, mode selector, live seat/chip/phase updates
- Turn countdown timer, raise UI with bet presets and all-in, last-action overlay, win-equity display toggle
- Split-pot support with correct remainder distribution
- Late join/leave support between hands without crashing the server
- **Anteater Mode**: 67-card deck with two Joker wildcards and Anteater-suit hand rankings (Anteater Flush, Anteater Royal Flush, Hand 67)

## Requirements

- Linux (developed and tested on UCI EECS servers) or macOS
- GCC/Clang with C++17 support
- GNU Make and/or CMake
- GTK3 development libraries
- An X11 display (SSH clients need `-X` forwarding; macOS clients need [XQuartz](https://www.xquartz.org))

## Build

```sh
make
```

or with CMake:

```sh
mkdir build && cd build
cmake ..
make
```

Run tests with `make test`. See [INSTALL](INSTALL) for full packaging/install instructions.

## Usage

```sh
# start the server on a given port
bin/poker_server 10170

# start a client, pointing at the server's host and port
bin/poker_client <host> 10170
```

## Card Notation

Standard suits are shown as `S` / `H` / `D` / `C`. The Anteater suit is shown as `★` (e.g. `7★`). Jokers appear as `★1` and `★2`. If `★` doesn't render on your system, it may show as `*`.

## Known Limitations

- No persistent account system — chip counts reset when the server restarts
- Each server instance handles a single game session; run a second instance on a different port for a second game
- Designed for trusted LAN/lab play, not adversarial public internet exposure

## Authors

Collan Harrington, Claire Nguyen, Jordan Le, Tara Pai, Yanilette Montano, Aurea Jolly

See [COPYRIGHT](COPYRIGHT) for license information.

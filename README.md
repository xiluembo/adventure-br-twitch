Colossal Cave Adventure
=======================
[![License Badge][]][License] [![GitHub Status][]][GitHub] [![Coverity Status][]][Coverity Scan]

This is the real, full-blown Colossal Cave Adventure game, written by
Will Crowther and Don Woods at Stanford AI Lab in the early '70s.  It is
the first interactive fiction game where the computer simulates and
describes a situation, and the user types in what to do next.

**This fork, Adventure BR, plays in Brazilian Portuguese.** For the game in English,
run `advent --lang en`.

```
Você está no fim de uma estrada, diante de uma casinha de tijolos.
Ao seu redor há uma floresta. Um pequeno riacho sai da casa e
desce por uma ravina.

> █
```


Quick start
-----------

**To play with a Twitch chat, on Windows or Linux, follow the
[guia do streamer](docs/STREAMER.md).** Packages are in the [releases][].

A tiny Docker container image of the terminal game is available from GitHub:

    docker pull ghcr.io/xiluembo/adventure:latest

The save game feature work only if you map your `$HOME` to the
container's `/root` and run:

    docker run -it --rm -v $HOME:/root ghcr.io/xiluembo/adventure:latest

This saves the game state to `~/.adventure` when you issue the `suspend`
command.  To resume the game, append the `-r` option:

    docker run -it --rm -v $HOME:/root ghcr.io/xiluembo/adventure:latest -r


Tips
----

Before you begin, a few suggestions:

1. Make a [map][].  There are two common ways to handle this.  You can
   use a piece of butcher paper and a pencil and sketch in all the rooms
   as circles or whatever with directions marked for the lines between
   rooms.  The other way to make a map is to make a word table with the
   room names down one side along with numbers you've assigned each
   room.  Along the top of the table you put N, NW, W, SW, S, SE, E and
   so on.  (Remember up and down).  Then you can tell at a glance which
   directions you have tried and haven't tried.

2. Save the game every half hour or so, using the `salvar` command
   (`suspend` in English), unless you have spent a lot of moves getting
   nowhere, of course.  Start with `advent -r` next time to resume from where you were.

3. Take your time.  Gamers have been known to spend months on this one.
   They were spending 2 or 3 hours a day and they weren't beginners!

Try everything!

**Note:** sometimes you will have to go back to a previous location to
be able to do something.  The game parser uses only simple two word
(verb-noun) commands, after all, this is the first text adventure game.


Build & Install
---------------

The only requirements are CMake 3.21 or later and a C compiler:

```bash
cmake --preset release
```

```bash
cmake --build --preset release
```

The game is `build/release/bin/advent`. To install it, together with the manual
and other documents:

```bash
sudo cmake --install build/release --strip
```

Options, given as `-D<option>=<value>` to the first command:

| Option                  | Default | Replaces                  |
|-------------------------|---------|---------------------------|
| `CMAKE_INSTALL_PREFIX`  | system  | `configure --prefix`      |
| `ADVENT_BUILTIN`        | `ON`    | `--disable-builtin`       |
| `ADVENT_SAVEDIR`        | empty   | `--with-savedir`          |
| `ADVENT_BUILD_HOST`     | `OFF`   | —, builds the chat tools  |
| `ADVENT_BUILD_TWITCH`   | `OFF`   | —, builds `advent-twitch` |
| `ADVENT_BUILD_HUD`      | `OFF`   | —, builds the HUD for OBS |
| `ADVENT_STATIC`         | `OFF`   | —, no shared libraries    |
| `ADVENT_PROGRAM_SUFFIX` | empty   | `--program-suffix`        |

Everything, in one package without dependencies (a `.zip` on Windows, with MinGW):

```bash
cmake --preset pacote && cmake --build --preset pacote
```

```bash
cmake --build --preset pacote --target package
```

On Debian and Ubuntu, `dpkg-buildpackage -us -uc -b` makes two packages: `advent`, for the
terminal, and `adventure-br`, for Twitch and OBS.

To run the tests:

```bash
cmake --preset dev && cmake --build --preset dev && ctest --preset dev
```


Adventure BR
------------

This fork is a Brazilian Portuguese version of the game that a Twitch chat can play. The game is translated, and tested command by command against
the frozen original in `legacy/`. Voting, moderation and recovery work with a chat
simulator or on Twitch. Web pages show the game on OBS, with sounds and a map the
chat can write on, and give the streamer a control panel. Campaigns keep a journal,
achievements, and messages left by expeditions that ended badly. A text only page and
`--linear` are for screen readers.

By default, the defects found in the original are corrected, and luck changes from
game to game. For the game exactly as it was:

```bash
advent --rules legado
```

`--record <file>` records a game, and `--replay <file>` plays it back. In Portuguese:

 - [Guia do streamer](docs/STREAMER.md), do download à primeira live
 - [Plano](docs/PLANO.md)
 - [Auditoria do jogo original](docs/AUDITORIA.md)
 - [Arquitetura e testes](docs/ARQUITETURA.md)
 - [Sessão: o chat jogando](docs/SESSAO.md), com o simulador de chat
 - [O jogo no chat da Twitch](docs/TWITCH.md)
 - [HUD para o OBS, mapa, diário e painel](docs/HUD.md)
 - [Conquistas](docs/CONQUISTAS.md), com revelações sobre o jogo
 - [Vocabulário](docs/VOCABULARIO.md) e [glossário da tradução](data/lang/pt_BR/glossario.md),
   com revelações sobre o jogo


Origin & References
-------------------

The original Fortran code was by William Crowther, with major features
added by Don Woods.  Conversion to BDS C by J. R. Jaeger and UNIX<TM>
standardization by Jerry D. Pohl. The last port to QNX 4 and bug fixes
by James Lummel.  This last version should work without any change on
HP-UX, Sun Solaris, *BSD and GNU/Linux systems.

The actual license of this program is unknown, although most people
agree that it is likely to be considered to be under the public domain.

See the files in the `doc/` directory for the original documentation,
including [cheat][] codes, some history, and a [map][].

Relevant Resources:

 - https://rickadams.org/adventure/
 - http://www.spitenet.com/cave/
 - http://groups.google.com/group/rec.arts.int-fiction/browse_thread/thread/607acaf1a279d4dd/9181d75148500b30 (original code, uncovered)
 - http://en.wikipedia.org/wiki/Colossal_Cave_Adventure

Other writings on this cult classic:

 - http://www.wurb.com/if/game/1
 - http://www.spitenet.com/cave/
 - http://advent.jenandcal.familyds.org/
 - https://github.com/Quuxplusone/Advent

 -- Compiled on July 26th, 2009 and updated August 8th 2023
    by Joachim Wiberg <troglobit@gmail.com>

[cheat]:           doc/cheat.txt
[releases]:        https://github.com/xiluembo/adventure-br-twitch/releases
[map]:             doc/map.jpg
[License]:         https://unlicense.org/
[License Badge]:   https://img.shields.io/badge/License-Unlicense-blue.svg
[GitHub]:          https://github.com/xiluembo/adventure-br-twitch/actions/workflows/build.yml
[GitHub Status]:   https://github.com/xiluembo/adventure-br-twitch/actions/workflows/build.yml/badge.svg
[Coverity Scan]:   https://scan.coverity.com/projects/28918
[Coverity Status]: https://scan.coverity.com/projects/28918/badge.svg

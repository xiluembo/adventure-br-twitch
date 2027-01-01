Change Log
==========

All relevant changes to the project are documented in this file.


[UNRELEASED][]
--------------

### Changes
 - Replace autotools with CMake.  See the README for the equivalent options
 - Move the original source from `src/` to `legacy/`, unmodified, as the
   reference for the upcoming Portuguese version
 - Add a test oracle and an audit of the original game, `docs/AUDITORIA.md`
 - Separate the rules from input and output, in `core/`, with the whole game in
   one struct and texts in `data/lang/en/textos.txt`.  `advent` is now the new
   terminal; the original is built as `advent-legado`, for the tests only
 - Correct the defects found in the audit, e.g. `back`, `fee fie foe foo` and
   the spices, which makes the full 350 points possible.  This is the new
   default.  Use `--rules legado` for the original behavior
 - Different luck in every game, or as given by `--seed`
 - New saved game format, which keeps the rules and the state of the random
   numbers.  Old saved games can still be loaded
 - Add `--record` and `--replay`
 - Brazilian Portuguese, now the default: texts, vocabulary and manual.  Use
   `--lang en` for English
 - Correct `downstream`, which went upstream.  Not with `--rules legado`
 - Add chat sessions, in `host/`, with voting, other modes, moderation and a
   journal that survives crashes, and `advent-chatsim` to try them without
   Twitch.  Needs C++20, and `-DADVENT_BUILD_HOST=ON`
 - Add `advent-twitch`, which lets a Twitch chat play.  Needs OpenSSL, and
   `-DADVENT_BUILD_TWITCH=ON`
 - Add web pages for OBS with the scene, inventory, automatic map and votes, a
   control panel, and `advent-hud` to play or replay without a chat.  They only
   show what the game has already told.  Needs `-DADVENT_BUILD_HUD=ON`
 - Add map making to the chat: names, notes, marks, and three modes, where the
   program draws everything, asks for confirmation, or leaves it to the players.
   Nothing of this takes a turn.  Optional aids, off by default, tell what the
   game does not
 - Add picture layers, sounds with captions, and themes in CSS.  Files replaced
   while the program runs show up by themselves
 - Add a page with text only, and `--linear`, for screen readers
 - Add campaigns, each with its own expeditions, and a summary when a game is
   resumed or ends
 - Add 38 achievements, for each player or for everyone, which do not change the
   score.  They can be changed, disabled or added in a JSON file
 - Add a web page with the journal of every expedition
 - Add messages that players leave after a disaster, for other expeditions to
   find.  Off by default, and each needs the approval of the streamer
 - Add `!esquecer`, which removes a person from every journal, and an optional
   limit in days for keeping names
 - Add the hints of the original game, which it never used, to chat sessions, with
   `!dica`.  Off by default, and they do not change the score
 - Add packages: a `.zip` for Windows, `adventure-br` for Debian and Ubuntu, and
   a container for Twitch.  Add a guide for streamers, `docs/STREAMER.md`
 - Add `advent-twitch --verificar`, which tests the connection to Twitch
 - Keep expeditions in a folder of the user, unless `expedicoes` exists in the
   current one, and read `configuracao.json` from it
 - Fix `\n` shown in the help of the HUD options
 - Refuse invalid saved games without changing the current one
 - Build and test on Linux (gcc, clang, sanitizers) and Windows (MSVC, MinGW)


[v4.2][] - 2023-08-08
---------------------

### Changes
 - Update README and manual to focus on the story and game, the origin
   has its own place and need not be repeated everywhere.  Lead with
   the classic game intro.
 - Update maintainer surname and project name: advent4 -> adventure
 - Add `map.jpg` from https://rickadams.org/adventure/e_downloads.html
 - Add `Dockerfile` and auto-builder for tiny containers
 - Shrink stack usage for `gettrav()`
 - Log save game filename in error and status messages

### Fixes
 - Fix out-of-bounds problems reported in issue #2
   - Some of these fixes affect game play, e.g. moving things should now
     actually work, in particular for "odd" objects.  (What isn't odd in
     the Colossal Cave?)
 - Fix lots of other out-of-bounds issues found by Coverity Scan
 - Use `SEEK_SET` with `fseek()` instead of `0`
 - Fix missing game data when built with `--disable-builtin`


[v4.1][] - 2020-07-05
---------------------

### Changes

 - Change narrative back to original, start outside building
 - Change prompt slightly, add space after `>`
 - Change save game default to use `~/.adventure`
 - Add `.desktop` entry
 - Initial Debian packaging

### Fixes

 - Fix verb matching that broke in 4.0, issue #1
 - Fix game restore that broke in 4.0


[v4.0][] - 2018-11-25
---------------------

Initial release, based on an import from uClinux-dist-20080808.

### Changes
 - Code cleanup, ANSI-fication, reformat using Linux coding style

### Fixes
 - Fixed compiler warnings from modern C compiler

[UNRELEASED]: https://github.com/troglobit/sysklogd/compare/v4.1...HEAD
[v4.2]:       https://github.com/troglobit/sysklogd/compare/v4.1...v4.2
[v4.1]:       https://github.com/troglobit/sysklogd/compare/v4.0...v4.1
[v4.0]:       https://github.com/troglobit/sysklogd/compare/BASE...v4.0

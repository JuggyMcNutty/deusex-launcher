# DXLauncher for the Xbox 360

Deus Ex on the Xbox 360, an RGH or JTAG console on its retail kernel:
DXLauncher, the launcher, tailored to the console's TV and pad, and
[DXEngine](https://github.com/JuggyMcNutty/DXEngine), each a title of its
own, cross-built by [xsdk](https://github.com/xenosworks/xsdk). The launcher
finds the game beside it, keeps each way of playing in a profile, with its
own settings, saves and screenshots, hands the game to the engine's title and
takes it back as it ends. It wears the game's look and sound.

<p align="center">
  <img src="docs/screenshots/home.png" width="100%"
       alt="Home: the game's logo and buttons, the profile, its latest save">
</p>

**You need your own copy of Deus Ex, version 1112fm**, GOG's or Steam's
(1002f, the first release, runs with a warning; a 1112fm copy whose
`DeusEx.exe` another launcher or a patch replaced plays too, with a warning).
None of the game's files are included.
DXLauncher is part of
[Port Ex Machina](https://github.com/JuggyMcNutty/port-ex-machina). Made with
AI assistance.

**Status**: the launcher and the engine run on the console, and the game
plays on Vulkan at 720p, at some 26 frames a second on Liberty Island, 30 on
Hong Kong's market and 38 in Area 51's bunker
([performance](ports/xbox360/README.md#performance)); a new game from the
game's menu plays through the intro and explores Liberty Island within the
console's memory by scripted runs, the owner's play of it due
([ENG.62](https://github.com/JuggyMcNutty/port-ex-machina/blob/main/docs/bugs.md#eng-the-engine-its-input-and-its-config)),
and the game has not been played through
([the port](ports/xbox360/README.md#status)).
[Where to report a bug](https://github.com/JuggyMcNutty/port-ex-machina/blob/main/README.md#reporting-bugs).

## Features

- **Made for the console**: full screen on the TV at 720p, driven by its pad
  from the first frame, with an on-screen keyboard for the launcher's text
  and XAM's, the console's own, for the game's.
- **The game in its place**: in the `Game` folder beside the titles. The
  first start makes a profile from it, the game's settings and keys
  imported, with no pages to go through
  ([the first run](docs/LAUNCHER.md#the-first-run)).
- **Mods**: a mod's folder dropped in the `Mods` folder beside the titles is
  a switch on Home's Mods, played through a profile of its own, its folders
  first; those with no code of their own
  ([which play](https://github.com/JuggyMcNutty/DXEngine/blob/main/docs/NATIVES.md#mods)).
- **DXController**: dsgls's [DXController](https://github.com/dsgls/DXController),
  always on for the game: a weapon and augmentation wheel, the pad in every
  menu, conversation and device
  ([how it plays](docs/LAUNCHER.md#dxcontroller)).
- **Profiles**: one for each way of playing, with its own settings, keys,
  controller, saves and screenshots.
- **Settings**: those the engine really reads that the console can use, on
  seven pages: display, graphics, audio, controller, gameplay and HUD,
  multiplayer, and the launcher's own.
- **Saves and screenshots**: Continue on the latest save, load or delete
  any, look through the game's screenshots. A delete is for good, after the
  page asks. A save made on the console loads on a PC, and a PC's on the
  console.
- **Multiplayer**: the game's servers, from the local network and
  333networks' master server; favourites, passwords, an address joined.
- **The game handed over and back**: the launcher's title starts the
  engine's and ends; the engine's starts the launcher's again as the game
  ends, which records how it ended and comes back to Home
  ([the game and the launcher](docs/LAUNCHER.md#the-game-and-the-launcher)).
- **Recovery**: after a crash, how the run ended, the end of its log, and
  what to try next.

## Screenshots

<table>
  <tr>
    <td width="50%"><img src="docs/screenshots/saves.png" width="100%"
        alt="Saves, each with its place, date and snapshot"></td>
    <td width="50%"><img src="docs/screenshots/graphics.png" width="100%"
        alt="Settings, Graphics: the As in 2000 preset, Vulkan the renderer"></td>
  </tr>
  <tr>
    <td align="center">Saves, each with its snapshot</td>
    <td align="center">Graphics: Vulkan, anti-aliasing off</td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/screenshots/controller.png" width="100%"
        alt="Settings, Controller: the Xbox 360 pad, DXController on"></td>
    <td width="50%"><img src="docs/screenshots/multiplayer.png" width="100%"
        alt="Multiplayer: the servers 333networks lists"></td>
  </tr>
  <tr>
    <td align="center">The console's pad, DXController on</td>
    <td align="center">The game's servers</td>
  </tr>
</table>

The shots are the console's own, of this branch's title on the console,
driven by a UI script ([how it is tested](docs/LAUNCHER.md#how-it-is-tested)).

## Download

The app, DXLauncher and DXEngine together, is
[`DX-xbox360.zip`](https://github.com/JuggyMcNutty/port-ex-machina/releases/latest/download/DX-xbox360.zip)
in Port Ex Machina's latest release
([every release](https://github.com/JuggyMcNutty/port-ex-machina/releases)); the launcher
alone is `DXLauncher-xbox360.zip` there and in
[this repository's releases](https://github.com/JuggyMcNutty/deusex-launcher/releases), the
engine alone `DXEngine-xbox360.zip` there and in
[DXEngine's](https://github.com/JuggyMcNutty/DXEngine/releases). On the console's hard drive:

1. Unpack the zip and copy its `DeusEx` folder to the console, as
   `Hdd:\Apps\DeusEx` (over FTP, or from a USB drive by a file manager): the
   two titles, `DXLauncher.xex` and `DXEngine.xex`, with their files. It is
   `game:\` to them.
2. Start `DXLauncher.xex` from the dashboard once: it makes the `Game` and
   `Mods` folders there and says where the game goes. The console's video
   output must be progressive, 720p or 1080p
   ([the port's gotchas](ports/xbox360/README.md#gotchas)).
3. The game in the `Game` folder: what a GOG or Steam install's folder
   holds, its `System`, `Maps`, `Textures` and the rest, so that
   `Game\System\DeusEx.exe` is there.
4. Each mod in a folder of its own in the `Mods` folder.
5. Start `DXLauncher.xex` again.

The profiles, their settings, saves and screenshots are in the app's
`DXLauncher` folder: copy that folder to back them up
([where everything lives](docs/LAUNCHER.md#where-everything-lives)). An
update of the app's own files leaves it, `Game` and `Mods` as they are.

## Building

Port Ex Machina fetches this branch beside the engine, then builds, sends and
runs it
([its quick start](https://github.com/JuggyMcNutty/port-ex-machina/blob/main/README.md#quick-start)):

```sh
scripts/dx.sh deps    xbox360          # xsdk, its toolchain, SDL-xenon, vulkan4xenon
scripts/dx.sh test    xbox360          # the launcher's unit tests, on the PC's build
scripts/dx.sh deploy  xbox360 --game   # build, stage, send over xbdm, and the game once
scripts/dx.sh run     xbox360          # start the engine there, its log here
scripts/dx.sh profile xbox360          # Liberty Island's frame rate and where a frame goes
```

What the build needs and makes, and how the console is reached:
[the port](ports/xbox360/README.md#build-and-run).

## The branch

`xbox360` is linux-x86_64's launcher with the Xbox 360's port
(`ports/xbox360`, its preset in `CMakePresets.json`) and its tailoring, each
a commit of its own on top of linux-x86_64's
([what differs](ports/xbox360/README.md#what-differs-from-linux-x86_64)): the
console's platform code, the game handed over to the engine's title and
handed back, the Smart Pro's big screen alone, no desktop, deleting for good
and the game full screen alone, the settings cut to what the console can
use, the game and the mods in fixed folders, DXController always on.
Cross-built it makes `DXLauncher.xex`, beside the engine's title, which
DXEngine's `xbox360` branch builds; its host build,
`ports/linux-x86_64/port.cmake` and its preset, makes `deusex-launcher`,
`dxl-cli` and `dxl-shots` for the PC and runs the tests. Nothing merges into it, `main`
included: a change from linux-x86_64 comes over by a deliberate cherry-pick
([the branches](https://github.com/JuggyMcNutty/port-ex-machina/blob/main/docs/PORTING.md#the-branches)).

## Documentation

- [`docs/LAUNCHER.md`](docs/LAUNCHER.md): the launcher, from the files it
  writes to its known defects.
- [`ports/xbox360/README.md`](ports/xbox360/README.md): the port, how it is
  built and sent, the console as measured, what is verified, its
  performance.
- The other platforms, each a branch of its own:
  [Port Ex Machina's ports](https://github.com/JuggyMcNutty/port-ex-machina/blob/main/README.md#engine-ports).
- How ports work:
  [`PORTING.md`](https://github.com/JuggyMcNutty/port-ex-machina/blob/main/docs/PORTING.md).

## License

[zlib](LICENSE); what the app carries of others', under their own terms: the engine's
`DXEngine-LICENSE.md`, and in its `licenses/`, xsdk's, vulkan4xenon's, SDL-xenon's and newlib's
notices. Deus Ex belongs to its owners; this project is not affiliated with or endorsed by them.
Xbox and Xbox 360 are trademarks of Microsoft; this project is not affiliated with or endorsed by
it.

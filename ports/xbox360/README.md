# Port: Xbox 360 (xsdk)

The Xbox 360 on its retail kernel and dashboard: an RGH or JTAG console running DashLaunch with
xbdm, the debug monitor. The engine is a title of its own, `DXEngine.xex`, cross-built from a PC
by the toolchain of [xsdk](https://github.com/xenosworks/xsdk), a homebrew SDK built from public
reverse engineering. DXLauncher is a title of its own there too, `DXLauncher.xex`, beside it.

## Status

The engine runs on the console, its port DXEngine's `xbox360` branch. As a dedicated server,
Liberty Island loads and its scripts run as on the desktop, the server's screen on the TV. As the
game, the intro and Liberty Island play on the TV at 720p, drawn by the Vulkan device on
vulkan4xenon as on the desktop, its HUD too, or by the software device, and the sound plays, its
mix recorded on the console the desktop's; DXCapture's scripted runs show it as the desktop's runs
of the same consoles do, but for the differences [Verified](#verified) names, each in
[bugs.md](https://github.com/JuggyMcNutty/port-ex-machina/blob/main/docs/bugs.md).
Liberty Island draws at some 26 frames a second (25.8), Hong Kong's market 30.2 and Area 51's
bunker 38.1, the engine's thread the limit, its meshes and some of its passes over the actors worked out on the CPU's other five hardware threads, the Vulkan
device on one of them ([Performance](#performance)); a save made there
loads on the PC and
the PC's there. DXLauncher's title starts there with no first run's pages, the game's profile
made from `game:/Game` at its first start, and plays it: it hands the game over to the engine's
title, which hands back as it ends, and the launcher's next start records the game's end as its
wait on the game does on a desktop. Its pages are the console's: the big screen alone, the pad's
hints from the first frame, no desktop, deleting for good, the game full screen, the settings cut
to what the console can use, the mods dropped in `game:/Mods` each a switch on Home's Mods, and
DXController always on. A new game started from the game's menu plays the intro and Liberty Island
within the title's memory by scripted runs, the owner's play of it due, and a long session into
UNATCO HQ too
([ENG.62, ENG.69](https://github.com/JuggyMcNutty/port-ex-machina/blob/main/docs/bugs.md#eng-the-engine-its-input-and-its-config));
the owner's play on the console found the pad's and the menus' defects bugs.md lists (ENG.70 to
ENG.72); no sound has been listened to on the TV.

## Build and run

```sh
# from Port Ex Machina
scripts/dx.sh deps   xbox360          # xsdk, its toolchain, SDL-xenon and vulkan4xenon
scripts/dx.sh build  xbox360          # DXEngine.xex, and DXLauncher.xex by the xbox360 preset
scripts/dx.sh deploy xbox360 --game   # build, stage, send the app, and the game once
scripts/dx.sh run    xbox360          # start the engine there, its log here until it ends
```

`deps` fetches, each at the commit `port.sh` pins:
- [xsdk](https://github.com/xenosworks/xsdk) into `deps/toolchains/xsdk-<commit>`;
- its toolchain, which its
  [build script](https://github.com/xenosworks/xsdk/blob/9e6de98f6b5d737bce0fecd2864edae94bdd2637/tools/toolchain/build.sh)
  builds: GCC 15.3, binutils 2.47 and newlib 4.6 for `powerpc-xsdk-elf`. It goes into
  `deps/toolchains/xsdk-gcc-<hash>`, the hash of
  [that folder](https://github.com/xenosworks/xsdk/tree/9e6de98f6b5d737bce0fecd2864edae94bdd2637/tools/toolchain),
  and takes 10 GB while it builds and 1.5 GB after; that script's packages are `bison`, `flex`,
  `texinfo`, `gmp`, `mpfr` and `libmpc`;
- [SDL-xenon](https://github.com/xenosworks/SDL-xenon), SDL 3.4.10 for xsdk, and
  [vulkan4xenon](https://github.com/xenosworks/vulkan4xenon), a Vulkan 1.0 subset on xsdk's
  GPU layer, both built static into `deps/prefix/xbox360`. SDL-xenon has no video driver: the
  port's own, [`sdl3/SDL_xenonvideo.c`](sdl3/SDL_xenonvideo.c), is built into it as SDL's private
  driver, one window the console's 1280x720 screen, SDL's framebuffer shown through xsdk's present
  and Vulkan's surface made by vulkan4xenon's `VK_KHR_display`. SDL's Vulkan renderer is built in,
  on vulkan4xenon, which DXLauncher draws its pages with: SDL's options offer Vulkan to the
  desktops alone, so `port.sh` gives its build config Vulkan and the renderer
  ([`sdl3/sdl3.cmake`](sdl3/sdl3.cmake)); the renderer's shaders are the port's, GLSL that xost
  takes ([`sdl3/vulkan/`](sdl3/vulkan), made again by
  [`tools/sdl_vulkan_shaders.sh`](tools/sdl_vulkan_shaders.sh)), as xost refuses SDL's own; and
  [`sdl3/patches/`](sdl3/patches), applied to a copy of SDL-xenon's checkout, ask the surface for
  the swapchain it offers and destroy the old swapchain before making one again, as vulkan4xenon
  takes one at a time.

[`toolchain.cmake`](toolchain.cmake) is
[xsdk's own toolchain file](https://github.com/xenosworks/xsdk/blob/9e6de98f6b5d737bce0fecd2864edae94bdd2637/cmake/xsdk.cmake),
given those folders through the `paths.cmake` that `deps` writes. The engine builds with it from
[`engine.cmake`](engine.cmake). The three are pinned together and move together: a change of
[xsdk's toolchain](https://github.com/xenosworks/xsdk/tree/9e6de98f6b5d737bce0fecd2864edae94bdd2637/tools/toolchain)
changes the ABI everything is built for.

`deploy` sends the staged app into `DEVICE_APPDIR` (`Hdd:\Apps\DeusEx`), which is `game:\` to a
title started from there. It sends only the files whose MD5 differs from what the last deploy
sent, each in place of the console's copy, which is kept nowhere, and read back; nothing else
there is deleted, a file the build no longer holds staying. It makes the `Mods` folder there, where
the launcher takes the player's mods from. `--game` sends the game into its `Game` folder, from
the `gamefiles/` beside the repositories, its own folders alone: `Help`, `Maps`, `Music`,
`Sounds`, `System` and `Textures`, without the IDA databases, crash dumps, logs and engine inis
there. `--run` runs `run` after.

`run` starts `DXEngine.xex` as the dashboard would, and prints the title's log
(`DXEngine.log`, beside it) as it comes, until the title ends. A title starts with no command
line: the engine takes its words from [`packaging/DXEngine.args`](packaging/DXEngine.args) beside
it, one a line, which the app ships with `--no-launcher` and the game's folder, `game:\Game`. A
dedicated server's words there (`--server`, `--url=<map>`) put the server's screen on the TV: the
map, the console's address and port, the players, the ticks, the memory and the log's last lines,
a pad's Back stopping it.

**Access.** xbdm on TCP 730 at `DEVICE` (`192.168.1.118`), with no password. Override with
`DEVICE` and `DEVICE_APPDIR`. [`tools/xbdm.py`](tools/xbdm.py) is the client every step goes
through, and a tool of its own: `info`, `ls`, `stat`, `get`, `put`, `mkdir`, `rm`, `mv`, `sync`,
`launch`, `running`, `wait`, `tail` and `shot` (its header says how).
[`tools/netlog.py`](tools/netlog.py) is the PC's end of the title's log over UDP and of the
engine's heartbeat, where `net_log.txt` beside the title names the PC ([Gotchas](#gotchas)).

**Scripted runs.** [`tools/consolecap.sh`](tools/consolecap.sh) `<console> <map> [<secs>]` runs
the engine on the console as DXEngine's `tools/dxcap.sh dxe` runs it on the desktop
([scripted runs of both engines](https://github.com/JuggyMcNutty/DXEngine/blob/main/docs/DEVELOPMENT.md#scripted-runs-of-both-engines)),
and `dedicated <actor> <map> [<secs>]` as a dedicated server, as `dxcap.sh dedicated dxe` runs
one: a console class of the DXCapture package, built by `dxcap.sh compile`, drives the game (a
server's actor, the server), its ini the game's as `dxcap.sh` makes a dxe run's (no uplink, full
screen), its Settings.json dxcap's Vulkan one without multisampling. It takes `dxcap.sh`'s
`DXCAP_CONFIG`, `DXCAP_INI`, `DXCAP_USERINI`, `DXCAP_SETTINGS`, `DXCAP_TIMELINE`, `DXCAP_FLAGS`
and `DXCAP_PORT`, and the console's own (its header says how):

- `DXCAP_ENV`: `--env=` words, the engine's development switches and SDL's hints.
- `DXCAP_SOUND=1`: the engine's sound written on the console by SDL's disk driver, in place of
  the TV's, and brought back as the run's `audio.wav`, 16-bit at the ini's rate, as `dxcap.sh`'s
  `DXCAP_RECORD=1` records the desktop's: the music off, but with `DXCAP_MUSIC=1`. The driver
  waits a buffer's time after each write, so its own work adds to each: the file comes 10 to 25%
  slower than real time, more as the engine's load grows, its sounds closer together than the
  log's clock has them, each as the mix made it. A step is read where its own onsets fall, not at
  the log's time.
- `DXCAP_SAVES=1`: the run on an empty `game:\Game\Save`, the console's own set aside and put
  back after, the run's brought back.
- `DXCAP_PUT` and `DXCAP_TAKE`: files put on the console for the run and taken away after, and
  files the run makes there brought back and taken away.
- `DXCAP_PATHS`: `Paths=` values before the game's own, in order, as DXLauncher puts
  DXController's folders or a mod's first: with `DXCAP_INI`'s `Engine.Engine:Root=` and a
  Settings.json whose pad is in DXController's mode, a console's run with DXController's packages
  and root window as a game DXLauncher hands over has them.

The engine's own `DXEngine.args` is the run's while it runs and put back after; `clean` puts
back what a run that never finished left -- the console's saves, what it put there, the engine's
words -- and takes the runs' folder away. The engine is launched once, after the dashboard has
run some 45 s, and a title not running 90 s after stops the run: a launch some 30 s after a run's
end has now and then started no title, and the console now and then freezes as its dashboard
comes back, why not known ([Gotchas](#gotchas)). The console is
asked little while its dashboard comes back, every 5 s, and a run's results are fetched once it
has settled again. Each launch's outcome, and a dashboard that never settles, is a line of
`build/dxcap/runs/x360-launches.txt`. The log, the shots, the inis as the
run left them and its engine folder land in `build/dxcap/runs/x360-<console>-<time>`, beside the
desktop's `dxe-` runs to compare: the logged lines by their words, the shots side by side, a
recording by `tools/dxcap/sound.py`. The desktop's at the console's frame rate, `DXCAP_FPS=9`,
sets the physics' steps apart from what the engine does.

## What differs from linux-x86_64

The branch is linux-x86_64's launcher, with this port in place of linux-x86_64's and the
console's tailoring, the Smart Pro's own cherry-picked where it fits the console too, each a
commit of its own. The shared files each one touches are where a cherry-pick from linux-x86_64
may meet them:

| Edit | Its own files | Shared files touched |
|---|---|---|
| The port: xsdk's toolchain, the engine alone, its window by an SDL3 video driver of the port's own, its words in `packaging/DXEngine.args`, the console reached over xbdm | `ports/xbox360/*` | `CMakePresets.json` (the host preset native); `ports/linux-x86_64/` down to its `port.cmake`, the host build |
| DXLauncher a title of its own: the console's platform code where POSIX's will not do -- a drive as a path's root, no links, its files in `game:/DXLauncher`, one title at a time (no second launcher, no child program: the game handed over by `xsdk_launch`, the engine's `--version` its `DXEngine.version`), the GPU named, no trash and no app menu -- the finder's places the console's drives, SQLite without an operating-system layer, SDL-xenon prebuilt | `src/platform/xbox360/*`, `src/core/finder_places_xbox360.c`, `cmake/sqlite_no_os.c` | `CMakeLists.txt` (a port's `DXL_OS`, a platform file it has none of POSIX's; a console's title packed by `elf2xex`); `CMakePresets.json` (`xbox360`); `cmake/deps.cmake` (a port's prebuilt SDL3 and system libraries); `cmake/sqlite.cmake` (no operating-system layer); `src/platform/fs.h` (a port's program suffix, `.xex`); `THIRD-PARTY.md` (SDL-xenon and the port's driver, the titles' runtimes, vulkan4xenon) |
| The game's end the next start's (`DXL_HANDBACK`): a note of the profile, the game's log and its start written as the game is handed over; the hand-back the engine's title gives the launcher's as its launch data (its kept lines and `status <code>`), the run's end recorded from both and taken as a game's end, Home again after a clean one; the engine's own log (`DXL_GAME_LOG`) kept as the game's at the next start, a hand-back or none, for Recovery; the title's words from `DXLauncher.args` beside it, `--env=` among them (`DXL_ARGS_FILE`) | -- | `src/app/run.c` (the note, the hand-back, the end recorded apart from the play; Home after a clean end by default); `src/platform/process.h` (`dxl_game_handback`); `src/main.c` (the words file) |
| The big screen alone, the pad's hints from the first frame; no switch, offer, F11, launcher's size or window sizing | | `src/screens/window.c` (no launcher size or `[Window]` read, no fit to a desktop's work area), `src/app/session.h`, `src/ui/kit.{c,h}` (no F11, no fit scale), `src/screens/{shell,settings}.c` and `shell.h` (no offer, no `dxl_shell_big`), `src/core/settings_table.c` (Big screen and the launcher's size gone), `tools/shots.c` (no offer's scene); `src/core/bigscreen.{c,h}` and `test_bigscreen` gone, with `--big-screen` (`src/main.c`, `src/app/run.{c,h}`, `tests/test_play.c`), the UI scripts' `big` (`src/screens/uiscript.{c,h}`), `CMakeLists.txt`, `tests/CMakeLists.txt`; the `big_screen*` UI scripts gone; `tests/test_ui_{scripts,text}.c` |
| No desktop: no app menu, `xdg-open` or folder dialog, Home's The mod's folder... the launcher's browser at once | | `src/platform/desktop.h`, `src/platform/posix/desktop.c`, `test_desktop` and the `.desktop.in` gone; `src/main.c`, `src/screens/{window,about,log,shots,mods,firstrun,home,shell}.c`, `shell.h`, `window.h`, `src/platform/process.h`, `src/platform/posix/process.c`, `src/ui/icon.{c,h}` (no `dxl_icon_save`), `CMakeLists.txt`; `tests/test_{process,shell_choose}.c` |
| Deleting for good, after the page's confirm, a profile's settings last: no trash to put back from | `src/platform/delete.h`, `src/platform/posix/delete.c`, `src/platform/xbox360/delete.c`, `tests/test_delete.c` | `src/platform/trash.h`, `src/platform/posix/trash.c` and `test_trash` gone; `src/app/session.{c,h}`, `src/screens/{shots,saves,profiles}.c`, `shell.h`, `CMakeLists.txt`; the `profiles`, `saves_delete` and `shots` UI scripts and their checks in `tests/test_ui_scripts.c`, `tests/test_shell_profiles.c` |
| The game full screen alone: no Full screen, Full screen size, window size or `-defaultres` row, every run full screen whatever the profile's ini says, the next run on the software renderer with `-nohard` alone | | `src/core/settings_table.c`, `src/core/settings.h`, `src/screens/recovery.c`, `src/app/run.c` (`commit`), `docs/LAUNCHER.md`; `tests/test_settings.c`, `tests/test_ui_scripts.c`, the `recovery` and `settings_roundtrip` UI scripts |
| `dxl-shots` at the console's one size, 1280x720 on the big screen | | `tools/shots.c`, `tests/CMakeLists.txt` |
| The settings cut to what the console can use: no Keyboard & mouse page, vertical sync, HDR, GPU, pad switch, next run without the pad, launcher's renderer or render scale; Vulkan and Software the renderers; the probe answered in-process; anti-aliasing Off by default | `src/platform/xbox360/process.c` (`--probe --ini`) | `src/core/settings_table.c` (the rows, the presets), `src/screens/{settings,recovery}.c`, `shell.h` (the key rows' capture gone), `data/renderers.ini`, `data/engine-settings.json.default`, `tools/shots.c` (no keys scene), `docs/LAUNCHER.md`; `tests/test_{settings,renderers,ui_scripts}.c`, the `settings_roundtrip` UI script |
| The console's words: Welcome, the finder's places and About | | `src/screens/{firstrun,about}.c`, `docs/LAUNCHER.md` (the opening, the folders, the finder's places, the game handed over) |
| DXLauncher's pages drawn on the GPU, SDL's Vulkan renderer on vulkan4xenon, some 16 ms a frame where SDL's software renderer took 200 to 300; the GPU let go as the game is handed over and taken again at the hand-back ([LUI.24](https://github.com/JuggyMcNutty/port-ex-machina/blob/main/docs/bugs.md#lui-the-launchers-screens-and-ui-kit)); launcher.ini's `[Launcher]` `RenderDriver=software` the CPU's, which draws into the window's own framebuffer. The Controller page's pad model kept as a picture while it holds still, and held still at rest, as the CPU draws it ([LUI.23](https://github.com/JuggyMcNutty/port-ex-machina/blob/main/docs/bugs.md#lui-the-launchers-screens-and-ui-kit)) | `ports/xbox360/sdl3/` (the build, the shaders, the patches), `ports/xbox360/port.sh`, `src/platform/xbox360/startup.c` (vulkan4xenon linked in) | `ports/xbox360/port.cmake`, `src/screens/window.c` (no GPU renderer behind the software one), `src/ui/pad3d.{c,h}`, `src/ui/kit.c`, `src/screens/controller.c` (`DXL_PAD_STILL`) |
| The console's places fixed: the game's profile made from `game:/Game` at the first start, no first run's pages, no game's folder or engine to choose, the one page left saying where the game goes (`DXL_GAME_FOLDER`); the mods in `game:/Mods`, which deploy makes, each a switch on Home's Mods, a mod's profile made at its first switch (`DXL_MODS_FOLDER`); DXController always on, its row held on, no mapping wizard (`DXL_DXC_ALWAYS`) | `ports/xbox360/port.cmake` (the three), `port.sh` (Mods made), `tools/xbdm.py` (`mv`) | `src/app/run.c` (`first_run`), `src/app/session.c` (the mods folder), `src/core/dxcontroller.c`, `src/core/settings_table.c` (no engine or game's folder row), `src/screens/{firstrun,home,mods,controller,shell}.c`, `shell.h` (`dxl_shell_make_now`), `docs/LAUNCHER.md` |

## The device, as measured

Read over xbdm (`tools/xbdm.py info`) on the owner's console:

| What | Measured |
|---|---|
| Console | JTAG; Jasper board (`Platform=Waternoose System=Jasper`) |
| Kernel | 2.0.17559.0, the last update |
| Debug monitor | `xbdm.xex` (XDK 2.0.21076.11), loaded by DashLaunch (`launch.xex`) |
| Dashboard | FreeStyle Dash, the title running at rest |
| Drives xbdm names | `Hdd`, `Hdd1`, `HddX`, `GAME`, `D`, `MUINT`, `OnBoardMU`, `SysExt` |

## Verified

| What | Result |
|---|---|
| xsdk's test title, `xsdk_test.xex` at xsdk `9e6de98f6b5d`, built here, sent and started over xbdm, its log read back | 662 checks passed and 4 failed, each for the console's setup: no `net_host.txt` beside it naming the PC, no pad on port 1 (state and rumble), the speakers not at Dolby Digital 5.1 |
| `tools/xbdm.py` on the console | `sync` twice (the second sends nothing), a changed file sent in its copy's place, no copy kept, `get`, `rm -r`; `launch`, `tail --while` until the title ended; `shot` of the dashboard, its colours as on the TV |
| A dedicated server of Liberty Island for 60 s (`--server`, a timeline's `exit`), on the console and on linux-x86_64 from the same engine tree, an ini without the master servers' uplinks | the same lines from the scripts in the same order, and the same collection of the map's: 47,616 objects to 41,490, 173,359 references, 52 actors and 6,073 other objects freed; the collection 241 ms there against 27 ms on the desktop; exit 0 |
| The server's screen | the display opened at 1280x720, scaled to the 1080p output (the title's log) |
| The intro on the Vulkan device (`Settings.json`'s `Type` `Vulkan`), 50 s, a shot at 40 s and 46 s | every shader compiled on the console by xost; the DX logo as linux-x86_64 draws it, in the engine's shots and in xbdm's screenshot of the same run, each shot read back twice alike; the sound device started; exit 0 |
| The intro on the software device (`Type` `Bitmap`), the same run | its six threads; Ion Storm's logo as linux-x86_64 draws it, still showing at 46 s, where the Vulkan device had reached the DX logo; exit 0 |
| Liberty Island on the Vulkan device, 90 s, shots at 70 s and 85 s | the dock, the statue and the skyline as linux-x86_64 draws them, the HUD too; the title at 343.9 MB after the map's collection; exit 0; its frame rate [Performance](#performance)'s |
| A QuickSave made on the console by a timeline at Liberty Island's start, loaded on linux-x86_64; linux-x86_64's loaded on the console | each loads, the dock as it was saved, the two sides' shots alike but for the HUD's scale; the console's save a package as the PC's, little endian throughout (DXEngine 581ae4eb, its unsigned fields) |
| DXCapture's consoles on the console by `tools/consolecap.sh` and on linux-x86_64 by `dxcap.sh dxe`, the Vulkan device without multisampling | `SpriteConsole`, `FlashConsole`, `DecalConsole`, `CaptureConsole`, `FloatConsole`, `BumpConsole`, `ChurnConsole`, `EventEdgesConsole` and `FireHeatConsole` alike, their logged lines and their shots; `FlightConsole` alike with the desktop held to the console's 9 frames a second (`DXCAP_FPS=9`); `ParticleConsole` and `LaserConsole` alike once a script struct's bool was read by its mask and a palette's colours as little-endian words (DXEngine b86812e4, 27f42c66), the console's smoke sparser at its frame rate, the game spawning particles a frame; `CoronaConsole` alike, its light maps right since its staging buffer is in vulkan4xenon's cached memory (DXEngine-xbox360 f7869edc) |
| DXCapture's script, VM, AI and conversation consoles the same way, at 1280x720 | `OpsConsole`, `NameConsole`, `PrecisionConsole`, `SweepVmConsole`, `TweenConsole`, `ConObjectsConsole`, `ConPackageConsole`, `RandomLabelConsole` and `StairConsole` alike, line for line; `TextConsole`, `LevelClockConsole`, `MeshBoxConsole`, `TraceConsole` and `FrobConsole` alike but where a line follows the frame's time -- the menu map's ride, an animation's or a settling crate's state when asked, an NPC on its patrol; `NaNConsole` and `Nat6Console` alike but for a NaN's sign, the CPU's by choice ([the natives' edges](https://github.com/JuggyMcNutty/DXEngine/blob/main/docs/NATIVES.md#implemented-not-as-the-original)); `EngineWordsConsole` alike but for MEMSTAT's figures, the title's memory as the kernel counts it, the music's order after MUSICORDER ([AUD.30](https://github.com/JuggyMcNutty/port-ex-machina/blob/main/docs/bugs.md#aud-the-audio)) and the files of the config cache, the harness's folder linking the game's `.int` files on the desktop alone; `AIConsole`'s states but 2 to 11 of 174 over seven runs, each a pawn still starting up at its 2 s census, every pawn's changes of state the desktop's, in order |
| Saves, demos and inis between the console and linux-x86_64 (`DXCAP_SAVES`, `DXCAP_PUT`, `DXCAP_TAKE`) | `SaveConsole`'s save loaded on its own machine and on the other, both ways, the player, his goals, notes (16-bit characters among them), keys and logs as saved; `StartConsole`'s start on a save the same on both; `SaveEdgeConsole`'s structs and transient objects as saved, in all four directions; `DeleteSaveConsole`'s quick save kept; `DemoRecConsole`'s recording of each played on both, the island loaded as a client's and the recorded player followed, a frame of it a frame of the player's; `ConfigConsole`'s file the desktop's byte for byte, UTF-16 after FF FE; `IniWriteConsole`'s ini written back; a save's time the console's clock; the Save Game screen's free space the console's drive's |
| The script's sockets, on the console alone | `UdpRebindConsole` and `HighByteConsole` alike; `LinkConsole` alike, its 20 links bound and its loopback echo; `NetConsole`'s master server asked and its servers pinged, each answering, no socket failing, `GetLocalIP` the console's address; `UdpEdgesConsole` alike but for a datagram of 5,000 characters, which does not arrive; `TcpLinkConsole` and `LinkEdgesConsole` alike to the end of their connections' talk, their last bytes and a close not reaching the other link of the title, the same in a second run ([NET.49](https://github.com/JuggyMcNutty/port-ex-machina/blob/main/docs/bugs.md#net-the-network)) |
| DXCapture's rendering consoles, their shots against the desktop's at 1280x720 (`tools/dxcap/shots.py`) | `SnapSmoothConsole`, `MaskEdgeConsole`, `TileEdgeConsole`, `TileConsole`, `CanvasZConsole`, `MeshConsole`, `DecalLiftConsole`, `FlushConsole`, `MipConsole`, `RenderWordsConsole`, `LightConsole` and `SineTableConsole` alike; `NearConsole` and `HugeTileConsole` on the software device alike; `WallConsole` (UNATCO HQ), `FogConsole` (02_NYC_Underground) and `FogTintConsole` (02_NYC_Bar, its tint over the baseline within 1%) alike, those maps' first on the console; `ScriptedConsole` alike but for its random texture, `CameraConsole` and `GlowConsole` but for a patrolling bot and a pulse caught at another moment; `FaceConsole` alike; `MirrorConsole`'s floor within half a percent, the scene at ten bits a channel (DXEngine-xbox360 44c7dd6f) |
| DXCapture's sound consoles, the console's sound by `DXCAP_SOUND` against the desktop's `DXCAP_RECORD`, each step read where its onsets fall (`tools/dxcap/sound.py`'s measures) | `SoundConsole`'s fan 9.9 dB down behind the wall, as the desktop's, its brightness alike; its hearing test's probes heard and silent alike, the two behind the wall 0.7 dB under the desktop's, within the 2 dB its frame rate moves them there; the reverb zone's shots and their decay alike, tenth by tenth, the pans and the root window's sounds within 0.1 dB; `AmbientConsole`'s fan 23.3 dB up from a factor of 0.7 to 20 (the desktop's 23.1); `MonoSumConsole`'s sums within 0.2 dB, the player's three beeps before them too; `SolidSoundConsole`'s fan 9.9 dB down in the solid (the desktop's 9.7), the step down some 2 s after the move, 2 dB down meanwhile, where the desktop's takes 0.3 s at 9 frames a second as at its own, what holds it not measured; `MusicConsole`'s segments at Galaxy's steps from the slider, -8.9 and -24.5 dB, the game's songs at the desktop's levels; `LipConsole`'s lines starting after their beeps as the desktop's, 0.34, 0.41 and 0.56 s, its mouth shapes not the desktop's ([AUD.31](https://github.com/JuggyMcNutty/port-ex-machina/blob/main/docs/bugs.md#aud-the-audio)) |
| `WavKindsConsole` on the menu's map, the harness's sounds of kinds the game ships none of, the console's by `DXCAP_SOUND` against linux-x86_64's `DXCAP_RECORD`, each read from its own onset (`tools/dxcap/wavkinds.py`) | `Cap8Bit`, `Cap24Bit`, `CapALaw`, `CapMuLaw` and `CapFloat` each its own tone, -8.3 and -12.3 dB, within 0.1 dB of all the capture holds there, as the desktop's (DXEngine 31905484, bugs.md AUD.29); before it 24-bit PCM noise, its tone 28.8 dB under the rest, and the console frozen as the A-law sound played |
| `CommandConsole`'s `DELETEGAME 77` on a slot holding a file and a folder with a file (`DXCAP_SAVES`, `DXCAP_PUT`) | the slot gone whole, the run's `Save` empty (DXEngine d6eac809, bugs.md PKG.67); before it the slot left with its file and the folder emptied |
| `CommandConsole` at Liberty Island's dock, its shot after the brightness pass (`GammaCorrectScreenshots`) and before it, with Bloom and without, against linux-x86_64's at 1280x720 | the darks as the desktop's, luma 0 to 3 70,674, 7,294, 31,699 and 23,879 against 70,661, 6,231, 33,036 and 23,278, where the scene at eight bits a channel held 108,250, 4,073, 489 and 228 (DXEngine-xbox360 44c7dd6f, bugs.md REN.102); the means within 0.1 of the desktop's each way, Bloom's glow alike; with `Antialias` `MSAA4x` the shot as without (bugs.md LPORT.28) |
| `ThemeConsole` (the menu's map, the intro, Liberty Island) and `NewGameConsole` with DXController as DXLauncher wires a game: its two folders first (`DXCAP_PATHS`), its root window (`DXCAP_INI`), the pad in its mode (`DXCAP_SETTINGS`) | the collections at 240.2, 303.8 and 345.9 MB resident, where a game DXLauncher handed over held 309.8, 359.1 and 409.6 and ran out of memory at Liberty Island's first InfoLink; `NewGameConsole` through the island, the intro and the island again at 356.1 MB, played to its end (DXEngine 98180361, a texture's mips held once; DXEngine-xbox360 9a625525; bugs.md ENG.62) |
| DXCapture's consoles a frame's time moves, the desktop held to the console's rate (`DXCAP_FPS=9`, 60 on the menu's map) | `StepConsole`'s texture on the menu's map at 60 frames a second, its steps at each cadence within the desktop's own spread (19, 16 and 14, the desktop's 17 to 19, 16 to 17 and 13 to 14); `WalkConsole` alike line for line; `JumpLandConsole` alike but for the player's start, 0.05 lower; `SwimConsole`'s falls, dives and swims alike, each tick's trace its own frame's; `GarbageConsole` and `WindowChurnConsole` alike, their counts and collections; `NewGameConsole` alike but for the first game's pistol, still being drawn when asked, its new game through the intro to Liberty Island at 378.1 MB, within the title's memory |
| DXLauncher's title: `--game=game:/Game --import`, then `--play` with `DXL_ENGINE_ARGS=--timeline=` a 30 s timeline's | the profile made from `game:/Game`, its save among it; then the launcher, the engine and the launcher in turn: the game handed over, its timeline's exit, the hand-back "0, cleanly", `LastRun.ini` written clean, `Running.ini` and the note gone, the dashboard back |
| A game DXLauncher handed over, ended from the PC by another title's start (no hand-back), then DXLauncher started | Recovery: "The last run did not end cleanly", the end of the engine's log (kept from `DXEngine.log`), its pad found ("DXController: the Xbox360 pad active") |
| DXLauncher's pages, driven by a UI script (`DXL_UI_SCRIPT` by `DXLauncher.args`' `--env=`), each shot as a PNG | the big screen at 720p, the pad's hints from the first frame; Home with the profile, its save's snapshot; Settings' seven pages, no vertical sync, HDR, GPU or Keyboard & mouse, Vulkan the renderer; the Controller page naming the console's pad, "Xbox 360 Controller, SDL's mapping"; About with `game:/DXLauncher`'s folders |
| DXLauncher on SDL's Vulkan renderer, its pages by UI scripts, Play and the hand-back | its pages as the software renderer draws them, on the TV; the Controller page 2.6 ms a frame to draw and 13 to present, a virtual pad's stick swept; Play handing the GPU to the engine, which takes it, the engine's end handing back, the launcher's Home on the GPU again and Play again |
| Home's Play by the script, the engine's title playing a 30 s timeline, then the launcher's title again | Home, the game handed over, its timeline's exit, the hand-back "0, cleanly", Home again with "ended cleanly" and the game's time, the script's second half on the second start; in the game, DXController's root window (`ControllerRootWindow`, its 38 places to move between) and the pad active, the mod's `DeusEx.u` made on the console by the launcher's patch (`game:/DXLauncher/data/dxcontroller/`) |
| DXLauncher's first start with no `game:/DXLauncher` (moved aside) | the profile made from `game:/Game` at once, its save copied, Home with no first run's pages; Home's ten buttons on the screen |
| Multiplayer by a UI script | the servers of 333networks' master and of the local network listed, 7 answering, sorted by ping; none joined |
| A new game from the game's menu, by hand with the pad, after DXLauncher's Play | the menus worked by the pad in DXController's mode, XAM's keyboard taking the new game's name; the intro, Liberty Island played through its fight and into UNATCO HQ, where the title ran out of memory after half an hour of play (ENG.69, the decoded speech since held to 8 MB, the play again due); a run out of memory ends in the engine's hand-back, status 1, and DXLauncher's next start on Recovery with the engine's error, `std::bad_alloc`, which Home's last run then shows |
| `PlayMemConsole`'s session (DXCAP_CONFIG `Session=True`) with DXController as DXLauncher wires it: a new game through the intro, Liberty Island toured, a quick save and load, toured again, UNATCO HQ held 300 s | within the title's memory, never under 45 MB free, HQ some 100 MB free (ENG.69) |
| Hotel Carone in `game:/Mods`, its switch on Mods by a UI script, then off | its profile made at once from the game and the mod, Home with "Mod: HotelCarone"; DXController held off there (a mod's profile); off, `default` again; Settings' Launcher page with no engine or game's folder row |

## Performance

Liberty Island's level start (`01_NYC_UNATCOIsland`), the Vulkan device at 1280x720 without
multisampling (the launcher's defaults); frames a second and milliseconds a frame by the
engine's `stat fps`, its line read from the engine's shot, at the engine each row names, the
two rows of `5452d83` two runs of the same build; `44c7dd6f` the scene at ten bits a channel,
drawn into the present's image (bugs.md REN.102), and the light maps' pages 8-bit; `3ca12438`
the Vulkan device waiting for the GPU at the frame's first vertex, not at its Lock (DXEngine
`40116f32`); `375ca623` the occlusion grid's row ends found a run of rows at a time (DXEngine
`bb61a808`); `4f774f66` the scene's fragment shader a variant for each set of flags a draw takes
(DXEngine-xbox360 `67bccd9a`), `UObject::TryCast`'s answers kept by vtable (DXEngine `823e5658`)
and the occlusion proxies' actors gone through once a scene (`3ebb1ee1`); `a130d115` the water's
step by masks (`c488c8a7`) and the actors' mesh boxes kept while they stand still (`b41fd882`);
`8f7307f6` the meshes worked out on the console's other hardware threads while the BSP's
surfaces draw (`4228f390`); `bc33442a` the occlusion proxies' passes and the actors' boxes on
them too (`266a6db7`, `c16b170c`); `0f543ec4` the Vulkan device on a thread of its own
(DXEngine-xbox360 `e23695c2`) and the sound's two threads off the engine's hardware thread
(`0f543ec4`): with `--env=SDL_AUDIO_XSDK_HARDWARE_THREAD=0`, the sound's threads where they were,
16.4 frames a second, 60.8 ms a frame and 46.8 the render, and with `--env=DXE_DEVICE_THREAD=0`
too 15.4, 65.0 and 49.5, as `bc33442a`; `58f17ba8` the level's lights, its ambient sounds' actors
and its brushes found in runs of its actors on the scene's workers (DXEngine `8acd6a1a`,
`a59a944f`, `6adf54b8`) and a wet texture's texels shifted eight at a time (`eeed0082`);
`0ab985e4` the scene's workers four, on the other two cores, the engine's core left to its
thread; `08ad5a59` an event's arguments on its caller's stack (DXEngine `319f3ddc`), and the
light maps' casts between the integer and floating-point registers made by tables and stored a
run at a time before any is read back (`f5a6ff38`, DXEngine-xbox360 `08ad5a59`): by 300-frame
means in one build with each switched off by a word, the arguments 0.25 ms on Liberty Island and
Area 51's bunker, the casts 0.4 to 0.7 ms on the bunker and 0.2 on Hong Kong's market, none on
the island, whose maps are rebuilt little; `1616933b` the visibility walk's geometry worked out
ahead on the scene's workers (DXEngine `bd1f73fe`), the same way: Liberty Island 47.4 ms where
50.8 without it, Area 51's bunker 33.2 where 36.0, Hong Kong's market 38.0 where 40.8;
`f43ec30f` its results each in an entry of the node's own, a worker's writes the walk's reads,
where a table of the visits' slots made before the workers began took the walk's thread 4 ms
on the island, and the nodes the last walk visited next fetched into the cache as the walk goes
(DXEngine `29ee7509`, `b8691c95`): the island 42.4 ms where 43.1 without the fetch and 50.9
without the walk ahead, Area 51's bunker 31.1, Hong Kong's market 36.6; `7718fc79` the sky's
surfaces' rows taken from the walk ahead and their spans appended to the sky's frame's, where each
surface's spans were an array of their own, copied (DXEngine `50a10a7a`: the island 40.6 ms where
42.4), and the sky's frame's grid filled from bits its spans mark, where they were sorted each
frame, its walk taking the main frame's sky walk ahead, its spans 8 bytes and its grid made at its
first set-up (`6b39f9ca`: the island 39.3 where 40.6, the market 35.7 where 36.5); `a3cb0cc7`
the light maps kept as their pages' texels alone and their static parts as bytes (DXEngine
`26cb1e38`), the GPU's memory in blocks of 8 MB (`e187aa12`), a light map's lookup reading each
light's flags as its check takes them once a frame (`50de2372`: the lookups 1.67 ms where 2.05)
and an occlusion proxy's mesh box kept while what it is made from stands still (`cfaeeed8`: the
proxies' rectangles 0.50 where 0.78), each part timed by temporary hooks in 300-frame means, the
frame from Unlock to Unlock 38.1 to 39.3 ms over the runs, where 38.9 to 39.8 before; `3d9c7080`
a mesh's faces gone through on the scene's workers with its vertices, the draw left the textures,
the batches and the device (DXEngine `0b9aee7b`: the opaque actors' draw 1.6 ms on the island where
3.5, 1.8 on the bunker where 5.0, 2.1 on the market where 3.7; the frame from Unlock to Unlock 37.1
ms on the island, 33.4 on the market, 25.0 to 26.4 on the bunker). The stat line's frame is the mean of the 32 frames before the shot, which differs a
millisecond either way from run to run: the frames' times from Unlock to Unlock, timed by a
temporary hook in 300-frame windows, put Liberty Island at 51.6 to 52.2 ms at `58f17ba8`, where
its actors' passes on the engine's thread alone gave 53.4 to 54.4, and at 51.2 to 52.0 at
`0ab985e4`; Area 51's bunker at 37.8 to 37.9, where they gave 38.4 to 38.7, and at 35.4 to 35.7.

| Engine | FPS | Frame | Render |
|---|---|---|---|
| `dfb1889` | 8.5 | 117 | 99 |
| `5452d83` | 9.2 | 108.4 | 91.4 |
| `5452d83` | 9.3 | 107.7 | 91.1 |
| `44c7dd6f` | 9.5 | 105.4 | 87.7 |
| `3ca12438` | 11.3 | 88.3 | 72.0 |
| `375ca623` | 12.6 | 79.3 | 63.6 |
| `4f774f66` | 13.5 | 74.2 | 58.9 |
| `a130d115` | 14.0 | 71.3 | 56.0 |
| `8f7307f6` | 14.6 | 68.6 | 53.4 |
| `bc33442a` | 15.4 | 64.9 | 49.9 |
| `0f543ec4` | 17.9 | 56.0 | 42.1 |
| `58f17ba8` | 18.9 | 53.0 | 40.2 |
| `0ab985e4` | 19.0 | 52.6 | 39.7 |
| `08ad5a59` | 19.4 | 51.6 | 39.0 |
| `1616933b` | 20.6 | 48.4 | 36.2 |
| `f43ec30f` | 23.3 | 42.9 | 31.1 |
| `7718fc79` | 25.1 | 39.8 | 27.3 |
| `a3cb0cc7` | 24.8 | 40.3 | 27.4 |
| `3d9c7080` | 25.8 | 38.8 | 26.0 |

Two more maps the same way, at each one's start by `--url`, the player taking no damage, the
resident memory the title's after the map's collection, which since DXEngine `0df9f905` comes
within the load, before the game's spawn:

| Map | Engine | FPS | Frame | Render | Resident |
|---|---|---|---|---|---|
| `06_HongKong_WanChai_Market` | `5452d83` | 8.0 | 124.3 | 96.0 | 339.9 MB |
| `15_Area51_Bunker` | `5452d83` | 10.4 | 96.4 | 78.7 | 340.0 MB |
| `06_HongKong_WanChai_Market` | `3ca12438` | 13.9 | 71.8 | 54.8 | 283.5 MB |
| `15_Area51_Bunker` | `3ca12438` | 16.8 | 59.5 | 49.6 | 284.7 MB |
| `06_HongKong_WanChai_Market` | `375ca623` | 15.4 | 64.9 | 47.4 | 283.5 MB |
| `15_Area51_Bunker` | `375ca623` | 19.7 | 50.6 | 42.3 | 284.7 MB |
| `06_HongKong_WanChai_Market` | `bc33442a` | 19.8 | 50.5 | 34.2 | 283.8 MB |
| `15_Area51_Bunker` | `bc33442a` | 23.4 | 42.8 | 34.6 | 285.0 MB |
| `06_HongKong_WanChai_Market` | `0f543ec4` | 23.5 | 42.6 | 28.7 | 284.8 MB |
| `15_Area51_Bunker` | `0f543ec4` | 27.2 | 36.8 | 30.1 | 286.0 MB |
| `06_HongKong_WanChai_Market` | `58f17ba8` | 23.6 | 42.3 | 28.4 | 284.8 MB |
| `15_Area51_Bunker` | `58f17ba8` | 26.4 | 37.9 | 30.3 | 286.0 MB |
| `06_HongKong_WanChai_Market` | `0ab985e4` | 23.9 | 41.8 | 28.5 | 284.8 MB |
| `15_Area51_Bunker` | `0ab985e4` | 28.5 | 35.1 | 28.7 | 286.0 MB |
| `06_HongKong_WanChai_Market` | `08ad5a59` | 24.6 | 40.6 | 28.0 | 284.8 MB |
| `15_Area51_Bunker` | `08ad5a59` | 28.9 | 34.6 | 28.3 | 286.0 MB |
| `06_HongKong_WanChai_Market` | `1616933b` | 27.0 | 37.1 | 24.0 | 284.8 MB |
| `15_Area51_Bunker` | `1616933b` | 29.7 | 33.7 | 25.6 | 286.0 MB |
| `06_HongKong_WanChai_Market` | `f43ec30f` | 28.8 | 34.7 | 22.5 | 284.8 MB |
| `15_Area51_Bunker` | `f43ec30f` | 34.8 | 28.7 | 22.4 | 286.0 MB |
| `06_HongKong_WanChai_Market` | `7718fc79` | 28.8 | 34.7 | 21.7 | 284.4 MB |
| `15_Area51_Bunker` | `7718fc79` | 34.1 | 29.4 | 22.0 | 285.5 MB |
| `06_HongKong_WanChai_Market` | `a3cb0cc7` | 29.1 | 34.4 | 21.6 | -- |
| `15_Area51_Bunker` | `a3cb0cc7` | 34.5 | 29.0 | 21.7 | -- |
| `06_HongKong_WanChai_Market` | `3d9c7080` | 30.2 | 33.1 | 20.7 | -- |
| `15_Area51_Bunker` | `3d9c7080` | 38.1 | 26.2 | 19.2 | -- |

The render is the frame's drawing on the CPU, the visibility pass in it; the rest is the tick
and the view. The engine runs on a thread of its own, the main thread waiting on it, and its
work there is the frame. The GPU took some 33 ms over Liberty Island's frame, which the
device's Lock waited 18.5 ms of until `40116f32`, the sampler showing none of it; now it waits
for none, and the GPU's frame is 12.3 ms (`67bccd9a`), so the frame is the CPU's, on one of the
Xenon's six hardware threads, an in-order core that stalls on each load that misses its cache.
The GPU's time is vulkan4xenon's profile build's (its `make V4X_PROFILE=1`, linked in for a run),
which times each render pass and, with a draw's clock added in a copy of it, each draw: the
scene's pass took 31.8 ms of the 33, its 149 draws but four large surfaces 22 of it, every pixel
running the one shader's 117 instructions and 11 fetches, as xost runs both arms of each branch
that samples; the present's pass takes 1.3 ms and the scene's copy for it 0.5. 150 draws a
frame cost the CPU some 1 ms to submit. Of the 12.3 ms, the dock's planks near the eye take 5,
their detail texture's three bands each a fetch over the whole polygon.

Tried and not kept, each measured as above: newlib's `floor`, `ceil`, `trunc` and `round`, some
490 calls in the engine, each moving its value through memory, replaced by ones that keep it in
the float registers (no change to the frame); link-time optimisation (9.3 frames a second,
within a run's noise); and an occlusion grid of one row per two of the image's, timed as below:
filled only where a polygon covers both, so that it hides nothing the image's rows would show,
it left the seams between surfaces open and passed far more, the frame 106.9 ms where the
exact grid's took 89.6; sampling every other row, 2.4 ms faster than the exact grid with its
row ends batched, it could hide what a one-pixel slit shows. A bit for each row the spans fill
from end to end, which the boxes' and polygons' tests would pass over unread: on Liberty Island
few rows fill before the walk's end, and the test of each bit made the boxes' 5.1 ms where they
had taken 4.6. The lights' pass fetching the actors ahead into the cache, as the proxies' and
the filing's do: 0.1 ms, within a run's noise. The occlusion grid's solid spans filled by one
merge at the row's end, the row's spans read before any is written, where a span's end written
and the next span read from the same few bytes waited on the store: 0.086 us a call where the
loop that fills a gap at a time takes 0.067, timed by the time base over some 44,000 calls a
frame. The grid's rows fetched four ahead in the boxes' and the polygons' row loops: the
visibility pass the same to 0.1%. The grid's rows as bitmaps, a bit for each pixel, 64 to a
word, each test and fill taking a word at a time where the spans' loops take a span: the same
answers as the spans' over 1.24 billion calls on the desktop, but Liberty Island 53.1 ms a frame
where the spans' took 50.9, and Area 51's bunker 39.4 to 39.7 where 37.0 to 37.2, by 300-frame
means in two builds alike but for it; the desktop 2.6% slower too. The opaque surfaces' draw
fetching into the cache ahead of each surface, a stage at a time, its surface, its light map's
index, texture, vertices and lights, and the light maps' lookup keeping the model's cache from
one surface to the next: 41.0 ms on Liberty Island where 40.8 without, 36.6 on Hong Kong's
market where 36.4, by 300-frame means in one build. The meshes' lights set up on the scene's
workers, each actor's from the frame's lights and the BSP read alone, its lists the worker's own:
the same set-up as the frame's thread's for 160,000 actors on the desktop, but Area 51's bunker
28.1 ms where 28.1 without, the serial set-up's 0.15 ms taken back by the workers' longer mesh
work; with each thread's lists `thread_local`, the title hung in its workers' barrier. The
opaque surfaces' light maps looked up ahead in the draws' order and the builds they find due made
on the scene's workers, each map into its own place: the page's bytes the same over 75,625 builds
on the desktop, but the bunker 32.3 ms where 28.8 without and Hong Kong's market 39.0 where 33.4,
two or eight maps a frame split over workers on cores' second hardware threads slower than the
engine's thread building them alone, and the meshes' workers begun after them. A console preset
of less to draw: detail textures, volumetric lighting, decals, coronas, the high-detail actors,
moving lights and Medium texture detail, each off alone, Liberty Island within 0.7 ms of its
37.1, the GPU's frame not the limit.

### Where a frame goes

DXEngine-xbox360 `a130d115`, Liberty Island from 60 to 90 s of its start as
[measuring](#measuring) plays it, 412 frames of 72.8 ms, each part timed on the engine's thread by
a temporary hook, the occlusion grid's stages and the meshes' by their own clocks
(`BspClipper::Stats`, STAT MESH's, on for the run, which add some 1.5 ms), in ms a frame:

- **The visibility pass 28.5** (`VisibleFrame::Process`, the main view's): the BSP walk, each
  node's surfaces tested against `BspClipper`'s occlusion grid, the actors' proxies and the
  portals. With the views through portals', the walks take 25.7 and the proxies 4.1 (the
  level's actors gone through 1.7 of it, once a scene); in the walks the surfaces 14.6 -- the
  grid's rows filled 5.8, the polygons clipped 3.3 and set up for the rows 2.0 --, the boxes
  tested 4.7 (`IsAABBVisible`), the proxies split at the planes 1.5, the actors 0.9.
- **Drawing what is visible 22.5** (`VisibleFrame::Draw`): the views through portals, the sky's
  and the mirrors', 4.6 with their own walks; the opaque actors 10.3, the translucent 3.7 (the
  bay's water stepped in it), the BSP's opaque surfaces 4.0; the meshes 10.7 of it in all
  (`VisibleMesh::DrawMesh`): their vertices placed and their normals 2.0, their lights set up
  0.8, the vertices lit 2.3, the faces 3.0 and handed to the device 2.0; the surfaces handed to
  the device 2.4 and their light and fog maps 2.3.
- **The tick 11.0** (`ULevel::Tick`): the actors' 10.5, the scripts' events 6.8 of it.
- **The rest 10.8**: the actors filed into the BSP 2.3, the windows and the HUD drawn 2.0, the
  sound device's update 1.8, the lights' set-up 1.7, the present 1.2, the windows' tick 0.5,
  the scripts' `PlayerCalcView` and `PreRender`, the input; the wait for the GPU none.

The sampler ([measuring](#measuring)) put the visibility pass at 37% of the frame, the draw at
30% and the tick at 20%.

The Vulkan device's own work, timed at its entry points at `bc33442a`, was 6.0 ms of the frame:
the surfaces 2.4 (650 a frame, 3,500 corners), the meshes' triangles 1.9 (2,100), the submission
1.2 and the tiles 0.3; it runs on a thread of its own since `e23695c2`. The sound's two threads
ran on the engine's hardware thread until `0f543ec4`, and moving them took 4.8 ms off the frame.
At `83db081a`, the means of 1,500 frames by temporary hooks: the BSP's opaque surfaces draw in
3.7 ms while the scene's workers work out the meshes, which are ready before them
(`FinishMeshes` waits 0.02 ms); the meshes' set-up before that 0.9 ms, the opaque actors and the
translucent after 5.5; the device thread works 6.0 ms a frame, and Unlock waits 0.46 ms for the
frame's last draws.

At `67ae1911` (the merge of DXEngine `319f3ddc`) and `08ad5a59`, the means of 300 frames by
temporary hooks, ms a frame on Liberty Island, Area 51's bunker and Hong Kong's market:

- **The walk's polygons** (`BspClipper::DrawPolygon`), 2,218 a frame on the island of 5.2
  points, 416 of them clipped, 35,500 rows: transformed with their distances to the planes
  2.55, clipped 0.39, projected with their edges set up 1.50, their rows' ends 2.44, the rows
  given to the grid 2.94; on the bunker 2.01, 0.45, 0.88, 1.84 and 2.11. All but the grid's
  read the view alone.
- **The walk's boxes** (`IsAABBVisible`), 2,650 a frame on the island: the frustum's test
  0.95, the corners projected 1.93, their rows tested against the grid 1.51, 316,000 rows a
  frame; on the bunker 0.48, 0.65 and 0.93.
- **The nodes** the walk visits against those whose box the frustum holds: 3,180 of 8,540 on
  the island, 1,350 of 6,040 on the bunker, 990 of 10,800 on the market.
- **The light maps** (`LightSystem::GetLightmap`) before `f5a6ff38`: 1.9, 3.8 and 3.4 in all,
  their rebuilds 0.35, 2.6 and 1.5 (4, 2 and 8 a frame), their pages written 0.12, 0.8 and 1.3,
  the rest finding each surface's map and its lights, 640, 250 and 180 a frame.

### The start

The engine's start, from `Launching Deus Ex` to `Game: Deus Ex` in its log, takes 12.6 s here
(DXEngine `9273b8b0`, `CommandConsole` on `DX.dx` beside `tools/netlog.py`, its file calls timed
by a hook), where linux-x86_64 takes under a second. 9.3 s of it are the package files' 2,444
reads, each of them taking milliseconds whatever its size: `DeusExUI.u` 3.8 s, `DeusExItems.u`
1.2 s, `DeusExSounds.u` 1.1 s, `DeusEx.u` 1.0 s. Two thirds of the reads are the texture and
sound packages' exports, the textures and sounds the classes' defaults name, their data read as
each loads, as the original's client reads it; the original leaves that data to its first use
only on a server, with `-lazy` or at 64 MB of memory or less
([launch-flow.md](https://github.com/JuggyMcNutty/dx-reverse-info/blob/main/launch-flow.md),
`GLazyLoad`). The rest of the start is the package manager's own work.

### Measuring

`scripts/dx.sh profile xbox360 [seconds] [label] [map]` plays the map, Liberty Island by default,
as DXLauncher plays the default profile -- its inis and its engine folder, so its `Settings.json`,
the launcher's defaults' where it has none yet -- the player taking no damage, so that a map's enemies leave it to be profiled, the engine's `stat fps` on from 60 s in. It
samples the engine's thread for `seconds` (30) from then, takes the engine's shot after and ends
the title, and brings the samples, their report and the shot to
`build/xbox360/profile/<label>-*`: the frame rate is the shot's foot, the `stat fps` line. The
engine's own `DXEngine.args` is the run's while it runs and put back after, its timeline
removed; the engine is
launched once, after the dashboard has run some 45 s ([Gotchas](#gotchas)).

[`tools/xprof.py`](tools/xprof.py) is the sampler and its report (its header says how): over
xbdm, the title stopped as a debugger breaks it some 31 times a second, the engine's thread's
registers and stack read, each sample's calls by the PowerPC back chain, checked against the
build's ELF, `build/xbox360/engine/DXEngine`, which must be the build the console runs. The
title runs slower while it is sampled; the shot comes 5 s after, at its own rate again. Some
work it stretches far more than the rest, so a share of the samples is not a share of the
time: the conversations' binding after a map's load some eightfold, libopenmpt's
floating-point tables some sevenfold, a write to the disk of 0.4 s to 2.5 s. A phase's own
time comes from a hook timing it. Its 30 s take in the timeline's second `set` too, the start of
the level being some 20 s past the launch: 2.3 s of `Engine::ObjectExec` going through every
object, `dynamic_cast` most of it, which a report of the game leaves out (`Timeline::Run`'s
samples). A leaf function that saves no return address shows as its caller. Each break stops
every thread, so a phase the engine's thread shares with the scene's workers waits at its
barrier for all of them to go on again: since the occlusion proxies' passes went to them, 96% of
the samples fall in `SoftwareWorkers::Run`. `PROFILE_ENV="DXE_SW_THREADS=1 DXE_DEVICE_THREAD=0"`
gives the engine those words as `--env=` words, its work all on its own thread, as the sampler
can read it.

## Gotchas

- **DashLaunch's `sockpatch` on** where the stock dashboard is the console's own (its `launch.ini`'s
  `Default` unset): without it a title's sockets are refused there (10013), the engine's network
  log and the game's network with them.
- **The output must be progressive**, 720p or 1080p over HDMI or component: on a 480i or 1080i
  output, vulkan4xenon's swapchain fails.
- **FATX takes names of 42 characters at most**; `tools/xbdm.py sync` refuses a longer one.
- **The console now and then freezes between titles**, until it is restarted by hand: as its
  dashboard comes back after a title's clean end, or at a launch over xbdm made 20 to 30 s
  after one, which then starts no title (the console frozen or restarted, or the dashboard
  staying), none of the engine's code having run. Why is not known
  ([X.19](https://github.com/JuggyMcNutty/port-ex-machina/blob/main/docs/bugs.md#x-the-harness-the-scripts-and-ci)).
  `tools/consolecap.sh` launches once, after the dashboard has run 45 s, asks the console every
  5 s while its dashboard comes back, and stops where it does not answer.
- **A stack overflow hangs the console** until it is restarted, and a title has no fault
  handler: a crash ends it within seconds, the dashboard back, its log stopped where it was.
- **A 64-bit store into the GPU's write-combined memory at an address not 8-byte aligned hangs
  the whole console**, xbdm and the network with it, the vulkan4xenon logo left on the TV. GCC
  makes such stores of two 32-bit ones wherever it knows a word's alignment alone, so the engine
  is built with `-mstrict-align` (DXEngine's `docs/ENGINE.md`): without it, Liberty Island hung
  at its HUD's first tile, whose vertices' zeros were stored so.
- **A hang that takes the console leaves no log on its disk**: its file's last lines never
  reach it. `net_log.txt` beside the title (`<PC address> 7371`) sends each line over UDP as it
  is written, to the PC by its address: a PC whose address its network changes gets nothing
  until the file names the new one. The engine's lines are written there by a thread of their
  own, milliseconds after the engine logs them (DXEngine's `docs/ENGINE.md`, the Xbox 360), so a
  hang can keep its last few from both. The engine's trace (a word `--env=DXE_VK_TRACE=1` or `2` in
  `DXEngine.args`) logs each step of the Vulkan device's frames, with a heartbeat on the next
  port: `tools/netlog.py` on the PC keeps both, timed, so the last steps before the console stopped,
  and whether it was the console or the engine that stopped, are there.
- **The title's log** is beside its `.xex`, named after it, and can be read while it runs.
- **What xsdk's present shows reaches no xbdm screenshot** (below): the port's SDL3 driver saves
  its window's frame as `shot.bmp` beside the title when a file `shot.request` is put there
  (`tools/xbdm.py put`), a development aid that shows DXLauncher's pages.
- **xbdm's screenshot is the kernel's front buffer**: the Vulkan device's frames, which
  vulkan4xenon's swapchain presents there, come out whole at 1280x720; what xsdk's own present
  shows, the software device's frames and the server's screen, never reaches it, and xbdm reads
  the kernel's buffer at 640x480, black or torn. The engine's own `shot` takes either device's.

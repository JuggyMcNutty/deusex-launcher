# DXLauncher

DXLauncher is the desktop's launcher for Deus Ex: an app of its own,
outside the game's folder, that finds the game, keeps the player's settings
and saves in a profile, and starts
[DXEngine](https://github.com/JuggyMcNutty/DXEngine/blob/main/docs/ENGINE.md)
and stays with it. Two programs: `deusex-launcher.exe`, the launcher, and
`dxl-cli.exe`, the same with no window, for scripts and for looking. C11,
its core with no SDL. This is windows-x86_64's: linux-x86_64's launcher on
Windows' own calls (`src/platform/win32/`), its commits coming over from
there by a cherry-pick
([the branches](https://github.com/JuggyMcNutty/port-ex-machina/blob/main/docs/PORTING.md#the-branches)).
It keeps part of the original, which `main` recreates
([what it changes](#what-it-changes-from-the-original)).

`deusex-launcher`'s screens are a window of its own, drawn with SDL3 and
SDL3_ttf: Home, the first run, Settings, Profiles, Mods, Saves,
Screenshots, Multiplayer, Recovery, the log, About
([the window](#the-window)).

## Where everything lives

Nothing is written to the game's folder, but for an ini a line's `INI=` or
`USERINI=` names, the original's words: that one, in `System`, the engine
and the launcher read and write. The launcher's files are in the
user's own folders, Windows' Known Folders
(`src/platform/win32/folders.c`): `%LOCALAPPDATA%\DXLauncher`, not the
roaming folder, as its inis name this machine's paths, and the player's
own in `Saved Games\DXLauncher`, Saved Games made where it is missing. A
`data` folder in `%LOCALAPPDATA%\DXLauncher`, where a build that fell back
to it without Saved Games left one, is the data folder while Saved Games
holds no `DXLauncher`: its profiles name it as their `SavePath`. A Saved
Games that cannot be had, moved to a drive that is not there, stops the
start with a box that says so. `DXL_HOME=<dir>` puts all four under one
folder, a scratch home, each with a `dxlauncher` folder in it, as on every
platform, a relative one taken from the working folder (`src/core/xdg.h`):

| Folder | What is in it |
|---|---|
| `%LOCALAPPDATA%\DXLauncher\config\` | `launcher.ini`: the active profile (`[Launcher] Profile`), the engine chosen (`Engine`) and the launcher's own settings (`UIScale`, `BigScreen`, `ReducedMotion`, `ReturnAfterPlaying`, `RenderDriver`, `MusicVolume`, `SoundVolume`: [Settings](#settings)), whether the big screen has been offered (`BigScreenOffered`), each install met (`[Install.<id>]` `Path`, `Version`, `SHA1`), the window as it last closed out of the big screen (`[Window]` `Width`, `Height`, `Maximized`) |
| `%LOCALAPPDATA%\DXLauncher\config\profiles\<id>\` | `profile.ini` (`[Profile]` `Name`, `Install`, `Mod`: [Mods](#mods), `EngineArgs`, `Favourites`: [Multiplayer](#multiplayer); `DXController`, `DXControllerProblem`, `[DXController.Undo]`, `[DXController.Input]`: [DXController](#dxcontroller)); `DeusEx.ini` and `User.ini`, the engine's `--ini` and `--userini`; the `engine` folder, its `--userdir`: `Settings.json` (its renderer, how it draws, the controller's settings), a class's own config files, the engine's log |
| `Saved Games\DXLauncher\` | `gamecontrollerdb.txt`: the controllers the launcher has mapped, in SDL's words ([the controller](#the-controller)); `mods`, the launcher's mods folder ([Mods](#mods)); `dxcontroller`, the changed `DeusEx.u` DXController plays with ([DXController](#dxcontroller)) |
| `Saved Games\DXLauncher\profiles\<id>\` | `Save`, the inis' `SavePath`; `Screenshots`, the engine's shots (the `engine` folder's `Screenshots` is a link to it where Windows lets the user make one, in its developer mode; else that folder is the shots folder itself) |
| `%LOCALAPPDATA%\DXLauncher\state\` | `launcher.log`, each start's (a start beside a running launcher appends to it); in `profiles\<id>\`, each profile's `Running.ini`, `LastRun.ini`, and in its `logs` the engine's output, `last-run.log` and `previous-run.log` (a `last-run.log` that cannot be moved there, held open by another program, is emptied for the run, with a warning in `launcher.log`) |
| `%LOCALAPPDATA%\DXLauncher\cache\profiles\<id>\Cache\` | the inis' `CachePath`: a net game's downloads |
| `%LOCALAPPDATA%\DXLauncher\` | the Start menu's icon, `DXLauncher.ico`, and the pictures it is made of ([the app menu](#the-app-menu)) |
| the Recycle Bin | a deleted profile's four folders, a save, a screenshot, each by its own name, to be restored from it ([profiles](#profiles), [saves and screenshots](#saves-and-screenshots)) |

A profile's inis keep `[Core.System]`'s `Paths` as the game has them: the
engine resolves them against the game's `System` folder. A mod's profile
names the mod's folders before them, by their absolute paths
([Mods](#mods)), and, while a game plays with DXController, that mod's
two ([DXController](#dxcontroller)). `SavePath` and
`CachePath` are absolute, the profile's. The inis are LF, as the engine
writes them back, their text as the engine reads it: a byte a character,
Latin-1, a UTF-16 file kept UTF-16, and one holding a character past
Latin-1, a path under such a home, written UTF-16, the text ending at its
first NUL, what is past it neither read nor written back; the launcher's
own inis are UTF-8. A `SavePath`, `CachePath` or `Paths` an earlier launcher wrote
as UTF-8 is read as that UTF-8 at the next run. The engine never touches its own folder,
`%LOCALAPPDATA%\DXEngine`: an engine whose `--version` lacks `userdir` is
refused.

A file the launcher writes is written whole or not at all, the icon's PNGs
too: to a new file beside it, flushed, then moved over it
(`dxl_path_write_atomic`, `MoveFileExW`), one that a write killed before
its move left there swept by the file's next write once a minute old; a
symbolic link is written
through, the file it leads to replaced, or made there when it is not there
yet, and the link kept. Windows' files have no mode to keep. One file's
failure stops no other's save: `User.ini` is written whatever `DeusEx.ini`'s
save did, the profile's file whatever `launcher.ini`'s did, and Settings
says which file was not written, as the game reads the files and a change
that is in none is not kept. A file it copies is copied in place, not
flushed: Duplicate's engine files ([Profiles](#profiles)); the import's
saves and shots are each copied whole or not at all
([the first run](#the-first-run)).

The launcher's own folder is where `deusex-launcher.exe` is: the engine
beside it (`DXEngine.exe`, its `.pk3`, OpenAL Soft's `OpenAL32.dll`),
`THIRD-PARTY.md` with the notices it names (`DXEngine-LICENSE.md`,
`licenses/`), and `data/`: the window's type (`data/fonts`), the engine's
renderers and what each needs of the machine (`renderers.ini`), and
`Settings.json`'s defaults (`engine-settings.json.default`).
That engine is the one played with unless another is chosen, on Settings'
Launcher page or Home's The engine..., `launcher.ini`'s `[Launcher]
Engine`; `DXL_ENGINE=<path>` names one over both.

## An install

A folder is an install when `System/DeusEx.exe` is there, in any case, and
the engine plays it when that file's SHA1 is one it knows
(`src/core/gamedb.c`, the engine's own list, which Port Ex Machina's
`scripts/dx.sh check` holds them to): 1112fm, GOG's and Steam's; 1002f, the
first release, runs with a warning. Neither program runs the exe: one of
another hash (another launcher's in the stock one's place, a patched or a
localized one) plays 1112fm, with a warning in the finder's row, on Home and
in `launcher.log` at each start, when `System`'s `Core.u`, `Engine.u` and
`DeusEx.u` are 1112fm's, each with a GUID of the same file's list in its
header, read alone; with others' packages it is refused, the message naming
the first that is not 1112fm's. Such an install goes only to an engine whose
`--version` has `game-by-packages`: another is refused, saying so. The
GUIDs are GOG's and Steam's, whose packages are the same files; a copy that
carries others is a row more in the list, the engine's too. Beside it the files the engine cannot
start without, in any case: `System`'s `Core.u`, `Engine.u`, `Extension.u`,
`DeusEx.u`, `DeusExUI.u`, `Default.ini` and `DefUser.ini`, and
`Maps/DX.dx` (`src/core/install.c`).

## The first run

With no profile yet, the first run makes `default`, in three pages:
Welcome; The game, the install it is made from; Your profile, what will be
made, before anything is, and how it begins: its name, its graphics, the
engine's defaults or one of [Graphics'](#settings) presets, and with a
controller connected its [layout](#the-controller), Modern over the game's
own three buttons or none, else the controls as imported, a layout of the
player's (`src/app/session.c`). The game lists what the finder finds
(`src/core/finder.c`, Windows' places in `src/core/finder_places_win32.c`),
in a worker of the window's, each folder once and checked, as it is found:
the folder `--game=<dir>` names, the installs `launcher.ini` lists; the
libraries of the Steam the registry names, as its `libraryfolders.vdf`
lists them, the game where its `appmanifest_6910.acf` puts it; GOG's games,
by their keys, GOG Galaxy's and its installers'; where the original
installer put the game, its key under `Unreal Technology\Installed Apps`,
the CD's and the Steam and GOG releases'; Heroic's GOG games, the
`installed.json` of its `gog_store` in `%APPDATA%\heroic`, and each folder
in `%USERPROFILE%\Games\Heroic`; and on each fixed or removable drive,
where Windows' installers put the game: `DeusEx`, the CD's folder; each
folder in `GOG Games`, GOG Galaxy's `Games` and `Games`; Steam's library.
No folder is walked down blindly: a drive's is too deep to.
Another is shown by the launcher's folder browser, which a pad works, or
by the system's folder dialog. The browser reads each folder in a worker of
the window's, saying it reads until it is done, so a network mount that
does not answer holds the worker alone: the folder above, Home folder and
Cancel go on working, and Use this folder waits for the folder's list.
`dxl-cli` makes the profile from
`--game=<dir>`'s install. A game's `System` folder, shown or named, is
taken for the game it is in. Either way the profile is made from the
install by `dxl_profile_import` (`src/core/profile.c`), reading it and
writing nothing there:

- **`DeusEx.ini`**: the game's own, else `Default.ini`; one with no
  `[Core.System] Paths`, a stub the engine cannot start from, is
  `Default.ini` with its values over it, a key it gives, once or line by
  line (`ServerActors`), in place of all `Default.ini`'s lines of that key.
  The engine's own sections (`Engine.DXEngineClient`, `DXEngineAudioDevice`
  and `DXEngineRenderDevice`) come from `DXE-DeusEx.ini`, which the engine
  writes when no launcher names an ini, for each the game's lacks; then each
  key of them they lack is written, as the engine would take it
  (`src/core/engine_sections.h`).
- **`User.ini`**: the newer of `User.ini` and `DXE-User.ini`, else
  `DefUser.ini`. The bindings the original game saved, in
  `[Extension.InputExt]`, put in `[Engine.Input]`, the one section of them
  the engine reads, and taken out of the other.
- `SavePath` and `CachePath` the profile's; GameSpy's closed master server
  (`[DeusEx.MenuScreenJoinGame] MasterServerAddress=master0.gamespy.com`)
  given 333networks', `master.333networks.com`; full screen at the
  desktop's size (`FullscreenViewportX` and `Y` 0), where the install's
  size would switch the display's mode; one chosen after, in the game's
  Screen Resolution or Settings' Full screen size, is kept.
- **The saves** (every folder of the game's save folder but `Current` and a
  linked one, that folder its `SavePath` in any case, as the engine finds
  it) and the shots (`System/Shot*.bmp`) copied, the saves told those of
  them the Saves page lists. A save folder or a shot the
  profile's folders hold already -- a data folder an earlier profile of the
  id left, its config folder removed to start afresh -- is the profile's
  own and is kept as it is, the game's of that name not copied into or over
  it; the first run says how many were kept. Each save folder and shot is
  copied under a temporary name, `.dxl-copy-` before its own, which
  neither the Saves page nor the engine lists, and renamed to its own once
  whole; one an import cut short left is taken away as the next begins.
  Windows has no call that syncs a volume's whole without the
  administrator's rights, and the copy is not synced: a power cut soon
  after can leave a save's files empty. `main`'s launcher's files in
  `System` (its `DeusEx`, `run-game.sh`, `Running.ini`) are not read.

An import that fails, or a `profile.ini` that cannot be written, takes away
what it made and nothing else: the folders it created, the saves and shots
it copied, an ini it wrote, one that was there before put back as it was.
A link of the player's own among them -- a save folder linked to another
drive, an ini linked into a folder of dotfiles -- stays, the file written
through it alone taken away. Its message says why (`No space left on
device`).

Your profile says how large the copy is. Make the profile runs the import
in a worker of the window's, the window live meanwhile, into a profile of
the worker's own that becomes the session's once it is done: the page says
"Copying saves: n of m files" and the megabytes, with Cancel, which stops
the copy and takes away what it made; closing the window does too, and
waits for the worker. `dxl-cli` makes it at once.

`dxl-cli --dry-run --game=<dir>` says what it would make, before anything
is made. `--game=<dir>` on a profile that has one points it at that install
from then on, as Settings' Launcher page's The game's folder does, and
Home's The game's folder... when the install is not there to play: The
game, the one chosen its install from then on, and back to the page it came
from. A profile whose install is not there to play (moved or deleted) opens
on The game; one whose install's folder `launcher.ini`, which alone keeps
it, has no more (deleted, or the profiles copied without it) opens there
saying so, to choose the game again. A mod's profile whose mod was in the
game's folder it had, and is not there now, has it found at the same place
in the one chosen, as Home's The mod's folder... points it
([Mods](#mods)), and its paths into the old folder given the new; one
whose mod is elsewhere and runs from its own `System` has its paths into the
old folder given the new too.

## Profiles

Each profile is one way to play: its own settings, keys, controller,
saves and screenshots, and its install, and a mod's profile its mod.
Profiles, from Home (`src/screens/profiles.c`), lists each -- 32 at most:
the first by id, and the one in use always among them --, its game (a
mod's profile's, its mod on it), its saves and its last run, the one in use
marked; its buttons act on the one chosen, the row last focused:

- **Use this one**, or the row chosen: the profile played from now on,
  `launcher.ini`'s `Profile` (`dxl_run_use_profile`, `src/app/run.c`: the
  run's inis, `Running.ini` and last run its own).
- **New profile...**: The game, then Your profile, as the first run makes
  one, its folders named after its name (`Deus Ex 2`, `deus-ex-2`); Back
  out of them leaves the one in use as it was. Made, it is the one in use.
- **Mods...**: [the mods](#mods), each played with a profile of its own.
- **Duplicate**: a new profile with the chosen one's settings, keys and
  controller -- `profile.ini`, the inis with its own `SavePath` and
  `CachePath`, the engine folder's `Settings.json` and a class's config
  files -- and none of its saves, shots or logs (`dxl_profile_copy`); one
  that fails half-way takes away what it made.
- **Name**, under the list: the chosen one's, edited in place.
- **Delete...**: the chosen one's four folders to the Recycle Bin, all or
  none, each by its own name (`src/platform/win32/trash.c`); never the one
  in use. A Recycle Bin that stops part way, at a folder taken in use after
  the launcher's check, is said as such: how many went, and the first that
  stays. Its question for a folder it will not take, on a drive whose
  Recycle Bin is off, stands in front of the launcher's window.

## Mods

A mod is a folder of its own with a `System` folder of its packages
(`src/core/mods.c`), and is played through a profile of its own, whose
paths name the mod's folders before the game's, by their absolute paths.
Nothing of it is copied but its saves, and nothing is written to it or to
the game's folder. A mod is known by the folder it is found by, a link's
kept, and is named after it. Its text and the objects its `.int` files
register come from its folders too, with an engine whose `--version` has
`int-paths`
([DXEngine's mods](https://github.com/JuggyMcNutty/DXEngine/blob/main/docs/NATIVES.md#mods)):
the original reads them from `System` alone, where a mod's had to be put.

Mods, from Profiles (`src/screens/mods.c`), lists those it finds: each
folder of the game's folder that is one, each of the launcher's mods
folder, `Saved Games\DXLauncher\mods`, and the profiles' mods; each with
where it is, whose settings it starts from and the profiles that play it.
A folder with no `System` of its own, or no packages in it, is no mod, nor
is a copy of the game (its `System/DeusEx.exe`).

A mod with native code of its own does not play
([DXEngine's mods](https://github.com/JuggyMcNutty/DXEngine/blob/main/docs/NATIVES.md#mods)),
and no rule by its files' names tells it from one that does: the engine
tells. With an engine whose `--version` has `audit-natives`, Mods asks it of
each mod it lists whose answer it does not have yet, one at a time, in the
window's worker: `--audit-natives=<the mod's System>`, `--ini=` the paths a
profile of the mod would have (written in the launcher's cache, in its `audit` folder,
so that a mod of several folders, GMDX's `HDTP` beside it, has its
packages' imports found), and the game's folder
([DXEngine's options](https://github.com/JuggyMcNutty/DXEngine/blob/main/docs/ENGINE.md#running-it)),
in 30 seconds at most, the engine stopped as the window goes. A mod whose
packages declare natives the engine lacks, where a script of the mod's can
reach them (the engine's count: one in a package that only the mod's own
DLLs would load is not counted), says first, in red, "does not play: native
code of its own", how many functions and the first three named, and is made
no profile: its Make its profile... is off, and its row says why; a mod's
Make its profile... waits for its answer. Each answer is
kept by the mod's folder while the launcher runs, for that engine and game:
another engine or game asks again. An engine without the feature, or one
that fails, runs out of time or answers in part, marks nothing. A profile
made of such a mod before still plays it, and Recovery says why it stopped.

- **Use its profile**, or the row of a mod that has one: that profile
  played from now on, as Profiles uses one.
- **Make its profile...**, or the row of a mod that has none: Your
  profile, as a new profile's, on the game the profile in use plays, named
  after the mod; Back leaves the one in use as it was. Made, it is the one
  in use.
- **Browse...** and **The system's dialog...**: a mod's folder anywhere
  else, listed while the launcher runs, and by its profile from then on;
  its `System` folder shown instead is taken for the mod's, by either.
- **The mods folder**: the launcher's, in Explorer.

A mod's profile is made as the first run makes one
(`dxl_profile_import_mod`, `src/core/profile.c`), but:

- **`DeusEx.ini`**: the mod's own, when it has one -- a `System` ini with
  `[Core.System] Paths`, in its `System`, else in a `System` folder of one
  of its folders (GMDX's `GMDXv9\System`, which its shortcut's `INI=`
  names): the one named after its folder (or the folder a link of it is
  to) first, then one with its own `<name>User.ini` beside it, then any but
  `Default.ini`, then `Default.ini` --, else the game's. Its paths: the
  mod's folders first, by their absolute paths, then the others as they
  are. A path is the mod's when it comes to a folder of the mod's, a
  relative one as the engine resolves it against the game's `System`, in
  any case; or when it is `..\<the mod's name>\<rest>`, the mod's ini's
  path for it in the game's folder, where it is not, and the mod has the
  rest; or, the mod laid out in its folder as its installer lays it over
  the game (The Zodiac's `ZodiacMaps`, GMDX's `HDTP` and `System`), when it
  is `..\<folder>\<rest>` and the mod has that folder: its own copy, the
  game's after it where the game has one. When no path names a folder of
  the mod's by its place or its name, the mod's `System`, `Maps`,
  `Textures`, `Sounds` and `Music` that no path gave come after those. A
  path whose last part is no pattern (`*` or `?` in it) is kept as it is.
- **A mod that runs from its own `System`**, its own `Core.dll` there
  (Transcended's `Mods\Transcended`): its ini's relative paths
  are taken from that `System`, as its own launcher starting there takes
  them -- by their absolute paths where the folder is there, and one that
  climbs out of the mod's folder to none as the game's folder of its last
  names (Transcended's `..\..\..\System`, the mod anywhere) --; and the
  engine is given `--system` naming it, which takes the mod's config files
  and text from there too
  ([DXEngine's options](https://github.com/JuggyMcNutty/DXEngine/blob/main/docs/ENGINE.md#running-it)).
- **`User.ini`**: the mod's own, beside its settings (`<name>User.ini`; a
  launcher's `<name>Default.ini`'s `<name>User.ini`, else
  `<name>DefUser.ini`; `User.ini` beside a `DeusEx.ini`, else
  `DefUser.ini`), else the game's.
- **The saves**: those of the mod's own save folder, its ini's `SavePath`
  (from its own `System` for a mod that runs from one) when that is a
  folder in the mod's other than its `System`; none of the game's, and no
  shots.
- **`profile.ini`'s `Mod`**: the mod's folder. A profile whose mod is not
  there says so on Home and Profiles, and does not play. Home's **The mod's
  folder...**, on a game that is there, shows the launcher's browser, from
  the nearest folder there is of the one the mod had, or the system's
  dialog; the folder chosen, checked as Mods checks a mod (its `System`
  folder taken for it), is the profile's mod from then on
  (`dxl_run_set_mod`, `src/app/run.c`): its `DeusEx.ini`'s paths under the
  folder it had are given the new one, in their places, and the mod's paths
  made again as at the profile's making; `DeusEx.ini` is written first,
  `profile.ini`'s `Mod` last. Its saves and settings are left as they are.
  A folder of another name than the one the mod had is asked about first,
  "Another mod?": the settings and the saves being the old one's, saves made
  with one mod may not load with another.

## Saves and screenshots

A profile's saves are its `Save` folder's, the engine's `SavePath`: each
`SaveNNNN` under the engine's own name for slot NNNN, and `QuickSave`, the
quick save, slot -1 (`src/core/saves.c`). A folder and its `SaveInfo.dxs`
are found in any letter case, as the engine finds them: a copy of the game
recased by its unpacker has `save0003` and `saveinfo.dxs`. Each is read from
its `SaveInfo.dxs`, the game's `DeusExSaveInfo` (`src/core/upkg_assets.c`):
what it says, where and when it was made, how long the game had been
played, its snapshot; the newest first, one whose info does not read last.

- **Continue**, Home's first button where there is a save: the game started
  on the newest, which Home names, its snapshot under the profile's panel.
  Play is the game's own start.
- **Saves**, from Home: each save, the one chosen beside the list with its
  snapshot (the game's 160 x 120 of its picture), when it was made, how long
  it had been played, its map and folder. Load, or Enter or a click on its
  row, starts the game on it; Delete... puts its folder in the Recycle
  Bin.
- **Screenshots**, from Home: the profile's `Screenshots` folder's pictures,
  the engine's `ShotNNNN.bmp` and those the import copied, BMPs and PNGs,
  newest first (`src/core/shotlist.c`), as a gallery of thumbnails read off
  the window's thread (`src/ui/thumbs.c`), their textures held to 64 MB,
  those of tiles scrolled past let go of the least lately seen first, and
  read again when they come back; the one chosen beside it with when it
  was taken and its size. Show, or Enter or a click on one, shows
  it whole, Previous and Next stepping through them; Open the folder opens
  it in Explorer; Delete... puts it in the Recycle Bin.

The game starts on a save by the engine's start URL, `?loadgame=N` in
`--url`, which only an engine whose `--version` names `loadgame-url` takes
([the start URL](https://github.com/JuggyMcNutty/DXEngine/blob/main/docs/NATIVES.md#the-command-line)):
with an older one there is no Continue, and Load is off, saying why. A run
started on a save that the engine stopped with an error before its first
map opens Recovery saying the save did not load, its fix Saves...; a
crash, or an error Recovery knows, has its own advice.

## Multiplayer

Multiplayer, from Home (`src/screens/servers.c`), lists the game's
servers in one list, as the game's own Join LAN and Join Internet screens
ask for them, in a worker of the window's (`src/app/browser.c`). First the
local network, as `DeusEx.DeusExLocalLink` asks it: `REPORTQUERY` to the
ten ports from `DeusEx.ini`'s `[DeusEx.DeusExLocalLink] ServerBeaconPort`
(8777 when none), at 255.255.255.255 and each broadcast address of the
machine's interfaces; a beacon's answer that begins with its
`BeaconProduct` (`DeusEx`) and a space names its server's query port, and
the server is listed as LAN; the beacons are given a second at least, and
what they answer is read however long the master takes.
Meanwhile, on a thread of its own, the profile's master server, as the
game's Join Internet asks it:
`DeusEx.ini`'s `[DeusEx.MenuScreenJoinGame] MasterServerAddress`
(333networks', which the import writes), resolved whole, over TCP at its
`MasterServerTCPPort` (28900, the class's, where it holds no number), its
challenge answered as `IpDrv.dll`'s `Validate` answers it, GameSpy's RC4
keyed by six spaces for Deus Ex, and its list asked for
([the master server](https://github.com/JuggyMcNutty/dx-reverse-info/blob/main/ipdrv-dll.md#the-master-server)).
Each server it lists -- an entry that is not a dotted address and a
port is no server --, each of the profile's favourites
(`profile.ini`'s `Favourites`, asked whether the master lists them or
not: each `address:port`, the game's port, asked at the next one, or
`address:port:query` where its query port, as it answered, is another --
the game's `UdpServerQuery` takes the next free one, a second server's on
one host past the first's) and each beacon's server is asked for its
`\status\` over UDP as it is listed: a favourite at an address at once,
one by a host name once a thread of its own has looked it up, the names
one after another, a beacon's server at the beacon's answer, the master's
as its list comes, room kept among the 256 asked for the favourites' names
still looked up. Each answer is the game's, a
packet each for its basic, info and rules and one for each player, in
whatever order they come; one not whole a second after its asking -- a
packet lost, or all of them -- asked again, its answer begun again, three
times at most, and given up two seconds after the last, the later ask's
answer known by its id, which the server counts from 1 to 100 and begins
again (`src/core/gamespy.c`). Refresh asks them all again.
Each shows as it answers -- its name, or its address where it gives none,
map, game, players and ping (a server's text with its control characters
each a `?`, as `dxl-cli` shows it), the time to its first packet, LAN for one of
the local network's -- and, once all have, by the sort chosen: ping,
players or the name shown; the filter shows them
all, those with players, those not full, those with no password, the
favourites, or those on this network. Beside the one chosen: its address,
on this network for a LAN server, map, game, players and each player's
frags and ping, a version
not the game's 1100 said; Join, with the password typed for it in its field
when it asks for one; a favourite or not. One the filter hides is still
the one chosen, shown again with it. An address the list does not have,
typed, `host` or `host:port` (7790 when none), is joined by Enter or Join
it; a Tab or a click away keeps it. A server joined is the game's start,
its `--url` the server's `host:port` -- a host with no dot (`localhost`, a
machine's name) looked up first and given as its address, for the engine's
URL takes such a name for a protocol, as the original's does; one not found
plays no game, the run's error saying so --, `?lan` after it for one of the local
network's, as the game's Join LAN screen adds it (the client's LAN speed),
and `?password=` after that when it asks for one; the launcher's log and
the last run keep where it went, not the password.

A `deusex://host:port` link, of which the launcher is the handler, opens
Multiplayer asking whether to join its server; with `--play`, with no
window, or after another screen's Play that chose no other start, it is
joined. A second start with one hands it on: the window asks, once nothing
is half done there -- a dialog, a text being edited or a key being taken,
the game's folder or a profile being chosen. While the game plays, a link
never travels unasked: the game comes to the front, and joins the link's
server only where it is on a server already, a player going from one
server to another; a single-player game stays as it is, the link in
`launcher.log`. An engine whose `--version` lacks `open-link` cannot tell,
and joins none. What begins `deusex:` and is no such link -- no host, a
host that is not a name or an address, a port that is not a number from 1 to
65535 -- is passed over, with a message: it is never a word of the
original's command line, whose `INI=` and `USERINI=` it could carry, nor
handed to a game that plays.

## One start

`src/app/run.h`, in this order:

1. **A second start** hands its command line to the launcher that runs and
   ends, unless the line holds one of the original's four bypass words
   (`Server`, `NewWindow`, `changevideo`, `TestRenDev`). Every launcher of
   a home marks itself running for its whole run with a mutex of its own,
   named after its config folder and a number, as the original's every
   instance keeps its `DeusExIsRunning`: a start finds one started beside
   another live after that one has ended, its `Running.ini` no crash. The
   line is a named pipe, each client's own, numbered as its mark
   (`src/platform/win32/instance.c`), as the original marks every client's
   log window `IsBrowser`, a start's line read whenever it comes, before the
   launcher's first wait for it too. It goes to the newest, as the
   original's to the log window it finds first, each mark taking the number
   past every one held: one started beside another by a bypass word takes a
   later start's line, and still does once the other has ended; one the
   game relaunches takes a mark and a pipe anew, the newest, as the
   original's relaunched copy is a new instance. One playing a dedicated
   server (`-server`, started so or relaunched to it by the game) takes
   none, as the original's server, whose log window is never `IsBrowser`: a
   second start, finding no pipe, plays beside it at once with a pipe of its
   own, as the original's client, so a third start hands its command line
   to that one. A launcher run as administrator refuses its pipe, and may
   refuse its mark, to one that is not: a mark refused is held all the
   same, and the second start plays beside it, or ends as below while that
   launcher's client's game plays, `launcher.log` saying the one running
   was started as administrator. The game, an engine whose
   `--version` has `launcher-mark`, holds a handle of its launcher's mark
   for its whole run, as the original's mutex is the game's process's, and
   a client's game one of a second mutex, its launcher's mark of a game
   playing: a launcher ended alone while its game plays (Task Manager's End
   task, a crash of its own) leaves both held, and a start that finds a
   client's game playing and no launcher to take its line -- a window's,
   `--play`'s, a link's, `dxl-cli`'s -- opens no Recovery and starts no
   second game: it says the game is still running and to quit it first,
   and exits 5. A dedicated server's game holds the mark alone, and a
   start plays beside it.
2. **The profile**, made by the first run if there is none; pointed at
   another install, on The game, if its own is not there to play.
3. **The decision**, the original's (`src/core/policy.c`): Recovery after
   `-safe`, or after a run whose `Running.ini` survived; Graphics after
   `-changevideo`; else Home. The original's first-time renderer page has no
   screen of its own here: the first run is the launcher's. `--play` and
   `DXL_NO_HOME=1` skip Home, not the others; so does a window that does not
   open, Home being only a way to play: the game is played as `--play` plays
   it, and why the window did not open is in `launcher.log`. The first run,
   The game for a profile whose install is gone, Recovery and Graphics are
   never skipped so: each must be seen before anything plays.
4. **Before the game**, after the screens, as the original does it: the inis
   saved, `FirstRun` raised to 1100 (one above it kept, but under
   `-firstrun`, which writes 1100), `Running.ini` made; and any key of the
   engine's sections they lack written.
5. **The engine** asked what it can do (`--version`), and started: or
   refused, saying why -- not there, one this system cannot start (a DLL it
   needs not found, one built for another machine: the end Windows' loader
   gave it, by its name), one that gives no answer in 5 s, no DXEngine, or
   one without `userdir`.
6. **The end**: the inis read again, as the engine left them. A clean end
   (exit 0, with the engine's "ready" seen) takes `Running.ini` away and
   runs at once a `RELAUNCH` the engine passed on, as the original's
   relaunched `DeusEx.exe` does, decided again in this process but for
   Home, on its words alone, an `INI=` or `USERINI=` of the line before
   gone with them and the profile's inis read and written:
   `-server` a dedicated server, `-changevideo` Graphics; with no
   `RELAUNCH`, Home again when `[Launcher] ReturnAfterPlaying` is on and
   the launcher was not stopped. One that is not clean leaves `Running.ini`,
   and says how the run ended, but at a session's end on Windows
   ([the game and the launcher](#the-game-and-the-launcher)).

The launcher's own options start with `--` (`--game=`, `--profile=`,
`--play`); every other word is the original's command line, the player's,
which reaches the engine whole in `--cmdline`. Exit codes: the game's own
status, or 1 for a stop at a screen, 2 for an option it does not know, 3
for a screen other than Home that is due with no window (`dxl-cli`'s, or a
window that does not open), 4 for no install or engine to play, 5 for a
game still playing with no launcher to take the line. A start that stops
short says why on stderr and in `launcher.log`, and `deusex-launcher` in a
message box of the system's too, with why its window did not open where it
did not, for a player who started it from the desktop.

## The window

`deusex-launcher`'s window (`src/screens/`) opens only when a screen is
due -- a start that plays at once opens none -- and closes before the game
starts, its renderer and SDL's gamepads with it, so the game has the pads
to itself; a screen after the game, Recovery, opens it again. Its pages:

| Page | What it has |
|---|---|
| Home | Continue, Play, Multiplayer, Saves, Screenshots, Settings, Profiles, About, Quit; the profile's game, its build, a mod's profile's mod, the engine, its saves, its latest save and its snapshot, its last run; when the game, a mod's profile's mod or the engine is not there to play, The game's folder..., The mod's folder... or The engine... first, and why under it |
| Welcome, The game, Your profile | [the first run](#the-first-run) |
| Settings | [the settings](#settings), a tab a page |
| Profiles | [the profiles](#profiles): use one, a new one, the mods, a copy, a name, delete one |
| Mods | [the mods](#mods): one's profile used or made, another's folder shown, the mods folder opened |
| Saves | [the saves](#saves-and-screenshots): one loaded, one deleted |
| Screenshots | [the shots](#saves-and-screenshots), a gallery: one shown whole, their folder opened, one deleted |
| Multiplayer | [the servers](#multiplayer): the local network's, the master's and the favourites, sorted and filtered; one joined, with its password; a favourite or not; an address joined |
| Recovery | how the last run ended and when, the engine's error, its line where the software renderer drew in the chosen one's place, the engine where it does not start, what to do about it, the end of its log, the next run's words; Play, the fix, the log, the defaults, Home, Quit ([Recovery](#recovery)) |
| The log | the last run's output, the run's before it, or the engine's own log, scrolled by the keys, the wheel or a pad; the file opened |
| About | the launcher's version, the engine's and its features, the four folders, the libraries and fonts; the app menu's entry, the settings folder opened |

Graphics (`-changevideo`, and an engine's `RELAUNCH` with it) opens
Settings on its Graphics tab, whose Done is Play: off, the reason beside
it, with an engine whose `--version` refuses it. Left for Home, the next
Settings is Home's, its Done back to Home.

It is our own drawing on SDL3's renderer (`src/ui/`), wearing the game's:
steel panels with cut corners and lit edges, title bars in the theme's
colour, and round what has the focus the four corner brackets the game puts
round what can be used. Its colours are the player's menu theme's, as the
game takes it -- `User.ini`'s `[DeusEx.DeusExPlayer] MenuThemeName`, else
Grey -- the install's colours of it, from `DeusEx.u`'s `ColorThemeMenu_*`
(`src/core/theme_colors.c`), and the default theme's, the kit's own, until
there is an install (`src/ui/theme.c`). Home wears the game's art, read
from the install at run time and never kept: its logo's "Deus Ex"
(`Help/Logo.bmp`, without the makers' logos or, on Steam's, the Game of
the Year banner under the name) and its main menu's buttons
(`DeusExUI.u`'s `MenuMainButton*` and `MenuMainLight_*`), tinted by the
theme and added to what is under them, as the game draws them
(`src/ui/art.c`); ours stand in for what the install lacks. The game's
packages are read by our own code from their format (`src/core/upkg.c`).
Its type is in `data/fonts` (`THIRD-PARTY.md` says whose): Barlow Semi
Condensed and Share Tech Mono, which hold Latin alone, and for what they
lack Noto Sans, at each one's size (`src/ui/text.c`), which holds Cyrillic
and Greek. CJK, Arabic, emoji and the other scripts are in none of them, and
draw as a box: a font for each would add tens of megabytes. Where Noto Sans
is missing from the app the window opens all the same, Cyrillic and Greek
boxes too, as `launcher.log` says. It is laid out
in dp, which the display's scale makes pixels, so it is as sharp at any
size: for 1280 x 720 dp, and no smaller than 960 x 600; the window opens at
1280 x 720, or as it last closed, within the display's work area and the
window's frame. Where 960 x 600 dp and the frame do not fit the work area
(a short screen, a large display scale or launcher size), the dp is made
smaller until they do. On a display of another scale or work area its
smallest is worked out again, and the window keeps its size in dp within
the work area.

**The big screen**, for a television or a handheld
(`src/core/bigscreen.h`): the window full screen, its layout 1280 x 720 dp
an eighth larger -- the screen 640 dp tall, and no narrower than 960 dp --
and the hints a pad's when one is there as it opens. Settings' Launcher
page has it Always, Never, or Automatic, the default: the big screen under
Steam's Big Picture (`SteamTenfoot` or `SteamGamepadUI` set to 1), on a
Steam Deck (`SteamDeck=1`) or in gamescope (`GAMESCOPE_WAYLAND_DISPLAY`).
`--big-screen`, as the big screen's shortcut, asks for it whatever the
setting.
F11 switches it while the window is up, and a second start's
`--big-screen` -- the big screen's shortcut with the launcher up -- puts
it on; the desktop taking the window out of full screen ends it. In a
window, Home and Welcome offer it once, as a pad is first pressed there,
the press the question's; switched to, it is Always. Its size is the
screen's, not kept as the window's.

**Controls.** The keyboard: the arrows or WASD move, Enter or Space chooses,
Esc or Backspace goes back, Tab and Shift-Tab step through, Page Up and Page
Down move a page along the list the focus is in,
Ctrl-Tab and Ctrl-Shift-Tab change tabs, F5 plays, F11
switches the big screen. The mouse: the pointer focuses what it moves onto
(not what the window, coming up or changing size, puts under it), a click
chooses, the wheel scrolls a list and a list's scroll bar drags by its thumb
or pages by its track, the back button goes back. A pad: the d-pad or the
left stick moves (held, again 350 ms after the frame that took it and then
every 90; while one pad holds, another's presses move once and its stick
and its letting go end nothing), its confirm button chooses and its back button goes back -- south
and east, or on a Nintendo pad, whose A is east, east and south -- its
shoulders change tabs, and Start plays, on `-changevideo`'s Graphics too; a
view that scrolls (the log) takes up and down until its end, as a list does,
the move off it going on. The foot of each page shows what
to press on the device last used, keycaps or the pad's own buttons as SDL
names them, drawn as shapes of our own, no maker's logo; a hint clicked does
what its key does. The pointer hides while a pad is used.

**Text** (a text row, a profile's name) is edited in place as a desktop's
fields are (`src/ui/controls.c`): a click puts the caret where it is, a
drag or a Shift-click selects, a double click takes a word and a triple
all; Shift with the arrows, Home and End selects, Ctrl moves and erases by
words, Ctrl+A, C, X and V work the clipboard. A field with the focus takes
typing at once, what is typed in its place -- W, A, S and D too -- and
Backspace begins its edit; Enter begins it with the caret at the end. Enter
keeps the edit, Esc puts it back, Tab, Up and Down keep it and move on, a
click elsewhere keeps it. While it is edited the pointer takes no focus and
nothing scrolls. An input method's composition, where SDL leaves it to the
window (Wayland's text-input-v3), is drawn at the caret, underlined, till it
is committed as typed text or cancelled; a composition begun on a field with
the focus begins its edit as typing does. Elsewhere the input method draws
its own; its window and its candidates sit by the caret
(`SDL_SetTextInputArea`). A pad's confirm opens the on-screen keyboard
(`src/ui/osk.c`).

**Sound.** The game's title music, `Music/Title_Music.umx`'s module,
played from its first order and looped by libxmp, fading as the game
starts, and the game's six menu sounds (`DeusExSounds.u`'s `Menu_*`) for
the focus moving, a choice, play, back, a value stepped and a dialog
(`src/ui/audio.c`), at the launcher's own volumes: Settings' Audio page's
The launcher's music and The launcher's sounds (`launcher.ini`'s
`MusicVolume`, 0.5, and `SoundVolume`, 0.7). With no sound output, none.

**Text that types itself in**, as the game's menus' does: a page's title,
the help lines, a dialog's words, Recovery's advice, at 220 characters a
second. Enter, Space, Esc, the play key, Start or a click shows it whole,
as each does what it does; reduced motion turns it off.

Idle, it costs next to nothing: it waits on its events and draws only
while something moves or a picture is being read, VSync-paced; the title
music, while it plays, is mixed on SDL's audio thread. A second start while
it is up hands it its command line and raises it; a pad connected or lost is
a note in its corner.

## Settings

Settings' tabs are its pages: Display, Graphics, Audio, Keyboard & mouse,
Controller ([the controller](#the-controller)), Gameplay & HUD,
Multiplayer, Launcher; a page's advanced rows come after its others. Each
row is the settings table's (`src/core/settings_table.c`): what
it is, its help, and the places it is kept, each with the codec its reader
takes (`src/core/settings.c`):

| Kept in | What |
|---|---|
| `DeusEx.ini` | the engine's sections, `[Engine.DXEngineClient]`, `DXEngineAudioDevice`, `DXEngineRenderDevice`: full screen and its size (the desktop's, `0x0`, or the display's nearest mode to one), the window's size, brightness, decals, moving lights, flashes, detail textures, fog, the volumes and the mixer; `[DeusEx.MenuScreenJoinGame] MasterServerAddress` and `MasterServerTCPPort`, the Master server row's address and its port after a colon |
| `User.ini` | `[Engine.PlayerPawn]`: the field of view, the mouse; `[DeusEx.DeusExPlayer]`: the gameplay and HUD rows and the colour themes; `[DefaultPlayer] Name`; `[Engine.Input]`: the keys, the controller's buttons |
| the engine folder's `Settings.json` | the renderer, anti-aliasing, lighting, the brightness curve, contrast, colour and gamma, vertical sync, the render scale, bloom, HDR, the textures' LOD bias, screenshots with the brightness; the controller's dead zone, speeds, inverted looking and whether the game reads it |
| `launcher.ini`, `profile.ini` | the launcher's own: the engine, its size, the big screen, reduced motion, Home after playing, its renderer, its volumes; the profile's game, the engine's extra words |

**As the engine reads them.** The engine reads its own sections once
`[Engine.DXEngineAudioDevice]` has a key, else the retail ones
(`[WinDrv.WindowsClient]`, `[Galaxy.GalaxyAudioSubsystem]`, the render
device's), taking its built-in default for a key missing there; a row reads
the same way, and is written to both, so the two agree. The engine takes its
built-in default for a value its converters cannot read -- for a bool any
text but `True` or `1` and `False` or `0`, `Yes` and `No` among it, as the
classes' import in `User.ini` reads them; for a rate any but Galaxy's seven
names, `8000Hz` to `48000Hz` -- stopping nothing: to a row such text is no
value either, so it shows that default. A float is read from any text, 0
where it holds no number, as the engine and the classes' import read it.
The launcher's own files take a `Yes` or a `No` too, and a float only from a
number. A value is written as the engine writes it
(`True`, `0.600000`, `153`, `44100Hz`), and only as the player changes it:
one outside a slider's range, as the game's console or a hand sets it, shows
at the slider's end and stays as it is until the slider is moved. Before the
page opens and before each run, each key of the engine's sections that is
missing is written, from the retail value where there is one, read as the
engine reads it, else the engine's default (`src/core/engine_sections.c`),
the original's config the engine keeps and has no use for (the client's
`MipFactor`, D3DDrv's options) among them, so the engine reads what the page
shows. A row's default is what is taken with no value kept: the
engine's own, the class's for `User.ini`'s keys, the defaults file's for
`Settings.json` but its renderer (below).

**Back to the defaults** gives a page what a new profile has: the install's
`Default.ini` as the import makes it, its `DefUser.ini`, `Settings.json`'s
defaults file, Software for the renderer where the probe finds no GPU
driver, Graphics' and all the pages' waiting for its answer; a mod's profile
the mod's own ini and controls where it has them, as its import takes them;
on Keyboard & mouse the keys too, on Controller its buttons. Recovery's
Defaults... does it for a page or for all.

**Graphics** has the presets: As in 2000 (the game as its Direct3D renderer
drew it: detail textures, and no multisampling or bloom), Enhanced (4x
multisampling, bloom, detail textures) and Performance (less to draw, three
quarters of the window's size); Custom whenever the rows match none of them,
a first run's engine defaults among them. Detail textures, a preset's or
the row's, are drawn only while the game's own World Texture Detail is
High, as the original's Render.dll hands them over, which the row's help
says. Its
Renderer offers the engine's renderers that run here, Vulkan, OpenGL 4.2,
and Software, which draws on the CPU and needs nothing of the GPU
(`data/renderers.ini`); `dxl-cli --probe --ini` finds the GPU's in a child
process as the page needs them, and a profile made where it finds none
begins on Software. A profile's renderer that does not run here shows as
it is, "(not on this machine)" after it. The row is `Settings.json`'s
`Type`, written only
as a renderer is chosen; where none is, it shows the one the engine takes
by `DeusEx.ini`'s `GameRenderDevice`, the software renderer for
`SoftDrv.SoftwareRenderDevice`, else Vulkan.
With Software chosen, the help of Anti-aliasing, Bloom, Bloom strength and
the preset says that the software renderer draws neither multisampling nor
bloom, which it leaves out
([the software device](https://github.com/JuggyMcNutty/DXEngine/blob/main/docs/NATIVES.md#the-software-device)).
Its last row, GPU, is the GPU the Vulkan renderer draws on: Automatic, the
engine's own choice, a discrete GPU before an integrated one, then each GPU
the probe names by its Vulkan device, written as `Settings.json`'s `Device`
(none for Automatic), a part of whose name the engine matches
([which device draws](https://github.com/JuggyMcNutty/DXEngine/blob/main/docs/ENGINE.md#rendering)).
It offers Automatic alone where the engine's `--version` lacks
`vulkan-device`, the help line saying so, and a play with a GPU named to
such an engine is logged, the engine taking its own; a profile's GPU that is
none of those listed shows as it is, "(not on this machine)" after it once
the probe has looked, unless it is a part of a listed GPU's name, which the
engine takes; with another renderer chosen, its help says it is the Vulkan
renderer's alone.

**On a GPU that multisamples badly**, a PowerVR, whose resolve turns
partly covered pixels into speckle (`dxl_gpu_msaa_broken`),
anti-aliasing is Off: its row has Off alone, and its help line says why;
Off written for it by a preset or the defaults, and a preset matched
without it. Before a game
that would multisample, by the profile's `Settings.json` or, with none,
by the engine's own 4x (a first run's engine defaults), the launcher asks
`dxl-cli --probe`, once a run, and on such a GPU writes Off there, the
file made from the defaults file when there is none (`src/app/run.c`).

**Keyboard & mouse** has the game's key menu's actions, and the commands the
game's defaults bind besides (the pause menu, the belt's slots, the
augmentations' F-keys), two keys each from `User.ini`'s `[Engine.Input]`. A
slot takes the next key, mouse button or wheel notch; Esc puts it back, as
its Cancel hint clicked does, Delete takes the key away. A key bound to
another action asks: that action instead, or both (`a|b`), the key then each
one's. Keys are named as the engine's window names them, as the original
does (`src/core/keys.c`, DXWidgets' SDL3 window's KeyEventToInputKey): a
typing key by the layout, AZERTY's, QWERTZ's, Dvorak's, Swedish's, ABNT's
and JIS's own as Wine names them and any other's by its US place, on
Windows the code Windows' layout gives it; the keypad's digits and point by
Num Lock, with it off the keys they move by (`Up`, `Insert`, 5 `Unknown0C`);
the ISO key `JoyZ`, as the original names it, the left trigger's axis's
name too, so a Controller Layout chosen blanks a binding of it and its row
reads Custom, and the defaults put back pass it over; a shift, control or alt
as `Shift`, `Ctrl` or `Alt`, the name of both sides, which the engine
follows with its side's own (`LShift`); a binding on a name that window
never gives is marked. The game's own key menu refuses Escape, F1 to F18,
the digits, Tilde, PrintScrn and Pause, whose bindings it does not show;
this page shows them, and takes all but Escape.

**Launcher** begins with the engine and the game's folder. The engine:
its version, or what is wrong with it, and as its choices the launcher's
own or another, in a folder shown by the launcher's browser or the
system's dialog, DXEngine in it, checked before it is
taken (one that finds no `DXEngine.pk3` where the engine looks is said
to). The game's folder: the profile's install, another chosen on The game.

**A text row** is edited as [the window's text](#the-window) is. Your name
keeps what the game takes in a name, letters, digits and `[ ] ( )`, and is
`Player` when nothing of it is left.

**The next run's words**, `-nosound`, `-nohard -noddraw` (the software
renderer, in a window), `-defaultres` (640 x 480) and `-nojoy`, are
Launcher's advanced rows and Recovery's: added to the original's command
line of the run Play starts next, and of no other.

The changes are in the open files at once, and written as Settings is
left, by Done or otherwise. The launcher's size, volumes, the big screen and
reduced motion apply at once, its renderer from the window's next opening.

`Settings.json` is read as the engine reads it: a form feed among the
blanks, a control byte in a string, a number as loose as `-.5` or `1e` and
values nested 512 deep are read by both; a comma before a close, or anything
after the document, makes it no JSON to either, the engine playing on its
defaults. One neither can read is written anew the next time the launcher
writes it, the old one kept beside it as `Settings.json.unreadable` and the
launcher's log saying why; one the launcher cannot open or read whole (its
rights, a disk's error) is never written over, a save of it failing with
why. Its numbers, and the inis', are read and written with a `.` for their
point whatever locale a library in the process sets.

## The controller

The engine takes the first controller SDL has a mapping for, in the order
the system lists them as the game starts, on SDL3 and SDL2 alike, and reads
its buttons by where they are, whoever made it: `User.ini`'s `Joy1` is the
bottom face button, `Joy2` the right, `Joy3` the left, `Joy4` the top,
`Joy5` and `Joy6` the shoulders, `Joy7` and `Joy8` the middle two, `Joy9`
and `Joy10` the stick clicks, `Joy11` and `Joy12` the triggers,
`JoyPovUp` to `JoyPovRight` the d-pad; in the game's menus they have uses of
their own
([the gamepad](https://github.com/JuggyMcNutty/DXEngine/blob/main/docs/ENGINE.md#running-on-our-devices)).

Settings' Controller page (`src/screens/controller.c`) has on its left the
controller shown: a model of its family, of our own shapes, no maker's --
an Xbox pad's, a PlayStation pad's, a Nintendo pad's, any other's
(`src/ui/padmesh.c`) -- drawn in 3D in the theme's colour and live, a
button held sinking and lit, a stick tilting, a trigger pulled
(`src/ui/pad3d.c`); dragged, or turned by the right stick, it turns. A line
from each control names what it does, the chosen row's lit; where a side's
do not fit, the chosen one's alone. Under it, each stick and trigger as the
engine takes it, through the dead zone, the curve and the look speeds
(`src/core/padcurve.c`), so a change of those is seen before it is played.
With several controllers, the one shown is chosen above the model, and the
line under it says how it is joined, its battery, whose mapping SDL has for
it -- the launcher's, Steam's, SDL's own -- and whether the game takes it:
the first in the order the launcher met them, as the game's is, but for one
plugged in again while the launcher is open, last here, which the system
may give back its old place, so first for the game.

On its right, the rows: DXController ([below](#dxcontroller)); Layout, a
preset -- Modern, Modern with the sticks
swapped, Original Deus Ex, the game's own -- or Custom once a button is
changed by itself (`src/core/bindings.c`); Test the controller...; Find a
button, the next button pressed or trigger pulled then its row, as a click
on the model's is; a
row for each of the sixteen buttons, named as the controller's maker names
it (the bottom face button A on an Xbox pad, Cross on a PlayStation pad, B
on a Nintendo pad), whose choice is Keyboard & mouse's actions; the dead
zone, the look speeds, inverted looking, the pointer's speed in the game's
menus and, advanced, whether the game reads the controller at all,
`Settings.json`'s `Gamepad`; Map this controller....

**Test the controller...** shows the controller's model larger, and while
it is up every pad's input drives the model alone, none of the window: each
control pressed lit and its line's label with it, the sticks not turning
the view, the triggers rumbling the controller as far as they are
pulled, each its own motor. Its back button held a second ends it, as do
Esc, Stop testing and the controller going.

**Map this controller...** learns a controller SDL has no mapping for, or
one it maps wrongly: each of SDL's controls asked for in turn -- the face
buttons, the shoulders, the triggers, the middle buttons and the maker's,
the stick clicks, the d-pad, each stick's two ways -- and pressed or moved,
the model showing which; Skip for one the controller lacks, Back for a step
again, and Cancel, by the keyboard or the mouse, or from the controller
itself: a face button it has given, held a second, a bar filling as it is
held -- the bottom one Skip, the left one Back, the right one Cancel -- no
step taking a control given (`src/screens/padwizard.c`). It begins once the
controller is let go of, at rest as SDL first read it, or as it has then
been still a second; while it is up, the controller moves nothing of the
window. Its mapping, SDL's text for it (`src/core/padmap.c`), is given to
SDL at once and kept in `gamecontrollerdb.txt`, a line a controller, by its
GUID, which the window loads as it opens its pads, each line naming the
system it was made on, SDL's name for it, as SDL reads a file's lines of its
own system alone; with nothing mapped, nothing is kept. The value of
`SDL_GAMECONTROLLERCONFIG` the launcher was started with, as Steam sets it,
is SDL's but for its lines of a controller the launcher maps, which SDL
would take over the launcher's. The engine is given that, then the file
(`src/app/run.c`): each mapping, and a copy of it for an SDL2 before 2.26,
whose GUIDs have no CRC of the pad's name: its GUID without the CRC, a
`crc:` field naming it, which a newer SDL reads, so that the copy maps the
pad of that name alone.

## DXController

[DXController](https://github.com/dsgls/DXController) is a mod by dsgls
(the GNU GPL, version 3 or later) that gives the game full controller
support: a weapon and augmentation wheel, the pad in every menu,
conversation and in-world device, an on-screen keyboard
([`THIRD-PARTY.md`](../THIRD-PARTY.md#dxcontroller)). It is the mod's
scripts, `DXController.u`, and the game's `DeusEx.u` with the mod's hooks
in it, which DXEngine plays with its pad in a mode of the mod's own.

**What ships**, in the app's `data/dxcontroller/`: `DXController.u`, the
author's build of release v1.6.1, taken from its release zip as the app is
built (`cmake/dxcontroller.cmake`, the zip pinned by `cmake/deps.lock`);
`COPYING`, the GPL's text; `README`, what the folder is and where its source
is; and `DeusEx-v1.6.1.dxlpatch`, the launcher's patch from the stock
`DeusEx.u` of the GOG and Steam editions (5,386,972 bytes, SHA-1
`f32766c053ba1cc6ed408bcebe065470e4487574`) to release v1.6.1's (5,420,652
bytes, SHA-1 `7158c266040dc2e98f3f460eba7d3508d7279d77`). No `DeusEx.u` ships.

**What is made on the player's machine**: the changed `DeusEx.u`, from the
player's own stock one by the patch, in
`Saved Games\DXLauncher\dxcontroller\<source>-<result>\`, each the first
12 digits of its SHA-1, so that another stock file or patch has a folder of
its own. A start makes it where it is missing or not the patch's result, its
SHA-1 read each start: an app moved or updated, a game folder changed or the
file deleted mend themselves.

**The patch** (`src/core/patch.c`; made by `tools/dxpatch.py`, Python's
standard library alone) is a header -- `DXLPATCH`, its version 1, the
source's size and SHA-1, the result's size and SHA-1, the numbers
little-endian -- then operations to the file's end, each a LEB128 number
whose low two bits are its kind and the rest its length: 0 adds that many
bytes, which follow; 1 copies that many from the source where the last copy
ended plus the bytes added since; 2 the same from a distance off that place,
a second LEB128 number, zigzag-signed. It applies only to a source of exactly
that size and SHA-1, each operation checked against both files before a
byte is copied, the result built in memory and written only if its SHA-1 is
the header's, whole or not at all (`dxl_path_write_atomic`): a kill or a
full disk leaves the old file or none.

**The option**, `DXController` in `profile.ini`'s `[Profile]`, is the
Controller page's first row, on for a new profile. It can be on only for a
profile of the game itself, not a mod's (the mod is made for the game
alone); with an engine whose `--version` names `dxcontroller-pad`; with the
app's two files there; and with the install's `DeusEx.u` the stock one the
patch is for (a translation's or another mod's is not). Where it cannot be,
the row shows it off, held so, and its help line says why. While it is on,
the page says that the game's own Settings, Controller holds the pad's
settings, and shows its row, the test and the mapping wizard alone, the
model naming each control's role under the mod: the layout, the buttons and
the tuning wait, and a controller's mapping is still the launcher's
(`SDL_GAMECONTROLLERCONFIG`, above).

**A start** with it on and able (`src/core/dxcontroller.c`): the changed
`DeusEx.u` is made where it must be; `profile.ini` keeps, in
`[DXController.Undo]` and `[DXController.Input]`, the player's
`[Engine.Engine]` `Console` and `Root` and the player's own bindings of the
pad's keys, written before anything else; then the profile's `DeusEx.ini`
gets the changed `DeusEx.u`'s folder and the app's `data/dxcontroller`
first in `[Core.System]` `Paths` (the first package of a name found is the
one loaded), `Console=DXController.ControllerConsole` and
`Root=DXController.ControllerRootWindow` -- the paths and the console in
that one file, written together -- `User.ini`'s `[Engine.Input]` the mod's
own bindings (`Joy1` Jump, `Joy2` ReloadWeapon, `Joy3` ParseRightClick,
`Joy4` SwitchAmmo, `Joy7` TogglePlayerMenuWindow, `Joy8` ShowMainMenu, the
d-pad `ActivateBelt` 1 to 4, `JoyX` and `JoyY` moving and `JoyU` and `JoyV`
looking, with no `Speed`, the other pad keys none: the mod's console takes
them itself), and, once the inis are saved, `Settings.json`
`Gamepad.DXController` true, the engine's pad in the mod's mode (inis that
cannot be saved leave it in its own). After the game, as the launcher starts,
and at a start with it off or unable, all of it is put back from what
`profile.ini` kept, then `Settings.json`, then `profile.ini` forgets it: a
kill at any step leaves a profile that starts, the next start mending it. A
binding of one of the pad's keys that the game wrote while it was on is put
back too, `launcher.log` naming the key, the binding dropped and the one
put back. A
`Console` or `Root` of the mod's with nothing kept is given the game's own
back. A changed `DeusEx.u` that cannot be made (the stock file changed
under it, no room) turns it off for that start, said in `launcher.log` and
on the Controller page, as `[Profile]` `DXControllerProblem` keeps it until
a start that makes it.

**Multiplayer**: a start that joins a server (the server browser, a link) or
hosts one (`-server`, a `?listen` URL) runs without it, whatever the option
says, and `launcher.log` says so: the changed `DeusEx.u` is not the stock
one to a server, which refuses a client whose packages differ. A game joined
from the game's own Multiplayer menu with it on meets that refusal; joined
from the launcher, it plays.

**Saves** made with it on load with it off, the player's variables the mod
adds dropped as the engine meets them; saves made with it off load with it
on, those variables at their defaults. A save names nothing of `DXController.u`.

## The app menu

`deusex-launcher --install-desktop`, or About's button, puts the launcher
in Windows' Start menu (`src/platform/win32/desktop.c`): `DXLauncher.lnk`
and `DXLauncher (big screen).lnk`, the second starting it with
`--big-screen`, in the user's Programs folder; their icon,
`DXLauncher.ico` in `%LOCALAPPDATA%\DXLauncher`, our own drawing at 16 to
256 px (`src/ui/icon.c`); and the launcher as the handler of `deusex://`
links, under `HKEY_CURRENT_USER\Software\Classes\deusex`.
`deusex-launcher.exe` carries the same drawing as its own icon, for
Explorer, a taskbar pin and Task Manager:
`ports/windows-x86_64/win32/DXLauncher.ico`, packed as the Start menu's is
(`src/core/ico.c`), committed, and made again by `dxl-icon` (`tools/icon.c`,
the host build's) when the drawing changes, `test_icon` failing until it is;
DXEngine carries a copy of it. `dxl-cli.exe`, a console tool, has none.
`--remove-desktop`, or the button again, takes them away; nothing else
writes them. A shortcut whose target is another program (a copy of the app
moved, deleted or unpacked again elsewhere) is not this copy's: About's
button then updates it to this one.

## The game and the launcher

The engine is the launcher's child, started by its words, with no shell
between them (`src/core/engine_args.c`, `src/platform/win32/process.c`):

```
<app>/DXEngine.exe --no-launcher <game> --ini=<profile>/DeusEx.ini
    --userini=<profile>/User.ini --userdir=<profile>/engine
    [--url=<url>] [profile.ini's EngineArgs] [DXL_ENGINE_ARGS's words]
    --cmdline=<the original's command line>
```

in the game's `System` folder, its output into the profile's
`last-run.log`, with `DXE_DISPLAY_BACKEND` naming the SDL
window the port's engine is built with, the one with the pad, unless the
environment names a backend,
`SDL_GAMECONTROLLERCONFIG` with the controllers the launcher has mapped
([the controller](#the-controller)), and `DXL_LAUNCHER_FD`, the value of
the handle of its end of a named pipe, `\\.\pipe\dxl-line-<pid>-<n>`,
whose other end the launcher keeps. Of the launcher's handles the engine
is given that one, its output's and, where its `--version` has
`launcher-mark`, the launcher's marks ([one start](#one-start)), their
values in `DXL_LAUNCHER_MARK_FD` (`<mark>` or `<mark>,<playing>`), which
DXEngine keeps from what it starts in turn, alone, by the list
`CreateProcessW` is given, as every program the launcher runs is; its
words are quoted as `CommandLineToArgvW`, the engine's, splits them. On that line the
engine says `hello` as it starts, `ready` once its first map is in, and
`relaunch <line>` for the original's `RELAUNCH`; the launcher hands it
`TakeFocus` and `Open <url>` for a line a second start forwards, once the
engine is ready (`src/app/play.c`), and `OpenLink <host:port>` for a
`deusex://` link in it, which the engine opens only from a game on a
server ([links](#multiplayer)). A start URL goes in `--url`, a save's
`?loadgame=N` for Continue and Load ([saves](#saves-and-screenshots)): in
`--cmdline` the engine takes one only with `-hax0r` or `-server`.
`dxl-cli --print-command` shows the command for a profile.

The launcher waits on the line, a second start's pipe and the engine's
process, waking once a second besides. Stopped (dxl-cli's console's Ctrl+C,
Ctrl+Break or its closing, for which the console's handler waits for the
stop, as Windows ends the process when it returns,
`src/platform/win32/startup.c`; the GUI launcher says what its start says
on the console it was started from, then lets go of it, its own as a GUI
program started from cmd is), it asks the engine to quit --
`Quit` on the line, and `WM_CLOSE` to its windows -- and ends one still
running 5 s later (`TerminateProcess`, its code 0x40010004, which Recovery
calls the launcher's): DXEngine quits at its next frame, so only a stuck one
is ended. A sign-out, a shutdown or an update's restart is a stop too:
Windows gives their console events to no program that loads user32, as both
of the launcher's do, but tells every top-level window, and each program
keeps a hidden one, on a thread of its own, for the program's life
(`src/platform/win32/startup.c`). It never holds the session up
(`WM_QUERYENDSESSION` answered yes); at `WM_ENDSESSION` it stops the game
and waits for the run's end, inside the 5 s Windows gives a program with no
visible window before it ends it, a game that takes no notice ended 2 s
after the stop. Windows may end the game first, whose window takes no
notice of the session's end: the run is recorded as the launcher's stop
all the same, and `Running.ini` taken away, so the next start opens Home,
not Recovery ([Recovery](#recovery)).

## Recovery

`Running.ini`, the original's crash sentinel, in the profile's state
folder: made before the game, the folder with it where it is gone, taken
away at a clean end and at one with no game -- a quit on a screen,
`-consolecommand=`, `-testrendev=`, a stop before the game, which starts
none -- as the original's at every end but a crash and its CD prompt, and
at a session's end on Windows, however the game ended (the owner's
choice); at one with no game, not while another launcher runs,
whose it may be. A
screen no one answered is no quit: one whose
window does not open leaves it, and a stop
after a run that was not clean opens no Recovery, the next start's to
open. Beside it,
`LastRun.ini` (`src/core/lastrun.c`) says how the last run ended: its exit
code, or what ended it, an exception's code by its name (0xC0000005, an
access violation), the engine's error line (`DXEngine error: ...`), its line
where the renderer chosen did not start and the software one drew in its
place, its line where its audio device did not start and the game played
silent, whether it was ever ready, whether the launcher stopped it
(`Stopped`, and `Killed` where it took no notice and was killed), and the
save it started on. It is
written as the run ends, the run before's taken away as `Running.ini` is
made: a launcher killed while the game plays, or a power cut, leaves
none, and Recovery, Home and `dxl-cli` say how that
run ended is not known, never the run before's end. The window
opens on Recovery after a run that was not clean, and at the next start that
finds `Running.ini`; with no window (`dxl-cli`), that start says so with the
end of the run's log, and exits 3.

The page says what to do about the run's end (`src/core/advice.c`). For a
crash, and for the errors it knows -- a package or the
engine's `.pk3` not found, a file or folder it could not open or make, a
folder the engine finds no game in, a native
the engine does not have (a script error's reason read with its line: a mod
with native code of its own, which does not play), a save
it started on that did not load -- it says the likely cause, and has its fix
as a button: another renderer, of those that run here;
the game's folder; Saves (the engine's `.pk3` missing has none: it asks for
a stage or install of DXLauncher again). A run the launcher itself
stopped -- its window closed, the console's Ctrl+C or closing --
is said to be no fault
of the game's, though its settings and last save may not have been
written. A run the engine drew with its
software renderer, the one chosen not having started, ends cleanly: Home
says so of the last run, and the page, opened by `-safe`, has the engine's
line and that fix. So does a run the game played silent, its audio device
not started (`Audio device not started: ...`, OpenAL's error, which the engine
logs and plays on), with a run without sound.
Below are the end of the log where it fits, the
[next run's words](#settings), and Play, the fix, the log, the defaults of a
page or of all, Home, Quit. Home, or the back button, goes to Home with the
run as it was: its Play plays, as Recovery's does. With an engine whose
`--version` refuses it, the page says why, as Home does, and Play is off:
Home's The engine... chooses another.

## dxl-cli

| Mode | What it does |
|---|---|
| `--dry-run` | what the start would decide, make and run; nothing is written |
| `--print-command` | the engine's command line for the profile, as cmd.exe's lines: the folder, each variable set, the command as `CreateProcessW` is given it; nothing is run |
| `--import --game=<dir>` | a profile made from the install, nothing run; with `--mod=<dir>`, a mod's ([Mods](#mods)), named by `--profile=<id>` |
| `--play` | the start, with no Home |
| `--probe` | the Vulkan and OpenGL this machine offers, every GPU's Vulkan device by name, Windows having no OpenGL ES (`src/platform/win32/gpu_probe.c`: `vulkan-1.dll`, and WGL on a hidden window, on a thread a driver that hangs is left behind on); with `--ini`, as an ini, as the window reads it |
| `--find` | the installs the first run's finder finds here, but `launcher.ini`'s: each folder, where it was found, its build or what is wrong with it |
| `--mods` | the mods Mods lists, of the install `--game=<dir>` names, else the profile's: each with where it is, its settings and controls, and the profiles that play it; with an engine that has `audit-natives`, its natives as the engine's audit finds them, a mod with native code of its own "does not play" ([Mods](#mods)) |
| `--servers[=<master>]` | the servers the master lists (333networks' when none is named), each asked as Multiplayer asks it and printed as it answers: its name (its address where it gives none), map, game, players, ping and address; then those that gave none. Their text and a master's refusal, here and in `launcher.log`, have each control character a terminal acts on (C0's, DEL, C1's CSI and OSC) as `?` |
| `--lan` | the servers on the local network, found and asked as Multiplayer finds and asks them, each LAN, printed as `--servers` prints them; `DXL_LAN=<host>[:<port>]` asks that one place's beacons, from that port, in place of the network's, and `DXL_LAN=none` no beacon (Multiplayer's too) |

## How it is tested

`scripts/dx.sh test windows-x86_64` runs the host build's tests, as
linux-x86_64 has them but for what is desktop Linux's alone (Lutris'
database in the finder, the GPU probe of Mesa's CPU drivers and its
`test_gpu_probe`, which no Windows build has), then the same cross-built for
Windows, under Proton's wine (Port Ex Machina's `scripts/wine.sh`, CMake's
emulator), each side by side, all but the host's `test_ui_scripts` with no
display, each of the host's with a runtime folder of its own
(`XDG_RUNTIME_DIR`, set in `tests/test.h`), removed as it ends: a test's
launchers leave no lock or channel in the user's. Under Wine run all of
them but the POSIX ones, `test_xdg`, `test_icon`,
`test_finder`, `test_desktop`, `test_desktop_mime_cache`, `test_trash` and
`test_ui_scripts`, `test_gamefiles` there without its four that fork a
launcher (one killed mid-game, one killed alone while its game plays, a
link while it plays, a dedicated server that takes no hand-over) and with
two of Windows' own (a sign-out while the game plays, told to the hidden
window: the run recorded as stopped, `Running.ini` taken away; `dxl-cli`
ended alone by `TerminateProcess` while its game plays: each start exits
5, no second game, and once the game ends Recovery), `test_play` with
the handles of the marks the game is given in place of its two of POSIX's
alone (the mark's descriptor, a helper that outlives the game), and
`test_cli` without its two of POSIX's alone (a master's refusal, a
server's lines caught as it answers), and Windows' own
besides: `test_folders_win32` the Known Folders, Saved Games made where it
is missing, and `DXL_HOME`'s;
`test_finder_win32` the finder's Windows places, with a home given and the
registry's, read from a key of the test's own in theirs (`DXL_FINDER_KEYS`);
`test_desktop_win32` the Start menu's shortcuts and their icon in a folder
of its own (`DXL_START_MENU`) and `deusex://`, each gone again;
`test_trash_win32` the Recycle Bin, several at once all or none, one that
stops part way said, its question's owner the window;
`test_instance_win32` the hand-over's pipe: a line while it waits and after
one, a start that says nothing, one come and gone before its first wait, a
mark and a pipe that refuse the start.
`test_ini`
loads and saves an ini in the game's format byte for byte (CR LF, blank
lines, repeated keys; 8-bit text Latin-1 and UTF-16 kept, as the engine
reads and writes them, and a path past Latin-1 written UTF-16; the text to
its first NUL; each line read as the original's reader takes it; a symbolic link written where it
leads, made there when it is not there yet, where Windows lets the test
make one, in its developer mode), and
`test_json` `Settings.json`, the members it does not know kept in their
order; `test_cmdline` the original's three parsers, which differ, and
`test_argv` and `test_engine_args` the game's words and the engine's, a
quoted word whole; `test_policy` the original's entry matrix, its first
match winning
([`wizard.md`](https://github.com/JuggyMcNutty/dx-reverse-info/blob/main/wizard.md));
`test_config` the system ini as the launcher keeps it, FirstRun only raised
but under `-firstrun`, which writes 1100 over a higher one, an empty
`User.ini` where there is no `DefUser.ini`, and `INI=`'s folders found in
any case;
`test_engine_settings` the engine's `Settings.json`, a file it cannot read
replaced, a `Device` written only as one is chosen; `test_gamedb` SHA1 by
FIPS 180's examples, the engine's builds and 1112fm's packages;
`test_install` what makes an install, in the odd cases a copy leaves, an
unknown exe beside 1112fm's packages, others' and none, and a
file of 2 GiB and more there, its size whole;
`test_lastrun` a run's end, written and read back; `test_runtime` the crash
sentinel, the state folder, every launcher's mark of running, and each
client's channel of its own, a line going to the newest;
`test_renderers` the renderers the probe and
the engine's build offer, the probe's answer through its ini and back, every
GPU's name in it, and the PowerVR's anti-aliasing lock;
`test_desktop` the app menu's entry, its `Exec` quoted as the spec has it,
and the `deusex://` links it takes, and `test_desktop_mime_cache` those in
the MimeType cache, skipped where the desktop has no
`update-desktop-database`; `test_xdg` the XDG folders, the spec's
defaults where none is set. `test_settings` takes the settings table's rows
through each codec, both generations of the system ini, the sizes, the next
run's words, `Settings.json` and the renderer where it names none, the GPU
row, the presets and a new profile's defaults; `test_keys` the key names, bindings
and their reset; `test_bindings` the controller's layouts, labels and
actions; `test_padcurve` its sticks and triggers as the engine takes them;
`test_padmap` SDL's mappings, `gamecontrollerdb.txt`, read back by SDL, and
what the engine is given, SDL held to its pad's make and model as
`test_ui_input` is to its virtual pads'; `test_shell_pick` a list's choice
found again in
it, two of its labels alike, and an answer whose control is gone dropped;
`test_shell_choose` a repoint whose save fails, the profile's install left as
it was, in memory too, a mod's profile pointed at its mod moved, a mod of
another name asked about first, or at its place in the game's folder chosen,
its own System's elsewhere given the new game's folder, and one not written
left as it was;
`test_shell_mods` Mods' audit of each mod's natives by the stand-in engine,
a mod lacking some made no profile, each asked once for an engine and a
game, an engine that fails, answers in part or lacks the feature marking
nothing, and the window's worker handed the engine's words;
`test_shell_make` the worker's import handed to Your
profile, made, cancelled and failed; `test_shell_browse` the master server Multiplayer
asks, at the profile's port; `test_shell_folders` the folder browser's list,
read at once or handed to the window's worker, an answer for a folder left
since dropped; `test_engine_sections` the keys written, each
as the engine reads its retail one;
`test_advice` the advice; `test_upkg` the game's packages, on packages it
writes itself and the same broken a thousand ways, read at a page's end so
that a read past them faults, and a header's GUID of both layouts;
`test_saves` a profile's saves and shots, the
saves' infos written as the game writes them (`tests/upkg_writer.h`), a
snapshot read only when asked for; `test_vdf` Steam's KeyValues files,
blocks nested past 32 refused,
and `test_finder` the host's places, desktop Linux's, in homes it makes up,
and a copy of an unknown exe listed by its packages;
`test_bigscreen` when the big screen is wanted, by the setting, the
environment and `--big-screen`; `test_mods` which folders are mods, their
settings and where they are found, and their profiles' paths, settings and
saves, and the paths of a mod or a game's folder moved, of mods it makes up,
and the engine's audit of a mod's natives read; `test_gamespy` the master's and the servers'
words, the challenge's answer against the original's own; `test_servers` a
server's answer, the sort, the filters (on this network among them), the
join URL and the favourites; `test_cli` `dxl-cli`'s look, each server
printed as it answers, and others' text, there and in the log, with no
control character a terminal acts on; `test_browser` a look at a master
and servers of its own on this machine, one of them silent, one losing a
packet of its first answer, and at beacons of its own (`DXL_LAN`): the
game's, its server asked and handed over as LAN, another game's passed
over, a second given them, their answers read past a master slower than
that, none asked with `none`; behind a master that greets and then sends
nothing, a LAN server and a favourite each shown as it answers; a master
that lists more than a look asks, the favourite asked, the rest passed over
and the look ended of itself. The stand-in engine `tests/stub_engine.c`
answers `--version` -- or
fails it as a loader that cannot start it does -- and `--audit-natives`, and talks on the line as
the engine does, or crashes, fails, relaunches, prints its words or never
ends (`test_process`, which has the engine's refusals and its choice too,
`test_play`).
`test_profile` imports from a fake install, read-only on POSIX, which it
leaves as it was, and makes, lists and copies profiles; an import that
fails on a save it cannot read (on POSIX), one cancelled, one after another
killed half-way and a profile whose `profile.ini` cannot be written;
`test_trash` puts folders in a scratch trash; `test_dxcontroller` DXController's patches on
made-up files (a wrong source refused, a result not the patch's never given, a patch cut
anywhere or reaching past either file refused, a write that fails leaving what was there or
nothing) and its start on a scratch profile (every key set, a second start changing nothing,
every key put back, a multiplayer start, a start cut short, an app moved, each reason it
cannot be on, a patched file that cannot be made, the pad's mode only after the inis' save,
a binding the game wrote said as it is dropped); `test_gamefiles`, on a real install in
`gamefiles/`, applies DXController's patch to its `DeusEx.u` where that is the stock one,
reads every asset the window takes from it -- the menu themes,
the art, the menu sounds, the title music (`test_gamefiles_saves` its saves'
infos and snapshots, skipped where it has none) -- plays the stub from a
scratch home through a first run,
a crash with the profile's state folder gone and the Recovery that follows,
a launcher killed while it plays, a dedicated server, started so or
relaunched to, that takes no second start's line, and ends with no game
after a crash, Recovery quit, `-consolecommand=` and `-testrendev=`, which
take `Running.ini` away, and with Recovery not answered, which leaves it,
or a stop before the game, which starts none; finds a launcher started
beside another live once that one has ended, its `Running.ini` no crash,
and hands it a later start's line; and checks that nothing in the game's
folder changed over them all, no file or folder made, written or taken
away, but the IDA databases beside the game's binaries.

The window's kit is tested on SDL's software renderer and a surface: focus
and navigation and what the d-pad's moves reach (`test_ui_focus`), text
(`test_ui_text`: Cyrillic and Greek in every role drawn by the fallback, not
as boxes; the window's fonts opened without it), and the keyboard,
the mouse and virtual pads with an Xbox's, a DualSense's and a Switch Pro's
ids (`test_ui_input`), the controls and the on-screen keyboard
(`test_ui_controls`, an input method's composition drawn at a field's caret
and a toggle held as it is among them), the sound on SDL's dummy output
(`test_ui_audio`) and
the thumbnails (`test_ui_thumbs`), and, on the host, the Windows programs'
icon file against the drawing, its pixels, not the bytes of SDL's PNG encoder
(`test_icon`). `dxl-shots` (`tools/shots.c`) draws every
page and dialog, each settings page too, from states it makes up in a
scratch home, at 1280x720, 1280x800, 1920x1080, 2560x1440 at 1.5, 3840x2160
at 2 and 960x600, and on the big screen at 1920x1080 and 1280x800, with the
keyboard, the mouse and four virtual pads, and fails on any diagnostic of
the kit's: a label cut short, focusables on one another or off the window
(`test_ui_shots_*`), and on an `--only=<text>` that no shot's name holds;
with `--out=<dir>` it writes them as PNGs for review.
On the desktop's display, `DXL_UI_SCRIPT=<file>` gives the window a script
of keys, text, controls found by their labels -- given the focus where the
arrows, a pad's d-pad, reach them, FAILED where they do not -- virtual
controllers, page
checks and shots, through its own event queue (`src/screens/uiscript.h`),
`ui script: done` once its last line has run, FAILED for a line that fails
or one never run: a first run from a fresh home to the game and its clean
end, a crash into Recovery, and a second start handed over are run that
way. `test_ui_scripts` runs `tests/ui/`'s, on a profile made from
`gamefiles/` in a scratch home, with the stub for the engine and no beacon
asked (`DXL_LAN=none`), each to its end and the launcher's exit, whose
status it checks, and reads what they changed:
`settings_roundtrip` changes a row of each kind on each page and finds each
in its file as its reader takes it, a value outside its slider's range as it
was, no renderer named where none was chosen, and the next run's words on
that run; `settings_kept` leaves Settings on a `Settings.json` edited by
hand that neither reads -- a comma before a close, a comma missing -- and
finds it kept beside the new one, and said; `recovery` goes from a crash to
Recovery's log, the next run in a window and another renderer, and finds
those on the next run alone; `remap_pad` binds three buttons of a virtual
Xbox pad, two found by pressing or pulling them, maps that pad with the
wizard its own confirm opened, and a controller SDL has no mapping for, its
trigger resting at the top and first read before it was, and finds the
bindings in `User.ini`, the mappings in `gamecontrollerdb.txt` and in the
engine's environment; `padwizard_pad_only` maps a controller SDL has no
mapping for from the controller alone, a step skipped and gone back to and
the sticks skipped by face buttons held, cancels another so, and finds the
mapping in `gamecontrollerdb.txt`; `pad_test` tries a virtual pad, whose
buttons move nothing of the window until its back is held; `engine_and_game`
starts with an engine this system cannot start, puts another in its place
from Home, and the game's folder from Settings; `recovery_engine` and
`graphics_engine` start with one at Recovery, after a run's `Running.ini`,
and at `-changevideo`'s Graphics, whose play key and Play start nothing;
`graphics_then_home` leaves that Graphics by Esc for Home and opens Settings
from there, its Done, not Play, which that Graphics alone has, and
`graphics_play` plays that Graphics by F5; `profiles`
makes a profile, duplicates one, renames and deletes the copy to the trash,
and uses the first again; `mods` makes a made-up mod's profile from Mods,
and finds its paths, its settings and its save in it; `continue` starts the
game on the latest save from Home, `saves_load` on a save from Saves,
`saves_delete` deletes one, of the saves the test writes alone, none of the
install's, and `shots` shows a shot whole and deletes it,
each finding the save's URL on the engine's command line or what was deleted
in the trash; `big_screen` is offered the big screen on a pad's first press,
an A that does not play, and stays as it is, switches it by F11, then has it
Always on Settings' Launcher page, and finds the two in `launcher.ini`;
`big_screen_switch` is offered it and switches to it, and
`big_screen_handover` is put on it by a second start, made once the script
has run its `big off`; `multiplayer` joins
the server a master on this machine lists, `multiplayer_pad` goes from Sort
to Refresh by a pad's d-pad and asks again, `multiplayer_address` an address
left half typed by a Tab, which joins nothing, then typed and joined,
`multiplayer_link` the server of a start's `deusex://` link once asked,
`multiplayer_handover_edit` one a second start hands over while a name is
edited, made once the name is typed, asked once the edit is kept, the name
kept, and
`multiplayer_password` a server that asks for a password, the engine's and
not the log's, each finding it in the engine's `--url`; `first_run` and
`first_run_defaults` make a profile from nothing, a controller connected,
with Your profile's choices made and as they come, and `make_waits` with
Make the profile pressed before the GPU's probe answered, then Back, which
leaves the press behind; `defaults_wait` takes Graphics back to the defaults
before then, a probe that finds no GPU driver, and finds the software
renderer in `Settings.json`. SDL takes in each only controllers of the virtual
ones' makes and models (`SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT`): a pad
of another plugged in moves nothing of a run, though a real one of those
models would. It is skipped with no display or no install.

## What it changes from the original

The original's behaviour is recorded in
[`launcher.md`](https://github.com/JuggyMcNutty/dx-reverse-info/blob/main/launcher.md).
Kept as the original does it: the decision's order (`-safe`, the `FirstRun`
gates, `-changevideo`, `Running.ini`), `Running.ini` made after the screens
and taken away at a clean end or one with no game, `FirstRun` raised to 1100
(one above it kept, but under `-firstrun`), the three command-line parsers
(`ParseParam` stricter, as `main`'s), and the second start's hand-over,
though its line goes to a launcher that keeps it whatever the install, and
to the newest client past a server started after it, as `main`'s, where the
original asks the newest copy's log window alone and, a server's, starts a
second game.
Changed:

| Original | DXLauncher | Why |
|---|---|---|
| `System/DeusEx.exe`, in the game's folder, its settings in the game's `DeusEx.ini` and `User.ini` | An app of its own; the settings, saves and shots in a profile in the user's own folders | Nothing written to the game's folder but an ini the line names; more than one way to play one install |
| The launcher and the engine one process, which stays for the game's run | The engine a child, started by its words, which the launcher waits on, marked running to its end | The engine is a program of its own; started by its words, a quoted word in the command line arrives whole |
| The CD check | Dropped; an install is checked by `DeusEx.exe`'s build and the files the engine needs | No disc to wait for |
| The setup wizard's pages, Win32 dialogs of a fixed size | A window of pages of its own, laid out in dp, for the keyboard, the mouse and a pad | The desktop's screens, from a laptop's to a television's, and pads |
| The renderer page, the first run's and `-changevideo`'s: the drivers installed | Settings' Graphics page: the engine's renderers that run here, and its other drawing settings; `-changevideo` opens it, and its Done plays | The engine's renderers are its own; the probe says which run on this machine |
| Safe mode's eight flags, for a relaunch | Four of them, `-nosound`, `-nohard -noddraw`, `-defaultres` and `-nojoy`, for the run Play starts next | Of the others, `-no3dsound` and the processor box (MMX, KNI, K6) name what the engine does not use; `-nohard` alone, which the engine takes (its software device), and Reset, which deletes the ini and is no flag, are not offered |
| The save migration below FirstRun 220; the Detail page | Not carried | Of the Detail page's keys the engine reads `TextureDetail` and `SkinDetail`, each texture's mip (`TextureDetail` also leaving the detail textures out below High, as the Detail textures row does), `MinDesiredFrameRate`, the viewport sizes and the sound's (`OutputRate`, `UseReverb`, `LowSoundQuality`; `UseFilter` read and, as the original's, inert); the saves are 1112fm's |
| No server browser: the game's menus have one | Multiplayer: the local network's servers, the master's and the favourites, one joined as the game starts; `deusex://` links | A server chosen before the game, with a pad or from a link |
| A mod started by a shortcut of its own, `INI=` and `USERINI=` naming its inis; its `.int` files in the game's `System` | Mods: a profile of its own for each, its folders first in its paths by their absolute paths; its text read from its folders | A mod in a folder of its own, anywhere, with the game's folder left as it is |

## Known defects

None open in Port Ex Machina's
[`bugs.md`](https://github.com/JuggyMcNutty/port-ex-machina/blob/main/docs/bugs.md).

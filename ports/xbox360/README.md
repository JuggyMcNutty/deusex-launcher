# Port: Xbox 360 (xsdk)

The Xbox 360 on its retail kernel and dashboard: an RGH or JTAG console running DashLaunch with
xbdm, the debug monitor. The engine is a title of its own, `DXEngine.xex`, cross-built from a PC
by the toolchain of [xsdk](https://github.com/xenosworks/xsdk), a homebrew SDK built from public
reverse engineering. DXLauncher is not built for the console: the engine comes first.

## Status

Nothing of Deus Ex runs on the console. The toolchain builds titles that run there, xsdk's own
test title among them ([Verified](#verified)), and the app goes to the console, starts and is read
back over xbdm. The engine does not build for the console: its port is DXEngine's `xbox360` branch.

## Build and run

```sh
# from Port Ex Machina
scripts/dx.sh deps   xbox360          # xsdk, its toolchain, SDL-xenon and vulkan4xenon
scripts/dx.sh build  xbox360          # DXEngine.xex (no launcher for the console)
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
  GPU layer, both built static into `deps/prefix/xbox360`.

[`toolchain.cmake`](toolchain.cmake) is
[xsdk's own toolchain file](https://github.com/xenosworks/xsdk/blob/9e6de98f6b5d737bce0fecd2864edae94bdd2637/cmake/xsdk.cmake),
given those folders through the `paths.cmake` that `deps` writes. The engine builds with it from
[`engine.cmake`](engine.cmake). The three are pinned together and move together: a change of
[xsdk's toolchain](https://github.com/xenosworks/xsdk/tree/9e6de98f6b5d737bce0fecd2864edae94bdd2637/tools/toolchain)
changes the ABI everything is built for.

`deploy` sends the staged app into `DEVICE_APPDIR` (`Hdd:\Apps\DeusEx`), which is `game:\` to a
title started from there. It sends only the files whose MD5 differs from what the last deploy
sent, each one read back. The console's copies of those go into `.prev-<date-time>` there first,
and nothing is deleted. `--game` sends the game into its `Game` folder, from the `gamefiles/`
beside the repositories, its own folders alone: `Help`, `Maps`, `Music`, `Sounds`, `System` and
`Textures`, without the IDA databases, crash dumps, logs and engine inis there. `--run` runs
`run` after.

`run` starts `DXEngine.xex` as the dashboard would, and prints the title's log
(`DXEngine.log`, beside it) as it comes, until the title ends.

**Access.** xbdm on TCP 730 at `DEVICE` (`192.168.1.118`), with no password. Override with
`DEVICE` and `DEVICE_APPDIR`. [`tools/xbdm.py`](tools/xbdm.py) is the client every step goes
through, and a tool of its own: `info`, `ls`, `get`, `put`, `mkdir`, `rm`, `sync`, `launch`,
`running`, `wait` and `tail` (its header says how).

## What differs from linux-x86_64

The branch is linux-x86_64's launcher, with this port in place of linux-x86_64's:

| Edit | Its own files | Shared files touched |
|---|---|---|
| The port: xsdk's toolchain, the engine alone, the console reached over xbdm | `ports/xbox360/*` | `CMakePresets.json` (the host preset native); `ports/linux-x86_64/` down to its `port.cmake`, the host build |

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
| `tools/xbdm.py` on the console | `sync` twice (the second sends nothing), a changed file sent with its previous copy kept, `get`, `rm -r`; `launch`, `tail --while` until the title ended |

## Gotchas

- **The output must be progressive**, 720p or 1080p over HDMI or component: on a 480i or 1080i
  output, vulkan4xenon's swapchain fails.
- **FATX takes names of 42 characters at most**; `tools/xbdm.py sync` refuses a longer one.
- **A stack overflow hangs the console** until it is restarted, and a title has no fault
  handler: a crash ends it within seconds, the dashboard back, its log stopped where it was.
- **The title's log** is beside its `.xex`, named after it, and can be read while it runs.

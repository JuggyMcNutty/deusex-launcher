# DXLauncher for the Xbox 360

The Xbox 360's port of [Port Ex Machina](https://github.com/JuggyMcNutty/port-ex-machina):
[DXEngine](https://github.com/JuggyMcNutty/DXEngine) as a title of its own on an RGH or JTAG
console's retail kernel, cross-built by [xsdk](https://github.com/xenosworks/xsdk). Its launcher
is to be DXLauncher; the engine comes first, and DXLauncher is not built for the console.

**You need your own copy of Deus Ex, version 1112fm**, GOG's or Steam's. None of the game's files
are included. Made with AI assistance.

**Status**: nothing of Deus Ex runs on the console; the toolchain and the way to it do
([the port](ports/xbox360/README.md#status)).
[Where to report a bug](https://github.com/JuggyMcNutty/port-ex-machina/blob/main/README.md#reporting-bugs).

## Building

Port Ex Machina fetches this branch beside the engine, then builds, sends and runs it
([its quick start](https://github.com/JuggyMcNutty/port-ex-machina/blob/main/README.md#quick-start)):

```sh
scripts/dx.sh deps   xbox360          # xsdk, its toolchain, SDL-xenon, vulkan4xenon
scripts/dx.sh build  xbox360          # DXEngine.xex
scripts/dx.sh deploy xbox360 --game   # the app to the console over xbdm, and the game once
scripts/dx.sh run    xbox360          # start it there, its log here
scripts/dx.sh test   xbox360          # the launcher's unit tests, on the host build
```

What the build needs and makes, and how the console is reached: [the port](ports/xbox360/README.md).

## The branch

`xbox360` is the branch for the Xbox 360: linux-x86_64's DXLauncher source (`src/`), built for the
host alone, where its tests run, and the port (`ports/xbox360`). Each platform is a branch of its
own, and `main` the original launcher, `DeusEx.exe`, recreated. None merges another: a change
crosses by a deliberate cherry-pick
([the branches](https://github.com/JuggyMcNutty/port-ex-machina/blob/main/docs/PORTING.md#the-branches)).

## Documentation

- [`ports/xbox360/README.md`](ports/xbox360/README.md): the port, how it is built and sent, the
  console as measured, what is verified.
- [`docs/LAUNCHER.md`](docs/LAUNCHER.md): the launcher, linux-x86_64's, as this branch's source
  has it.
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

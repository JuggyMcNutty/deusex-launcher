# The Xbox 360 on its retail kernel: an RGH or JTAG console running
# DashLaunch with xbdm. DXEngine is a title of its own, DXEngine.xex,
# cross-built by xsdk's toolchain (GCC for powerpc-xsdk-elf) against xsdk,
# its SDL3 (SDL-xenon) and its Vulkan (vulkan4xenon), each pinned below by
# commit. DXLauncher is a title of its own beside it, DXLauncher.xex,
# handing the game to the engine's title and taking it back (README.md).
# The app goes to the console, starts there and is read back over xbdm
# (tools/xbdm.py).
PORT_DESC="Xbox 360 (RGH or JTAG, xsdk): DXEngine and DXLauncher as titles of their own, cross-built"
PORT_ENGINE=1
PORT_LAUNCHER="DXLauncher.xex"
PORT_ENGINE_FILES="DXEngine.xex DXEngine.pk3 DXEngine.version"

# The console, its xbdm on TCP 730, and the app's folder as xbdm names it:
# game:\ to the titles started from there.
DEVICE=${DEVICE:-192.168.1.118}
DEVICE_APPDIR=${DEVICE_APPDIR:-'Hdd:\Apps\DeusEx'}

# xsdk and the libraries ported to it publish no releases: each is pinned
# by commit, and they move together, as a change of xsdk's toolchain
# (tools/toolchain/) changes the ABI everything is built for.
XSDK_COMMIT=9e6de98f6b5d737bce0fecd2864edae94bdd2637
SDL_XENON_COMMIT=adb87a744ae056f1849718770cf198fa6c4899f9
VULKAN4XENON_COMMIT=2901d33c153498bd91a7b9ea8dad546f5ef747a6

X360_PREFIX="$DX_DEPS/prefix/xbox360"
X360_SDL="$DX_DEPS/src/SDL-xenon-${SDL_XENON_COMMIT:0:12}"
X360_VULKAN="$DX_DEPS/src/vulkan4xenon-${VULKAN4XENON_COMMIT:0:12}"

x360_xbdm() { python3 -I "$PORT_DIR/tools/xbdm.py" --host "$DEVICE" "$@"; }

# What the toolchain file (toolchain.cmake) reads: xsdk's checkout, its
# toolchain and the prefix the libraries below are installed in.
x360_paths() {
    mkdir -p "$X360_PREFIX"
    {
        printf '# Written by ports/xbox360/port.sh (port_deps): where toolchain.cmake finds xsdk.\n'
        printf 'set(XSDK_DIR "%s")\n' "$DX_XSDK"
        printf 'set(XSDK_TOOLCHAIN "%s" CACHE PATH "" FORCE)\n' "$DX_XSDK_GCC"
        printf 'set(X360_PREFIX "%s")\n' "$X360_PREFIX"
    } > "$X360_PREFIX/paths.cmake.part"
    mv "$X360_PREFIX/paths.cmake.part" "$X360_PREFIX/paths.cmake"
}

# SDL-xenon, SDL 3.4.10 for xsdk, static, into deps/prefix/xbox360, with
# this port's video driver first (sdl3/: the 720p display, vulkan4xenon's
# surfaces, the software renderer's frames), SDL-xenon having none, and SDL's
# Vulkan renderer on vulkan4xenon with the port's shaders (sdl3/sdl3.cmake); again
# whenever it, the driver or the toolchain it is built with moves.
x360_sdl3() {
    local flags=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_LIBDIR=lib
        -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF -DSDL_TEST_LIBRARY=OFF
        -DSDL_VIDEO_DRIVER_PRIVATE=ON -DSDL_VIDEO_VULKAN=ON -DSDL_VIDEO_RENDER_VULKAN=ON)
    # The driver, the toolchain file and the flags: a change of any builds it again
    local driver
    driver="$({ find "$PORT_DIR/sdl3" -type f -print0 | sort -z | xargs -0 cat; cat "$PORT_DIR/toolchain.cmake"; } |
        sha256sum | cut -c1-12)"
    local recipe="SDL-xenon $SDL_XENON_COMMIT, xsdk $XSDK_COMMIT, ${DX_XSDK_GCC##*/}, driver $driver, ${flags[*]}"
    if [ "$(cat "$X360_PREFIX/.dx-sdl3" 2>/dev/null)" = "$recipe" ]; then
        say "SDL-xenon present: $X360_PREFIX"
        return 0
    fi
    local b; b="$(mktemp -d)"
    say "building SDL-xenon ..."
    # In a subshell, so its copy of SDL and its build go whatever ends it
    (
        trap 'rm -rf "$b"' EXIT
        # SDL-xenon as pinned, with the port's patches (sdl3/patches/) on a
        # copy of it, the fetched checkout left as it is
        cp -a "$X360_SDL" "$b/src"
        for p in "$PORT_DIR"/sdl3/patches/*.patch; do
            [ -e "$p" ] || continue
            git -C "$b/src" apply "$p" || die "SDL-xenon: $p does not apply"
        done
        cmake -S "$b/src" -B "$b/build" "${flags[@]}" -DCMAKE_TOOLCHAIN_FILE="$PORT_DIR/toolchain.cmake" \
            -DCMAKE_INSTALL_PREFIX="$X360_PREFIX" -DCMAKE_PROJECT_SDL3_INCLUDE="$PORT_DIR/sdl3/sdl3.cmake" \
            >"$b/configure.log" 2>&1 || { tail -30 "$b/configure.log" >&2; die "SDL-xenon would not configure"; }
        cmake --build "$b/build" >"$b/build.log" 2>&1 || { tail -30 "$b/build.log" >&2; die "SDL-xenon would not build"; }
        cmake --install "$b/build" >/dev/null
    )
    printf '%s\n' "$recipe" > "$X360_PREFIX/.dx-sdl3"
    say "SDL-xenon built: $X360_PREFIX"
}

# vulkan4xenon's library, by its own Makefile in its checkout, then into
# deps/prefix/xbox360 with its headers and the Vulkan headers it carries.
# Its entry points are renamed there, vkFoo to v4x_vkFoo: the engine reaches
# Vulkan through volk, whose function pointers have the API's own names, so
# the library and they would clash; volk starts from v4x_vkGetInstanceProcAddr
# instead, and every other entry point comes through it, as from a loader.
x360_vulkan() {
    # The patches (vulkan4xenon/patches/) with the recipe: a change of one builds it again
    local patches
    patches="$(find "$PORT_DIR/vulkan4xenon" -type f -print0 2>/dev/null | sort -z | xargs -0 -r cat | sha256sum | cut -c1-12)"
    local recipe="vulkan4xenon $VULKAN4XENON_COMMIT, xsdk $XSDK_COMMIT, ${DX_XSDK_GCC##*/}, v4x_ names, patches $patches"
    if [ "$(cat "$X360_PREFIX/.dx-vulkan" 2>/dev/null)" = "$recipe" ]; then
        say "vulkan4xenon present: $X360_PREFIX"
        return 0
    fi
    say "building vulkan4xenon ..."
    mkdir -p "$X360_PREFIX/lib" "$X360_PREFIX/include"
    # vulkan4xenon as pinned, with the port's patches (vulkan4xenon/patches/)
    # on a copy of it, the fetched checkout left as it is; the copy removed
    # however the build ends
    (
        b="$(mktemp -d)"
        trap 'rm -rf "$b"' EXIT
        cp -a "$X360_VULKAN" "$b/src"
        for p in "$PORT_DIR"/vulkan4xenon/patches/*.patch; do
            [ -e "$p" ] || continue
            git -C "$b/src" apply "$p" || die "vulkan4xenon: $p does not apply"
        done
        make -C "$b/src" clean >/dev/null 2>&1 || true
        make -C "$b/src" -j"$(nproc)" XSDK="$DX_XSDK" TOOLCHAIN="$DX_XSDK_GCC/bin/powerpc-xsdk-elf-" \
            build/libvulkan4xenon.a >"$b/build.log" 2>&1 ||
            { tail -30 "$b/build.log" >&2; die "vulkan4xenon would not build"; }
        tc="$DX_XSDK_GCC/bin/powerpc-xsdk-elf-"
        names="$b/names.txt"
        "${tc}nm" -g --defined-only "$b/src/build/libvulkan4xenon.a" |
            awk 'NF == 3 && $3 ~ /^vk[A-Z]/ { print $3 " v4x_" $3 }' | sort -u > "$names"
        grep -q '^vkGetInstanceProcAddr ' "$names" || die "vulkan4xenon defines no vkGetInstanceProcAddr"
        "${tc}objcopy" --redefine-syms="$names" "$b/src/build/libvulkan4xenon.a" "$X360_PREFIX/lib/libvulkan4xenon.a"
    ) || exit 1
    cp -a "$X360_VULKAN/include/." "$X360_VULKAN/third_party/vulkan-headers/include/." "$X360_PREFIX/include/"
    printf '%s\n' "$recipe" > "$X360_PREFIX/.dx-vulkan"
    say "vulkan4xenon built: $X360_PREFIX"
}

port_deps() {
    # The launcher's vendored sources, which its xbox360 preset builds, and
    # the host build's SDL3 for the tests
    dx_fetch_src "$SRC/cmake/deps.lock" sdl3 freetype sdl3_ttf xmp_lite sqlite dxcontroller
    dx_fetch_xsdk "$XSDK_COMMIT"
    dx_fetch_git https://github.com/xenosworks/SDL-xenon.git "$SDL_XENON_COMMIT" "$X360_SDL"
    dx_fetch_git https://github.com/xenosworks/vulkan4xenon.git "$VULKAN4XENON_COMMIT" "$X360_VULKAN"
    x360_paths
    x360_sdl3
    x360_vulkan
}

# In the app's licenses/, the notices of what DXEngine.xex carries besides
# the engine's own (DXEngine-LICENSE.md): xsdk's, with the libxenon and
# Xenia code its THIRD_PARTY_NOTICES.md names, vulkan4xenon's, SDL-xenon's,
# and newlib's, the C library, which the toolchain's prefix keeps
# (dx_fetch_xsdk), else from its source archive.
# libgcc and libstdc++ come under the GCC Runtime Library Exception, which
# asks nothing of a program built with them.
port_stage() {
    dx_xsdk_paths "$XSDK_COMMIT"
    local l="$APP/licenses" newlib
    mkdir -p "$l"
    cp "$DX_XSDK/LICENSE" "$l/xsdk-LICENSE.txt"
    cp "$DX_XSDK/THIRD_PARTY_NOTICES.md" "$l/xsdk-THIRD_PARTY_NOTICES.md"
    cp "$X360_VULKAN/LICENSE" "$l/vulkan4xenon-LICENSE.txt"
    cp "$X360_VULKAN/THIRD_PARTY_NOTICES.md" "$l/vulkan4xenon-THIRD_PARTY_NOTICES.md"
    cp "$X360_SDL/LICENSE.txt" "$l/SDL-xenon-LICENSE.txt"
    if [ -f "$DX_XSDK_NEWLIB" ]; then
        cp "$DX_XSDK_NEWLIB" "$l/newlib-COPYING.NEWLIB.txt"
        return 0
    fi
    # A prefix built before it kept the notice: the archive
    newlib="$(find "$DX_XSDK_SRC" -maxdepth 1 -name 'newlib-*.tar.gz' 2>/dev/null | sort | head -n 1 || true)"
    [ -n "$newlib" ] || die "no newlib notice in ${DX_XSDK_GCC##*/}, nor its archive -- scripts/dx.sh deps xbox360"
    tar -xOzf "$newlib" "$(basename "$newlib" .tar.gz)/COPYING.NEWLIB" > "$l/newlib-COPYING.NEWLIB.txt" ||
        die "no COPYING.NEWLIB in $newlib"
}

# The game's own folders, from the gamefiles/ beside the repositories: not
# the IDA databases beside its DLLs, crash dumps, logs, a mod's folder or the
# engine's own inis there.
X360_GAME_FOLDERS="Help Maps Music Sounds System Textures"
X360_GAME_SKIP="*.i64 *.id0 *.id1 *.id2 *.nam *.til *.crash-* *.log DXE-*.ini Running.ini"

# Sends the staged app to the console's DEVICE_APPDIR (only what changed,
# each file read back; tools/xbdm.py sync). --game sends the player's game
# too, into the app's Game folder: once, as it is 750 MB. --run starts the
# engine after, and prints its log until it ends.
port_deploy() {
    local game=0 run=0 a
    for a in "$@"; do
        case "$a" in
            --game) game=1 ;;
            --run)  run=1 ;;
            *) die "deploy takes --game and --run, not '$a'" ;;
        esac
    done
    x360_xbdm sync "$APP" "$DEVICE_APPDIR" --exclude '*.log'
    # The Mods folder a player drops a mod's folder in, there from the
    # first deploy (DXL_MODS_FOLDER, port.cmake).
    x360_xbdm mkdir "$DEVICE_APPDIR\\Mods" >/dev/null 2>&1 || true
    if [ "$game" = 1 ]; then
        local g="$DX_ROOT/gamefiles" args=() d p
        [ -f "$g/System/DeusEx.exe" ] || die "no Deus Ex in $g (no System/DeusEx.exe)"
        for d in $X360_GAME_FOLDERS; do args+=(--only "$d"); done
        set -f
        for p in $X360_GAME_SKIP; do args+=(--exclude "$p"); done
        set +f
        x360_xbdm sync "$g" "$DEVICE_APPDIR\\Game" "${args[@]}"
    fi
    [ "$run" = 0 ] || port_run
}

# Starts the engine on the console, as the dashboard would, and prints its
# log (game:\DXEngine.log) as it comes, until the title ends.
port_run() {
    local xex="$DEVICE_APPDIR\\DXEngine.xex"
    x360_xbdm launch "$xex"
    x360_xbdm tail "$DEVICE_APPDIR\\DXEngine.log" --while "$xex" --from-start
}

# profile [seconds] [label] [map]: the map, Liberty Island by default, played
# by the engine's title as DXLauncher plays the default profile -- its inis,
# its engine folder and so its Settings.json, the launcher's defaults' where
# it has none yet -- with the engine's stat fps from 60 s in, its thread
# sampled over xbdm for <seconds> (30) from then (tools/xprof.py), its frame
# shot after, and the title ended. The samples, their report against the
# build's ELF and the shot land in build/xbox360/profile/<label>-*. The
# engine's own DXEngine.args is the run's while it runs and the staged one
# put back after, the timeline removed, however the run ends; the title is
# launched once the dashboard has run some 45 s, and once only (README.md,
# Gotchas). PROFILE_ENV's NAME=VALUE words,
# spaces between, are the engine's --env= words (README.md, Measuring).
port_profile() {
    local secs="${1:-30}" label="${2:-profile}" map="${3:-01_NYC_UNATCOIsland}"
    local out="$BUILD/profile" prof='game:\DXLauncher\config\profiles\default'
    local shots="$DEVICE_APPDIR\\DXLauncher\\config\\profiles\\default\\engine\\Screenshots"
    local elf="$BUILD/engine/DXEngine" xex="$DEVICE_APPDIR\\DXEngine.xex" t now
    [ -f "$elf" ] || die "no $elf: scripts/dx.sh build xbox360"
    dx_xsdk_paths "$XSDK_COMMIT"
    mkdir -p "$out"
    # The player takes no damage (Pawn's ReducedDamageType), set on the class
    # before a player is made and again once the map is in: a map whose
    # enemies kill him in the first minute (Area 51's sniper) would otherwise
    # be profiled at its death and the menu after
    printf 'start 5 set DeusExPlayer ReducedDamageType All\nstart 45 set DeusExPlayer ReducedDamageType All\nstart 60 stat fps\nstart %d shot\nstart %d exit\n' \
        $((60 + secs + 5)) $((60 + secs + 8)) > "$out/$label-timeline.txt"
    local envwords=() word
    for word in ${PROFILE_ENV:-}; do envwords+=("--env=$word"); done
    printf '%s\n' --no-launcher '--timeline=game:\profile.txt' "--ini=$prof\\DeusEx.ini" \
        "--userini=$prof\\User.ini" "--userdir=$prof\\engine" "--url=$map" ${envwords[@]+"${envwords[@]}"} \
        'game:\Game' > "$out/$label-DXEngine.args"
    [ -f "$APP/DXEngine.args" ] || die "no $APP/DXEngine.args to put back after: scripts/dx.sh stage xbox360"
    # From the first put on, the console is the run's: the trap puts the
    # staged DXEngine.args back and takes the timeline away, whatever ends
    # the run -- a failed put, a launch or a sampling that fails, Ctrl-C
    (
        restore() {
            local rc=$?
            trap - EXIT
            x360_xbdm put "$APP/DXEngine.args" "$DEVICE_APPDIR\\DXEngine.args" >/dev/null 2>&1 ||
                say "warning: the console's DXEngine.args not put back: scripts/dx.sh deploy xbox360 puts it"
            x360_xbdm rm "$DEVICE_APPDIR\\profile.txt" >/dev/null 2>&1 || true
            exit "$rc"
        }
        trap restore EXIT
        trap 'exit 130' INT
        trap 'exit 143' TERM
        x360_xbdm put "$out/$label-timeline.txt" "$DEVICE_APPDIR\\profile.txt" >/dev/null
        x360_xbdm put "$out/$label-DXEngine.args" "$DEVICE_APPDIR\\DXEngine.args" >/dev/null
        # A profile never played has no Settings.json yet: the launcher's
        # defaults' (anti-aliasing Off), as its first Play writes, not the
        # engine's own 4x multisampling, untried on the console
        if ! x360_xbdm ls "$DEVICE_APPDIR\\DXLauncher\\config\\profiles\\default\\engine" 2>/dev/null |
                grep -q ' Settings\.json$'; then
            x360_xbdm put "$APP/data/engine-settings.json.default" \
                "$DEVICE_APPDIR\\DXLauncher\\config\\profiles\\default\\engine\\Settings.json" >/dev/null
            say "the profile's Settings.json written from the launcher's defaults"
        fi
        (x360_xbdm ls "$shots" 2>/dev/null || true) | awk '{print $NF}' | sort > "$out/$label-shots.before"
        local steady=0
        for t in $(seq 1 90); do
            case "$(x360_xbdm running 2>/dev/null || true)" in
                *DXEngine*|*DXLauncher*|*lhelper*|'') steady=0 ;;
                *) steady=$((steady + 1)) ;;
            esac
            [ "$steady" -ge 18 ] && break
            sleep 2.5
        done
        x360_xbdm launch "$xex" >/dev/null
        now=""
        for t in $(seq 1 45); do
            now="$(x360_xbdm running 2>/dev/null || true)"
            case "$now" in *DXEngine*) break ;; esac
            sleep 2
        done
        case "$now" in
            *DXEngine*) ;;
            *) die "the engine's title not running 90 s after its launch -- not launched again" ;;
        esac
        sleep 60
        python3 -I "$PORT_DIR/tools/xprof.py" sample "$DEVICE" "$secs" "$out/$label-samples.txt"
        for t in $(seq 1 $((secs + 30))); do
            x360_xbdm running 2>/dev/null | grep -q DXEngine || break
            sleep 2
        done
    )
    local shot
    shot="$(x360_xbdm ls "$shots" | awk '{print $NF}' | sort | comm -13 "$out/$label-shots.before" - | tail -1)"
    [ -z "$shot" ] || x360_xbdm get "$shots\\$shot" "$out/$label-frame.bmp" >/dev/null
    python3 -I "$PORT_DIR/tools/xprof.py" report "$elf" "$DX_XSDK_GCC/bin/powerpc-xsdk-elf-nm" \
        "$out/$label-samples.txt" > "$out/$label-report.txt"
    head -n 24 "$out/$label-report.txt"
    local frame=""
    [ -z "$shot" ] || frame=", the frame with the stat fps line ($shot)"
    say "$out/$label-*: the samples, their report$frame"
}

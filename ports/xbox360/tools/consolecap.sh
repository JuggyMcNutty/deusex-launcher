#!/usr/bin/env bash
# consolecap.sh: a scripted run of DXEngine on the Xbox 360, as DXEngine's
# tools/dxcap.sh dxe makes one on the desktop: a console class of the
# DXCapture package drives the game, and its log and shots come back here,
# for the desktop's run of the same console to be compared with
# (DXEngine's docs/DEVELOPMENT.md, scripted runs of both engines).
#
#   ports/xbox360/tools/consolecap.sh <console> <map> [<secs>]
#   ports/xbox360/tools/consolecap.sh dedicated <actor> <map> [<secs>]
#   ports/xbox360/tools/consolecap.sh clean
#
# A <console> of - keeps the stock console, a <map> of - gives the engine no
# URL: its own start. dedicated runs the engine as a dedicated server of
# <map>, DXCapture.<actor> the first of its ServerActors, which drives the
# run and ends it, as dxcap.sh dedicated dxe runs one. clean puts back what
# a run that never finished left on the console -- the console's own
# game:\Game\Save, the files DXCAP_PUT put there, the engine's own
# DXEngine.args -- and takes game:\dxcap away.
#
# The package is DXEngine's, built into build/dxcap/System by its
# tools/dxcap.sh compile. The run's ini is the game's DeusEx.ini as
# dxcap.sh makes a dxe run's: the console class, the package's folder among
# the paths, no uplink to any master server, FirstRun 1100, D3DDrv's
# settings for the render device (the engine's device is Settings.json's),
# full screen, the console's only way. Its User.ini is the game's.
#
#   DXCAP_CONFIG="<key>=<value> ..."  the console's keys, as dxcap.sh's
#   DXCAP_INI="<Section>:<Key>=<Value> ..."
#                                     keys of the run's ini, as dxcap.sh's
#   DXCAP_PATHS="<path> ..."          Paths= values before the game's own,
#                                     in order, as DXLauncher puts
#                                     DXController's or a mod's folders first
#   DXCAP_USERINI=<file>              the run's User.ini, in the game's place
#   DXCAP_SETTINGS=<file>             the engine's Settings.json (default:
#                                     dxcap's vulkan-settings.json, no MSAA)
#   DXCAP_TIMELINE=<file>             its lines the run's timeline, before
#                                     the run's end at <secs>
#   DXCAP_FLAGS="<flags>"             the original's flags, by --cmdline
#   DXCAP_PORT=<port>                 the run's server listens there, not on
#                                     7790 ([URL] Port)
#   DXCAP_ENV="<NAME>=<VALUE> ..."    --env= words: the engine's development
#                                     switches, SDL's hints
#   DXCAP_SOUND=1                     the engine's sound written on the
#                                     console by SDL's disk driver, not
#                                     played, and brought back as the run's
#                                     audio.wav, 16-bit, as dxcap.sh's
#                                     DXCAP_RECORD=1 records one: the music
#                                     off, but with DXCAP_MUSIC=1
#   DXCAP_SAVES=1                     the run starts with no game:\Game\Save,
#                                     the console's own set aside and put
#                                     back after, the run's brought back as
#                                     its Save
#   DXCAP_PUT="<local>=<path> ..."    a file or folder put at game:\<path>
#                                     for the run and taken away after; one
#                                     there already stops the run
#   DXCAP_TAKE="<path> ..."           a file or folder the run makes at
#                                     game:\<path>, brought back into the
#                                     run's folder and taken away
#   DEVICE=<host>                     the console, port.sh's DEVICE by default
#   DEVICE_APPDIR=<folder>            the app's folder there as xbdm names
#                                     it, port.sh's DEVICE_APPDIR by default
#
# The run's files go to the console's game:\dxcap, the engine's own
# DXEngine.args beside its title is the run's while it runs and put back
# after; the engine is started once, after the dashboard has run some 45
# s, and a title not running 90 s after stops the run. Its log, its shots
# (as PNGs too), its inis as it left them (ini-after.ini,
# userini-after.ini), its engine folder (engine-after) and what DXCAP_TAKE
# names land in build/dxcap/runs/x360-<console>-<time>, and the log's
# DXCapture lines, errors and Unimplemented natives are printed. Each
# launch's outcome is a line of build/dxcap/runs/x360-launches.txt.
set -euo pipefail

say() { printf '%s\n' "$*" >&2; }
die() { printf 'error: %s\n' "$*" >&2; exit 1; }
usage() { sed -n '2,/^set -euo/p' "${BASH_SOURCE[0]}" | sed '$d; s/^# \{0,1\}//'; exit 2; }

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DX_ROOT="${DX_ROOT:-$(cd "$HERE/../../../../.." && pwd)}"
GAME="$DX_ROOT/gamefiles"
CAP="$DX_ROOT/build/dxcap"
# The console: DEVICE, else port.sh's
DEVICE="${DEVICE:-$(sed -n 's/^DEVICE=\${DEVICE:-\(.*\)}$/\1/p' "$HERE/../port.sh")}"
[ -n "$DEVICE" ] || die "which console? DEVICE=<its address>"
XBDM=(python3 -I "$HERE/xbdm.py" --host "$DEVICE")
# The app's folder: DEVICE_APPDIR, else port.sh's, where its deploy puts it
APPDIR="${DEVICE_APPDIR:-$(sed -n "s/^DEVICE_APPDIR=\${DEVICE_APPDIR:-'\(.*\)'}$/\1/p" "$HERE/../port.sh")}"
[ -n "$APPDIR" ] || die "which folder on the console? DEVICE_APPDIR=<it, as xbdm names it>"
# Where a run's saves leave the console's own while it runs, and the list of
# what DXCAP_PUT put there, both for clean when a run never finished
ASIDE="$APPDIR\\Game\\Save.dxcap-aside"
PUTLIST="$APPDIR\\dxcap\\put.txt"

x() { "${XBDM[@]}" "$@"; }
there() { x stat "$1" >/dev/null 2>&1; }
# A path under game:\ as xbdm names it: slashes taken too
console_path() { local p="${1//\//\\}"; printf '%s' "${p#\\}"; }

cmd_clean() {
    local left="" p list now args="$DX_ROOT/build/xbox360/app/DXEngine.args"
    if there "$ASIDE"; then
        if there "$APPDIR\\Game\\Save"; then
            left="$CAP/runs/x360-left-$(date +%Y%m%d-%H%M%S)"
            mkdir -p "$left"
            x get -r "$APPDIR\\Game\\Save" "$left/Save" >/dev/null
            x rm -r "$APPDIR\\Game\\Save"
        fi
        x mv "$ASIDE" "$APPDIR\\Game\\Save"
        say "the console's own game:\\Game\\Save put back"
    fi
    if there "$PUTLIST"; then
        list="$(mktemp)"
        x get "$PUTLIST" "$list" >/dev/null
        while IFS= read -r p; do
            [ -n "$p" ] || continue
            if there "$APPDIR\\$p"; then
                x rm -r "$APPDIR\\$p"
                say "taken away: game:\\$p"
            fi
        done < "$list"
        rm -f "$list"
    fi
    if there "$APPDIR\\dxcap"; then
        x rm -r "$APPDIR\\dxcap"
        say "game:\\dxcap taken away"
    fi
    local checked=1
    if [ -f "$args" ]; then
        now="$(mktemp)"
        x get "$APPDIR\\DXEngine.args" "$now" >/dev/null 2>&1 || : > "$now"
        if ! cmp -s "$args" "$now"; then
            x put "$args" "$APPDIR\\DXEngine.args" >/dev/null
            say "the engine's own DXEngine.args put back"
        fi
        rm -f "$now"
    else
        checked=0
    fi
    [ -z "$left" ] || say "what the run left in game:\\Game\\Save: $left/Save"
    if [ "$checked" = 1 ]; then
        say "the console is clean"
    else
        say "the console is clean but for its DXEngine.args, not checked: none staged in $args (scripts/dx.sh stage xbox360)"
    fi
}

mode=console
case "${1:-}" in
    clean) cmd_clean; exit 0 ;;
    dedicated) mode=dedicated; shift ;;
esac
console="${1:-}"
map="${2:-}"
secs="${3:-120}"
[ -n "$console" ] && [ -n "$map" ] || usage
[ "$mode" = console ] || [ "$console" != - ] || die "dedicated takes a server actor's class, not -"
[[ "$secs" =~ ^[0-9]+$ ]] || die "<secs> is a number of seconds, not $secs"
[ -f "$CAP/System/DXCapture.u" ] || die "no $CAP/System/DXCapture.u: DXEngine's tools/dxcap.sh compile"
[ -f "$GAME/System/DeusEx.ini" ] || die "no game at $GAME"
settings="${DXCAP_SETTINGS:-$DX_ROOT/DXEngine/tools/dxcap/vulkan-settings.json}"
[ -f "$settings" ] || die "no settings file $settings"
userini="${DXCAP_USERINI:-$GAME/System/User.ini}"
[ -f "$userini" ] || die "no user ini $userini"
[ -z "${DXCAP_TIMELINE:-}" ] || [ -f "$DXCAP_TIMELINE" ] || die "no timeline $DXCAP_TIMELINE"

name="$console"
[ "$console" != - ] || name=stock
[ "$mode" = console ] || name="dedicated-$console"
run="$CAP/runs/x360-$name-$(date +%Y%m%d-%H%M%S)"

# What DXCAP_PUT puts, each checked before anything on the console changes:
# a path there already would be taken away after the run. One in
# game:\Game\Save goes into the run's own Save with DXCAP_SAVES=1.
puts=() locals=()
for kv in ${DXCAP_PUT:-}; do
    [[ "$kv" == ?*=?* ]] || die "DXCAP_PUT is \"<local>=<path> ...\", not $kv"
    l="${kv%%=*}" p="$(console_path "${kv#*=}")"
    # A path of nothing (=/ or =\) would be the app's folder, taken away whole after the run
    [ -n "${p//\\/}" ] || die "DXCAP_PUT: $kv puts nothing at a path of its own under game:\\"
    [ -e "$l" ] || die "no $l to put"
    puts+=("$p")
    locals+=("$l")
done
there "$APPDIR\\DXEngine.version" || die "no DXEngine on the console at $APPDIR: scripts/dx.sh deploy xbox360"
! there "$ASIDE" || die "a run's game:\\Game\\Save is left on the console, the console's own beside it: $0 clean"
! there "$PUTLIST" || die "files a run put are left on the console: $0 clean"
for p in "${puts[@]}"; do
    if [ "${DXCAP_SAVES:-0}" = 1 ] && [[ "${p,,}" == game\\save\\* ]]; then
        continue
    fi
    ! there "$APPDIR\\$p" || die "game:\\$p is on the console already: the run would take it away after"
done

mkdir -p "$run/engine"
# The run's ini: the game's, as dxcap.sh's make_ini makes a dxe run's, by the
# console's paths; a dedicated server's with its actor first among the game
# engine's ServerActors, as dxcap.sh's server_actor makes it
python3 -I - "$GAME/System/DeusEx.ini" "$run/DeusEx.ini" "$mode" "$console" <<'EOF'
import os, re, sys
src, out, mode, console = sys.argv[1:]
s = open(src, encoding='latin1', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
def put(key, value):
    global s
    s, n = re.subn(r'^%s=.*$' % re.escape(key), lambda m: '%s=%s' % (key, value), s, count=1, flags=re.M)
    if n != 1:
        sys.exit('no %s= in %s' % (key, src))
if mode == 'console' and console != '-':
    put('Console', 'DXCapture.' + console)
s, n = re.subn(r'^(Paths=\.\.\\System\\\*\.u)\r?$', lambda m: m.group(1) + nl + 'Paths=game:\\dxcap\\System\\*.u', s,
              count=1, flags=re.M)
if n != 1:
    sys.exit('no Paths=..\\System\\*.u in ' + src)
# DXCAP_PATHS: folders before the game's own paths, as DXLauncher puts them
first = ''.join('Paths=%s%s' % (p, nl) for p in os.environ.get('DXCAP_PATHS', '').split())
if first:
    s, n = re.subn(r'^(?=Paths=)', lambda m: first, s, count=1, flags=re.M)
    if n != 1:
        sys.exit('no Paths= in ' + src)
put('MasterServerAddress', 'master.333networks.com')
# No uplink: a run's server never tells a master server about itself
s, n = re.subn(r'^ServerActors=IpServer\.UdpServerUplink.*\r?\n', '', s, flags=re.M)
if n == 0:
    sys.exit('no ServerActors=IpServer.UdpServerUplink in ' + src)
put('FirstRun', '1100')
put('GameRenderDevice', 'D3DDrv.D3DRenderDevice')
put('StartupFullscreen', 'True')
# The music off in a recording, as dxcap.sh's DXCAP_RECORD=1 has it
if os.environ.get('DXCAP_SOUND') == '1' and os.environ.get('DXCAP_MUSIC') != '1':
    put('MusicVolume', '0')
if os.environ.get('DXCAP_PORT'):
    put('Port', os.environ['DXCAP_PORT'])
# DXCAP_INI="<Section>:<Key>=<Value> ...": each key set in its section, added
# at the section's end where it has none, the section at the file's end
for item in os.environ.get('DXCAP_INI', '').split():
    sect, _, kv = item.partition(':')
    key, eq, value = kv.partition('=')
    if not sect or not key or not eq:
        sys.exit('DXCAP_INI: %s is not <Section>:<Key>=<Value>' % item)
    m = re.search(r'^\[%s\]\r?$' % re.escape(sect), s, flags=re.M | re.I)
    if not m:
        s = s.rstrip('\r\n') + nl + nl + '[%s]%s%s=%s%s' % (sect, nl, key, value, nl)
        continue
    start = m.end()
    nxt = re.search(r'^\[', s[start:], flags=re.M)
    end = start + nxt.start() if nxt else len(s)
    body, n = re.subn(r'^%s=.*?(?=\r?$)' % re.escape(key), lambda _: '%s=%s' % (key, value), s[start:end], count=1,
                      flags=re.M | re.I)
    if n == 0:
        body = body.rstrip('\r\n') + nl + '%s=%s%s' % (key, value, nl) + (nl if nxt else '')
    s = s[:start] + body + s[end:]
if mode == 'dedicated':
    s, n = re.subn(r'^\[DeusEx\.DeusExGameEngine\]\r?\n', lambda m: m.group(0) + 'ServerActors=DXCapture.' + console + nl,
                   s, count=1, flags=re.M)
    if n != 1:
        sys.exit('no [DeusEx.DeusExGameEngine] in ' + src)
open(out, 'w', encoding='latin1', newline='').write(s)
EOF
if [ -n "${DXCAP_CONFIG:-}" ] && [ "$console" != - ]; then
    {
        printf '\r\n[DXCapture.%s]\r\n' "$console"
        for kv in $DXCAP_CONFIG; do
            [[ "$kv" == ?*=* ]] || die "DXCAP_CONFIG is \"<key>=<value> ...\", not $kv"
            printf '%s\r\n' "$kv"
        done
    } >> "$run/DeusEx.ini"
fi
cp "$userini" "$run/User.ini"
cp "$settings" "$run/engine/Settings.json"
# The timeline's lines, then the run's end at secs at the latest
{
    [ -z "${DXCAP_TIMELINE:-}" ] || sed -e 's/\r$//' -e '$a\' "$DXCAP_TIMELINE"
    printf 'start %s exit\n' "$secs"
} > "$run/timeline.txt"
# The engine's words, one a line (the engine's MainGame.cpp)
{
    printf '%s\n' --no-launcher
    [ "$mode" = console ] || printf '%s\n' --server
    printf '%s\n' '--ini=game:\dxcap\run\DeusEx.ini' '--userini=game:\dxcap\run\User.ini' \
        '--userdir=game:\dxcap\run\engine' '--timeline=game:\dxcap\run\timeline.txt'
    [ -z "${DXCAP_FLAGS:-}" ] || printf '%s\n' "--cmdline=$DXCAP_FLAGS"
    for kv in ${DXCAP_ENV:-}; do
        [[ "$kv" == ?*=* ]] || die "DXCAP_ENV is \"<NAME>=<VALUE> ...\", not $kv"
        printf '%s\n' "--env=$kv"
    done
    if [ "${DXCAP_SOUND:-0}" = 1 ]; then
        printf '%s\n' '--env=SDL_AUDIO_DRIVER=disk' '--env=SDL_AUDIO_DISK_OUTPUT_FILE=game:\dxcap\run\audio.raw'
    fi
    [ "$map" = - ] || printf '%s\n' "--url=$map"
    printf '%s\n' 'game:\Game'
} > "$run/DXEngine.args"

say "== the run's files to the console"
x get "$APPDIR\\DXEngine.args" "$run/DXEngine.args.before" >/dev/null
# A run that never finished left its own words there: the engine's own, as
# staged, are put back after this one
if grep -qiF 'game:\dxcap\' "$run/DXEngine.args.before"; then
    [ -f "$DX_ROOT/build/xbox360/app/DXEngine.args" ] || die "the console's DXEngine.args is a run's, and none is staged"
    cp "$DX_ROOT/build/xbox360/app/DXEngine.args" "$run/DXEngine.args.before"
    say "the console's DXEngine.args was a run's: the staged one goes back after"
fi
x rm -r "$APPDIR\\dxcap\\run" >/dev/null 2>&1 || true
for f in DXCapture.u DXCapTwin.u; do
    x put "$CAP/System/$f" "$APPDIR\\dxcap\\System\\$f" >/dev/null
done
for f in DeusEx.ini User.ini timeline.txt engine/Settings.json; do
    x put "$run/$f" "$APPDIR\\dxcap\\run\\${f//\//\\}" >/dev/null
done

# From here the console is the run's: finish puts it back, whatever ends the
# script
saves_aside=0
finish() {
    local rc=$? p
    trap - EXIT
    x put "$run/DXEngine.args.before" "$APPDIR\\DXEngine.args" >/dev/null 2>&1 ||
        say "warning: DXEngine.args not put back: $0 clean"
    if [ "$saves_aside" = 1 ]; then
        if there "$APPDIR\\Game\\Save"; then
            x get -r "$APPDIR\\Game\\Save" "$run/Save" >/dev/null 2>&1 || say "warning: the run's Save not brought back"
            x rm -r "$APPDIR\\Game\\Save" >/dev/null 2>&1 || true
        fi
        x mv "$ASIDE" "$APPDIR\\Game\\Save" >/dev/null 2>&1 ||
            say "warning: the console's own game:\\Game\\Save not put back: $0 clean"
    fi
    for p in "${puts[@]}"; do
        x rm -r "$APPDIR\\$p" >/dev/null 2>&1 || true
    done
    [ "${#puts[@]}" = 0 ] || x rm "$PUTLIST" >/dev/null 2>&1 || true
    exit "$rc"
}
trap finish EXIT
x put "$run/DXEngine.args" "$APPDIR\\DXEngine.args" >/dev/null
if [ "${DXCAP_SAVES:-0}" = 1 ]; then
    if there "$APPDIR\\Game\\Save"; then
        x mv "$APPDIR\\Game\\Save" "$ASIDE"
    else
        x mkdir "$ASIDE"
    fi
    saves_aside=1
fi
if [ "${#puts[@]}" -gt 0 ]; then
    printf '%s\n' "${puts[@]}" > "$run/put.txt"
    x put "$run/put.txt" "$PUTLIST" >/dev/null
    for i in "${!puts[@]}"; do
        x put -r "${locals[$i]}" "$APPDIR\\${puts[$i]}" >/dev/null
    done
fi

say "== $name on $map, $secs s at most"
# The dashboard settled first, some 45 s of it running, asked every 5 s. A
# launch some 30 s after a run's end has now and then started no title, the
# console freezing once and restarting once instead, before any of the
# engine's code ran, and the console now and then stops answering as a
# dashboard comes back after a title's end; why is not known (bugs.md X.19).
# The console is asked little while its dashboard comes back: a run's
# results are fetched once it has settled again. A launch is made once: a
# second one onto a console that is restarting is no help.
SETTLED="$CAP/runs/.x360-settled"
settle() {
    local steady=0 now last
    # The run before this one saw it settled under 90 s ago: the dashboard
    # still running is enough
    last="$(cat "$SETTLED" 2>/dev/null || echo 0)"
    if [ $(( $(date +%s) - last )) -lt 90 ]; then
        case "$(x running 2>/dev/null || true)" in
            *DXEngine*|*DXLauncher*|*lhelper*|'') ;;
            *) date +%s > "$SETTLED"; return 0 ;;
        esac
    fi
    for _ in $(seq 1 60); do
        now="$(x running 2>/dev/null || true)"
        case "$now" in
            *DXEngine*|*DXLauncher*|*lhelper*|'') steady=0 ;;
            *) steady=$((steady + 1)) ;;
        esac
        [ "$steady" -ge 9 ] && { date +%s > "$SETTLED"; return 0; }
        sleep 5
    done
    printf '%s %s %s: the dashboard not settled in 5 min; xbdm %s\n' "$(date +'%F %T')" "$name" "$1" \
        "$(x info >/dev/null 2>&1 && echo answering || echo 'not answering')" >> "$CAP/runs/x360-launches.txt"
    return 1
}
settle "before its launch" || die "the dashboard never settled"
launched_at="$(date +%T)"
started=$SECONDS
# A title comes: the dashboard settles anew after it
rm -f "$SETTLED"
x launch "$APPDIR\\DXEngine.xex" >/dev/null
seen=0
for _ in $(seq 1 30); do
    case "$(x running 2>/dev/null || true)" in *DXEngine*) seen=1; break ;; esac
    sleep 3
done
if [ "$seen" != 1 ]; then
    printf '%s %s launched, no title after 90 s; running: %s\n' "$(date +%F) $launched_at" "$name" \
        "$(x running 2>/dev/null || echo 'xbdm not answering')" >> "$CAP/runs/x360-launches.txt"
    die "launched at $launched_at, the engine's title not running 90 s after; the console runs $(x running 2>/dev/null || echo nothing xbdm answers for) -- not launched again"
fi
printf '%s %s launched, the title running %d s after\n' "$(date +%F) $launched_at" "$name" $((SECONDS - started)) \
    >> "$CAP/runs/x360-launches.txt"
now=""
for _ in $(seq 1 $(( (secs + 180) / 5 ))); do
    now="$(x running 2>/dev/null || true)"
    case "$now" in
        *DXEngine*) ;;
        *) break ;;
    esac
    sleep 5
done
case "$now" in *DXEngine*) die "the engine's title still runs after $((secs + 180)) s" ;; esac
settle "after its title ended" || die "the dashboard never settled after the run; its results are on the console in game:\\dxcap\\run"

say "== its log, shots and files"
x get "$APPDIR\\DXEngine.log" "$run/engine.log" >/dev/null
x get -r "$APPDIR\\dxcap\\run\\engine" "$run/engine-after" >/dev/null 2>&1 ||
    say "warning: the run's engine folder not brought back"
x get "$APPDIR\\dxcap\\run\\DeusEx.ini" "$run/ini-after.ini" >/dev/null 2>&1 || true
x get "$APPDIR\\dxcap\\run\\User.ini" "$run/userini-after.ini" >/dev/null 2>&1 || true
shots=0
for s in "$run"/engine-after/Screenshots/Shot*.bmp; do
    [ -f "$s" ] || continue
    mv "$s" "$run/"
    s="$run/${s##*/}"
    # Not -I, which leaves out the user's site-packages, where Pillow may be:
    # -E and -P alone, the environment's and the current folder's paths ignored
    python3 -E -P -c "import sys; from PIL import Image; Image.open(sys.argv[1]).save(sys.argv[2])" "$s" "${s%.bmp}.png" \
        2>/dev/null || true
    shots=$((shots + 1))
done
for p in ${DXCAP_TAKE:-}; do
    p="$(console_path "$p")"
    if x get -r "$APPDIR\\$p" "$run/${p##*\\}" >/dev/null 2>&1; then
        x rm -r "$APPDIR\\$p" >/dev/null 2>&1 || say "warning: game:\\$p not taken away"
    else
        say "warning: no game:\\$p brought back"
    fi
done
if [ "${DXCAP_SOUND:-0}" = 1 ]; then
    if x get "$APPDIR\\dxcap\\run\\audio.raw" "$run/audio.raw" >/dev/null 2>&1; then
        # SDL's disk driver writes the device's frames as the engine's stream
        # gives them: stereo floats in the console's byte order, big endian,
        # at the ini's OutputRate. audio.wav is 16-bit, as sound.py reads it.
        python3 -I - "$run/audio.raw" "$run/audio.wav" "$run/DeusEx.ini" <<'EOF'
import array, re, sys, wave
raw, out, ini = sys.argv[1:]
m = re.search(r'^OutputRate=(\d+)Hz', open(ini, encoding='latin1').read(), flags=re.M)
rate = int(m.group(1)) if m else 44100
f = array.array('f')
data = open(raw, 'rb').read()
f.frombytes(data[:len(data) // 8 * 8])
if sys.byteorder == 'little':
    f.byteswap()
pcm = array.array('h', (int(max(-1.0, min(1.0, v)) * 32767) for v in f))
if sys.byteorder == 'big':
    pcm.byteswap()
w = wave.open(out, 'wb')
w.setnchannels(2)
w.setsampwidth(2)
w.setframerate(rate)
w.writeframes(pcm.tobytes())
w.close()
print('%s: %.1f s at %d Hz' % (out, len(f) / 2 / rate, rate), file=sys.stderr)
EOF
        rm -f "$run/audio.raw"
    else
        say "warning: no audio.raw: SDL's disk driver wrote nothing"
    fi
fi
grep -aE 'DX[A-Z0-9]+:|Error|Unimplemented|Critical|Exit \(' "$run/engine.log" | head -60 || true
say "$run: $shots shot(s)"

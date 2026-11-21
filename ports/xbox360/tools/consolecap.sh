#!/usr/bin/env bash
# consolecap.sh: a scripted run of DXEngine on the Xbox 360, as DXEngine's
# tools/dxcap.sh dxe makes one on the desktop: a console class of the
# DXCapture package drives the game, and its log and shots come back here,
# for the desktop's run of the same console to be compared with
# (DXEngine's docs/DEVELOPMENT.md, scripted runs of both engines).
#
#   ports/xbox360/tools/consolecap.sh <console> <map> [<secs>]
#
# The package is DXEngine's, built into build/dxcap/System by its
# tools/dxcap.sh compile. The run's ini is the game's DeusEx.ini as
# dxcap.sh makes a dxe run's: the console class, the package's folder among
# the paths, no uplink to any master server, FirstRun 1100, D3DDrv's
# settings for the render device (the engine's device is Settings.json's),
# full screen, the console's only way. Its User.ini is the game's.
#
#   DXCAP_CONFIG="<key>=<value> ..."  the console's keys, as dxcap.sh's
#   DXCAP_SETTINGS=<file>             the engine's Settings.json (default:
#                                     dxcap's vulkan-settings.json, no MSAA)
#   DEVICE=<host>                     the console (xbdm.py's)
#
# The run's files go to the console's game:\dxcap, the engine's own
# DXEngine.args beside its title is the run's while it runs and put back
# after; the engine is started once, after the dashboard has run some 45
# s, and a title not running 90 s after stops the run. Its log and shots land in build/dxcap/runs/x360-<console>-<time>,
# the shots as PNGs too, and the log's DXCapture lines, errors and
# Unimplemented natives are printed.
set -euo pipefail

say() { printf '%s\n' "$*" >&2; }
die() { printf 'error: %s\n' "$*" >&2; exit 1; }

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DX_ROOT="${DX_ROOT:-$(cd "$HERE/../../../../.." && pwd)}"
GAME="$DX_ROOT/gamefiles"
CAP="$DX_ROOT/build/dxcap"
XBDM=(python3 "$HERE/xbdm.py")
APPDIR='Hdd:\Apps\DeusEx'

console="${1:-}"
map="${2:-}"
secs="${3:-120}"
[ -n "$console" ] && [ -n "$map" ] || { sed -n '2,/^set -euo/p' "${BASH_SOURCE[0]}" | sed '$d; s/^# \{0,1\}//'; exit 2; }
[ -f "$CAP/System/DXCapture.u" ] || die "no $CAP/System/DXCapture.u: DXEngine's tools/dxcap.sh compile"
[ -f "$GAME/System/DeusEx.ini" ] || die "no game at $GAME"
settings="${DXCAP_SETTINGS:-$DX_ROOT/DXEngine/tools/dxcap/vulkan-settings.json}"
[ -f "$settings" ] || die "no settings file $settings"

run="$CAP/runs/x360-$console-$(date +%Y%m%d-%H%M%S)"
mkdir -p "$run/engine"

# The run's ini: the game's, as dxcap.sh's make_ini makes a dxe run's, by the
# console's paths
python3 - "$GAME/System/DeusEx.ini" "$run/DeusEx.ini" "$console" <<'EOF'
import re, sys
src, out, console = sys.argv[1:]
s = open(src, encoding='latin1', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
def put(key, value):
    global s
    s, n = re.subn(r'^%s=.*$' % re.escape(key), lambda m: '%s=%s' % (key, value), s, count=1, flags=re.M)
    if n != 1:
        sys.exit('no %s= in %s' % (key, src))
put('Console', 'DXCapture.' + console)
s, n = re.subn(r'^(Paths=\.\.\\System\\\*\.u)\r?$', lambda m: m.group(1) + nl + 'Paths=game:\\dxcap\\System\\*.u', s,
              count=1, flags=re.M)
if n != 1:
    sys.exit('no Paths=..\\System\\*.u in ' + src)
put('MasterServerAddress', 'master.333networks.com')
# No uplink: a run's server never tells a master server about itself
s, n = re.subn(r'^ServerActors=IpServer\.UdpServerUplink.*\r?\n', '', s, flags=re.M)
if n == 0:
    sys.exit('no ServerActors=IpServer.UdpServerUplink in ' + src)
put('FirstRun', '1100')
put('GameRenderDevice', 'D3DDrv.D3DRenderDevice')
put('StartupFullscreen', 'True')
open(out, 'w', encoding='latin1', newline='').write(s)
EOF
if [ -n "${DXCAP_CONFIG:-}" ]; then
    {
        printf '\r\n[DXCapture.%s]\r\n' "$console"
        for kv in $DXCAP_CONFIG; do
            [[ "$kv" == ?*=* ]] || die "DXCAP_CONFIG is \"<key>=<value> ...\", not $kv"
            printf '%s\r\n' "$kv"
        done
    } >> "$run/DeusEx.ini"
fi
cp "$GAME/System/User.ini" "$run/User.ini"
cp "$settings" "$run/engine/Settings.json"
# A run ends by its console, or at secs at the latest
printf 'start %s exit\n' "$secs" > "$run/timeline.txt"
printf '%s\n' --no-launcher \
    'game:\dxcap\run\DeusEx.ini' \
    'game:\dxcap\run\User.ini' \
    'game:\dxcap\run\engine' \
    'game:\dxcap\run\timeline.txt' \
    "$map" 'game:\Game' |
    sed -e '2s/^/--ini=/' -e '3s/^/--userini=/' -e '4s/^/--userdir=/' -e '5s/^/--timeline=/' \
        -e '6s/^/--url=/' > "$run/DXEngine.args"

say "== the run's files to the console"
"${XBDM[@]}" get "$APPDIR\\DXEngine.args" "$run/DXEngine.args.before" >/dev/null
"${XBDM[@]}" rm -r "$APPDIR\\dxcap\\run" >/dev/null 2>&1 || true
for f in DXCapture.u DXCapTwin.u; do
    "${XBDM[@]}" put "$CAP/System/$f" "$APPDIR\\dxcap\\System\\$f" >/dev/null
done
for f in DeusEx.ini User.ini timeline.txt engine/Settings.json; do
    "${XBDM[@]}" put "$run/$f" "$APPDIR\\dxcap\\run\\${f//\//\\}" >/dev/null
done
"${XBDM[@]}" put "$run/DXEngine.args" "$APPDIR\\DXEngine.args" >/dev/null
put_back() { "${XBDM[@]}" put "$run/DXEngine.args.before" "$APPDIR\\DXEngine.args" >/dev/null || say "warning: DXEngine.args not put back"; }
trap put_back EXIT

say "== $console on $map, $secs s at most"
# The dashboard settled first, some 45 s of it running. A launch some 30 s
# after a run's end has now and then started no title, the console
# freezing once and restarting once instead, before any of the engine's
# code ran; why is not known. A launch is made once: a second one onto a
# console that is restarting is no help.
steady=0
for _ in $(seq 1 90); do
    case "$("${XBDM[@]}" running 2>/dev/null || true)" in
        *DXEngine*|*DXLauncher*|*lhelper*|'') steady=0 ;;
        *) steady=$((steady + 1)) ;;
    esac
    [ "$steady" -ge 18 ] && break
    sleep 2.5
done
[ "$steady" -ge 18 ] || die "the dashboard never settled"
launched_at="$(date +%T)"
"${XBDM[@]}" launch "$APPDIR\\DXEngine.xex" >/dev/null
seen=0
for _ in $(seq 1 45); do
    case "$("${XBDM[@]}" running 2>/dev/null || true)" in *DXEngine*) seen=1; break ;; esac
    sleep 2
done
[ "$seen" = 1 ] || die "launched at $launched_at, the engine's title not running 90 s after; the console runs $("${XBDM[@]}" running 2>/dev/null || echo nothing xbdm answers for) -- not launched again"
for _ in $(seq 1 $(( (secs + 180) / 2 ))); do
    now="$("${XBDM[@]}" running 2>/dev/null || true)"
    case "$now" in
        *DXEngine*) ;;
        *) break ;;
    esac
    sleep 2
done
case "$now" in *DXEngine*) die "the engine's title still runs after $((secs + 180)) s" ;; esac

say "== its log and shots"
"${XBDM[@]}" get "$APPDIR\\DXEngine.log" "$run/engine.log" >/dev/null
shots="$("${XBDM[@]}" ls "$APPDIR\\dxcap\\run\\engine\\Screenshots" 2>/dev/null | awk '{print $NF}' | grep -i '^Shot.*\.bmp$' || true)"
for s in $shots; do
    "${XBDM[@]}" get "$APPDIR\\dxcap\\run\\engine\\Screenshots\\$s" "$run/$s" >/dev/null
    python3 -c "import sys; from PIL import Image; Image.open(sys.argv[1]).save(sys.argv[2])" "$run/$s" "$run/${s%.bmp}.png" 2>/dev/null || true
done
grep -aE 'DXCAP|DXPART|Error|Unimplemented|Critical|Exit \(' "$run/engine.log" | head -60 || true
say "$run: $(printf '%s\n' $shots | grep -c . || true) shot(s)"

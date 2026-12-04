#!/usr/bin/env python3
"""A client for the Xbox 360's debug monitor, xbdm, over its text protocol on TCP 730.

The port's deploy, run and log steps go through it (port.sh); it needs nothing but Python 3.

    xbdm.py [--host H] info                       the console: name, kernel, drives, running title
    xbdm.py [--host H] ls <dir>                   a folder's entries
    xbdm.py [--host H] stat <path>                dir, or a file's size; exit 1 where none is
    xbdm.py [--host H] get [-r] <file> <local>    a file from the console; -r: a folder, whole
    xbdm.py [--host H] put [-r] <local> <file>    a file to the console, its folders made; -r: a
                                                  folder, whole
    xbdm.py [--host H] mkdir <dir>                a folder and its parents
    xbdm.py [--host H] rm [-r] <path>             a file, or a folder with -r
    xbdm.py [--host H] mv <path> <to>             a file or a folder renamed, on its drive
    xbdm.py [--host H] sync <local dir> <dir> [--only TOP]... [--exclude PATTERN]...
                                                  the folder made to match a local one (below)
    xbdm.py [--host H] launch <xex>               start a title, as the dashboard would
    xbdm.py [--host H] running                    the running title's path
    xbdm.py [--host H] wait <xex> [--timeout S]   until the title has started and ended
    xbdm.py [--host H] tail <file> [--while <xex>] [--from-start] [--start-timeout S]
                                                  print a log's new lines while the title runs;
                                                  an error if it has not started in S s (90)
    xbdm.py [--host H] shot <png>                 the kernel's front buffer, untiled: the dashboard,
                                                  a Vulkan title's frames, not xsdk's own present's

Paths on the console are xbdm's: a drive as it names it (Hdd:, Usb0:, ...) and backslashes;
slashes are taken too. The host is $DEVICE unless --host names one.

sync sends only the files whose MD5 differs from the manifest it left there last time
(.dx-manifest, beside them), each in place of the console's copy, which is deleted first and
kept nowhere. Every file sent is read back and compared. Nothing else on the console is
deleted: a file the local folder no longer holds stays. --only takes the local folder's top
folders named (each once), --exclude leaves out the files whose names match a shell pattern.
"""
import argparse
import contextlib
import fnmatch
import hashlib
import os
import socket
import struct
import sys
import time
import zlib

PORT = 730
MANIFEST = ".dx-manifest"
TIMEOUT = 15            # seconds a command's answer may take
RATE = 1 << 20          # bytes a second a file is given at the least, past TIMEOUT


class XbdmError(Exception):
    pass


def console_path(p):
    return p.replace("/", "\\")


def drive_and_rest(p):
    """A console path's drive (Hdd, Usb0, game, ...) and the rest after its colon."""
    drive, colon, rest = console_path(p).partition(":")
    return (drive, rest) if colon else ("", console_path(p))


class Xbdm:
    def __init__(self, host, timeout=TIMEOUT):
        self.host = host
        try:
            self.sock = socket.create_connection((host, PORT), timeout=timeout)
        except OSError as e:
            raise XbdmError(f"cannot reach xbdm on {host}:{PORT} ({e}) -- is the console on, with xbdm loaded?")
        self.file = self.sock.makefile("rb")
        hello = self.line()
        if not hello.startswith("201"):
            raise XbdmError(f"{host} answered {hello!r}, not xbdm's greeting")

    def close(self):
        try:
            self.sock.sendall(b"bye\r\n")
            self.line()
        except OSError:
            pass
        self.sock.close()

    def line(self):
        raw = self.file.readline()
        if not raw:
            raise XbdmError("xbdm closed the connection")
        return raw.decode("latin-1").rstrip("\r\n")

    def send(self, text):
        self.sock.sendall(text.encode("latin-1") + b"\r\n")

    def command(self, text):
        """One command: its status line, and the lines of a multiline answer."""
        self.send(text)
        status = self.line()
        lines = []
        if status.startswith("202"):
            while True:
                l = self.line()
                if l == ".":
                    break
                lines.append(l)
        elif not status.startswith(("200", "201", "203", "204")):
            raise XbdmError(f"{text.split()[0]}: {status}")
        return status, lines

    # ---- files -------------------------------------------------------------
    def dirlist(self, path):
        path = console_path(path).rstrip("\\") + "\\"
        _, lines = self.command(f'dirlist name="{path}"')
        return [parse_fields(l) for l in lines]

    def attributes(self, path):
        try:
            _, lines = self.command(f'getfileattributes name="{console_path(path)}"')
        except XbdmError as e:
            if "402" in str(e):
                return None
            raise
        return parse_fields(lines[0]) if lines else None

    def get(self, path):
        status, _ = self.command(f'getfile name="{console_path(path)}"')
        if not status.startswith("203"):
            raise XbdmError(f"getfile: {status}")
        size = struct.unpack("<I", self.read_exact(4))[0]
        with self.time_for(size):
            return self.read_exact(size)

    @contextlib.contextmanager
    def time_for(self, size):
        """The socket's timeout, for the while, one a file of size bytes has
        time for: a whole send is held to it (sendall), not each block."""
        was = self.sock.gettimeout()
        self.sock.settimeout(TIMEOUT + size / RATE)
        try:
            yield
        finally:
            self.sock.settimeout(was)

    def read_exact(self, n):
        chunks, left = [], n
        while left:
            c = self.file.read(min(left, 1 << 20))
            if not c:
                raise XbdmError("xbdm closed the connection mid-file")
            chunks.append(c)
            left -= len(c)
        return b"".join(chunks)

    def put(self, path, data):
        self.send(f'sendfile name="{console_path(path)}" length=0x{len(data):x}')
        status = self.line()
        if not status.startswith("204"):
            raise XbdmError(f"sendfile {path}: {status}")
        with self.time_for(len(data)):
            self.sock.sendall(data)
            status = self.line()
        if not status.startswith("200"):
            raise XbdmError(f"sendfile {path}: {status}")

    def mkdir(self, path):
        """The folder and its parents; one already there is fine."""
        path = console_path(path).rstrip("\\")
        drive, _, rest = path.partition("\\")
        cur = drive
        for part in [p for p in rest.split("\\") if p]:
            cur += "\\" + part
            try:
                self.command(f'mkdir name="{cur}"')
            except XbdmError as e:
                if "410" not in str(e):     # 410: it exists
                    raise

    def delete(self, path, recursive=False):
        path = console_path(path).rstrip("\\")
        # Never a drive's root, nor a folder straight under it: a path that
        # lost its last part (an empty name) would take everything there
        drive, rest = drive_and_rest(path)
        if recursive and (not drive or len([p for p in rest.split("\\") if p]) < 2):
            raise XbdmError(f"rm -r {path}: not a drive's root, nor a folder of fewer than two parts")
        a = self.attributes(path)
        if a is None:
            raise XbdmError(f"no {path} on the console")
        if "directory" in a:
            if not recursive:
                raise XbdmError(f"{path} is a folder (rm -r)")
            for e in self.dirlist(path):
                self.delete(path + "\\" + e["name"], True)
            self.command(f'delete name="{path}" dir')
        else:
            self.command(f'delete name="{path}"')

    def rename(self, old, new):
        self.command(f'rename name="{console_path(old)}" newname="{console_path(new)}"')

    # ---- titles ------------------------------------------------------------
    def running(self):
        _, lines = self.command("xbeinfo running")
        for l in lines:
            f = parse_fields(l)
            if "name" in f:
                return f["name"]
        return ""

    def launch(self, xex):
        xex = console_path(xex)
        folder = xex.rsplit("\\", 1)[0] + "\\"
        self.command(f'magicboot title="{xex}" directory="{folder}"')


def parse_fields(line):
    """key=value key="quoted value" flag ... as a dict, a bare flag mapping to True."""
    out, i, n = {}, 0, len(line)
    while i < n:
        while i < n and line[i] == " ":
            i += 1
        j = i
        while j < n and line[j] not in "= ":
            j += 1
        key = line[i:j]
        if j < n and line[j] == "=":
            j += 1
            if j < n and line[j] == '"':
                k = line.index('"', j + 1)
                out[key] = line[j + 1:k]
                j = k + 1
            else:
                k = j
                while k < n and line[k] != " ":
                    k += 1
                out[key] = line[j:k]
                j = k
        elif key:
            out[key] = True
        i = j
    return out


def size_of(fields):
    return (int(fields.get("sizehi", "0"), 16) << 32) | int(fields.get("sizelo", "0"), 16)


def md5(data):
    return hashlib.md5(data).hexdigest()


# ---- commands ----------------------------------------------------------------
def cmd_info(x, a):
    print("name     ", x.command("dbgname")[0][5:])
    _, lines = x.command("systeminfo")
    for l in lines:
        print("system   ", l)
    print("drives   ", " ".join(parse_fields(l)["drivename"] for l in x.command("drivelist")[1]))
    print("running  ", x.running())


def cmd_ls(x, a):
    for e in x.dirlist(a.path):
        kind = "dir " if "directory" in e else f"{size_of(e):>12}"
        print(f"{kind:>12}  {e['name']}")


def get_tree(x, path, local):
    """A file, or a folder with everything in it, from the console into local;
    the number of files and their bytes."""
    path = console_path(path).rstrip("\\")
    a = x.attributes(path)
    if a is None:
        raise XbdmError(f"no {path} on the console")
    if "directory" not in a:
        data = x.get(path)
        with open(local, "wb") as f:
            f.write(data)
        return 1, len(data)
    os.makedirs(local, exist_ok=True)
    files = size = 0
    for e in x.dirlist(path):
        n, b = get_tree(x, path + "\\" + e["name"], os.path.join(local, e["name"]))
        files += n
        size += b
    return files, size


def put_tree(x, local, path):
    """A file, or a folder with everything in it, onto the console at path;
    the number of files and their bytes."""
    path = console_path(path).rstrip("\\")
    if os.path.isdir(local):
        x.mkdir(path)
        files = size = 0
        for name in sorted(os.listdir(local)):
            if len(name) > 42:
                raise XbdmError(f"{os.path.join(local, name)}: FATX takes names of 42 characters at most")
            n, b = put_tree(x, os.path.join(local, name), path + "\\" + name)
            files += n
            size += b
        return files, size
    with open(local, "rb") as f:
        data = f.read()
    x.put(path, data)
    return 1, len(data)


def cmd_stat(x, a):
    attr = x.attributes(a.path)
    if attr is None:
        print(f"no {a.path} on the console", file=sys.stderr)
        sys.exit(1)
    print("dir" if "directory" in attr else size_of(attr))


def cmd_get(x, a):
    if a.r:
        files, size = get_tree(x, a.path, a.local)
        print(f"{a.path} -> {a.local} ({files} files, {size} bytes)", file=sys.stderr)
        return
    data = x.get(a.path)
    with open(a.local, "wb") as f:
        f.write(data)
    print(f"{a.path} -> {a.local} ({len(data)} bytes)", file=sys.stderr)


def cmd_put(x, a):
    folder = console_path(a.path).rstrip("\\").rsplit("\\", 1)[0]
    x.mkdir(folder)
    if a.r:
        files, size = put_tree(x, a.local, a.path)
        print(f"{a.local} -> {a.path} ({files} files, {size} bytes)", file=sys.stderr)
        return
    with open(a.local, "rb") as f:
        data = f.read()
    x.put(a.path, data)
    print(f"{a.local} -> {a.path} ({len(data)} bytes)", file=sys.stderr)


def cmd_mkdir(x, a):
    x.mkdir(a.path)


def cmd_rm(x, a):
    x.delete(a.path, a.r)


def cmd_mv(x, a):
    x.rename(a.path, a.to)


def cmd_sync(x, a):
    src, dst = a.local, console_path(a.path).rstrip("\\")
    files = []
    for root, _, names in os.walk(src):
        for n in names:
            if any(fnmatch.fnmatch(n, pat) for pat in a.exclude):
                continue
            rel = os.path.relpath(os.path.join(root, n), src)
            if a.only and rel.split(os.sep)[0] not in a.only:
                continue
            files.append(rel)
    files.sort()
    if not files:
        raise XbdmError(f"nothing to send in {src}")
    for f in files:
        for part in f.split(os.sep):
            if len(part) > 42:
                raise XbdmError(f"{f}: FATX takes names of 42 characters at most")
    local = {}
    for f in files:
        with open(os.path.join(src, f), "rb") as fh:
            local[f] = md5(fh.read())
    x.mkdir(dst)
    there = {}
    if x.attributes(dst + "\\" + MANIFEST) is not None:
        for l in x.get(dst + "\\" + MANIFEST).decode().splitlines():
            s, _, f = l.partition("  ")
            there[f] = s
    # A file the manifest names but the console lacks, or holds at another
    # size than was sent, is sent again.
    changed = []
    for f in files:
        remote = dst + "\\" + f.replace(os.sep, "\\")
        attr = x.attributes(remote)
        if (there.get(f) != local[f] or attr is None
                or size_of(attr) != os.path.getsize(os.path.join(src, f))):
            changed.append(f)
    if not changed:
        print(f"the console already has this build ({len(files)} files)", file=sys.stderr)
        return
    for f in changed:
        remote = dst + "\\" + f.replace(os.sep, "\\")
        with open(os.path.join(src, f), "rb") as fh:
            data = fh.read()
        # The console's copy deleted first: a longer one is not left for
        # sendfile to write over
        if x.attributes(remote) is not None:
            x.delete(remote)
        x.mkdir(remote.rsplit("\\", 1)[0])
        x.put(remote, data)
        if md5(x.get(remote)) != local[f]:
            raise XbdmError(f"{remote} reads back other than it was sent")
    manifest = "".join(f"{local[f]}  {f}\n" for f in files).encode()
    x.put(dst + "\\" + MANIFEST, manifest)
    print(f"sent and verified {len(changed)} of {len(files)} files: {' '.join(changed)}", file=sys.stderr)


def cmd_launch(x, a):
    x.launch(a.xex)
    print(f"launched {a.xex}", file=sys.stderr)


def tiled_offset(x, y, width, log_bpp):
    """The pixel at (x, y) of a surface Xenos keeps in its 2D tiled layout, as
    the offset of its texel in the surface's memory: tiles of 32x32, each a
    swizzle of 8x8 micro-tiles and banks, as emulators document the layout
    (XGAddress2DTiledOffset); width in texels, log_bpp the texel's bytes'
    log2."""
    aligned = (width + 31) & ~31
    macro = ((x >> 5) + (y >> 5) * (aligned >> 5)) << (log_bpp + 7)
    micro = ((x & 7) + ((y & 6) << 2)) << log_bpp
    offset = macro + ((micro & ~15) << 1) + (micro & 15) + ((y & 8) << (3 + log_bpp)) + ((y & 1) << 4)
    return (((offset & ~511) << 3) + ((offset & 448) << 2) + (offset & 63) + ((y & 16) << 7)
            + (((((y & 8) >> 2) + (x >> 3)) & 3) << 6)) >> log_bpp


def write_png(path, width, height, rows):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)
    raw = b"".join(b"\0" + r for r in rows)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(raw, 6)))
        f.write(chunk(b"IEND", b""))


def cmd_shot(x, a):
    """The front buffer xbdm hands over: tiled 32-bit texels, each B, G, R, A
    as memory holds them (the parameters' format k_8_8_8_8), untiled into a
    PNG of the frame's size. It is the kernel's front buffer: vulkan4xenon's
    swapchain presents there, at 1280x720; xsdk's own present (the software
    device's frames, the server's screen) does not, and the kernel's 640x480
    buffer is read, black or torn. The engine's own shot takes either."""
    status, _ = x.command("screenshot")
    if not status.startswith("203"):
        raise XbdmError(f"screenshot: {status}")
    params = parse_fields(x.line().replace(",", ""))
    width, height = int(params["width"], 16), int(params["height"], 16)
    pitch, size = int(params["pitch"], 16), int(params["framebuffersize"], 16)
    data = x.read_exact(size)
    texels = pitch // 4
    rows = []
    for y in range(height):
        row = bytearray(width * 3)
        for px in range(width):
            o = tiled_offset(px, y, texels, 2) * 4
            row[px * 3:px * 3 + 3] = (data[o + 2], data[o + 1], data[o])
        rows.append(bytes(row))
    write_png(a.local, width, height, rows)
    print(f"{a.local}: {width}x{height}, the console's output {int(params['sw'], 16)}x{int(params['sh'], 16)}",
          file=sys.stderr)


def cmd_running(x, a):
    print(x.running())


def same_title(running, xex):
    """Whether xbeinfo's running title, which it names by the kernel's
    device (\\Device\\Harddisk0\\Partition1\\..., \\Device\\Mass0\\...), is
    the xex: the path after the drive the same, whatever the drive's name."""
    _, rest = drive_and_rest(xex)
    run = console_path(running).lower()
    return bool(rest) and (run == console_path(xex).lower() or run.endswith(rest.lower()))


def cmd_wait(x, a):
    """Until the title is seen running and then not; its end is what returns."""
    deadline = time.time() + a.timeout
    seen = False
    while time.time() < deadline:
        try:
            now = Xbdm(x.host).running()
        except XbdmError:
            now = None                      # between titles xbdm may not answer
        if now is not None:
            if same_title(now, a.xex):
                seen = True
            elif seen:
                print(f"{a.xex} ended; running: {now}", file=sys.stderr)
                return
        time.sleep(1)
    raise XbdmError(f"{a.xex} {'still runs' if seen else 'never started'} after {a.timeout} s")


def cmd_tail(x, a):
    """A log's lines as they come: the file read whole each time (xsdk's log
    reserves its space up front, so its size says nothing), zeros past its end
    dropped. With --while, until that title has ended, then once more."""
    printed = 0
    if not a.from_start:
        try:
            printed = len(x.get(a.path).rstrip(b"\0"))
        except XbdmError:
            printed = 0
    seen = False
    start_by = time.time() + a.start_timeout
    while True:
        try:
            c = Xbdm(x.host)
            data = c.get(a.path).rstrip(b"\0") if c.attributes(a.path) is not None else b""
            now = c.running()
            c.close()
        except XbdmError:
            data, now = None, None
        if data is not None:
            if len(data) < printed:
                printed = 0                 # a new log: the title started again
            if len(data) > printed:
                sys.stdout.write(data[printed:].decode("utf-8", "replace"))
                sys.stdout.flush()
                printed = len(data)
        if a.while_xex and now is not None:
            if same_title(now, a.while_xex):
                seen = True
            elif seen:
                return
        if a.while_xex and not seen and time.time() > start_by:
            raise XbdmError(f"{a.while_xex} not running {a.start_timeout} s after; running: {now or 'nothing xbdm answers for'}")
        time.sleep(a.interval)


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("--host", default=os.environ.get("DEVICE"))
    sub = p.add_subparsers(dest="cmd", required=True)
    sub.add_parser("info").set_defaults(func=cmd_info)
    s = sub.add_parser("ls"); s.add_argument("path"); s.set_defaults(func=cmd_ls)
    s = sub.add_parser("stat"); s.add_argument("path"); s.set_defaults(func=cmd_stat)
    s = sub.add_parser("get"); s.add_argument("-r", action="store_true"); s.add_argument("path")
    s.add_argument("local"); s.set_defaults(func=cmd_get)
    s = sub.add_parser("put"); s.add_argument("-r", action="store_true"); s.add_argument("local")
    s.add_argument("path"); s.set_defaults(func=cmd_put)
    s = sub.add_parser("mkdir"); s.add_argument("path"); s.set_defaults(func=cmd_mkdir)
    s = sub.add_parser("rm"); s.add_argument("-r", action="store_true"); s.add_argument("path")
    s.set_defaults(func=cmd_rm)
    s = sub.add_parser("mv"); s.add_argument("path"); s.add_argument("to"); s.set_defaults(func=cmd_mv)
    s = sub.add_parser("sync"); s.add_argument("local"); s.add_argument("path")
    s.add_argument("--only", action="append", default=[]); s.add_argument("--exclude", action="append", default=[])
    s.set_defaults(func=cmd_sync)
    s = sub.add_parser("launch"); s.add_argument("xex"); s.set_defaults(func=cmd_launch)
    sub.add_parser("running").set_defaults(func=cmd_running)
    s = sub.add_parser("shot"); s.add_argument("local"); s.set_defaults(func=cmd_shot)
    s = sub.add_parser("wait"); s.add_argument("xex"); s.add_argument("--timeout", type=int, default=600)
    s.set_defaults(func=cmd_wait)
    s = sub.add_parser("tail"); s.add_argument("path"); s.add_argument("--while", dest="while_xex")
    s.add_argument("--from-start", action="store_true"); s.add_argument("--interval", type=float, default=1.0)
    s.add_argument("--start-timeout", type=int, default=90)
    s.set_defaults(func=cmd_tail)
    a = p.parse_args()
    if not a.host:
        p.error("which console? --host, or DEVICE in the environment")
    try:
        x = Xbdm(a.host)
        try:
            a.func(x, a)
        finally:
            x.close()
    except XbdmError as e:
        print(f"xbdm: {e}", file=sys.stderr)
        sys.exit(1)
    except (OSError, UnicodeError) as e:
        # A socket that timed out or was reset, a local file not there, a
        # name xbdm's latin-1 cannot carry: one line, not a traceback
        print(f"xbdm: {a.cmd}: {e.__class__.__name__}: {e}", file=sys.stderr)
        sys.exit(1)
    except KeyboardInterrupt:
        sys.exit(130)


if __name__ == "__main__":
    main()

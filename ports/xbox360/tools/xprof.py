#!/usr/bin/env python3
"""A sampling profiler of the engine's title on the Xbox 360, over xbdm (xbdm.py beside it).

    xprof.py sample <host> <seconds> <samples> [--stack-bytes N] [--method stop|suspend]
    xprof.py report <elf> <nm> <samples> [--self N] [--inclusive N]

sample: the engine's thread -- the title's thread with the largest stack, the scripts' 16 MB --
stopped as a debugger breaks the title (or that thread alone suspended), its IAR, LR and a stretch
of its stack read, then let go, again and again for <seconds>; each sample's return addresses, by
the PowerPC back chain from its stack pointer, written to <samples> a line each. The IAR of a
stopped thread is the kernel's, never the title's, so where the time is comes from its callers.

report: each sample's chain checked against the ELF's calls, from its outermost frame inward: a
frame kept while the instruction before its caller's return address is a bl to its function, or
an indirect call (bctrl, blrl); the first that fails, and everything inside it, dropped as words
of the kernel's frames that the walk took for the title's. An address is the title's code from
its first function to the first data after its last, not to its executable segment's end, which
takes the data in. Prints the innermost frame kept ("own", the function the thread was in or the
caller of a leaf it was in) and every frame kept ("inclusive"), each as the share of the
samples. <nm> is the toolchain's nm, which names the ELF's functions.
"""
import argparse
import bisect
import collections
import importlib.util
import os
import struct
import subprocess
import sys
import time


def xbdm_module():
    here = os.path.dirname(os.path.abspath(__file__))
    spec = importlib.util.spec_from_file_location("xbdm", os.path.join(here, "xbdm.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def value(text):
    """A context register as xbdm gives it: 0x... or a quadword's 0q..., its low word."""
    text = text.strip()
    if text.startswith("0q"):
        return int(text[2:], 16) & 0xFFFFFFFF
    return int(text, 16) & 0xFFFFFFFF


def sample(a):
    xbdm = xbdm_module()
    x = xbdm.Xbdm(a.host)
    _, lines = x.command("threads")
    best, best_size = None, 0
    for t in [int(l.strip()) & 0xFFFFFFFF for l in lines if l.strip()]:
        if (t >> 24) != 0xF9:   # the title's threads
            continue
        _, info = x.command(f"threadinfo thread=0x{t:08x}")
        f = xbdm.parse_fields(" ".join(info))
        size = int(f["base"], 16) - int(f["limit"], 16)
        if size > best_size:
            best, best_size = t, size
    if best is None:
        sys.exit("no title's thread: is the engine running?")
    print(f"engine thread 0x{best:08x}, stack {best_size >> 20} MB", flush=True)

    chains = []
    started = time.time()
    while time.time() < started + a.seconds:
        x.command("stop" if a.method == "stop" else f"suspend thread=0x{best:08x}")
        try:
            _, ctx = x.command(f"getcontext thread=0x{best:08x} control int")
            f = xbdm.parse_fields(" ".join(ctx))
            iar, lr, r1 = value(f["Iar"]), value(f["Lr"]), value(f["Gpr1"])
            _, mem = x.command(f"getmem addr=0x{r1:08x} length=0x{a.stack_bytes:x}")
        finally:
            x.command("go" if a.method == "stop" else f"resume thread=0x{best:08x}")
        data = bytes.fromhex("".join(m.strip().replace("?", "0") for m in mem))
        chain = [iar, lr]
        frame = r1
        for _ in range(200):
            off = frame - r1
            if off < 0 or off + 4 > len(data):
                break
            prev = int.from_bytes(data[off:off + 4], "big")
            if prev <= frame:
                break
            poff = prev - r1
            if poff + 8 > len(data):
                break
            chain.append(int.from_bytes(data[poff + 4:poff + 8], "big"))
            frame = prev
        chains.append(chain)
    took = time.time() - started
    with open(a.samples, "w") as f:
        for chain in chains:
            f.write(" ".join(f"{c:08x}" for c in chain) + "\n")
    print(f"{len(chains)} samples in {took:.1f} s ({len(chains) / took:.1f} a second): {a.samples}")


def report(a):
    data = open(a.elf, "rb").read()
    # A 32-bit big-endian ELF's loadable segments; the text, its executable one
    phoff, = struct.unpack(">I", data[28:32])
    phentsize, phnum = struct.unpack(">HH", data[42:46])
    segments, text = [], None
    for i in range(phnum):
        p = data[phoff + i * phentsize: phoff + (i + 1) * phentsize]
        ptype, offset, vaddr, _, filesz, _, flags = struct.unpack(">IIIIIII", p[:28])
        if ptype == 1:
            segments.append((vaddr, filesz, offset))
            if flags & 1 and text is None:
                text = (vaddr, vaddr + filesz)
    if text is None:
        sys.exit(f"{a.elf}: no executable segment")

    def word(addr):
        for vaddr, size, offset in segments:
            if vaddr <= addr < vaddr + size - 3:
                return struct.unpack(">I", data[offset + addr - vaddr: offset + addr - vaddr + 4])[0]
        return None

    out = subprocess.run([a.nm, "-n", "-C", a.elf], capture_output=True, text=True, check=True).stdout
    addrs, names, others = [], [], []
    for line in out.splitlines():
        p = line.split(" ", 2)
        if len(p) != 3:
            continue
        if p[1] in "TtWw":
            addrs.append(int(p[0], 16))
            names.append(p[2])
        else:
            others.append(int(p[0], 16))
    # The code ends where the first of the data after its last function
    # begins: the executable segment goes on into the data (.init_array, the
    # vtables), whose words on a stack would be taken for that last function
    after = [o for o in others if o > addrs[-1]]
    if after:
        text = (text[0], min(text[1], min(after)))
    # and begins at its first function: an address below it has none
    text = (max(text[0], addrs[0]), text[1])

    def func(addr):
        return bisect.bisect_right(addrs, addr) - 1

    def calls(ra, callee):
        """Whether the instruction before return address ra calls function callee."""
        w = word(ra - 4)
        if w is None:
            return False
        if w in (0x4E800421, 0x4E800021):   # bctrl, blrl
            return True
        if (w & 0xFC000003) == 0x48000001:  # bl
            li = w & 0x03FFFFFC
            if li & 0x02000000:
                li -= 0x04000000
            target = func((ra - 4 + li) & 0xFFFFFFFF)
            return target == callee or (target >= 0 and names[target] == names[callee])
        return False

    own, inclusive = collections.Counter(), collections.Counter()
    n = 0
    for line in open(a.samples):
        user = [c for c in (int(w, 16) for w in line.split()) if text[0] <= c < text[1]]
        if not user:
            continue
        user.reverse()   # the outermost first
        kept = [user[0]]
        for ra in user[1:]:
            if calls(kept[-1], func(ra)):
                kept.append(ra)
            else:
                break
        n += 1
        kept_names = [names[func(c)] for c in kept]
        own[kept_names[-1]] += 1
        for name in set(kept_names):
            inclusive[name] += 1
    if not n:
        sys.exit(f"{a.samples}: no sample in the title's text")

    def short(s):
        return s if len(s) < 130 else s[:127] + "..."

    print(f"{n} samples")
    print("\n== own (the innermost frame that checks out: the function the thread was in, or its caller):")
    for k, c in own.most_common(a.self):
        print(f"{100 * c / n:5.1f}%  {short(k)}")
    print("\n== inclusive:")
    for k, c in inclusive.most_common(a.inclusive):
        print(f"{100 * c / n:5.1f}%  {short(k)}")


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = p.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("sample")
    s.add_argument("host")
    s.add_argument("seconds", type=float)
    s.add_argument("samples")
    s.add_argument("--stack-bytes", type=lambda v: int(v, 0), default=0x6000)
    s.add_argument("--method", choices=["stop", "suspend"], default="stop",
                   help="stop the title as a debugger breaks it, or suspend the engine's thread alone")
    s.set_defaults(func=sample)
    r = sub.add_parser("report")
    r.add_argument("elf")
    r.add_argument("nm")
    r.add_argument("samples")
    r.add_argument("--self", type=int, default=30)
    r.add_argument("--inclusive", type=int, default=60)
    r.set_defaults(func=report)
    a = p.parse_args()
    a.func(a)


if __name__ == "__main__":
    main()

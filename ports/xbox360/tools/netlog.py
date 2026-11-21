#!/usr/bin/env python3
"""The PC's end of the title's network log and of the Vulkan device's heartbeat, on UDP.

    netlog.py [--port P] [--out DIR] [--quiet]

A title with net_log.txt beside its .xex, holding this PC's address and a port
("192.168.1.122 7371"), sends each line of its log there as it writes it, one UDP datagram,
its 32-bit sequence number first (xsdk's log). The engine's trace (DXE_VK_TRACE, set by a word
--env=DXE_VK_TRACE=1 in DXEngine.args) also sends a heartbeat every 100 ms to the port after,
in the same form, with the trace's line count and the title's free memory: its log stopping
while the beats go on is the engine stuck, both stopping the whole console, whose last steps
are then here, where the log's file on its disk loses them.

Each datagram is written as it arrives, with the PC's time: '<unix time> <port> <sequence>
<text>', a file a run in DIR (netlog by default), a run starting where the log's sequence goes
back to 0. Lines also print as they come unless --quiet; a sequence that skips is noted. Runs
until stopped.
"""
import argparse
import pathlib
import select
import socket
import struct
import sys
import time

SEQUENCE_BYTES = 4
DATAGRAM_BYTES = 2048


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--port", type=int, default=7371, help="the log's port, 7371 by default; the heartbeat's is the next")
    parser.add_argument("--out", type=pathlib.Path, default=pathlib.Path("netlog"), help="the folder the runs go to")
    parser.add_argument("--quiet", action="store_true", help="write the runs alone, printing nothing")
    arguments = parser.parse_args()
    arguments.out.mkdir(parents=True, exist_ok=True)
    sockets = {}
    for port in (arguments.port, arguments.port + 1):
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.bind(("", port))
        sockets[s] = port
    print(f"netlog: listening on UDP {arguments.port} and {arguments.port + 1}, runs into {arguments.out}", flush=True)
    run = None
    expected = {}
    try:
        while True:
            ready, _, _ = select.select(list(sockets), [], [], 1.0)
            for s in ready:
                data, (host, _) = s.recvfrom(DATAGRAM_BYTES)
                if len(data) < SEQUENCE_BYTES:
                    continue
                port = sockets[s]
                (sequence,) = struct.unpack(">I", data[:SEQUENCE_BYTES])
                text = data[SEQUENCE_BYTES:].decode("utf-8", "replace").rstrip("\n")
                if port == arguments.port and (run is None or sequence == 0):
                    if run:
                        run.close()
                    stem = time.strftime(f"%Y%m%d-%H%M%S-{host}")
                    path = arguments.out / f"{stem}.log"
                    again = 1
                    while path.exists():
                        path = arguments.out / f"{stem}-{again}.log"
                        again += 1
                    run = path.open("w", buffering=1)
                    expected = {}
                    print(f"netlog: a run from {host}, into {path}", flush=True)
                if run is None:
                    continue
                if port in expected and sequence > expected[port]:
                    run.write(f"{time.time():.3f} {port} - {sequence - expected[port]} never came\n")
                expected[port] = sequence + 1
                run.write(f"{time.time():.3f} {port} {sequence} {text}\n")
                if not arguments.quiet:
                    print(text if port == arguments.port else f"  [{text}]", flush=True)
    except KeyboardInterrupt:
        pass
    if run:
        run.close()


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""
            ***OLD RETRO CODE***
Laptop-side sender for the tank's UDP link. Stage 1 stand-in for the controller Pico.

The tank runs its own access point, so the laptop has to JOIN that network first. Look for the SSID the sketch prints at boot ("tank-pico" unless it was changed) and the IP it prints with it. Windows will warn that the network has no internet. That is correct and expected.

The packets are the same text the Serial Monitor takes, so anything that works when typed works when sent. This script does not listen, so the replies the tank sends now go nowhere. The tank also prints what it did on USB serial.

USAGE
    python3 send_udp.py [ip] [port]

Then type commands, one per line:

    t 60 -60            spin in place
    l 40                left track only
    c                   coast
    hold 3 t 50 50      stream "t 50 50" at 50Hz for 3 seconds, then coast

`hold` is the one thing that is not a raw command. A single packet only moves the tank for about 300ms, because the sketch drops to its short dead-man timeout as soon as a packet arrives and then hears nothing more. `hold` keeps the stream alive, which is what the controller Pico will do continuously once stage 3 is done.
"""

import socket
import sys
import time

DEFAULT_IP = "192.168.42.1"  # what the core usually hands softAP. Confirm against the banner.
DEFAULT_PORT = 4210

RATE_HZ = 50


def main():
    ip = sys.argv[1] if len(sys.argv) > 1 else DEFAULT_IP
    port = int(sys.argv[2]) if len(sys.argv) > 2 else DEFAULT_PORT

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    print(f"sending to {ip}:{port}. Ctrl-C to quit.")

    try:
        for line in sys.stdin:
            line = line.strip()
            if not line:
                continue

            if line.startswith("hold "):
                send_hold(sock, ip, port, line)
            else:
                sock.sendto(line.encode(), (ip, port))
                print(f"  -> {line}")
    except KeyboardInterrupt:
        pass
    finally:
        # Never walk away with the tracks live.
        sock.sendto(b"c", (ip, port))
        print("\nsent c (coast)")


def send_hold(sock, ip, port, line):
    """hold <seconds> <command>"""
    parts = line.split(maxsplit=2)

    if len(parts) < 3:
        print("  usage: hold <seconds> <command>")
        return

    try:
        seconds = float(parts[1])
    except ValueError:
        print("  usage: hold <seconds> <command>")
        return

    cmd = parts[2].encode()
    gap = 1.0 / RATE_HZ
    end = time.monotonic() + seconds
    count = 0

    while time.monotonic() < end:
        sock.sendto(cmd, (ip, port))
        count += 1
        time.sleep(gap)

    sock.sendto(b"c", (ip, port))
    print(f"  -> {parts[2]} x{count} over {seconds}s, then c")


if __name__ == "__main__":
    main()

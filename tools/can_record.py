#!/usr/bin/env python3
"""Records the CAN frames the board streams over its console (APP_CAN_LOG = 1)
into a candump log file; log text lines are shown on the screen meanwhile.

    python tools/can_record.py COM5 -o drive.log [--baud 2000000] [--seconds 60]
    <simulator> | python tools/can_record.py - -o drive.log

The board writes frames as candump lines, "(sec.usec) can0 ID#DATA", in
between its normal log lines; every line starting with "(" goes to the
file, everything else to the screen. The file is what can-utils (canplayer,
cansniffer), python-can, SavvyCAN, tools/can_log2c.py and the simulator's
SIM_CAN_REPLAY read.

Reading a serial port needs pyserial (pip install pyserial); reading
standard input ("-") needs nothing beyond the standard library.
Stop with Ctrl+C.
"""
import argparse
import sys
import time


def open_input(name, baud):
    if name == "-":
        return sys.stdin.buffer, None
    try:
        import serial  # pyserial
    except ImportError:
        sys.exit("pyserial is needed to read a serial port: pip install pyserial")
    port = serial.Serial(name, baud, timeout=0.2)
    return port, port


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("port", help='serial port (COM5, /dev/ttyACM0) or "-" for standard input')
    ap.add_argument("-o", "--output", required=True, help="candump log file to write")
    ap.add_argument("--baud", type=int, default=115200, help="console baud rate (APP_CONSOLE_BAUDRATE)")
    ap.add_argument("--seconds", type=float, default=0.0, help="stop after this long (0 = until Ctrl+C)")
    ap.add_argument("--quiet", action="store_true", help="do not show the log lines")
    args = ap.parse_args()

    stream, port = open_input(args.port, args.baud)
    frames = 0
    bad = 0
    start = time.monotonic()
    pending = b""
    try:
        with open(args.output, "w", encoding="ascii", newline="\n") as out:
            while args.seconds <= 0 or time.monotonic() - start < args.seconds:
                chunk = port.read(4096) if port is not None else stream.readline()
                if not chunk:
                    if port is None:
                        break  # end of standard input
                    continue
                pending += chunk
                *lines, pending = pending.split(b"\n")
                for raw in lines:
                    line = raw.decode("ascii", errors="replace").strip()
                    if line.startswith("("):
                        if "#" in line and ")" in line:
                            out.write(line + "\n")
                            frames += 1
                        else:
                            bad += 1  # cut by the console (dropped bytes)
                    elif line and not args.quiet:
                        print(line, flush=True)
    except KeyboardInterrupt:
        pass
    finally:
        if port is not None:
            port.close()
    secs = time.monotonic() - start
    print("%d frames in %.1f s (%.0f/s) -> %s%s"
          % (frames, secs, frames / secs if secs > 0 else 0, args.output,
             ", %d damaged lines skipped" % bad if bad else ""), file=sys.stderr)


if __name__ == "__main__":
    main()

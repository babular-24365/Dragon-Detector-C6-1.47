#!/usr/bin/env python3
"""Set the clock of a Dragon Detector board over USB serial (for boards the web flasher cannot sync).

Sends:  time <utc-epoch>   ->  TIME_OK
        clock offset <min> ->  CLOCK_OK     (minutes from UTC; your computer's current offset is used)
then prints  clock status.

Usage:   python set_clock_serial.py PORT
Example: ~/.platformio/penv/bin/python tools/set_clock_serial.py /dev/ttyACM1

The board keeps the time only while powered; set it again after a full power loss.
Close the serial monitor first.
"""
import re
import sys
import time


def run(ser, now=None, offset_min=None, log=print):
    now = int(time.time() if now is None else now)
    if offset_min is None:
        offset_min = -(time.altzone if time.daylight and time.localtime().tm_isdst > 0 else time.timezone) // 60
    buf = b""

    def ask(cmd, pattern, timeout=3):
        nonlocal buf
        ser.write(cmd.encode() + b"\n")
        deadline = time.time() + timeout
        while time.time() < deadline:
            buf += ser.read(256)
            while b"\n" in buf:
                line, buf = buf.split(b"\n", 1)
                text = line.decode("ascii", "replace").strip()
                if re.search(pattern, text):
                    return text
        raise TimeoutError("no reply to '%s' matching %s" % (cmd, pattern))

    ser.write(b"\n")
    time.sleep(0.4)
    ser.reset_input_buffer()
    for attempt in range(3):
        try:
            log("Board says: " + ask("badge info", r"BADGE_INFO"))
            break
        except TimeoutError:
            if attempt == 2:
                raise
            log("No answer yet, trying again...")
    ask("time %d" % now, r"TIME_OK|TIME_ERROR")
    ask("clock offset %d" % offset_min, r"CLOCK_OK|CLOCK_ERROR")
    log("Board says: " + ask("clock status", r"CLOCK_STATUS"))
    log("Clock set (UTC offset %+d min)." % offset_min)


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    import serial

    ser = serial.Serial()
    ser.port, ser.baudrate, ser.timeout = argv[1], 115200, 0.2
    ser.dtr = False
    ser.rts = False
    ser.open()
    try:
        run(ser)
    except TimeoutError as e:
        print("FAILED: %s" % e)
        return 1
    finally:
        ser.close()
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

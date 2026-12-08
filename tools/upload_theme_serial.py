#!/usr/bin/env python3
"""Install a .ddtheme personal theme on a Dragon Detector board over USB serial.

For boards the web Theme Creator does not list (for example the waveshare_147b port).
Speaks the same USB protocol the firmware documents in docs/CUSTOM-THEME.md:
    theme upload <bytes> <crc32-hex>   ->  THEME_READY, then raw bytes, THEME_ACK <n> after each read, THEME_OK

Usage:   python upload_theme_serial.py PORT FILE.ddtheme
Example: ~/.platformio/penv/bin/python tools/upload_theme_serial.py /dev/ttyACM0 Babular_Theme.ddtheme

Close the serial monitor first (only one program can hold the port). Needs pyserial, which
PlatformIO's own Python already has.
"""
import re
import sys
import time
import zlib

THEME_BYTES = 102468
CHUNK = 512


class Reader:
    """Line reader that keeps unread lines between waits, so two replies that arrive in one USB read
    (for example THEME_ACK then THEME_OK) are never lost."""

    def __init__(self, ser):
        self.ser = ser
        self.buf = b""
        self.seen = ""

    def wait(self, patterns, timeout):
        """Return (match, line) for the first line matching a regex in patterns. Raises TimeoutError."""
        deadline = time.time() + timeout
        while True:
            while b"\n" in self.buf:
                line, self.buf = self.buf.split(b"\n", 1)
                text = line.decode("ascii", "replace").strip()
                if not text:
                    continue
                self.seen = (self.seen + text + "\n")[-400:]
                for p in patterns:
                    m = re.search(p, text)
                    if m:
                        return m, text
            if time.time() > deadline:
                raise TimeoutError("no reply matching %s; last output:\n%s" % (patterns, self.seen or "(nothing)"))
            self.buf += self.ser.read(256)


def run(ser, data, log=print):
    if len(data) != THEME_BYTES or data[:4] != b"DDT1":
        raise ValueError("not a DDT1 theme file of %d bytes (got %d bytes, starts %r)" % (THEME_BYTES, len(data), data[:4]))
    crc = zlib.crc32(data) & 0xFFFFFFFF

    # Only talk to a real Dragon Detector: it must answer 'badge info' first.
    # Linux's ModemManager probes new USB serial ports with junk text, which can leave half a line in the
    # board's input. Send a bare newline first to end that line, then ask again a few times if needed.
    rd = Reader(ser)
    for attempt in range(3):
        ser.write(b"\n")
        time.sleep(0.4)
        ser.reset_input_buffer()
        rd.buf = b""
        ser.write(b"badge info\n")
        try:
            _, line = rd.wait([r"BADGE_INFO"], 3)
            break
        except TimeoutError:
            if attempt == 2:
                raise
            log("No answer yet, trying again...")
    log("Board says: " + line)

    ser.write(b"theme upload %d %08x\n" % (THEME_BYTES, crc))
    m, line = rd.wait([r"THEME_READY", r"THEME_ERROR.*"], 6)
    if "ERROR" in line:
        raise RuntimeError(line)

    sent = 0
    acked = 0
    while sent < THEME_BYTES:
        ser.write(data[sent:sent + CHUNK])
        sent = min(sent + CHUNK, THEME_BYTES)
        deadline = time.time() + 6
        while acked < sent:
            if time.time() > deadline:
                raise TimeoutError("board stopped acknowledging at %d of %d bytes" % (acked, THEME_BYTES))
            m, line = rd.wait([r"THEME_ACK (\d+)", r"THEME_ERROR.*"], 6)
            if "ERROR" in line:
                raise RuntimeError(line)
            acked = max(acked, int(m.group(1)))
        if sent % (CHUNK * 40) < CHUNK:
            log("  sent %d / %d bytes" % (sent, THEME_BYTES))

    m, line = rd.wait([r"THEME_OK", r"THEME_ERROR.*"], 25)
    if "ERROR" in line:
        raise RuntimeError(line)
    ser.write(b"theme info\n")
    try:
        _, info = rd.wait([r"THEME_INFO.*"], 4)
        log("Board says: " + info)
    except TimeoutError:
        pass
    log("Theme installed.")


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 2
    import serial  # pyserial

    port, path = argv[1], argv[2]
    with open(path, "rb") as f:
        data = f.read()
    # Do not toggle DTR/RTS on open: on the S3's native USB that can reset the board.
    ser = serial.Serial()
    ser.port = port
    ser.baudrate = 115200
    ser.timeout = 0.2
    ser.dtr = False
    ser.rts = False
    ser.open()
    try:
        run(ser, data)
    except (TimeoutError, RuntimeError, ValueError) as e:
        print("FAILED: %s" % e)
        return 1
    finally:
        ser.close()
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

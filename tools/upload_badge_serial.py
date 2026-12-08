#!/usr/bin/env python3
"""Install a Badge Mode file (.ddb, made by make_badge_147b.py) on a Dragon Detector board over USB.

Speaks the firmware's own protocol:
    badge upload <bytes> <crc32-hex>  ->  BADGE_READY, raw bytes, BADGE_ACK <n> ..., BADGE_OK

Usage:   python upload_badge_serial.py PORT FILE.ddb
Example: ~/.platformio/penv/bin/python tools/upload_badge_serial.py /dev/ttyACM1 Babular_Badge.ddb
Close the serial monitor first. Needs pyserial (PlatformIO's Python has it).
"""
import re
import sys
import time
import zlib

EXPECTED = 8 + 240 * 320 * 2
CHUNK = 512


class Reader:
    def __init__(self, ser):
        self.ser, self.buf, self.seen = ser, b"", ""

    def wait(self, patterns, timeout):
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
    if len(data) != EXPECTED or data[:4] != b"DDB1" or data[4:8] != b"\xf0\x00\x40\x01":
        raise ValueError("not a 240x320 DDB1 badge file (got %d bytes, expected %d)" % (len(data), EXPECTED))
    crc = zlib.crc32(data) & 0xFFFFFFFF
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
    ser.write(b"badge upload %d %08x\n" % (len(data), crc))
    _, line = rd.wait([r"BADGE_READY", r"BADGE_ERROR.*"], 6)
    if "ERROR" in line:
        raise RuntimeError(line)
    sent = acked = 0
    while sent < len(data):
        ser.write(data[sent:sent + CHUNK])
        sent = min(sent + CHUNK, len(data))
        deadline = time.time() + 8
        while acked < sent:
            if time.time() > deadline:
                raise TimeoutError("board stopped acknowledging at %d of %d bytes" % (acked, len(data)))
            m, line = rd.wait([r"BADGE_ACK (\d+)", r"BADGE_ERROR.*", r"BADGE_TRANSFER.*"], 8)
            if "ERROR" in line or "TRANSFER" in line:
                raise RuntimeError(line)
            acked = max(acked, int(m.group(1)))
        if sent % (CHUNK * 40) < CHUNK:
            log("  sent %d / %d bytes" % (sent, len(data)))
    _, line = rd.wait([r"BADGE_OK", r"BADGE_ERROR.*", r"BADGE_TRANSFER.*"], 25)
    if "ERROR" in line or "TRANSFER" in line:
        raise RuntimeError(line)
    log("Badge installed. The board now shows it; hold the button to leave Badge Mode.")


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 2
    import serial

    with open(argv[2], "rb") as f:
        data = f.read()
    ser = serial.Serial()
    ser.port, ser.baudrate, ser.timeout = argv[1], 115200, 0.2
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

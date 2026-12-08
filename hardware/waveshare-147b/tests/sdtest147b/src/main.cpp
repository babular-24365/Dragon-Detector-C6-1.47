// Waveshare ESP32-S3-LCD-1.47B microSD test. UNTESTED.
// Pins from Waveshare's docs (SDMMC): CLK 14, CMD 15, D0 16, D1 18, D2 17, D3 21.
// Watch the serial monitor (115200). It tries 4-bit, then 1-bit, and reports what worked.
#include <Arduino.h>
#include <FS.h>
#include <SD_MMC.h>

static const int PIN_CLK = 14, PIN_CMD = 15, PIN_D0 = 16, PIN_D1 = 18, PIN_D2 = 17, PIN_D3 = 21;

static bool mountCard(bool oneBit) {
  SD_MMC.end();
  if (!SD_MMC.setPins(PIN_CLK, PIN_CMD, PIN_D0, PIN_D1, PIN_D2, PIN_D3)) {
    Serial.println("SDTEST setPins failed");
    return false;
  }
  // begin(mountpoint, mode1bit, format_if_mount_failed, freq_khz)
  bool ok = SD_MMC.begin("/sdcard", oneBit, false, 20000);
  Serial.printf("SDTEST mount %s-bit: %s\n", oneBit ? "1" : "4", ok ? "OK" : "FAILED");
  return ok;
}

static void listDir(const char* path, int depth) {
  File dir = SD_MMC.open(path);
  if (!dir || !dir.isDirectory()) return;
  for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
    Serial.printf("SDTEST %*s%s%s %u\n", depth * 2, "", f.name(), f.isDirectory() ? "/" : "", (unsigned)f.size());
    if (f.isDirectory() && depth < 2) listDir(f.path(), depth + 1);
  }
}

static void runTest() {
  Serial.println("SDTEST start");

  if (!mountCard(false) && !mountCard(true)) {
    Serial.println("SDTEST RESULT: card did not mount. Check: card inserted, FAT32, or pins differ.");
    return;
  }

  uint8_t type = SD_MMC.cardType();
  Serial.printf("SDTEST card type: %s\n", type == CARD_MMC ? "MMC" : type == CARD_SD ? "SDSC" : type == CARD_SDHC ? "SDHC/SDXC" : "unknown");
  Serial.printf("SDTEST card size: %llu MB, used %llu MB\n", SD_MMC.cardSize() / (1024ULL * 1024ULL), SD_MMC.usedBytes() / (1024ULL * 1024ULL));

  Serial.println("SDTEST root listing:");
  listDir("/", 0);

  // Write, read back, delete a small file to prove the card is writable.
  const char* path = "/sdtest147b.txt";
  File w = SD_MMC.open(path, FILE_WRITE);
  if (!w) {
    Serial.println("SDTEST RESULT: mounted but cannot write (card locked or read-only?)");
    return;
  }
  w.print("hello from the 1.47B");
  w.close();
  File r = SD_MMC.open(path);
  String back = r ? r.readString() : String("");
  if (r) r.close();
  SD_MMC.remove(path);
  Serial.printf("SDTEST write/read back: \"%s\" -> %s\n", back.c_str(), back == "hello from the 1.47B" ? "OK" : "MISMATCH");
  Serial.println("SDTEST RESULT: done");
}

void setup() { Serial.begin(115200); }

// Repeats every 8 seconds so the monitor can be opened at any time.
void loop() {
  delay(8000);
  runTest();
}

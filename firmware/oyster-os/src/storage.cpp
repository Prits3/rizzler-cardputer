#include "storage.h"

#include <LittleFS.h>
#include <SD.h>
#include <SPI.h>
#include <esp_partition.h>

namespace storage {

static bool flash_ = false, sd_ = false;
static const char *flashMsg_ = "not mounted";
constexpr int SD_SCK = 40, SD_MISO = 39, SD_MOSI = 14, SD_CS = 12;  // Cardputer / Cardputer-ADV microSD slot

static const char *mountFlash(bool &mounted) {
  mounted = LittleFS.begin(false);
  if (mounted) return "mounted";
  const esp_partition_t *p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
  if (!p) return "no storage partition";
  static uint8_t buf[1024];
  for (size_t off = 0; off < p->size; off += sizeof buf) {
    if (esp_partition_read(p, off, buf, sizeof buf) != ESP_OK) return "partition unreadable";
    for (size_t i = 0; i < sizeof buf; i++)
      if (buf[i] != 0xFF) return "not mounted (data kept; reset it in Settings > Storage)";
  }
  mounted = LittleFS.begin(true);  // completely blank: nothing to lose
  return mounted ? "formatted (was blank)" : "format failed";
}

static bool mountSd() {
  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  if (!SD.begin(SD_CS, SPI, 20000000)) return false;
  if (SD.cardType() == CARD_NONE) {
    SD.end();
    return false;
  }
  return true;
}

void begin() {
  flashMsg_ = mountFlash(flash_);
  sd_ = mountSd();
}

bool flashOk() { return flash_; }
bool sdOk() { return sd_; }
const char *flashStatus() { return flashMsg_; }

bool retrySd() {
  if (sd_) SD.end();
  sd_ = mountSd();
  return sd_;
}

bool formatFlash() {
  if (flash_) LittleFS.end();
  bool ok = LittleFS.format() && LittleFS.begin(false);
  flash_ = ok;
  flashMsg_ = ok ? "formatted by user" : "format failed";
  return ok;
}

FS *notesFs() {
  if (sd_) return &SD;
  if (flash_) return &LittleFS;
  return nullptr;
}
const char *notesLabel() { return sd_ ? "microSD" : flash_ ? "internal flash" : "none"; }
bool notesOnSd() { return sd_; }

uint64_t flashTotal() { return flash_ ? LittleFS.totalBytes() : 0; }
uint64_t flashUsed() { return flash_ ? LittleFS.usedBytes() : 0; }
uint64_t sdTotal() { return sd_ ? SD.totalBytes() : 0; }
uint64_t sdUsed() { return sd_ ? SD.usedBytes() : 0; }
const char *sdTypeName() {
  if (!sd_) return "none";
  switch (SD.cardType()) {
    case CARD_MMC: return "MMC";
    case CARD_SD: return "SD";
    case CARD_SDHC: return "SDHC";
    default: return "unknown";
  }
}

bool ensureDir(FS &fs, const String &path) {
  if (fs.exists(path)) return true;
  // create each level
  String cur;
  int i = 0;
  while (i < (int)path.length()) {
    int j = path.indexOf('/', i + 1);
    if (j < 0) j = path.length();
    cur = path.substring(0, j);
    if (cur.length() && !fs.exists(cur) && !fs.mkdir(cur)) return false;
    i = j;
  }
  return fs.exists(path);
}

bool writeFile(FS &fs, const String &path, const String &data, String &err) {
  String tmp = path + ".tmp";
  fs.remove(tmp);
  File f = fs.open(tmp, "w");
  if (!f) { err = "cannot create file (card missing or full?)"; return false; }
  size_t n = f.print(data);
  f.flush();
  f.close();
  if (n != data.length()) { fs.remove(tmp); err = "short write (storage full?)"; return false; }
  File v = fs.open(tmp, "r");
  bool good = v && (size_t)v.size() == data.length();
  if (v) v.close();
  if (!good) { fs.remove(tmp); err = "verify failed"; return false; }
  fs.remove(path);
  if (!fs.rename(tmp, path)) { fs.remove(tmp); err = "rename failed"; return false; }
  return true;
}

bool readFile(FS &fs, const String &path, String &out, size_t maxBytes) {
  File f = fs.open(path, "r");
  if (!f || f.isDirectory()) return false;
  out = "";
  out.reserve(min((size_t)f.size(), maxBytes));
  while (f.available() && out.length() < maxBytes) out += (char)f.read();
  f.close();
  return true;
}

}  // namespace storage

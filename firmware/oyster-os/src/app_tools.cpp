// Tools: real readings from this device and the air around it (header tag LIVE). Nothing here is simulated.
#include <WiFi.h>
#include <WiFiClient.h>
#include <esp_wifi.h>

#include <algorithm>
#include <vector>

#include "app.h"
#include "devconsole.h"
#include "prefs.h"
#include "storage.h"
#include "textutil.h"

namespace {

void wifiOff() {
  WiFi.scanDelete();
  WiFi.disconnect(true, false);
  WiFi.mode(WIFI_OFF);
}

const char *encName(wifi_auth_mode_t m) {
  switch (m) {
    case WIFI_AUTH_OPEN: return "OPEN";
    case WIFI_AUTH_WEP: return "WEP";
    case WIFI_AUTH_WPA_PSK: return "WPA";
    case WIFI_AUTH_WPA2_PSK: return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK: return "WPA/2";
    case WIFI_AUTH_WPA2_ENTERPRISE: return "WPA2-E";
    case WIFI_AUTH_WPA3_PSK: return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA2/3";
    default: return "other";
  }
}

const char *encAdvice(wifi_auth_mode_t m) {
  switch (m) {
    case WIFI_AUTH_OPEN: return "Open network: nothing is encrypted, so others nearby can read what is not protected by HTTPS. Avoid sensitive logins.";
    case WIFI_AUTH_WEP: return "WEP is broken and can be cracked in minutes. Avoid it.";
    case WIFI_AUTH_WPA_PSK: return "Old WPA (TKIP). Prefer WPA2 or WPA3.";
    case WIFI_AUTH_WPA2_ENTERPRISE: return "Enterprise Wi-Fi: each person signs in with an account.";
    case WIFI_AUTH_WPA3_PSK:
    case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA3 is the newest standard. Good.";
    default: return "WPA2 is fine with a long, unique passphrase.";
  }
}

int bars(int rssi) { return rssi >= -55 ? 4 : rssi >= -65 ? 3 : rssi >= -75 ? 2 : rssi >= -85 ? 1 : 0; }

void drawBars(int x, int y, int n) {
  for (int i = 0; i < 4; i++) {
    int h = 3 + i * 2;
    ui::cv.fillRect(x + i * 3, y + 8 - h, 2, h, i < n ? ui::ACC : ui::LINE);
  }
}

String two(unsigned v) { return v < 10 ? "0" + String(v) : String(v); }

String sizeText(uint64_t b) {
  if (b >= 1024ull * 1024 * 1024) return String((double)b / (1024.0 * 1024 * 1024), 1) + " GB";
  if (b >= 1024ull * 1024) return String((double)b / (1024.0 * 1024), 1) + " MB";
  return String((unsigned long)(b / 1024)) + " KB";
}

// ---- Wi-Fi survey -----------------------------------------------------------------------------------------------------------------

struct Ap {
  String ssid, bssid;
  int rssi, ch;
  wifi_auth_mode_t enc;
};

void apDetails(const Ap &a) {
  ui::setScreen("wifi-detail");
  String s;
  s += String("Name:    ") + (a.ssid.length() ? a.ssid : String("(hidden)")) + "\n";
  s += "BSSID:   " + a.bssid + "\n";
  s += String("Signal:  ") + a.rssi + " dBm (" + (bars(a.rssi) >= 3 ? "strong" : bars(a.rssi) == 2 ? "fair" : "weak") + ")\n";
  s += String("Channel: ") + a.ch + " (2.4 GHz)\n";
  s += String("Security: ") + encName(a.enc) + "\n\n";
  s += encAdvice(a.enc);
  ui::message("NETWORK", s, ui::FG, ui::Tag::Live);
  ui::setScreen("wifi-survey");
}

void channelView(const std::vector<Ap> &aps) {
  ui::setScreen("wifi-channels");
  int count[14] = {0};
  for (auto &a : aps)
    if (a.ch >= 1 && a.ch <= 13) count[a.ch]++;
  int mx = 1;
  for (int c = 1; c <= 13; c++) mx = max(mx, count[c]);
  int best = 1;
  for (int c : {6, 11})
    if (count[c] < count[best]) best = c;
  ui::cv.fillScreen(ui::BG);
  ui::header("CHANNELS", ui::Tag::Live, "2.4 GHz");
  for (int c = 1; c <= 13; c++) {
    int x = 10 + (c - 1) * 17;
    int h = count[c] * 56 / mx;
    ui::cv.fillRect(x, 82 - h, 11, h, (c == 1 || c == 6 || c == 11) ? ui::ACC : ui::GAME);
    ui::cv.drawFastHLine(x, 82, 11, ui::LINE);
    ui::text(x + (c > 9 ? 0 : 3), 86, String(c), ui::DIM);
    if (count[c]) ui::text(x + (count[c] > 9 ? 0 : 3), max(20, 82 - h - 10), String(count[c]), ui::FG);
  }
  ui::text(8, 100, String("Quietest of 1 / 6 / 11: channel ") + best, ui::FG);
  ui::text(8, 110, "Bars show networks per channel.", ui::DIM);
  ui::footer("Esc back  Opt home");
  ui::flush();
  while (true) {
    ui::Key k;
    if (!ui::pollNav(k)) { delay(10); continue; }
    if (ui::isBack(k) || k.t == ui::Key::Enter) return;
  }
}

}  // namespace

void runWifiSurvey() {
  ui::setScreen("wifi-survey");
  std::vector<Ap> aps;
  int sel = 0, top = 0;
  bool scanning = false, dirty = true, scanFailed = false;
  uint32_t scanStart = 0;
  auto startScan = [&]() {
    WiFi.persistent(false);         // never write the radio's own flash config
    WiFi.setAutoReconnect(false);   // a saved network must not start connecting under the scan
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(false, false);
    delay(150);                     // let the station settle; a scan started mid-connect fails
    WiFi.scanDelete();
    // The Arduino core abandons an async scan after max_ms_per_chan * 20 ms (6 s at 300), which a busy
    // neighbourhood can exceed. 500 gives it 10 s; channels with little traffic still finish in ~100 ms.
    int rc = WiFi.scanNetworks(true, true, false, 500);
    if (rc == WIFI_SCAN_FAILED) devc::logf("survey: scanNetworks refused to start (rc=%d)", rc);
    scanning = true;
    scanFailed = false;
    scanStart = millis();
    dirty = true;
  };
  startScan();
  const int rows = 8, rowH = 12, y0 = 18;
  while (true) {
    if (ui::homePending()) break;
    if (scanning) {
      int r = WiFi.scanComplete();
      if (r >= 0) {
        aps.clear();
        for (int i = 0; i < r; i++) {
          Ap a;
          a.ssid = WiFi.SSID(i);
          a.bssid = WiFi.BSSIDstr(i);
          a.rssi = WiFi.RSSI(i);
          a.ch = WiFi.channel(i);
          a.enc = WiFi.encryptionType(i);
          aps.push_back(a);
        }
        std::sort(aps.begin(), aps.end(), [](const Ap &x, const Ap &y) { return x.rssi > y.rssi; });
        if (aps.size() > 40) aps.resize(40);
        WiFi.scanDelete();
        scanning = false;
        sel = top = 0;
        dirty = true;
      } else if (r == WIFI_SCAN_FAILED || millis() - scanStart > 15000) {
        devc::logf("survey: scan ended without a result (r=%d, %lu ms)", r, (unsigned long)(millis() - scanStart));
        scanning = false;
        scanFailed = true;
        dirty = true;
      } else if (millis() - scanStart > 0 && (millis() / 300) % 4 != (uint32_t)(((millis() - 10) / 300) % 4)) {
        dirty = true;  // animate the dots
      }
    }
    if (dirty) {
      ui::cv.fillScreen(ui::BG);
      char right[16];
      snprintf(right, sizeof right, "%d found", (int)aps.size());
      ui::header("WI-FI SURVEY", ui::Tag::Live, scanning ? "scanning" : right, scanning ? ui::WARN : ui::DIM);
      if (scanning && aps.empty()) {
        ui::text(70, 56, String("Scanning") + String("...").substring(0, (millis() / 300) % 4), ui::FG, 1);
        ui::text(34, 72, "Listening only. No network is joined.", ui::DIM);
      } else if (scanFailed) {
        ui::text(8, 40, "The scan did not finish.", ui::WARN);
        ui::text(8, 54, "Press R to try again.", ui::DIM);
      } else if (aps.empty()) {
        ui::text(8, 40, "No networks heard.", ui::FG);
        ui::text(8, 54, "Move closer to a router, then press R.", ui::DIM);
      } else {
        if (sel < top) top = sel;
        if (sel >= top + rows) top = sel - rows + 1;
        for (int i = 0; i < rows && top + i < (int)aps.size(); i++) {
          const Ap &a = aps[top + i];
          int y = y0 + i * rowH;
          bool s = top + i == sel;
          if (s) ui::cv.fillRoundRect(2, y - 1, ui::W - 4, rowH, 2, ui::ACC_BG);
          drawBars(6, y, bars(a.rssi));
          String name = a.ssid.length() ? a.ssid : String("(hidden)");
          if (name.length() > 16) name = name.substring(0, 15) + "~";
          char line[48];
          snprintf(line, sizeof line, "%-16s %4d c%-2d", name.c_str(), a.rssi, a.ch);
          ui::text(22, y + 1, line, s ? ui::ACC : ui::FG);
          ui::text(ui::W - 6 - 6 * (int)strlen(encName(a.enc)), y + 1, encName(a.enc),
                   a.enc == WIFI_AUTH_OPEN || a.enc == WIFI_AUTH_WEP ? ui::WARN : ui::DIM);
        }
      }
      ui::footer("Ent info  R scan  Tab chan  Esc back");
      ui::flush();
      dirty = false;
    }
    ui::Key k;
    if (!ui::pollNav(k)) { delay(15); continue; }
    if (ui::isBack(k)) { ui::beep(ui::Beep::Back); break; }
    if (k.t == ui::Key::Up && sel > 0) { sel--; dirty = true; }
    else if (k.t == ui::Key::Down && sel + 1 < (int)aps.size()) { sel++; dirty = true; }
    else if (k.t == ui::Key::Enter && !aps.empty()) { apDetails(aps[sel]); dirty = true; }
    else if (k.t == ui::Key::Tab && !aps.empty()) { channelView(aps); ui::setScreen("wifi-survey"); dirty = true; }
    else if (k.t == ui::Key::Char && (k.c == 'r' || k.c == 'R') && !scanning) { startScan(); }
  }
  wifiOff();
}

// ---- connectivity check -------------------------------------------------------------------------------------------------------------

bool wifiSetupFlow() {
  ui::setScreen("wifi-setup");
  String s = P.ssid, p = P.pass;
  if (!ui::textInput("WI-FI NAME", "Network name (SSID):", s, 32)) return false;
  if (!s.length()) return false;
  if (!ui::textInput("WI-FI PASSWORD", "Password (blank if open):", p, 63, true)) return false;
  P.ssid = s;
  P.pass = p;
  prefsSave();
  return true;
}

void requestWifiSetup(bool force) {
  if (!force && P.ssid.length()) return;
  wifiSetupFlow();
}

namespace {

struct Step {
  const char *label;
  bool ran = false, ok = false;
  String detail = "";
  explicit Step(const char *l) : label(l) {}
};

}  // namespace

void runConnectivity() {
  ui::setScreen("connectivity");
  if (!P.ssid.length()) {
    if (!ui::confirm("Wi-Fi needed", "This check joins a Wi-Fi network, so it needs a name and password once. They stay on this device. Set it up now?", "Ent set up  Esc cancel")) return;
    if (!wifiSetupFlow()) return;
  }
  if (ui::homePending()) return;
  Step steps[5] = {Step("Wi-Fi"), Step("Address"), Step("DNS"), Step("Internet"), Step("Web")};
  String verdict;
  uint16_t verdictColor = ui::DIM;
  int stage = -1;  // -1 connecting, 0..4 steps, 5 finished
  uint32_t t0 = millis();
  bool dirty = true;
  String err;
  auto start = [&]() {
    for (auto &s : steps) { s.ran = false; s.ok = false; s.detail = ""; }
    verdict = "";
    err = "";
    stage = -1;
    t0 = millis();
    WiFi.mode(WIFI_STA);
    WiFi.begin(P.ssid.c_str(), P.pass.c_str());
    dirty = true;
  };
  start();
  while (true) {
    if (ui::homePending()) break;
    if (stage == -1) {
      wl_status_t st = WiFi.status();
      if (st == WL_CONNECTED) {
        stage = 0;
      } else if (millis() - t0 > 20000 || st == WL_NO_SSID_AVAIL || st == WL_CONNECT_FAILED) {
        steps[0].ran = true;
        steps[0].ok = false;
        steps[0].detail = st == WL_NO_SSID_AVAIL ? "network not found" : st == WL_CONNECT_FAILED ? "wrong password?" : "timed out";
        verdict = "Could not join " + P.ssid;
        verdictColor = ui::BAD;
        stage = 5;
        dirty = true;
      } else if ((millis() / 400) != ((millis() - 15) / 400)) {
        dirty = true;
      }
    } else if (stage >= 0 && stage < 5) {
      Step &s = steps[stage];
      uint32_t t = millis();
      switch (stage) {
        case 0:
          s.ok = true;
          s.detail = WiFi.SSID() + " " + WiFi.RSSI() + "dBm ch" + WiFi.channel();
          break;
        case 1:
          s.ok = WiFi.localIP() != IPAddress(0, 0, 0, 0);
          s.detail = WiFi.localIP().toString() + " gw " + WiFi.gatewayIP().toString();
          break;
        case 2: {
          IPAddress ip;
          s.ok = WiFi.hostByName("example.com", ip) == 1;
          s.detail = s.ok ? String("example.com ") + (millis() - t) + " ms" : "could not resolve names";
          break;
        }
        case 3: {
          WiFiClient c;
          s.ok = c.connect(IPAddress(1, 1, 1, 1), 443, 3500);
          s.detail = s.ok ? String("1.1.1.1:443 ") + (millis() - t) + " ms" : "cannot reach the internet";
          c.stop();
          break;
        }
        case 4: {
          WiFiClient c;
          s.detail = "no reply";
          if (c.connect("connectivitycheck.gstatic.com", 80, 4000)) {
            c.print("GET /generate_204 HTTP/1.1\r\nHost: connectivitycheck.gstatic.com\r\nConnection: close\r\n\r\n");
            uint32_t w = millis();
            while (!c.available() && c.connected() && millis() - w < 4000) delay(10);
            String l = c.readStringUntil('\n');
            int code = l.startsWith("HTTP/") ? l.substring(9, 12).toInt() : 0;
            if (code == 204) { s.ok = true; s.detail = "open internet (HTTP 204)"; }
            else if (code > 0) { s.ok = false; s.detail = String("HTTP ") + code + ": sign-in page?"; }
          } else {
            s.detail = "could not connect";
          }
          c.stop();
          break;
        }
      }
      s.ran = true;
      dirty = true;
      stage++;
      if (stage == 5) {
        bool inet = steps[3].ok, web = steps[4].ok;
        if (steps[2].ok && inet && web) { verdict = "Internet works"; verdictColor = ui::ACC; }
        else if (steps[2].ok && inet && !web) { verdict = "Likely a captive portal: sign in"; verdictColor = ui::WARN; }
        else if (!steps[2].ok && inet) { verdict = "Connected, but DNS is failing"; verdictColor = ui::WARN; }
        else { verdict = "Joined, but no internet"; verdictColor = ui::BAD; }
      }
    }
    if (dirty) {
      ui::cv.fillScreen(ui::BG);
      ui::header("CONNECTIVITY", ui::Tag::Live);
      for (int i = 0; i < 5; i++) {
        int y = 20 + i * 14;
        const Step &s = steps[i];
        ui::text(6, y, s.ran ? (s.ok ? "OK  " : "FAIL") : (i == stage ? " ...  " : "      "), s.ran ? (s.ok ? ui::ACC : ui::BAD) : ui::DIM);
        ui::text(40, y, s.label, ui::FG);
        String d = s.detail;
        if (d.length() > 24) d = d.substring(0, 23) + "~";
        ui::text(92, y, d, s.ok ? ui::DIM : (s.ran ? ui::WARN : ui::DIM));
      }
      if (stage == -1) ui::text(6, 96, String("Joining ") + P.ssid + String("...").substring(0, (millis() / 400) % 4), ui::WARN);
      if (verdict.length()) ui::text(6, 100, verdict, verdictColor);
      ui::footer(stage == 5 ? "R again  W change Wi-Fi  Esc back" : "Esc cancel  Opt home");
      ui::flush();
      dirty = false;
    }
    ui::Key k;
    if (!ui::pollNav(k)) { delay(15); continue; }
    if (ui::isBack(k)) { ui::beep(ui::Beep::Back); break; }
    if (stage == 5 && k.t == ui::Key::Char && (k.c == 'r' || k.c == 'R')) start();
    if (stage == 5 && k.t == ui::Key::Char && (k.c == 'w' || k.c == 'W')) {
      if (wifiSetupFlow()) start();
      ui::setScreen("connectivity");
      dirty = true;
    }
  }
  wifiOff();
}

// ---- device info -------------------------------------------------------------------------------------------------------------------------

void runDeviceInfo() {
  ui::setScreen("device-info");
  int page = 0;
  bool dirty = true;
  uint32_t last = 0;
  while (true) {
    if (ui::homePending()) return;
    if (millis() - last > 1000) { last = millis(); dirty = true; }
    if (dirty) {
      ui::cv.fillScreen(ui::BG);
      static const char *const TITLES[3] = {"SYSTEM", "POWER", "STORAGE"};
      char right[8];
      snprintf(right, sizeof right, "%d/3", page + 1);
      ui::header(TITLES[page], ui::Tag::Live, right);
      int y = 19;
      auto row = [&](const char *label, const String &val, uint16_t c = ui::FG) {
        ui::text(6, y, label, ui::DIM);
        ui::text(92, y, val, c);
        y += 11;
      };
      if (page == 0) {
        row("Chip", String(ESP.getChipModel()) + " rev " + ESP.getChipRevision() + ", " + ESP.getChipCores() + " cores");
        row("CPU", String(ESP.getCpuFreqMHz()) + " MHz");
        row("Flash", String(ESP.getFlashChipSize() / (1024 * 1024)) + " MB");
        row("PSRAM", ESP.getPsramSize() ? sizeText(ESP.getPsramSize()) : String("none"));
        row("Free memory", sizeText(ESP.getFreeHeap()));
        row("Lowest free", sizeText(ESP.getMinFreeHeap()));
        row("Uptime", String(millis() / 3600000) + ":" + two(millis() / 60000 % 60) + ":" + two(millis() / 1000 % 60));
        row("Display", "240x135 ST7789");
        row("Firmware", String(__DATE__));
      } else if (page == 1) {
        int pct = ui::batteryPercent();
        row("Battery", pct >= 0 ? String(pct) + " %" : String("unknown"), pct >= 0 && pct <= 20 ? ui::WARN : ui::FG);
        int mv = M5Cardputer.Power.getBatteryVoltage();
        row("Voltage", mv > 0 ? String(mv) + " mV" : String("unknown"));
        auto ch = M5Cardputer.Power.isCharging();
        row("Charging", ch == m5::Power_Class::is_charging ? "yes" : ch == m5::Power_Class::is_discharging ? "no" : "unknown");
        row("Brightness", String((int)P.brightness) + "/5");
        row("Dim after", dimLabel(P.dim));
        row("Settings store", P.nvsOk ? "ok" : "FAULT (defaults in use)", P.nvsOk ? ui::FG : ui::BAD);
      } else {
        row("Flash (LittleFS)", storage::flashOk() ? sizeText(storage::flashUsed()) + " / " + sizeText(storage::flashTotal()) : String("not available"),
            storage::flashOk() ? ui::FG : ui::BAD);
        ui::text(6, y, storage::flashStatus(), ui::DIM);
        y += 11;
        if (storage::sdOk()) {
          row("microSD", String(storage::sdTypeName()) + " " + sizeText(storage::sdTotal()));
          row("  used", sizeText(storage::sdUsed()));
        } else {
          row("microSD", "no card detected", ui::WARN);
          ui::text(6, y, "Insert a card and press S.", ui::DIM);
          y += 11;
        }
        row("Notes saved to", storage::notesLabel(), storage::notesFs() ? ui::ACC : ui::BAD);
      }
      ui::footer(page == 2 ? "< > page  S retry card  Esc back" : "< > page  Esc back  Opt home");
      ui::flush();
      dirty = false;
    }
    ui::Key k;
    if (!ui::pollNav(k)) { delay(20); continue; }
    if (ui::isBack(k)) { ui::beep(ui::Beep::Back); return; }
    if (k.t == ui::Key::Left || k.t == ui::Key::Up) { page = (page + 2) % 3; dirty = true; }
    else if (k.t == ui::Key::Right || k.t == ui::Key::Down || k.t == ui::Key::Tab || k.t == ui::Key::Enter) { page = (page + 1) % 3; dirty = true; }
    else if (page == 2 && k.t == ui::Key::Char && (k.c == 's' || k.c == 'S')) {
      bool ok = storage::retrySd();
      ui::toast(ok ? "microSD found." : "Still no card. Check it is seated.", ok ? 8 : 4, 3000);
      dirty = true;
    }
  }
}

// ---- menu ---------------------------------------------------------------------------------------------------------------------------------

void runTools() {
  int sel = 0;
  while (true) {
    ui::setScreen("tools");
    if (ui::homePending()) return;
    static const char *const items[4] = {"Wi-Fi survey", "Connectivity", "Device info", "Music tracker"};
    sel = ui::menu("TOOLS", items, 4, sel, ui::Tag::None, [](int i, uint16_t &c) -> String {
      c = ui::DIM;
      switch (i) {
        case 0: return "no login";
        case 1: return P.ssid.length() ? String("uses ") + P.ssid.substring(0, 10) : String("needs Wi-Fi");
        case 3: return "offline";
        default: return "";
      }
    });
    if (sel < 0) return;
    switch (sel) {
      case 0: runWifiSurvey(); break;
      case 1: runConnectivity(); break;
      case 2: runDeviceInfo(); break;
      default:
        ui::setScreen("tracker");
        ui::audioBusy(true);
        runTracker();
        ui::audioBusy(false);
        ui::applyBrightness();
        break;
    }
  }
}

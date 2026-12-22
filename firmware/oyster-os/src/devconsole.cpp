#include "devconsole.h"

#include <M5Cardputer.h>
#include <WiFi.h>
#include <stdarg.h>

#include "focus.h"
#include "lights.h"
#include "prefs.h"
#include "rizzler.h"
#include "storage.h"
#include "ui.h"

namespace devc {

static String line;

void begin() {
  Serial.setRxBufferSize(1024);
  Serial.setTxBufferSize(2048);
  Serial.setTxTimeoutMs(20);
  Serial.begin(115200);
}

void logf(const char *fmt, ...) {
  char b[200];
  va_list ap;
  va_start(ap, fmt);
  int n = vsnprintf(b, sizeof b, fmt, ap);
  va_end(ap);
  if (n <= 0) return;
  if (n > (int)sizeof b - 2) n = sizeof b - 2;
  if (Serial.availableForWrite() < n + 2) return;  // nobody is reading: drop the line rather than stall the UI
  Serial.write((const uint8_t *)b, n);
  Serial.write('\n');
}

static void b64(const uint8_t *d, size_t n) {
  static const char *T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  char out[121];
  size_t o = 0;
  for (size_t i = 0; i < n; i += 3) {
    uint32_t v = d[i] << 16 | (i + 1 < n ? d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
    out[o++] = T[v >> 18 & 63];
    out[o++] = T[v >> 12 & 63];
    out[o++] = i + 1 < n ? T[v >> 6 & 63] : '=';
    out[o++] = i + 2 < n ? T[v & 63] : '=';
    if (o >= 120) {
      out[o] = 0;
      Serial.println(out);
      o = 0;
    }
  }
  if (o) {
    out[o] = 0;
    Serial.println(out);
  }
}

static void shot() {
  M5Canvas tmp(&M5Cardputer.Display);
  tmp.setColorDepth(16);
  if (!tmp.createSprite(ui::W, ui::H)) {
    Serial.println("SHOT ERR no memory");
    return;
  }
  ui::snapshot(tmp);
  Serial.printf("SHOT BEGIN %d %d rgb565-be\n", ui::W, ui::H);
  b64((const uint8_t *)tmp.getBuffer(), (size_t)ui::W * ui::H * 2);
  Serial.println("SHOT END");
  tmp.deleteSprite();
}

static void handle(String cmd) {
  cmd.trim();
  if (!cmd.length()) return;
  if (cmd == "help") {
    Serial.println("DECK help | state | key <up|down|left|right|enter|esc|back|tab|space|home|g0> [n] | type <text> | shot | led <r> <g> <b> | win");
  } else if (cmd == "state") {
    Serial.printf("DECK state screen=%s detail=%s home=%d heap=%u minheap=%u batt=%d mood=%d frame=%d focus=%s talk=%d dim=%d sd=%d flash=%d nvs=%d ssidlen=%u led=%d%d bri=%u pts=%u radio=%d up=%lu\n", ui::screen(),
                  ui::detail().length() ? ui::detail().c_str() : "-", ui::homePending(), (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMinFreeHeap(), ui::batteryPercent(), (int)rizzler::mood(), rizzler::frame(),
                  focus::chip().c_str(), P.talk, ui::dimmed(), storage::sdOk(), storage::flashOk(), P.nvsOk, (unsigned)P.ssid.length(), lights::available(), lights::active(), (unsigned)M5Cardputer.Display.getBrightness(), (unsigned)P.game.points, (int)WiFi.getMode(), millis());
  } else if (cmd == "win") {  // victory sound and lights only, without playing a level (hardware check)
    ui::jingle();
    lights::celebrate();
    Serial.printf("DECK ok win led=%s sound=%d lights_setting=%d\n", lights::status(), P.sound, P.lights);
  } else if (cmd.startsWith("led ")) {
    int r = 0, g = 0, b = 0;
    if (sscanf(cmd.c_str() + 4, "%d %d %d", &r, &g, &b) == 3 && lights::available()) {
      lights::set((uint8_t)constrain(r, 0, 255), (uint8_t)constrain(g, 0, 255), (uint8_t)constrain(b, 0, 255));
      Serial.println("DECK ok led");
    } else {
      Serial.printf("DECK err led (%s)\n", lights::status());
    }
  } else if (cmd == "shot") {
    shot();
  } else if (cmd.startsWith("type ")) {
    String t = cmd.substring(5);
    for (size_t i = 0; i < t.length(); i++) {
      ui::Key k;
      k.t = ui::Key::Char;
      k.c = t[i];
      ui::injectKey(k);
    }
    Serial.println("DECK ok");
  } else if (cmd.startsWith("key ")) {
    String name = cmd.substring(4);
    int n = 1;
    int sp = name.indexOf(' ');
    if (sp > 0) { n = constrain(name.substring(sp + 1).toInt(), 1, 50); name = name.substring(0, sp); }
    ui::Key k;
    if (name == "up") k.t = ui::Key::Up;
    else if (name == "down") k.t = ui::Key::Down;
    else if (name == "left") k.t = ui::Key::Left;
    else if (name == "right") k.t = ui::Key::Right;
    else if (name == "enter") k.t = ui::Key::Enter;
    else if (name == "esc") k.t = ui::Key::Esc;
    else if (name == "back") k.t = ui::Key::Back;
    else if (name == "tab") k.t = ui::Key::Tab;
    else if (name == "space") { k.t = ui::Key::Char; k.c = ' '; }
    else if (name == "home") k.t = ui::Key::Home;
    else if (name == "g0") { for (int i = 0; i < n; i++) ui::pressHomeButton(); Serial.println("DECK ok"); return; }  // same path as the physical G0 button
    else { Serial.println("DECK err unknown key"); return; }
    for (int i = 0; i < n; i++) ui::injectKey(k);
    Serial.println("DECK ok");
  } else {
    Serial.println("DECK err unknown command (try help)");
  }
}

void service() {
  int guard = 0;
  while (Serial.available() && guard++ < 256) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      if (line.length()) handle(line);
      line = "";
    } else if (line.length() < 200) {
      line += c;
    }
  }
}

}  // namespace devc

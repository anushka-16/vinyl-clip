// VINYL CLIP
// A round hair clip that spins the cover of the song playing on your iPhone,
// or shows your own words, photos and drawings.
//
// Parts: ESP32-S3 Mini board (ESP32-S3FH4R2) + 1.28 inch round GC9A01 screen
// Arduino settings: Board "Waveshare ESP32-S3-Zero", PSRAM "Enabled",
// Partition Scheme "Huge APP", USB CDC On Boot "Enabled"
#ifndef ARDUINO_WAVESHARE_ESP32_S3_ZERO
#error In the Arduino app choose Tools > Board > esp32 > Waveshare ESP32-S3-Zero
#endif
#ifndef BOARD_HAS_PSRAM
#error In the Arduino app choose Tools > PSRAM > Enabled
#endif

#include <ESPmDNS.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include "display.h"
#include "draw.h"
#include "music.h"
#include "covers.h"
#include "page.h"

constexpr uint32_t keepAfterPause = 30000;  // a paused record stays this long
constexpr uint32_t titleTime = 4000;        // how long the song name shows
constexpr uint32_t sleepAfter = 60000;      // screen off when there is nothing to show
constexpr size_t maxDesign = 200000;

enum Show { AUTO, MUSIC_ONLY, DESIGN_ONLY };
enum Motion { STILL, SPIN, SCROLL };
enum Screen { SETUP, MUSIC, DESIGN, IDLE };

struct Settings {
  uint8_t show = AUTO, vinyl = 1, spin = 1, turn = 0, motion = STILL, speed = 60;
} settings;

Preferences prefs;
WebServer server(80);
String key, clipPassword;
bool setupMode = false, storage = false, haveDesign = false, showQr = false, dirty = true;
Cover lastCover{0, nullptr, 0};  // kept so the look can change without a new download
uint32_t recordKey = 0, titleUntil = 0, busyAt = 0, restartAt = 0;

// ---------- Settings ----------
void loadSettings() {
  if (prefs.getBytesLength("set") == sizeof(settings)) prefs.getBytes("set", &settings, sizeof(settings));
}
void saveSettings() { prefs.putBytes("set", &settings, sizeof(settings)); }

String makePassword() {
  const char *letters = "abcdefghjkmnpqrstuvwxyz23456789";
  String s;
  for (int i = 0; i < 10; i++) s += letters[esp_random() % 31];
  return s;
}

// ---------- What to show ----------
// This screen's light can't be switched off by the board, so blank it instead.
void setScreenOn(bool on) {
  static bool now = true;
  if (now == on) return;
  now = on;
  if (on) lcd.wakeup(); else lcd.sleep();
}

void showCover(const Cover &c) {
  if (drawCover(c.data, c.size, settings.vinyl)) { recordKey = c.key; dirty = true; }
}

Screen chooseScreen(const Track &t) {
  if (showQr) return SETUP;
  bool song = !t.title.empty() && settings.show != DESIGN_ONLY &&
              (t.playing || (t.stoppedAt && millis() - t.stoppedAt < keepAfterPause));
  if (song) return MUSIC;
  if (haveDesign && settings.show != MUSIC_ONLY) return DESIGN;
  return setupMode ? SETUP : IDLE;
}

void render() {
  static uint32_t last = 0;
  static Screen was = IDLE;
  static uint32_t songWas = 0, qrAt = 0;
  uint32_t now = millis();
  if (now - last < 40) return;
  float seconds = min<uint32_t>(now - last, 200) / 1000.0f;
  last = now;

  Track t = currentTrack();
  Screen screen = chooseScreen(t);
  uint32_t song = t.title.empty() ? 0 : hashText(t.title + "|" + t.artist);
  if (song != songWas) { songWas = song; titleUntil = now + titleTime; dirty = true; }
  if (screen != was) { was = screen; busyAt = now; dirty = true; }
  if (screen != IDLE) busyAt = now;
  static bool titleWas = false;
  bool titleOn = (int32_t)(titleUntil - now) > 0;
  if (titleOn != titleWas) { titleWas = titleOn; dirty = true; }

  setScreenOn(now - busyAt < sleepAfter);

  bool labelOnly = !dirty && settings.vinyl;  // nothing but the turning label has changed
  if (screen == MUSIC && t.playing && settings.spin) {
    recordAngle = fmodf(recordAngle + (settings.spin == 2 ? 200 : 45) * seconds, 360);
    dirty = true;
  } else if (screen == DESIGN && settings.motion != STILL) {
    designAngle = fmodf(designAngle + settings.speed * seconds, 360);
    scrollX = fmodf(scrollX + settings.speed * seconds, design.width());
    dirty = true;
  } else if ((screen == SETUP || screen == IDLE) && now - qrAt > 1000) {
    qrAt = now;
    dirty = true;
  }
  if (!dirty) return;
  dirty = false;

  bool haveCover = recordKey == coverKey(t.title, t.artist, t.album);
  if (screen == SETUP) drawSetup(WiFi.softAPgetStationNum() > 0, clipPassword.c_str());
  else if (screen == IDLE) drawIdle(phoneLinked);
  else if (screen == DESIGN) drawDesign(settings.motion == SPIN, settings.motion == SCROLL);
  else if (haveCover) {
    drawRecord(settings.vinyl);
    if (titleOn) drawTitle(t);
  } else drawPlaceholder(t);

  if (labelOnly && screen == MUSIC && haveCover && !titleOn && settings.turn == 0)
    lcd.setClipRect(120 - labelSize, 120 - labelSize, labelSize * 2 + 1, labelSize * 2 + 1);
  canvas.pushSprite(0, 0);
  lcd.clearClipRect();
}

// ---------- Your own designs ----------
bool openDesign(const uint8_t *data, size_t size) {
  int w, h;
  if (!jpegSize(data, size, w, h) || h != 240 || w < 240 || w > 1440) return false;
  haveDesign = false;
  design.deleteSprite();
  if (!design.createSprite(w, h)) return false;
  haveDesign = design.drawJpg(data, size, 0, 0);
  scrollX = designAngle = 0;
  dirty = true;
  return haveDesign;
}

void loadDesign() {
  if (!storage || !LittleFS.exists("/design.jpg")) return;
  File f = LittleFS.open("/design.jpg");
  size_t n = f.size();
  if (!n || n > maxDesign) return;
  uint8_t *data = (uint8_t *)ps_malloc(n);
  if (data && f.read(data, n) == n) openDesign(data, n);
  free(data);
}

bool saveDesign(const uint8_t *data, size_t n) {
  if (!storage) return false;
  File f = LittleFS.open("/design.jpg", "w");
  bool ok = f && f.write(data, n) == n;
  f.close();
  if (!ok) LittleFS.remove("/design.jpg");
  return ok;
}

// ---------- Phone page ----------
uint8_t *incoming = nullptr;
size_t incomingSize = 0;

bool allowed() {
  if (server.header("X-Clip") == key) return true;
  server.send(403, "text/plain", "Reload the page");
  return false;
}

void receiveDesign() {
  HTTPUpload &u = server.upload();
  if (u.status == UPLOAD_FILE_START) {
    free(incoming);
    incoming = nullptr;
    incomingSize = 0;
    if (server.header("X-Clip") == key) incoming = (uint8_t *)ps_malloc(maxDesign);
  } else if (u.status == UPLOAD_FILE_WRITE && incoming) {
    if (incomingSize + u.currentSize > maxDesign) { free(incoming); incoming = nullptr; return; }
    memcpy(incoming + incomingSize, u.buf, u.currentSize);
    incomingSize += u.currentSize;
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    free(incoming);
    incoming = nullptr;
  }
}

int number(const char *name, int low, int high, int fallback) {
  return server.hasArg(name) ? constrain((int)server.arg(name).toInt(), low, high) : fallback;
}

void startServer() {
  key = String(esp_random(), HEX) + String(esp_random(), HEX);
  const char *headers[] = {"X-Clip"};
  server.collectHeaders(headers, 1);

  server.on("/", HTTP_GET, [] {
    const char *mark = strstr(page, "@KEY@");
    if (!mark) { server.send(500); return; }
    server.setContentLength(strlen(page) - 5 + key.length());
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "text/html; charset=utf-8", "");
    server.sendContent_P(page, mark - page);
    server.sendContent(key);
    server.sendContent_P(mark + 5);
  });

  server.on("/status", HTTP_GET, [] {
    if (!allowed()) return;
    Track t = currentTrack();
    JsonDocument d;
    d["phone"] = phoneLinked;
    d["online"] = WiFi.status() == WL_CONNECTED;
    d["setup"] = setupMode;
    d["title"] = t.title;
    d["artist"] = t.artist;
    d["playing"] = t.playing;
    d["cover"] = !t.title.empty() && recordKey == coverKey(t.title, t.artist, t.album);
    d["show"] = settings.show;
    d["vinyl"] = settings.vinyl;
    d["spin"] = settings.spin;
    d["turn"] = settings.turn;
    String out;
    serializeJson(d, out);
    server.send(200, "application/json", out);
  });

  server.on("/design", HTTP_POST, [] {
    if (!allowed()) return;
    bool ok = incoming && openDesign(incoming, incomingSize);
    bool saved = ok && saveDesign(incoming, incomingSize);
    free(incoming);
    incoming = nullptr;
    if (!ok) { server.send(400, "text/plain", "The clip could not read that picture"); return; }
    settings.motion = number("motion", 0, 2, STILL);
    settings.speed = number("speed", 10, 200, 60);
    if (settings.show == MUSIC_ONLY) settings.show = AUTO;
    saveSettings();
    showQr = false;
    server.send(200, "text/plain", saved ? "ok" : "Showing now, but it could not be saved");
  }, receiveDesign);

  server.on("/settings", HTTP_POST, [] {
    if (!allowed()) return;
    uint8_t vinyl = settings.vinyl;
    settings.show = number("show", 0, 2, settings.show);
    settings.vinyl = number("vinyl", 0, 1, settings.vinyl);
    settings.spin = number("spin", 0, 2, settings.spin);
    settings.turn = number("turn", 0, 3, settings.turn);
    saveSettings();
    lcd.setRotation(settings.turn);
    if (vinyl != settings.vinyl) {  // redraw the current cover in the new style
      if (lastCover.data) showCover(lastCover);
    }
    dirty = true;
    server.send(200, "text/plain", "ok");
  });

  server.on("/wifi", HTTP_POST, [] {
    if (!allowed()) return;
    String name = server.arg("name"), pass = server.arg("pass");
    if (name.isEmpty() || name.length() > 32 || pass.length() < 8 || pass.length() > 63) {
      server.send(400, "text/plain", "Check the hotspot name and password (8 letters or more)");
      return;
    }
    prefs.putString("ssid", name);
    prefs.putString("pass", pass);
    server.send(200, "text/plain", "ok");
    restartAt = millis() + 1500;
  });

  server.on("/restart", HTTP_POST, [] {
    if (!allowed()) return;
    server.send(200, "text/plain", "ok");
    restartAt = millis() + 1000;
  });
  server.begin();
}

// ---------- Start ----------
void setup() {
  Serial.begin(115200);
  lcd.init();
  prefs.begin("vinyl", false);
  loadSettings();
  lcd.setRotation(settings.turn);
  lcd.fillScreen(TFT_BLACK);
  for (LGFX_Sprite *s : {&canvas, &record, &design}) { s->setPsram(true); s->setColorDepth(16); }
  if (!psramFound() || !canvas.createSprite(240, 240) || !record.createSprite(240, 240)) {
    lcd.fillScreen(TFT_RED);
    lcd.drawCenterString("Set PSRAM to Enabled", 120, 112, &fonts::Font2);
    for (;;) delay(1000);
  }
  record.setPivot(120, 120);
  design.setPivot(120, 120);
  button.begin();
  rgbLedWrite(RGB_BUILTIN, 0, 0, 0);  // the board's own light stays off

  storage = LittleFS.begin(true);
  if (!storage) Serial.println("Storage failed: designs will not be saved");
  loadDesign();

  String name = prefs.getString("ssid", ""), pass = prefs.getString("pass", "");
  bool asked = prefs.getBool("setup", false);
  if (asked) prefs.putBool("setup", false);
  setupMode = asked || name.isEmpty();
  showQr = asked;

  WiFi.persistent(false);
  if (setupMode) {
    WiFi.mode(WIFI_AP);
    clipPassword = prefs.getString("clip", "");
    if (clipPassword.length() < 8) { clipPassword = makePassword(); prefs.putString("clip", clipPassword); }
    if (!WiFi.softAP("Vinyl Clip", clipPassword)) Serial.println("Could not start the clip's Wi-Fi");
    name = "";
  } else {
    WiFi.mode(WIFI_STA);
    WiFi.setHostname("vinylclip");
  }
  WiFi.setSleep(true);  // needed when Wi-Fi and Bluetooth run together
  covers::begin(storage, name, pass);
  ams::begin(setupMode);
  startServer();
  MDNS.begin("vinylclip");  // http://vinylclip.local
  busyAt = millis();
}

void loop() {
  server.handleClient();
  Cover c;
  if (xQueueReceive(covers::ready, &c, 0) == pdTRUE) {
    Track t = currentTrack();
    if (c.key == coverKey(t.title, t.artist, t.album)) {
      showCover(c);
      free(lastCover.data);
      lastCover = c;
    } else free(c.data);
  }
  int pressed = button.poll();
  if (pressed == 1) { titleUntil = millis() + titleTime; busyAt = millis(); dirty = true; }
  if (pressed == 2) {  // hold three seconds: into setup, or back out of it
    if (!setupMode) prefs.putBool("setup", true);
    restartAt = millis();
  }
  if (restartAt && (int32_t)(millis() - restartAt) >= 0) ESP.restart();
  render();
  delay(1);
}

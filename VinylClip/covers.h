#pragma once
// Finds the album cover for the playing song and remembers the last 20.
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <LittleFS.h>
#include <NetworkClientSecure.h>
#include <Preferences.h>
#include <WiFi.h>
#include "music.h"

constexpr char storeCountry[] = "IN";  // which Apple Music country to search

struct Cover { uint32_t key; uint8_t *data; size_t size; };

namespace covers {
constexpr int slots = 20;
constexpr size_t maxSize = 40000;
constexpr size_t keepFree = 210000;  // always leave room to save a design
extern const uint8_t bundleStart[] asm("_binary_x509_crt_bundle_start");
extern const uint8_t bundleEnd[] asm("_binary_x509_crt_bundle_end");

static QueueHandle_t ready = nullptr;
static uint32_t keys[slots] = {0};
static int nextSlot = 0;
static bool saving = false;
static String wifiName, wifiPassword;

String path(int i) { return "/c" + String(i) + ".bin"; }

void deliver(uint32_t key, uint8_t *data, size_t size) {
  Cover c{key, data, size};
  if (xQueueSend(ready, &c, pdMS_TO_TICKS(2000)) != pdTRUE) free(data);
}

// Each saved file is the 4-byte key followed by the picture.
void loadIndex() {
  Preferences p;
  p.begin("covers", true);
  nextSlot = p.getInt("next", 0) % slots;
  p.end();
  for (int i = 0; i < slots; i++) {
    if (!LittleFS.exists(path(i))) continue;
    File f = LittleFS.open(path(i));
    if (f && f.read((uint8_t *)&keys[i], 4) != 4) keys[i] = 0;
  }
}

bool fromMemory(uint32_t key) {
  for (int i = 0; i < slots; i++) {
    if (keys[i] != key) continue;
    File f = LittleFS.open(path(i));
    if (!f || f.size() <= 4 || f.size() > maxSize + 4) { keys[i] = 0; continue; }
    size_t n = f.size() - 4;
    uint8_t *data = (uint8_t *)ps_malloc(n);
    f.seek(4);
    if (data && f.read(data, n) == n) { deliver(key, data, n); return true; }
    free(data);
    keys[i] = 0;
  }
  return false;
}

void remember(uint32_t key, const uint8_t *data, size_t n) {
  if (!saving) return;
  int i = nextSlot;
  keys[i] = 0;
  LittleFS.remove(path(i));
  if (LittleFS.totalBytes() - LittleFS.usedBytes() < n + keepFree) return;
  File f = LittleFS.open(path(i), "w");
  if (!f) return;
  bool ok = f.write((const uint8_t *)&key, 4) == 4 && f.write(data, n) == n;
  f.close();
  if (!ok) { LittleFS.remove(path(i)); return; }
  keys[i] = key;
  nextSlot = (i + 1) % slots;
  Preferences p;
  p.begin("covers", false);
  p.putInt("next", nextSlot);
  p.end();
}

enum Result { FOUND, NOT_FOUND, FAILED };

Result search(const std::string &words, const Track &t, std::string &art) {
  NetworkClientSecure net;
  net.setCACertBundle(bundleStart, bundleEnd - bundleStart);
  HTTPClient http;
  http.setTimeout(8000);
  http.setConnectTimeout(8000);
  String url = String("https://itunes.apple.com/search?media=music&entity=song&limit=8&country=") +
               storeCountry + "&term=" + urlEncode(words).c_str();
  if (!http.begin(net, url)) return FAILED;
  int code = http.GET();
  if (code != 200) { Serial.printf("Cover: search answered %d\n", code); http.end(); return FAILED; }
  String body = http.getString();
  http.end();
  JsonDocument filter, doc;
  for (const char *k : {"trackName", "artistName", "collectionName", "artworkUrl100"}) filter["results"][0][k] = true;
  if (deserializeJson(doc, body, DeserializationOption::Filter(filter))) return FAILED;
  int best = 0;
  for (JsonObject r : doc["results"].as<JsonArray>()) {
    int s = matchScore(t.title, t.artist, t.album, r["trackName"] | "", r["artistName"] | "", r["collectionName"] | "");
    std::string u = coverUrl(r["artworkUrl100"] | "");
    if (s > best && !u.empty()) { best = s; art = u; }
  }
  return best ? FOUND : NOT_FOUND;
}

Result download(const std::string &url, uint8_t *&data, size_t &size) {
  NetworkClientSecure net;
  net.setCACertBundle(bundleStart, bundleEnd - bundleStart);
  HTTPClient http;
  http.setTimeout(8000);
  http.setConnectTimeout(8000);
  if (!http.begin(net, url.c_str())) return FAILED;
  int code = http.GET();
  int n = http.getSize();
  if (code != 200) { http.end(); return FAILED; }
  if (n <= 0 || n > (int)maxSize) { http.end(); return NOT_FOUND; }
  data = (uint8_t *)ps_malloc(n);
  size = data ? http.getStream().readBytes(data, n) : 0;
  http.end();
  int w, h;
  if (size == (size_t)n && jpegSize(data, size, w, h) && w == 240 && h == 240) return FOUND;
  Result why = size == (size_t)n ? NOT_FOUND : FAILED;
  free(data);
  data = nullptr;
  return why;
}

Result fetch(const Track &t, uint32_t key) {
  std::string art, title = coreTitle(t.title);
  Result r = search(title + " " + t.artist, t, art);
  if (r == NOT_FOUND) r = search(title, t, art);
  if (r != FOUND) return r;
  uint8_t *data = nullptr;
  size_t size = 0;
  r = download(art, data, size);
  if (r != FOUND) return r;
  remember(key, data, size);
  deliver(key, data, size);
  return FOUND;
}

void keepOnline() {
  static uint32_t lastTry = 0;
  static bool tried = false, other = false;
  if (wifiName.isEmpty() || WiFi.status() == WL_CONNECTED) return;
  if (tried && millis() - lastTry < 15000) return;
  std::string name = wifiName.c_str();
  if (other) name = otherApostrophe(name);
  other = !other;
  tried = true;
  lastTry = millis();
  WiFi.disconnect();
  WiFi.begin(name.c_str(), wifiPassword.c_str());
}

void run(void *) {
  uint32_t finished = 0, waitingFor = 0, retryAt = 0, delayMs = 5000;
  for (;;) {
    delay(200);
    keepOnline();
    Track t = currentTrack();
    // Title, artist and album arrive separately, so let them settle first.
    if (t.title.empty() || millis() - t.changedAt < 500) continue;
    uint32_t key = coverKey(t.title, t.artist, t.album);
    if (key != waitingFor) {
      waitingFor = key;
      finished = 0;
      retryAt = 0;
      delayMs = 5000;
      if (fromMemory(key)) finished = key;
    }
    if (key == finished) continue;
    if (WiFi.status() != WL_CONNECTED || (retryAt && (int32_t)(millis() - retryAt) < 0)) continue;
    Result r = fetch(t, key);
    Serial.printf("Cover: %s\n", r == FOUND ? "found" : r == NOT_FOUND ? "no match" : "failed, will retry");
    if (r == FAILED) { retryAt = millis() + delayMs; delayMs = min<uint32_t>(delayMs * 2, 60000); }
    else finished = key;
  }
}

void begin(bool storage, const String &name, const String &password) {
  saving = storage;
  wifiName = name;
  wifiPassword = password;
  ready = xQueueCreate(2, sizeof(Cover));
  if (saving) loadIndex();
  xTaskCreatePinnedToCore(run, "covers", 12288, nullptr, 1, nullptr, 0);
}
}  // namespace covers

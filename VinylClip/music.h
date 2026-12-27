#pragma once
// Asks the iPhone what is playing, using Apple Media Service over Bluetooth.
// Spec: developer.apple.com, "Apple Media Service Reference"
#include <NimBLEDevice.h>
#include "logic.h"

static Track sharedTrack;
static SemaphoreHandle_t trackLock = xSemaphoreCreateMutex();
static volatile bool phoneLinked = false;

Track currentTrack() {
  xSemaphoreTake(trackLock, portMAX_DELAY);
  Track copy = sharedTrack;
  xSemaphoreGive(trackLock);
  return copy;
}

namespace ams {
const NimBLEUUID service("89D3502B-0F36-433A-8EF4-C502AD55F8DC");
const NimBLEUUID entityUpdate("2F7CABCE-808D-411F-9A0C-BB92BA96C102");
const NimBLEUUID entityAttribute("C6B2F38C-23AB-46D8-A6AB-A3A870BBD5D7");
enum { PLAYER = 0, TRACK = 2 };
enum { PLAYBACK_INFO = 1 };
enum { ARTIST = 0, ALBUM = 1, TITLE = 2 };

static NimBLEServer *server = nullptr;
static TaskHandle_t task = nullptr;
static volatile uint16_t handle = BLE_HS_CONN_HANDLE_NONE;
static volatile uint8_t cutOff = 0;  // one bit per text that arrived shortened
static bool allowNewPhone = false;
static int knownPhones = 0;

void store(uint8_t entity, uint8_t attribute, const std::string &value) {
  xSemaphoreTake(trackLock, portMAX_DELAY);
  uint32_t now = millis();
  if (entity == TRACK) {
    std::string *slot = attribute == TITLE ? &sharedTrack.title
                      : attribute == ARTIST ? &sharedTrack.artist
                      : attribute == ALBUM ? &sharedTrack.album : nullptr;
    if (slot && *slot != value) { *slot = value; sharedTrack.changedAt = now; }
  } else if (entity == PLAYER && attribute == PLAYBACK_INFO) {
    bool playing = isPlaying(value);
    if (sharedTrack.playing && !playing) sharedTrack.stoppedAt = now;
    sharedTrack.playing = playing;
  }
  xSemaphoreGive(trackLock);
}

void onUpdate(NimBLERemoteCharacteristic *, uint8_t *data, size_t length, bool) {
  if (length < 3) return;
  store(data[0], data[1], std::string((char *)data + 3, length - 3));
  if (data[0] == TRACK && data[1] <= TITLE && (data[2] & 1)) {
    cutOff = cutOff | (1 << data[1]);
    if (task) xTaskNotifyGive(task);
  }
}

class Callbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer *, NimBLEConnInfo &info) override {
    NimBLEDevice::startSecurity(info.getConnHandle());
  }
  void onAuthenticationComplete(NimBLEConnInfo &info) override {
    if (!info.isEncrypted()) {
      Serial.println("Bluetooth: pairing failed");
      server->disconnect(info.getConnHandle());
      return;
    }
    // Once your phone is paired, strangers can only pair in setup mode.
    int phones = NimBLEDevice::getNumBonds();
    if (!allowNewPhone && knownPhones > 0 && phones > knownPhones) {
      Serial.println("Bluetooth: refused a new phone outside setup mode");
      NimBLEDevice::deleteBond(info.getIdAddress());
      server->disconnect(info.getConnHandle());
      return;
    }
    knownPhones = phones;
    handle = info.getConnHandle();
    phoneLinked = true;
    Serial.println("Bluetooth: iPhone paired");
    if (task) xTaskNotifyGive(task);
  }
  void onDisconnect(NimBLEServer *, NimBLEConnInfo &, int) override {
    handle = BLE_HS_CONN_HANDLE_NONE;
    phoneLinked = false;
    store(PLAYER, PLAYBACK_INFO, "0");
    Serial.println("Bluetooth: iPhone disconnected");
    if (task) xTaskNotifyGive(task);
  }
};

NimBLERemoteCharacteristic *subscribe(NimBLEClient *client) {
  client->deleteServices();  // forget what we learned on an earlier connection
  auto *svc = client->getService(service);
  if (!svc) return nullptr;
  auto *update = svc->getCharacteristic(entityUpdate);
  auto *attribute = svc->getCharacteristic(entityAttribute);
  if (!update || !attribute || !update->subscribe(true, onUpdate)) return nullptr;
  const uint8_t wantTrack[] = {TRACK, ARTIST, ALBUM, TITLE};
  const uint8_t wantPlayer[] = {PLAYER, PLAYBACK_INFO};
  if (!update->writeValue(wantTrack, sizeof(wantTrack), true)) return nullptr;
  if (!update->writeValue(wantPlayer, sizeof(wantPlayer), true)) return nullptr;
  return attribute;
}

void run(void *) {
  uint16_t subscribed = BLE_HS_CONN_HANDLE_NONE;
  NimBLERemoteCharacteristic *attribute = nullptr;
  for (;;) {
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(3000));
    uint16_t now = handle;
    if (now == BLE_HS_CONN_HANDLE_NONE) { subscribed = now; attribute = nullptr; cutOff = 0; continue; }
    if (subscribed != now) {
      NimBLEClient *client = server->getClient(now);
      attribute = client ? subscribe(client) : nullptr;
      if (!attribute) { Serial.println("Bluetooth: music info not ready, trying again"); continue; }
      subscribed = now;
      Serial.println("Bluetooth: listening for songs");
    }
    for (uint8_t a = ARTIST; a <= TITLE; a++) {
      if (!(cutOff & (1 << a))) continue;
      cutOff = cutOff & ~(1 << a);
      const uint8_t ask[] = {TRACK, a};
      if (handle == now && attribute->writeValue(ask, 2, true)) {
        std::string full = attribute->readValue();
        if (!full.empty()) store(TRACK, a, full);
      }
    }
  }
}

void begin(bool setupMode) {
  allowNewPhone = setupMode;
  NimBLEDevice::init("Vinyl Clip");
  NimBLEDevice::setSecurityAuth(true, false, true);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
  knownPhones = NimBLEDevice::getNumBonds();
  server = NimBLEDevice::createServer();
  static Callbacks callbacks;
  server->setCallbacks(&callbacks, false);
  server->advertiseOnDisconnect(true);
  xTaskCreatePinnedToCore(run, "music", 6144, nullptr, 2, &task, 0);

  // "I am looking for a phone that offers Apple Media Service."
  const uint8_t wanted[] = {17, 0x15, 0xDC, 0xF8, 0x55, 0xAD, 0x02, 0xC5, 0xF4, 0x8E,
                            0x3A, 0x43, 0x36, 0x0F, 0x2B, 0x50, 0xD3, 0x89};
  NimBLEAdvertisementData main, reply;
  main.setFlags(0x06);
  main.addData(wanted, sizeof(wanted));
  reply.setName("Vinyl Clip");
  auto *adv = server->getAdvertising();
  adv->enableScanResponse(true);
  adv->setAdvertisementData(main);
  adv->setScanResponseData(reply);
  adv->setMinInterval(244);
  adv->setMaxInterval(338);
  adv->start();
}
}  // namespace ams

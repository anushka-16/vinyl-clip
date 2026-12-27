#pragma once
// Pure logic with no hardware in it, so it can be tested on a computer.
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

struct Track {
  std::string title, artist, album;
  bool playing = false;
  uint32_t changedAt = 0;  // when any of the text last changed
  uint32_t stoppedAt = 0;
};

// iPhone sends playback as "state,rate,elapsed". State 1 means playing.
inline bool isPlaying(const std::string &info) {
  return !info.empty() && atoi(info.c_str()) == 1;
}

// Lower-case, drop punctuation and spaces. Non-English letters are kept.
inline std::string squash(const std::string &s) {
  std::string out;
  for (unsigned char c : s) {
    if (c >= 0x80) out += (char)c;
    else if (isalnum(c)) out += (char)tolower(c);
  }
  return out;
}

// "Kesariya (From "Brahmastra") - Remix" -> "Kesariya"
inline std::string coreTitle(const std::string &s) {
  std::string out;
  int depth = 0;
  for (size_t i = 0; i < s.size(); i++) {
    char c = s[i];
    if (c == '(' || c == '[') { depth++; continue; }
    if (c == ')' || c == ']') { if (depth) depth--; continue; }
    if (depth) continue;
    if (s.compare(i, 3, " - ") == 0 && !out.empty()) break;
    out += c;
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  while (!out.empty() && out.front() == ' ') out.erase(0, 1);
  return squash(out).empty() ? s : out;
}

// Splits "Pritam, Arijit Singh & Amitabh" into separate names.
inline std::vector<std::string> artistNames(const std::string &s) {
  std::vector<std::string> out;
  std::string word;
  auto push = [&] { word = squash(word); if (!word.empty()) out.push_back(word); word.clear(); };
  for (char c : s) { if (c == ',' || c == '&' || c == ';') push(); else word += c; }
  push();
  return out;
}

// How well a search result matches the playing song. 0 means "not this song".
inline int matchScore(const std::string &title, const std::string &artist, const std::string &album,
                      const std::string &rTitle, const std::string &rArtist, const std::string &rAlbum) {
  int score = 0;
  if (squash(title) == squash(rTitle)) score = 6;
  else if (squash(coreTitle(title)) == squash(coreTitle(rTitle))) score = 4;
  else return 0;
  if (!artist.empty()) {
    bool shared = false;
    for (auto &a : artistNames(artist))
      for (auto &b : artistNames(rArtist))
        if (a == b) shared = true;
    if (!shared) return 0;
    score += 4;
  }
  if (!album.empty()) {
    if (squash(album) == squash(rAlbum)) score += 5;
    else if (squash(coreTitle(album)) == squash(coreTitle(rAlbum))) score += 3;
  }
  return score;
}

inline std::string urlEncode(const std::string &s) {
  const char *hex = "0123456789ABCDEF";
  std::string out;
  for (unsigned char c : s) {
    if (c < 0x80 && (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')) out += (char)c;
    else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
  }
  return out;
}

// Apple returns a 100x100 cover address. Ask for our screen size instead.
// Returns "" unless it is an https address on Apple's picture server.
inline std::string coverUrl(const std::string &url) {
  const std::string scheme = "https://", host = ".mzstatic.com";
  if (url.compare(0, scheme.size(), scheme) != 0) return "";
  size_t slash = url.find('/', scheme.size());
  if (slash == std::string::npos || slash < scheme.size() + host.size()) return "";
  if (url.compare(slash - host.size(), host.size(), host) != 0) return "";
  return url.substr(0, url.rfind('/')) + "/240x240bb.jpg";
}

inline uint32_t hashText(const std::string &s) {
  uint32_t h = 2166136261u;
  for (unsigned char c : s) { h ^= c; h *= 16777619u; }
  return h ? h : 1;
}

// Songs on one album share a cover, so they share a key.
inline uint32_t coverKey(const std::string &title, const std::string &artist, const std::string &album) {
  return hashText(squash(artist) + "|" + squash(album.empty() ? title : album));
}

// Reads the size of a JPEG. Fails on damaged files and on "progressive" JPEGs,
// which the clip cannot draw.
inline bool jpegSize(const uint8_t *d, size_t n, int &w, int &h) {
  if (n < 4 || d[0] != 0xFF || d[1] != 0xD8) return false;
  size_t i = 2;
  while (i + 9 < n) {
    if (d[i] != 0xFF) return false;
    uint8_t m = d[i + 1];
    if (m == 0xFF) { i++; continue; }
    if (m == 0xC0 || m == 0xC1) {
      h = d[i + 5] << 8 | d[i + 6];
      w = d[i + 7] << 8 | d[i + 8];
      return w > 0 && h > 0;
    }
    if (m == 0xDA || m == 0xD9 || (m >= 0xC2 && m <= 0xCF && m != 0xC4 && m != 0xC8 && m != 0xCC)) return false;
    size_t len = d[i + 2] << 8 | d[i + 3];
    if (len < 2) return false;
    i += 2 + len;
  }
  return false;
}

// The iPhone types a curly apostrophe in names like "Anu's iPhone" but people
// often type a straight one. Returns the other spelling, or the same text.
inline std::string otherApostrophe(const std::string &s) {
  const std::string curly = "\xE2\x80\x99";
  std::string out;
  for (size_t i = 0; i < s.size(); i++) {
    if (s.compare(i, 3, curly) == 0) { out += '\''; i += 2; }
    else if (s[i] == '\'') out += curly;
    else out += s[i];
  }
  return out;
}

// The built-in screen font has no Indian scripts, emoji or similar.
inline bool fontCanShow(const std::string &s) {
  for (size_t i = 0; i < s.size(); i++) {
    unsigned char c = s[i];
    if (c >= 0xF0) return false;
    if (c == 0xE0 && i + 1 < s.size() && (unsigned char)s[i + 1] >= 0xA4) return false;
  }
  return !s.empty();
}

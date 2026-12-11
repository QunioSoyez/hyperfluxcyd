#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

// A downloaded album-art JPEG kept in RAM (so a flip can redraw it without downloading again).
struct ArtBuffer {
  uint8_t* data = nullptr;
  size_t len = 0;
  void clear();  // frees the bytes

  ArtBuffer() = default;
  ~ArtBuffer() { clear(); }
  ArtBuffer(const ArtBuffer&) = delete;  // owns its memory: no copies
  ArtBuffer& operator=(const ArtBuffer&) = delete;
};

// Downloads a Last.fm image URL through the art-converter Worker (any image -> 300x300 baseline
// JPEG) over verified HTTPS. False on TLS/HTTP error, missing or >100 KB Content-Length, or a short
// read; `out` is cleared first and stays empty on failure.
bool artDownload(const std::string& lastfmUrl, ArtBuffer& out);

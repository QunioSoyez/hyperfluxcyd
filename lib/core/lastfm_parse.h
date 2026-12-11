#pragma once
#include <string>

// One result from Last.fm's user.getRecentTracks (limit=1), track[0] only.
struct NowPlaying {
  bool playing = false;  // track[0]["@attr"]["nowplaying"] == "true"
  std::string title, artist, album;
  std::string imageUrl;  // image with size "extralarge", "" if none
};

enum class LfmResult {
  Ok,       // parsed; out filled (playing may be false)
  ApiError, // Last.fm returned {"error": n, "message": ...} (bad key, unknown user, rate limit...)
  BadJson,  // not JSON, or no "recenttracks"
};

// Parses a getRecentTracks response. `out` is only changed when the result is Ok.
// "track" may be an array or a single object; an empty array means not playing.
LfmResult parseRecentTracks(const char* json, NowPlaying& out);

// Same song: title, artist and album all match (the image URL is ignored).
bool sameTrack(const NowPlaying& a, const NowPlaying& b);

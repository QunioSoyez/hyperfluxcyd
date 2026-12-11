#include "lastfm_parse.h"

#include <ArduinoJson.h>

namespace {

void readTrack(JsonObjectConst t, NowPlaying& np) {
  np.playing = (t["@attr"]["nowplaying"] | "") == std::string("true");
  np.title = t["name"] | "";
  np.artist = t["artist"]["#text"] | "";
  np.album = t["album"]["#text"] | "";
  np.imageUrl.clear();
  for (JsonObjectConst img : t["image"].as<JsonArrayConst>()) {  // match by size, not index
    if ((img["size"] | "") == std::string("extralarge")) {
      np.imageUrl = img["#text"] | "";
      break;
    }
  }
}

}  // namespace

LfmResult parseRecentTracks(const char* json, NowPlaying& out) {
  // limit=1 responses are ~2 KB (now-playing + last scrobble), so no filter is needed.
  JsonDocument doc;
  if (deserializeJson(doc, json)) return LfmResult::BadJson;
  if (!doc["error"].isNull()) return LfmResult::ApiError;

  JsonVariantConst tracks = doc["recenttracks"]["track"];
  if (doc["recenttracks"].isNull()) return LfmResult::BadJson;

  NowPlaying np;  // default: not playing
  if (tracks.is<JsonArrayConst>()) {
    if (tracks.size() > 0) readTrack(tracks[0], np);
  } else if (tracks.is<JsonObjectConst>()) {
    readTrack(tracks.as<JsonObjectConst>(), np);
  }
  out = np;
  return LfmResult::Ok;
}

bool sameTrack(const NowPlaying& a, const NowPlaying& b) {
  return a.title == b.title && a.artist == b.artist && a.album == b.album;
}

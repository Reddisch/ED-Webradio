#include "Icy.h"

#include "Http.h"
#include "Log.h"
#include "Util.h"

#include <thread>

namespace {

std::string CodecFromContentType(std::string ct) {
  ct = ToLower(ct);
  if (ct.find("mpeg") != std::string::npos || ct.find("mp3") != std::string::npos) return "MP3";
  if (ct.find("aac") != std::string::npos || ct.find("mp4") != std::string::npos) return "AAC";
  if (ct.find("ogg") != std::string::npos) return "OGG";
  if (ct.find("opus") != std::string::npos) return "OPUS";
  if (ct.find("flac") != std::string::npos) return "FLAC";
  return {};
}

std::string ParseStreamTitle(const std::string& meta) {
  // StreamTitle='Artist - Title';StreamUrl='...';   (the title itself may contain quotes)
  const auto start = meta.find("StreamTitle='");
  if (start == std::string::npos) return {};
  const size_t b = start + 13;
  auto e = meta.find("';", b);
  if (e == std::string::npos) e = meta.rfind('\'');
  if (e == std::string::npos || e < b) return {};
  return Trim(FixEncoding(meta.substr(b, e - b)));
}

bool SleepFor(const std::atomic<bool>& stop, int ms) {
  for (int t = 0; t < ms && !stop.load(); t += 100) Sleep(100);
  return !stop.load();
}

}  // namespace

void IcyWatcher::Start(const std::string& url) {
  Stop();
  auto shared = std::make_shared<Shared>();
  shared_ = shared;
  {
    const std::string lc = ToLower(url);
    if (lc.find(".m3u8") != std::string::npos) return;  // HLS: no ICY metadata
  }
  std::thread([shared, url] {
    int failures = 0;
    bool loggedHeaders = false;
    while (!shared->stop.load()) {
      http::Head head;
      std::string error;
      size_t metaint = 0, skip = 0;
      enum { Audio, Length, Meta } phase = Audio;
      size_t metaLen = 0;
      std::string meta;
      bool gotMeta = false;
      bool headersSeen = false;

      auto onData = [&](const char* d, size_t n) -> bool {
        if (!headersSeen) {
          headersSeen = true;
          metaint = (size_t)atoi(head.Header("icy-metaint").c_str());
          skip = metaint;
          std::lock_guard lock(shared->mutex);
          auto& info = shared->info;
          info.name = head.Header("icy-name");
          info.genre = head.Header("icy-genre");
          info.bitrate = atoi(head.Header("icy-br").c_str());
          info.codec = CodecFromContentType(head.Header("content-type"));
          ++info.version;
          if (metaint == 0) return false;
        }
        size_t i = 0;
        while (i < n) {
          if (phase == Audio) {
            const size_t take = std::min(skip, n - i);
            skip -= take;
            i += take;
            if (skip == 0) phase = Length;
          } else if (phase == Length) {
            metaLen = (size_t)(unsigned char)d[i++] * 16;
            if (metaLen == 0) {  // no metadata in this block, the title did not change
              phase = Audio;
              skip = metaint;
              // first block without metadata: the server only sends it on changes; keep the old title
              gotMeta = true;
              return false;
            }
            phase = Meta;
            meta.clear();
          } else {
            const size_t take = std::min(metaLen - meta.size(), n - i);
            meta.append(d + i, take);
            i += take;
            if (meta.size() == metaLen) {
              const std::string title = ParseStreamTitle(meta);
              std::lock_guard lock(shared->mutex);
              if (title != shared->info.title) {
                shared->info.title = title;
                ++shared->info.version;
              }
              gotMeta = true;
              return false;
            }
          }
        }
        return !shared->stop.load();
      };

      const bool ok = http::Stream(url, {"Icy-MetaData: 1"}, head, onData, error, &shared->stop);
      if (shared->stop.load()) break;
      if (!loggedHeaders && headersSeen) {
        loggedHeaders = true;
        Log("icy %s: metaint=%zu name='%s' br=%s type=%s", url.c_str(), metaint, head.Header("icy-name").c_str(),
            head.Header("icy-br").c_str(), head.Header("content-type").c_str());
      }
      if (headersSeen && metaint == 0) break;  // stream has no titles
      if (!ok || !gotMeta) {
        if (++failures >= 6) break;
        if (!SleepFor(shared->stop, 15000)) break;
        continue;
      }
      failures = 0;
      if (!SleepFor(shared->stop, 12000)) break;
    }
  }).detach();
}

void IcyWatcher::Stop() {
  if (shared_) shared_->stop = true;
  shared_.reset();
}

IcyWatcher::Info IcyWatcher::Get() const {
  if (!shared_) return {};
  std::lock_guard lock(shared_->mutex);
  return shared_->info;
}

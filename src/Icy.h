#pragma once

#include <atomic>
#include <memory>
#include <mutex>
#include <string>

// Reads the "now playing" title of a Shoutcast/Icecast stream (ICY metadata) on a background
// thread. It connects every few seconds, reads up to the first metadata block and disconnects again,
// so it does not double the bandwidth of the stream.
class IcyWatcher {
 public:
  struct Info {
    std::string title;    // StreamTitle, empty if none
    std::string name;     // icy-name
    std::string genre;    // icy-genre
    std::string codec;    // from content-type
    int bitrate = 0;      // icy-br
    int version = 0;      // increases whenever something changed
  };

  ~IcyWatcher() { Stop(); }
  void Start(const std::string& url);
  void Stop();
  Info Get() const;

 private:
  struct Shared {
    std::atomic<bool> stop{false};
    mutable std::mutex mutex;
    Info info;
  };
  std::shared_ptr<Shared> shared_;
};

#pragma once

#include <atomic>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace http {

struct Head {
  int status = 0;
  std::map<std::string, std::string> headers;  // lower-case names
  std::string Header(const std::string& name) const {
    auto it = headers.find(name);
    return it == headers.end() ? std::string() : it->second;
  }
};

// GET request; onData receives the body in chunks and returns false to stop reading.
// Returns false (with `error` set) when the request could not be made or the status is not 2xx.
bool Stream(const std::string& url, const std::vector<std::string>& extraHeaders, Head& head,
            const std::function<bool(const char*, size_t)>& onData, std::string& error,
            const std::atomic<bool>* cancel = nullptr);

// Whole body, at most maxBytes.
bool Get(const std::string& url, std::string& body, std::string& error, size_t maxBytes = 4 << 20,
         Head* head = nullptr);

std::string UrlEncode(const std::string& s);

// .pls / .m3u / .asx playlist -> first stream URL; anything else is returned unchanged.
std::string ResolvePlaylist(const std::string& url);

}  // namespace http

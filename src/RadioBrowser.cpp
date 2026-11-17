#include "RadioBrowser.h"

#include "Http.h"
#include "Log.h"
#include "Util.h"

#include <nlohmann/json.hpp>

#include <atomic>
#include <set>
#include <thread>

namespace {

const char* kServers[] = {"de1.api.radio-browser.info", "fi1.api.radio-browser.info",
                          "de2.api.radio-browser.info", "all.api.radio-browser.info"};
std::atomic<int> g_server{0};  // last server that answered

bool Query(const std::string& pathAndQuery, std::string& body, std::string& error) {
  const int first = g_server.load();
  for (int k = 0; k < (int)std::size(kServers); ++k) {
    const int s = (first + k) % (int)std::size(kServers);
    if (http::Get(std::string("https://") + kServers[s] + pathAndQuery, body, error)) {
      g_server = s;
      return true;
    }
    Log("radio-browser %s: %s", kServers[s], error.c_str());
  }
  return false;
}

std::string Str(const nlohmann::json& o, const char* key) {
  auto it = o.find(key);
  if (it == o.end() || !it->is_string()) return {};
  return Trim(it->get<std::string>());
}

}  // namespace

void SearchStations(HWND notify, uint64_t id, const std::string& text, bool byTag) {
  std::thread([notify, id, text, byTag] {
    auto* result = new SearchResult;
    result->id = id;
    std::string q = "/json/stations/search?limit=80&hidebroken=true&order=clickcount&reverse=true&";
    q += byTag ? "tag=" : "name=";
    q += http::UrlEncode(Trim(text));
    std::string body, error;
    if (!Query(q, body, error)) {
      result->error = error;
    } else {
      try {
        const auto j = nlohmann::json::parse(body);
        std::set<std::string> seen;
        for (const auto& o : j) {
          Station st;
          st.name = Str(o, "name");
          st.url = Str(o, "url_resolved");
          if (st.url.empty()) st.url = Str(o, "url");
          if (st.name.empty() || st.url.empty() || !seen.insert(st.url).second) continue;
          st.genre = Str(o, "tags");
          // tags are a comma list, keep the first few readable
          {
            std::string g;
            int n = 0;
            size_t start = 0;
            while (start < st.genre.size() && n < 4) {
              size_t c = st.genre.find(',', start);
              std::string t = Trim(st.genre.substr(start, c == std::string::npos ? std::string::npos : c - start));
              if (!t.empty()) {
                if (!g.empty()) g += ", ";
                g += t;
                ++n;
              }
              if (c == std::string::npos) break;
              start = c + 1;
            }
            st.genre = g;
          }
          st.country = Str(o, "countrycode");
          st.codec = Upper(Str(o, "codec"));
          if (st.codec == "UNKNOWN") st.codec.clear();
          st.bitrate = o.value("bitrate", 0);
          st.homepage = Str(o, "homepage");
          st.uuid = Str(o, "stationuuid");
          result->stations.push_back(std::move(st));
        }
      } catch (const std::exception& e) {
        result->error = e.what();
      }
    }
    Log("search '%s' (%s): %zu stations %s", text.c_str(), byTag ? "tag" : "name", result->stations.size(),
        result->error.c_str());
    if (!PostMessageW(notify, WM_APP_SEARCH, 0, (LPARAM)result)) delete result;
  }).detach();
}

void ReportStationClick(const std::string& uuid) {
  if (uuid.empty()) return;
  std::thread([uuid] {
    std::string body, error;
    Query("/json/url/" + http::UrlEncode(uuid), body, error);
  }).detach();
}

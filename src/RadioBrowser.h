#pragma once

#include "Config.h"

#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

constexpr UINT WM_APP_SEARCH = WM_APP + 3;  // lParam: SearchResult* (receiver deletes it)

struct SearchResult {
  uint64_t id = 0;
  std::vector<Station> stations;
  std::string error;
};

// Station search in the community database radio-browser.info, on a background thread.
// byTag: search the genre tags instead of the station name.
void SearchStations(HWND notify, uint64_t id, const std::string& text, bool byTag);

// Tells radio-browser.info that a station from the search was played (their API asks for this,
// it keeps the popularity ranking useful). Fire and forget.
void ReportStationClick(const std::string& uuid);

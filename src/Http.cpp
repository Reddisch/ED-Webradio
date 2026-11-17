#include "Http.h"

#include "Log.h"
#include "Util.h"

#include <windows.h>
#include <winhttp.h>

#include <memory>
#include <sstream>

namespace http {
namespace {

HINTERNET Session() {
  static HINTERNET session = [] {
    HINTERNET s = WinHttpOpen(L"EDWebradio/" EDWR_VERSION, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                              WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s)  // older Windows without automatic proxy support
      s = WinHttpOpen(L"EDWebradio/" EDWR_VERSION, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
                      WINHTTP_NO_PROXY_BYPASS, 0);
    if (s) {
      DWORD decompression = WINHTTP_DECOMPRESSION_FLAG_ALL;
      WinHttpSetOption(s, WINHTTP_OPTION_DECOMPRESSION, &decompression, sizeof(decompression));
    }
    return s;
  }();
  return session;
}

struct HandleCloser {
  void operator()(void* h) const {
    if (h) WinHttpCloseHandle(h);
  }
};
using Handle = std::unique_ptr<void, HandleCloser>;

std::string LastError(const char* what) {
  return std::string(what) + " (" + std::to_string(GetLastError()) + ")";
}

}  // namespace

bool Stream(const std::string& url, const std::vector<std::string>& extraHeaders, Head& head,
            const std::function<bool(const char*, size_t)>& onData, std::string& error,
            const std::atomic<bool>* cancel) {
  head = {};
  if (!Session()) {
    error = LastError("WinHttpOpen");
    return false;
  }
  std::wstring wurl = Widen(url);
  URL_COMPONENTS uc{};
  uc.dwStructSize = sizeof(uc);
  uc.dwHostNameLength = (DWORD)-1;
  uc.dwUrlPathLength = (DWORD)-1;
  uc.dwExtraInfoLength = (DWORD)-1;
  if (!WinHttpCrackUrl(wurl.c_str(), (DWORD)wurl.size(), 0, &uc)) {
    error = "invalid URL";
    return false;
  }
  const std::wstring host(uc.lpszHostName, uc.dwHostNameLength);
  std::wstring path(uc.lpszUrlPath, uc.dwUrlPathLength);
  path.append(uc.lpszExtraInfo, uc.dwExtraInfoLength);
  if (path.empty()) path = L"/";
  const bool secure = uc.nScheme == INTERNET_SCHEME_HTTPS;

  Handle connect(WinHttpConnect(Session(), host.c_str(), uc.nPort, 0));
  if (!connect) {
    error = LastError("connect");
    return false;
  }
  Handle request(WinHttpOpenRequest(connect.get(), L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                    WINHTTP_DEFAULT_ACCEPT_TYPES, secure ? WINHTTP_FLAG_SECURE : 0));
  if (!request) {
    error = LastError("request");
    return false;
  }
  WinHttpSetTimeouts(request.get(), 6000, 8000, 8000, 10000);
  std::wstring hdrs;
  for (const auto& h : extraHeaders) hdrs += Widen(h) + L"\r\n";
  if (!WinHttpSendRequest(request.get(), hdrs.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : hdrs.c_str(),
                          hdrs.empty() ? 0 : (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
      !WinHttpReceiveResponse(request.get(), nullptr)) {
    error = LastError("no response");
    return false;
  }

  DWORD status = 0, size = sizeof(status);
  WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                      WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
  head.status = (int)status;
  size = 0;
  WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_RAW_HEADERS_CRLF, WINHTTP_HEADER_NAME_BY_INDEX, nullptr,
                      &size, WINHTTP_NO_HEADER_INDEX);
  if (size) {
    std::wstring raw(size / sizeof(wchar_t), L'\0');
    if (WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_RAW_HEADERS_CRLF, WINHTTP_HEADER_NAME_BY_INDEX,
                            raw.data(), &size, WINHTTP_NO_HEADER_INDEX)) {
      std::istringstream lines(Narrow(raw));
      std::string line;
      while (std::getline(lines, line)) {
        const auto colon = line.find(':');
        if (colon == std::string::npos) continue;
        head.headers[ToLower(Trim(line.substr(0, colon)))] = FixEncoding(Trim(line.substr(colon + 1)));
      }
    }
  }
  if (status < 200 || status >= 300) {
    error = "HTTP " + std::to_string(status);
    return false;
  }

  std::vector<char> buf(16384);
  for (;;) {
    if (cancel && cancel->load()) return true;
    DWORD read = 0;
    if (!WinHttpReadData(request.get(), buf.data(), (DWORD)buf.size(), &read)) {
      error = LastError("read");
      return false;
    }
    if (read == 0) return true;
    if (!onData(buf.data(), read)) return true;
  }
}

bool Get(const std::string& url, std::string& body, std::string& error, size_t maxBytes, Head* headOut) {
  body.clear();
  Head head;
  const bool ok = Stream(url, {}, head, [&](const char* d, size_t n) {
    body.append(d, std::min(n, maxBytes - body.size()));
    return body.size() < maxBytes;
  }, error);
  if (headOut) *headOut = head;
  return ok;
}

std::string UrlEncode(const std::string& s) {
  static const char* hex = "0123456789ABCDEF";
  std::string out;
  for (unsigned char c : s) {
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      out += (char)c;
    } else {
      out += '%';
      out += hex[c >> 4];
      out += hex[c & 15];
    }
  }
  return out;
}

std::string ResolvePlaylist(const std::string& url) {
  std::string path = ToLower(url.substr(0, url.find_first_of("?#")));
  auto endsWith = [&](const char* ext) {
    const size_t n = strlen(ext);
    return path.size() >= n && path.compare(path.size() - n, n, ext) == 0;
  };
  const bool pls = endsWith(".pls"), m3u = endsWith(".m3u"), asx = endsWith(".asx");
  if (!pls && !m3u && !asx) return url;

  std::string body, error;
  if (!Get(url, body, error, 256 * 1024)) {
    Log("playlist %s: %s", url.c_str(), error.c_str());
    return url;
  }
  std::istringstream lines(body);
  std::string line;
  while (std::getline(lines, line)) {
    line = Trim(line);
    std::string candidate;
    if (pls) {
      const auto eq = line.find('=');
      if (eq != std::string::npos && ToLower(line.substr(0, 4)) == "file") candidate = Trim(line.substr(eq + 1));
    } else if (m3u) {
      if (!line.empty() && line[0] != '#') candidate = line;
    } else {
      const auto href = ToLower(line).find("href=\"");
      if (href != std::string::npos) {
        const auto end = line.find('"', href + 6);
        if (end != std::string::npos) candidate = line.substr(href + 6, end - href - 6);
      }
    }
    const std::string lc = ToLower(candidate);
    if (lc.rfind("http://", 0) == 0 || lc.rfind("https://", 0) == 0) {
      Log("playlist %s -> %s", url.c_str(), candidate.c_str());
      return candidate;
    }
  }
  Log("playlist %s: no stream URL found", url.c_str());
  return url;
}

}  // namespace http

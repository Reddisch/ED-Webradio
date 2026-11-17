#include "Duck.h"

#include "Log.h"
#include "Util.h"

#include <audiopolicy.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <shlobj.h>
#include <winrt/base.h>

using winrt::com_ptr;

// ---------------------------------------------------------------------------
// other programs' audio
// ---------------------------------------------------------------------------

ProcessAudioMonitor::~ProcessAudioMonitor() { Release(); }

void ProcessAudioMonitor::Release() {
  for (auto& s : sessions_) s.meter->Release();
  sessions_.clear();
}

std::string ProcessAudioMonitor::ProcessName(DWORD pid) {
  auto it = names_.find(pid);
  if (it != names_.end()) return it->second;
  std::string name;
  if (HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
    wchar_t buf[MAX_PATH];
    DWORD size = MAX_PATH;
    if (QueryFullProcessImageNameW(p, 0, buf, &size)) {
      std::wstring w(buf, size);
      name = Narrow(w.substr(w.find_last_of(L"\\/") + 1));
    }
    CloseHandle(p);
  }
  names_[pid] = name;
  return name;
}

void ProcessAudioMonitor::Scan(const std::vector<std::string>& names) {
  Release();
  if (names_.size() > 500) names_.clear();  // process ids get reused
  com_ptr<IMMDeviceEnumerator> en;
  if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(en.put())))) return;
  com_ptr<IMMDeviceCollection> devices;
  if (FAILED(en->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, devices.put()))) return;
  UINT count = 0;
  devices->GetCount(&count);
  const DWORD self = GetCurrentProcessId();
  for (UINT i = 0; i < count; ++i) {
    com_ptr<IMMDevice> dev;
    com_ptr<IAudioSessionManager2> mgr;
    com_ptr<IAudioSessionEnumerator> list;
    if (FAILED(devices->Item(i, dev.put())) ||
        FAILED(dev->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, mgr.put_void())) ||
        FAILED(mgr->GetSessionEnumerator(list.put())))
      continue;
    int n = 0;
    list->GetCount(&n);
    for (int k = 0; k < n; ++k) {
      com_ptr<IAudioSessionControl> ctl;
      if (FAILED(list->GetSession(k, ctl.put()))) continue;
      auto ctl2 = ctl.try_as<IAudioSessionControl2>();
      DWORD pid = 0;
      if (!ctl2 || FAILED(ctl2->GetProcessId(&pid)) || pid == 0 || pid == self) continue;
      const std::string exe = ProcessName(pid);
      const std::string lc = ToLower(exe);
      bool match = false;
      for (const auto& nm : names)
        if (!nm.empty() && lc.find(ToLower(nm)) != std::string::npos) match = true;
      if (!match) continue;
      if (auto meter = ctl.try_as<IAudioMeterInformation>()) sessions_.push_back({meter.detach(), exe});
    }
  }
}

float ProcessAudioMonitor::Update(const std::vector<std::string>& names, std::string* who) {
  const double now = NowSeconds();
  // new programs / audio devices appear from time to time: look again every 3 seconds
  if (now >= nextScan_ || names != scannedFor_) {
    scannedFor_ = names;
    Scan(names);
    nextScan_ = now + 3.0;
  }
  float best = 0;
  for (const auto& s : sessions_) {
    float peak = 0;
    if (SUCCEEDED(s.meter->GetPeakValue(&peak)) && peak > best) {
      best = peak;
      if (who) *who = s.process;
    }
  }
  return best;
}

// ---------------------------------------------------------------------------
// game journal
// ---------------------------------------------------------------------------

JournalWatcher::~JournalWatcher() { Close(); }

void JournalWatcher::Close() {
  if (handle_ != INVALID_HANDLE_VALUE) CloseHandle(handle_);
  handle_ = INVALID_HANDLE_VALUE;
}

std::vector<std::string> JournalWatcher::Poll() {
  std::vector<std::string> events;
  const double now = NowSeconds();
  if (now >= nextDirScan_) {  // the game starts a new journal file per session
    nextDirScan_ = now + 5.0;
    if (dir_.empty()) {
      PWSTR saved = nullptr;
      if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_SavedGames, 0, nullptr, &saved))) {
        dir_ = std::wstring(saved) + L"\\Frontier Developments\\Elite Dangerous";
        CoTaskMemFree(saved);
      }
    }
    WIN32_FIND_DATAW fd;
    HANDLE f = FindFirstFileW((dir_ + L"\\Journal.*.log").c_str(), &fd);
    std::wstring newest;
    FILETIME newestTime{};
    if (f != INVALID_HANDLE_VALUE) {
      do {
        if (CompareFileTime(&fd.ftLastWriteTime, &newestTime) > 0) {
          newestTime = fd.ftLastWriteTime;
          newest = fd.cFileName;
        }
      } while (FindNextFileW(f, &fd));
      FindClose(f);
    }
    if (!newest.empty() && newest != file_) {
      const bool first = file_.empty();
      Close();
      file_ = newest;
      partial_.clear();
      handle_ = CreateFileW((dir_ + L"\\" + file_).c_str(), GENERIC_READ,
                            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
      offset_ = 0;
      if (first && handle_ != INVALID_HANDLE_VALUE) {  // old entries are history: start at the end
        LARGE_INTEGER size{};
        GetFileSizeEx(handle_, &size);
        offset_ = (uint64_t)size.QuadPart;
      }
      Log("journal: %s", Narrow(file_).c_str());
    }
  }
  if (handle_ == INVALID_HANDLE_VALUE) return events;

  LARGE_INTEGER size{};
  if (!GetFileSizeEx(handle_, &size) || (uint64_t)size.QuadPart <= offset_) return events;
  LARGE_INTEGER pos;
  pos.QuadPart = (LONGLONG)offset_;
  SetFilePointerEx(handle_, pos, nullptr, FILE_BEGIN);
  std::string buf((size_t)std::min<uint64_t>((uint64_t)size.QuadPart - offset_, 1 << 20), '\0');
  DWORD read = 0;
  if (!ReadFile(handle_, buf.data(), (DWORD)buf.size(), &read, nullptr)) return events;
  offset_ += read;
  partial_.append(buf.data(), read);

  size_t start = 0;
  for (size_t nl; (nl = partial_.find('\n', start)) != std::string::npos; start = nl + 1) {
    const std::string line = partial_.substr(start, nl - start);
    const auto k = line.find("\"event\":");
    if (k == std::string::npos) continue;
    const auto q1 = line.find('"', k + 8);
    const auto q2 = q1 == std::string::npos ? q1 : line.find('"', q1 + 1);
    if (q2 != std::string::npos) events.push_back(line.substr(q1 + 1, q2 - q1 - 1));
  }
  partial_.erase(0, start);
  return events;
}

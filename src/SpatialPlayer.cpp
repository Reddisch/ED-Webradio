#include "SpatialPlayer.h"

#include "Log.h"
#include "Util.h"
#include "VrSpeaker.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <condition_variable>
#include <mutex>
#include <thread>

#include <memorybuffer.h>

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.Numerics.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.Audio.h>
#include <winrt/Windows.Media.Core.h>
#include <winrt/Windows.Media.Devices.h>
#include <winrt/Windows.Media.Effects.h>
#include <winrt/Windows.Media.MediaProperties.h>
#include <winrt/Windows.Media.Render.h>

using namespace winrt;
using namespace winrt::Windows::Media;
using namespace winrt::Windows::Media::Audio;
using winrt::Windows::Media::MediaProperties::AudioEncodingProperties;

struct SpatialPlayer::Session {
  std::mutex mutex;
  std::condition_variable cv;
  std::string url;
  Callback cb;
  bool stop = false;
  bool changed = true;  // gain or params
  bool finished = false;
  bool hasPending = false;  // reported by one of the audio objects, handled by the worker
  Event pending = Event::Ended;
  std::string pendingDetail;
  double gain = 1.0;
  SpatialParams params;
  std::atomic<float> left{0.0f}, right{0.0f};  // peak levels of the stream

  void Signal(Event e, std::string detail) {
    {
      std::lock_guard lock(mutex);
      if (hasPending) return;
      hasPending = true;
      pending = e;
      pendingDetail = std::move(detail);
    }
    cv.notify_all();
  }
  // The lock is held during the callback, so that Stop() can guarantee silence afterwards.
  void Report(Event e, const std::string& detail = {}) {
    std::lock_guard lock(mutex);
    if (!stop) cb(e, detail);
  }
};

namespace {

constexpr float kUnityDistance = 1.0f;  // full level up to here, then 1/distance
constexpr double kHeadroom = 0.6;       // the HRTF raises the level at the near ear by up to 8 dB
constexpr double kCabinGain = 1.8;      // makes up for what the loudspeaker filter takes away

// Windows' HRTF (HrtfDspCpu.dll) corrupts its heap when one instance is set up while another one is
// being torn down, e.g. when skipping quickly through the stations: only one may exist at a time.
std::mutex g_hrtfMutex;

AudioEncodingProperties FloatFormat(uint32_t channels) {
  auto p = AudioEncodingProperties::CreatePcm(48000, channels, 32);  // the HRTF needs 48 kHz
  p.Subtype(L"Float");
  return p;
}

winrt::Windows::Foundation::Numerics::float3 ToPosition(const SpatialParams& p) {
  // AudioGraph: +x = right, +y = up, -z = ahead
  constexpr float rad = 3.14159265f / 180.0f;
  const float az = p.azimuth * rad, el = p.elevation * rad;
  return {p.distance * std::sin(az) * std::cos(el), p.distance * std::sin(el),
          -p.distance * std::cos(az) * std::cos(el)};
}

// Where the sound comes from right now: the loudspeaker in VR, or the fixed place around the head.
class Place {
 public:
  winrt::Windows::Foundation::Numerics::float3 Update(const SpatialParams& p, double now) {
    if (!p.vrSpeaker) {
      seen_ = -1;
      return ToPosition(p);
    }
    vr::Offset o;
    const vr::Speaker found = reader_.Read(p.vrWindow, o);
    if (found == vr::Speaker::Found) {
      if (seen_ < 0) Log("spatial: following the loudspeaker in VR");
      seen_ = now;
      last_ = {o.x, o.y, o.z};
      // the direction is undefined inside the head
      const float d = std::sqrt(o.x * o.x + o.y * o.y + o.z * o.z);
      if (d < 0.1f) last_ = {0.0f, 0.0f, -0.1f};
    } else if (seen_ >= 0 && found != vr::Speaker::NoHead && now - seen_ > kHold) {
      Log("spatial: the loudspeaker in VR is gone, back to the fixed place");
      seen_ = -1;
    }
    return seen_ >= 0 ? last_ : ToPosition(p);
  }

 private:
  static constexpr double kHold = 10.0;  // the game stops rendering for seconds while it loads: don't jump
  vr::SpeakerReader reader_;
  winrt::Windows::Foundation::Numerics::float3 last_{};
  double seen_ = -1;  // < 0: not following
};

std::string Hex(HRESULT hr) {
  char b[16];
  snprintf(b, sizeof(b), "0x%08lX", (unsigned long)hr);
  return b;
}

// Peak levels of the stream since the last call. Without data the graph renders exact zeros.
struct Peaks {
  float ch[2] = {0.0f, 0.0f};
  size_t samples = 0;
};
Peaks ReadPeaks(const AudioFrameOutputNode& tap) {
  Peaks p;
  const auto frame = tap.GetFrame();
  const auto buffer = frame.LockBuffer(AudioBufferAccessMode::Read);
  const auto ref = buffer.CreateReference();
  BYTE* data = nullptr;
  UINT32 capacity = 0;
  check_hresult(ref.as<::Windows::Foundation::IMemoryBufferByteAccess>()->GetBuffer(&data, &capacity));
  const size_t n = std::min<size_t>(buffer.Length(), capacity) / sizeof(float);
  for (size_t i = 0; i < n; ++i) {
    float v;
    memcpy(&v, data + i * sizeof(float), sizeof(v));
    p.ch[i & 1] = std::max(p.ch[i & 1], std::abs(v));
  }
  p.samples = n;
  return p;
}

struct DeviceFailure {
  std::string what;
};

}  // namespace

void SpatialPlayer::Play(const std::string& url, Callback cb) {
  Stop();
  auto s = std::make_shared<Session>();
  s->url = url;
  s->cb = std::move(cb);
  s->gain = gain_;
  s->params = params_;
  session_ = last_ = s;
  std::thread(Run, s).detach();  // opening a stream can hang in the network: never wait for it
}

void SpatialPlayer::Stop() {
  if (!session_) return;
  {
    std::lock_guard lock(session_->mutex);
    session_->stop = true;
  }
  session_->cv.notify_all();
  session_ = nullptr;
}

void SpatialPlayer::Shutdown() {
  Stop();
  if (!last_) return;
  std::unique_lock lock(last_->mutex);
  last_->cv.wait_for(lock, std::chrono::seconds(2), [&] { return last_->finished; });
}

void SpatialPlayer::Levels(float& left, float& right) const {
  left = session_ ? session_->left.load() : 0.0f;
  right = session_ ? session_->right.load() : 0.0f;
}

void SpatialPlayer::SetGain(double gain) {
  gain_ = gain;
  if (!session_) return;
  {
    std::lock_guard lock(session_->mutex);
    session_->gain = gain;
    session_->changed = true;
  }
  session_->cv.notify_all();
}

void SpatialPlayer::SetParams(const SpatialParams& p) {
  params_ = p;
  if (!session_) return;
  {
    std::lock_guard lock(session_->mutex);
    session_->params = p;
    session_->changed = true;
  }
  session_->cv.notify_all();
}

void SpatialPlayer::Run(std::shared_ptr<Session> s) {
  init_apartment(apartment_type::multi_threaded);
  AudioGraph graph{nullptr};
  Core::MediaSource source{nullptr};
  MediaSourceAudioInputNode input{nullptr};
  std::unique_lock hrtf(g_hrtfMutex, std::defer_lock);  // held until the graph is gone
  try {
    // source (stereo) -> cabin effects -> mono + HRTF -> volume -> headphones
    AudioGraphSettings settings(Render::AudioRenderCategory::Media);
    settings.EncodingProperties(FloatFormat(2));
    const auto created = AudioGraph::CreateAsync(settings).get();
    graph = created.Graph();
    if (!graph) throw DeviceFailure{"audio graph: " + Hex(created.ExtendedError())};
    const auto device = graph.CreateDeviceOutputNodeAsync().get();
    if (!device.DeviceOutputNode()) throw DeviceFailure{"audio device: " + Hex(device.ExtendedError())};

    source = Core::MediaSource::CreateFromUri(winrt::Windows::Foundation::Uri(Widen(s->url)));
    const auto opened = graph.CreateMediaSourceAudioInputNodeAsync(source).get();
    input = opened.Node();
    if (!input) {
      const std::string detail = "stream: " + Hex(opened.ExtendedError());
      switch (opened.Status()) {
        case MediaSourceAudioInputNodeCreationStatus::NetworkError: s->Report(Event::NetworkError, detail); break;
        case MediaSourceAudioInputNodeCreationStatus::FormatNotSupported:
          s->Report(Event::FormatError, detail);
          break;
        default:  // 0xC00D001A: the server answers "not found"
          s->Report(opened.ExtendedError() == HRESULT(0xC00D001A) ? Event::NetworkError : Event::OtherError, detail);
          break;
      }
    } else if (hrtf.lock(); [&] {  // opening may take long: the lock is only taken now
                 std::lock_guard lock(s->mutex);
                 return !s->stop;  // else: another station has been chosen meanwhile
               }()) {
      AudioNodeEmitter emitter(AudioNodeEmitterShape::CreateOmnidirectional(),
                               AudioNodeEmitterDecayModel::CreateNatural(0.02, 1.0, kUnityDistance, 100.0),
                               AudioNodeEmitterSettings::DisableDoppler);
      emitter.SpatialAudioModel(SpatialAudioModel::ObjectBased);  // HRTF; FoldDown would only pan
      Place place;
      winrt::Windows::Foundation::Numerics::float3 position{};
      SpatialParams params;
      {
        std::lock_guard lock(s->mutex);
        params = s->params;
      }
      position = place.Update(params, NowSeconds());
      emitter.Position(position);

      const auto cabin = graph.CreateSubmixNode(FloatFormat(2));
      EqualizerEffectDefinition eq(graph);
      {
        struct Band {
          double hz, gain, width;
        };
        const Band bands[] = {{70, 0.13, 2.0}, {220, 0.6, 1.5}, {2200, 1.5, 1.6}, {12000, 0.2, 2.0}};
        for (uint32_t i = 0; i < eq.Bands().Size() && i < 4; ++i) {
          const auto b = eq.Bands().GetAt(i);
          b.FrequencyCenter(bands[i].hz);
          b.Gain(bands[i].gain);
          b.Bandwidth(bands[i].width);
        }
      }
      ReverbEffectDefinition reverb(graph);
      reverb.WetDryMix(22);
      reverb.DecayTime(0.3);
      reverb.RoomSize(8);
      reverb.ReflectionsDelay(4);
      reverb.ReverbDelay(6);
      cabin.EffectDefinitions().Append(eq);
      cabin.EffectDefinitions().Append(reverb);
      cabin.OutgoingGain(kCabinGain);
      bool cabinOn = true;

      const auto spatial = graph.CreateSubmixNode(FloatFormat(1), emitter);
      const auto volume = graph.CreateSubmixNode(FloatFormat(2));
      cabin.AddOutgoingConnection(spatial);
      spatial.AddOutgoingConnection(volume);
      volume.AddOutgoingConnection(device.DeviceOutputNode());

      input.AddOutgoingConnection(cabin);
      const auto tap = graph.CreateFrameOutputNode(FloatFormat(2));  // before the volume: works when muted too
      input.AddOutgoingConnection(tap);

      // the audio objects only leave a note, the loop below acts on it
      const auto completed = input.MediaSourceCompleted(
          auto_revoke, [s](auto&&, auto&&) { s->Signal(Event::Ended, "stream ended"); });
      const auto broken = graph.UnrecoverableErrorOccurred(auto_revoke, [s](auto&&, auto&& a) {
        s->Signal(Event::DeviceError, "audio graph error " + std::to_string((int)a.Error()));
      });
      // e.g. the VR headset's headphones become the default device: start again on the new one
      const auto moved = Devices::MediaDevice::DefaultAudioRenderDeviceChanged(auto_revoke, [s](auto&&, auto&& a) {
        if (a.Role() == Devices::AudioDeviceRole::Default) s->Signal(Event::Ended, "default audio device changed");
      });

      bool started = false, playing = false;
      double lastSignal = NowSeconds();
      while (true) {
        double gain = 0;
        bool changed = false;
        {
          std::unique_lock lock(s->mutex);
          // following the head: more often, so that the sound does not lag behind
          s->cv.wait_for(lock, std::chrono::milliseconds(params.vrSpeaker ? 10 : 25),
                         [&] { return s->stop || s->changed || s->hasPending; });
          if (s->stop) break;
          if (s->hasPending) {
            s->cb(s->pending, s->pendingDetail);
            break;
          }
          changed = s->changed;
          s->changed = false;
          gain = s->gain;
          params = s->params;
        }
        if (changed) {
          volume.OutgoingGain(gain * kHeadroom);
          if (params.cabin != cabinOn) {
            cabinOn = params.cabin;
            cabin.OutgoingGain(cabinOn ? kCabinGain : 1.0);
            for (const auto& e : {Effects::IAudioEffectDefinition(eq), Effects::IAudioEffectDefinition(reverb)})
              cabinOn ? cabin.EnableEffectsByDefinition(e) : cabin.DisableEffectsByDefinition(e);
          }
        }
        if (const auto target = place.Update(params, NowSeconds()); target != position) {
          position = target;
          emitter.Position(position);
        }
        if (!started) {  // only now, so that nothing is heard at full volume
          started = true;
          graph.Start();
        }
        // There is no buffering event, and the position of a live stream always stays 0: listen to the
        // signal instead. A station may be silent for a moment, so wait a little before saying so.
        const double now = NowSeconds();
        const Peaks peaks = ReadPeaks(tap);
        if (peaks.samples > 0) {
          s->left = peaks.ch[0];
          s->right = peaks.ch[1];
        }
        if (peaks.ch[0] > 0.0f || peaks.ch[1] > 0.0f) {
          lastSignal = now;
          if (!playing) {
            playing = true;
            s->Report(Event::Playing);
          }
        } else if (playing && now - lastSignal > 3.0) {
          playing = false;
          s->Report(Event::Buffering);
        }
      }
    }
  } catch (const DeviceFailure& e) {
    s->Report(Event::DeviceError, e.what);
  } catch (const hresult_error& e) {
    s->Report(Event::OtherError, Trim(Narrow(std::wstring(e.message()))) + " (" + Hex(e.code()) + ")");
  }
  try {
    if (graph) graph.Stop();
    if (input) input.Close();
    if (graph) graph.Close();
    if (source) source.Close();
  } catch (const hresult_error&) {
  }
  graph = nullptr;
  input = nullptr;
  source = nullptr;
  if (hrtf.owns_lock()) hrtf.unlock();
  {
    std::lock_guard lock(s->mutex);
    s->finished = true;
  }
  s->cv.notify_all();
}

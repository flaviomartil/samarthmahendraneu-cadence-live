// Cadence WASAPI loopback capture helper (Windows parity for the macOS
// CoreAudio Process Tap in ../cadence-audio-tap/main.swift).
//
// CLI contract (identical to the macOS helper, plus --pid):
//   cadence-audio-tap --out <output.wav> [--meta <result.json>]
//                     [--duration 8] [--pid 1234] [--process Live]
//                     [--no-global] [--global-only]
//
// Capture strategy:
//   1. Per-process loopback (Windows 10 build 20348+ / Windows 11) via
//      ActivateAudioInterfaceAsync with AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK.
//      Only audio rendered by the target process tree (Ableton Live) is captured.
//   2. Fallback: classic WASAPI loopback on the default render endpoint captures
//      the whole system mix. This is recorded honestly in the meta "mode" field
//      as wasapi_loopback(global_fallback,...) so callers never mistake it for
//      per-process audio. --no-global disables this fallback.
//
// The stream is initialized in shared mode with AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM
// requesting 16-bit PCM stereo at 44.1 kHz, so packets are written to the WAV
// file verbatim (same 16-bit PCM WAV layout as the macOS helper).

#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <mmreg.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audioclientactivationparams.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#pragma comment(lib, "ole32.lib")

#ifndef VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK
#define VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK L"\\\\?\\SWD#MMDEVAPI#{0.0.0.00000000}.{00000000-0000-0000-0000-000000000000}"
#endif

namespace {

// MARK: - Small helpers

std::string toLower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

std::string jsonEscape(const std::string& s) {
  std::string out;
  out.reserve(s.size() + 8);
  for (char c : s) {
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if (static_cast<unsigned char>(c) < 0x20) {
          char buf[8];
          std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned char>(c));
          out += buf;
        } else {
          out += c;
        }
    }
  }
  return out;
}

std::string trimCopy(const std::string& s) {
  const auto begin = s.find_first_not_of(" \t\r\n");
  if (begin == std::string::npos) return "";
  const auto end = s.find_last_not_of(" \t\r\n");
  return s.substr(begin, end - begin + 1);
}

// MARK: - 16-bit PCM WAV writer (placeholder header, patched on close)

class WavFileWriter {
 public:
  explicit WavFileWriter(const std::string& path) : path_(path) {}
  ~WavFileWriter() { Close(); }

  bool Open() {
    if (fopen_s(&file_, path_.c_str(), "wb") != 0 || file_ == nullptr) return false;
    const uint8_t header[44] = {};
    return std::fwrite(header, 1, sizeof(header), file_) == sizeof(header);
  }

  bool Append(const void* data, size_t bytes) {
    if (file_ == nullptr || bytes == 0) return true;
    const size_t written = std::fwrite(data, 1, bytes, file_);
    dataBytes_ += static_cast<uint32_t>(written);
    return written == bytes;
  }

  void Close() {
    if (file_ == nullptr) return;
    const uint32_t sampleRate = 44100;
    const uint16_t channels = 2;
    const uint16_t bitsPerSample = 16;
    const uint16_t blockAlign = channels * bitsPerSample / 8;
    const uint32_t byteRate = sampleRate * blockAlign;
    const uint32_t chunkSize = 36 + dataBytes_;
    uint8_t header[44] = {};
    std::memcpy(header, "RIFF", 4);
    std::memcpy(header + 4, &chunkSize, 4);
    std::memcpy(header + 8, "WAVE", 4);
    std::memcpy(header + 12, "fmt ", 4);
    const uint32_t fmtSize = 16;
    std::memcpy(header + 16, &fmtSize, 4);
    const uint16_t formatTag = 1;  // PCM
    std::memcpy(header + 20, &formatTag, 2);
    std::memcpy(header + 22, &channels, 2);
    std::memcpy(header + 24, &sampleRate, 4);
    std::memcpy(header + 28, &byteRate, 4);
    std::memcpy(header + 32, &blockAlign, 2);
    std::memcpy(header + 34, &bitsPerSample, 2);
    std::memcpy(header + 36, "data", 4);
    std::memcpy(header + 40, &dataBytes_, 4);
    std::fseek(file_, 0, SEEK_SET);
    std::fwrite(header, 1, sizeof(header), file_);
    std::fclose(file_);
    file_ = nullptr;
  }

 private:
  std::string path_;
  FILE* file_ = nullptr;
  uint32_t dataBytes_ = 0;
};

// MARK: - Process discovery (Toolhelp snapshot, mirrors the macOS hint search)

DWORD ResolvePidFromProcessHint(const std::string& hint) {
  const std::string needle = toLower(trimCopy(hint));
  HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snapshot == INVALID_HANDLE_VALUE) return 0;

  DWORD bestExact = 0;
  DWORD bestAbleton = 0;
  DWORD bestHint = 0;
  PROCESSENTRY32W entry = {};
  entry.dwSize = sizeof(entry);
  if (Process32FirstW(snapshot, &entry)) {
    do {
      std::string exe;
      for (const wchar_t* p = entry.szExeFile; *p != L'\0'; ++p) {
        exe += (*p >= 0 && *p < 128) ? static_cast<char>(*p) : '?';
      }
      const std::string lower = toLower(exe);
      if (lower == "ableton live.exe" && bestExact == 0) {
        bestExact = entry.th32ProcessID;
      } else if (lower.find("ableton") != std::string::npos && bestAbleton == 0) {
        bestAbleton = entry.th32ProcessID;
      } else if (!needle.empty() && lower.find(needle) != std::string::npos && bestHint == 0) {
        bestHint = entry.th32ProcessID;
      }
    } while (Process32NextW(snapshot, &entry));
  }
  CloseHandle(snapshot);
  if (bestExact != 0) return bestExact;
  if (bestAbleton != 0) return bestAbleton;
  return bestHint;
}

// MARK: - Per-process loopback activation (Windows 10 build 20348+)

class ActivationHandler final : public IActivateAudioInterfaceCompletionHandler {
 public:
  ActivationHandler() : done_(CreateEventW(nullptr, FALSE, FALSE, nullptr)) {}

  // IUnknown declares no virtual destructor, so this intentionally has no override.
  ~ActivationHandler() {
    if (client_ != nullptr) client_->Release();
    if (done_ != nullptr) CloseHandle(done_);
  }

  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
    if (ppv == nullptr) return E_POINTER;
    if (IsEqualIID(riid, IID_IUnknown) ||
        IsEqualIID(riid, __uuidof(IActivateAudioInterfaceCompletionHandler))) {
      *ppv = static_cast<IActivateAudioInterfaceCompletionHandler*>(this);
      AddRef();
      return S_OK;
    }
    *ppv = nullptr;
    return E_NOINTERFACE;
  }

  ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(InterlockedIncrement(&refCount_)); }

  ULONG STDMETHODCALLTYPE Release() override {
    const ULONG count = static_cast<ULONG>(InterlockedDecrement(&refCount_));
    if (count == 0) delete this;
    return count;
  }

  HRESULT STDMETHODCALLTYPE ActivateCompleted(IActivateAudioInterfaceAsyncOperation* operation) override {
    HRESULT hrActivate = E_UNEXPECTED;
    IUnknown* unknown = nullptr;
    HRESULT hr = operation->GetActivateResult(&hrActivate, &unknown);
    if (SUCCEEDED(hr) && SUCCEEDED(hrActivate) && unknown != nullptr) {
      hr = unknown->QueryInterface(__uuidof(IAudioClient), reinterpret_cast<void**>(&client_));
      if (FAILED(hr)) hrActivate = hr;
    }
    if (unknown != nullptr) unknown->Release();
    result_ = SUCCEEDED(hr) ? hrActivate : hr;
    if (done_ != nullptr) SetEvent(done_);
    return S_OK;
  }

  HANDLE DoneEvent() const { return done_; }
  HRESULT Result() const { return result_; }
  IAudioClient* Client() const { return client_; }

 private:
  volatile LONG refCount_ = 1;
  HANDLE done_ = nullptr;
  HRESULT result_ = E_PENDING;
  IAudioClient* client_ = nullptr;
};

// Returns an IAudioClient (caller releases) or nullptr with *errorOut set.
IAudioClient* ActivateProcessLoopbackClient(DWORD pid, HRESULT* errorOut) {
  AUDIOCLIENT_ACTIVATION_PARAMS params = {};
  params.ActivationType = AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK;
  params.ProcessLoopbackParams.TargetProcessId = pid;
  params.ProcessLoopbackParams.ProcessLoopbackMode = PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE;

  PROPVARIANT activateParams = {};
  activateParams.vt = VT_BLOB;
  activateParams.blob.cbSize = sizeof(params);
  activateParams.blob.pBlobData = reinterpret_cast<BYTE*>(&params);

  ActivationHandler* handler = new ActivationHandler();
  IActivateAudioInterfaceAsyncOperation* operation = nullptr;
  HRESULT hr = ActivateAudioInterfaceAsync(VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK, __uuidof(IAudioClient),
                                           &activateParams, handler, &operation);
  if (operation != nullptr) operation->Release();
  if (FAILED(hr)) {
    handler->Release();
    *errorOut = hr;
    return nullptr;
  }
  const DWORD wait = WaitForSingleObject(handler->DoneEvent(), 10000);
  if (wait != WAIT_OBJECT_0) {
    handler->Release();
    *errorOut = HRESULT_FROM_WIN32(ERROR_TIMEOUT);
    return nullptr;
  }
  *errorOut = handler->Result();
  IAudioClient* client = handler->Client();
  // Client() borrowed the handler-owned reference; keep it alive past Release().
  if (client != nullptr) client->AddRef();
  handler->Release();
  if (FAILED(*errorOut)) {
    if (client != nullptr) client->Release();
    return nullptr;
  }
  return client;
}

// Classic system loopback: default render endpoint + AUDCLNT_STREAMFLAGS_LOOPBACK.
IAudioClient* ActivateGlobalLoopbackClient(HRESULT* errorOut) {
  IMMDeviceEnumerator* enumerator = nullptr;
  HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                                reinterpret_cast<void**>(&enumerator));
  if (FAILED(hr)) {
    *errorOut = hr;
    return nullptr;
  }
  IMMDevice* device = nullptr;
  hr = enumerator->GetDefaultAudioEndpoint(eRender, eMultimedia, &device);
  enumerator->Release();
  if (FAILED(hr)) {
    *errorOut = hr;
    return nullptr;
  }
  IAudioClient* client = nullptr;
  hr = device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&client));
  device->Release();
  *errorOut = hr;
  return SUCCEEDED(hr) ? client : nullptr;
}

struct CaptureResult {
  std::string mode;
  uint32_t sampleRate = 44100;
  uint16_t channels = 2;
};

bool RecordWithClient(IAudioClient* client, const std::string& outPath, double durationSec, CaptureResult* result,
                      std::string* error) {
  WAVEFORMATEX format = {};
  format.wFormatTag = WAVE_FORMAT_PCM;
  format.nChannels = 2;
  format.nSamplesPerSec = 44100;
  format.wBitsPerSample = 16;
  format.nBlockAlign = format.nChannels * format.wBitsPerSample / 8;
  format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;

  HANDLE sampleReady = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  if (sampleReady == nullptr) {
    *error = "CreateEventW failed for WASAPI capture notification";
    return false;
  }

  HRESULT hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED,
                                  AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK |
                                      AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM,
                                  0, 0, &format, nullptr);
  if (FAILED(hr)) {
    CloseHandle(sampleReady);
    char buf[96];
    std::snprintf(buf, sizeof(buf), "IAudioClient::Initialize failed (HRESULT 0x%08lx)",
                  static_cast<unsigned long>(hr));
    *error = buf;
    return false;
  }
  hr = client->SetEventHandle(sampleReady);
  if (FAILED(hr)) {
    CloseHandle(sampleReady);
    *error = "IAudioClient::SetEventHandle failed";
    return false;
  }

  IAudioCaptureClient* captureClient = nullptr;
  hr = client->GetService(__uuidof(IAudioCaptureClient), reinterpret_cast<void**>(&captureClient));
  if (FAILED(hr)) {
    CloseHandle(sampleReady);
    *error = "IAudioClient::GetService(IAudioCaptureClient) failed";
    return false;
  }

  WavFileWriter writer(outPath);
  if (!writer.Open()) {
    captureClient->Release();
    CloseHandle(sampleReady);
    *error = "failed to open output WAV for writing: " + outPath;
    return false;
  }

  result->sampleRate = format.nSamplesPerSec;
  result->channels = format.nChannels;

  hr = client->Start();
  if (FAILED(hr)) {
    writer.Close();
    captureClient->Release();
    CloseHandle(sampleReady);
    *error = "IAudioClient::Start failed";
    return false;
  }

  const ULONGLONG deadline = GetTickCount64() + static_cast<ULONGLONG>(durationSec * 1000.0);
  bool ok = true;
  while (true) {
    const ULONGLONG now = GetTickCount64();
    if (now >= deadline) break;
    const DWORD remainingMs = static_cast<DWORD>(std::min<ULONGLONG>(100, deadline - now));
    const DWORD wait = WaitForSingleObject(sampleReady, remainingMs);
    if (wait == WAIT_FAILED) {
      *error = "WaitForSingleObject failed while capturing WASAPI loopback audio";
      ok = false;
      break;
    }
    UINT32 packetFrames = 0;
    while (SUCCEEDED(captureClient->GetNextPacketSize(&packetFrames)) && packetFrames > 0) {
      BYTE* data = nullptr;
      UINT32 frames = 0;
      DWORD flags = 0;
      hr = captureClient->GetBuffer(&data, &frames, &flags, nullptr, nullptr);
      if (FAILED(hr)) {
        *error = "IAudioCaptureClient::GetBuffer failed";
        ok = false;
        break;
      }
      const size_t bytes = static_cast<size_t>(frames) * format.nBlockAlign;
      if ((flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0 || data == nullptr) {
        const std::vector<uint8_t> silence(bytes, 0);
        if (!silence.empty()) writer.Append(silence.data(), silence.size());
      } else if (!writer.Append(data, bytes)) {
        *error = "failed writing captured audio to WAV";
        captureClient->ReleaseBuffer(frames);
        ok = false;
        break;
      }
      captureClient->ReleaseBuffer(frames);
    }
    if (!ok) break;
  }

  client->Stop();
  writer.Close();
  captureClient->Release();
  CloseHandle(sampleReady);
  return ok;
}

struct Options {
  std::string out;
  std::string meta;
  double durationSec = 8.0;
  DWORD pid = 0;
  std::string processHint = "Live";
  bool globalFallback = true;
  bool globalOnly = false;
};

Options ParseArgs(int argc, char** argv, bool* help) {
  Options opts;
  *help = false;
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    auto nextValue = [&](const char* flag) -> std::string {
      if (i + 1 < argc) {
        ++i;
        return argv[i];
      }
      std::fprintf(stderr, "Missing value for %s\n", flag);
      return "";
    };
    if (arg == "--help" || arg == "-h") {
      *help = true;
    } else if (arg == "--out") {
      opts.out = nextValue("--out");
    } else if (arg == "--meta") {
      opts.meta = nextValue("--meta");
    } else if (arg == "--duration") {
      opts.durationSec = std::strtod(nextValue("--duration").c_str(), nullptr);
    } else if (arg == "--pid") {
      opts.pid = static_cast<DWORD>(std::strtoul(nextValue("--pid").c_str(), nullptr, 10));
    } else if (arg == "--process") {
      opts.processHint = nextValue("--process");
    } else if (arg == "--no-global") {
      opts.globalFallback = false;
    } else if (arg == "--global-only") {
      opts.globalOnly = true;
    }
  }
  return opts;
}

void WriteMeta(const std::string& path, const std::string& json) {
  if (path.empty()) return;
  FILE* f = nullptr;
  if (fopen_s(&f, path.c_str(), "wb") == 0 && f != nullptr) {
    std::fwrite(json.data(), 1, json.size(), f);
    std::fclose(f);
  }
}

const char* kUsage =
    "Usage: cadence-audio-tap --out <output.wav> [--meta <result.json>] [--duration 8] "
    "[--pid 1234] [--process Live] [--no-global] [--global-only]\n";

}  // namespace

int main(int argc, char** argv) {
  bool help = false;
  const Options opts = ParseArgs(argc, argv, &help);
  if (help) {
    std::fputs(kUsage, stdout);
    return 0;
  }
  if (opts.out.empty()) {
    std::fputs(kUsage, stderr);
    return 2;
  }

  const double durationSec = std::max(0.5, std::min(30.0, opts.durationSec > 0 ? opts.durationSec : 8.0));

  HRESULT hrCo = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  const bool coInitialized = SUCCEEDED(hrCo) || hrCo == RPC_E_CHANGED_MODE;

  std::string error;
  CaptureResult result;
  bool ok = false;

  DWORD pid = opts.pid;
  if (pid == 0 && !opts.globalOnly) {
    pid = ResolvePidFromProcessHint(opts.processHint);
  }

  IAudioClient* client = nullptr;
  HRESULT activationError = S_OK;
  if (!opts.globalOnly && pid != 0) {
    client = ActivateProcessLoopbackClient(pid, &activationError);
    if (client != nullptr) {
      result.mode = "wasapi_process_loopback(pid=" + std::to_string(pid) + ")";
    }
  }

  if (client == nullptr) {
    if (!opts.globalOnly && pid != 0 && !opts.globalFallback) {
      char buf[160];
      std::snprintf(buf, sizeof(buf),
                    "WASAPI per-process loopback failed for pid %lu (HRESULT 0x%08lx); "
                    "requires Windows 10 build 20348+ and --no-global disables system-loopback fallback",
                    static_cast<unsigned long>(pid), static_cast<unsigned long>(activationError));
      error = buf;
    } else if (opts.globalOnly || pid == 0 || opts.globalFallback) {
      HRESULT globalError = S_OK;
      client = ActivateGlobalLoopbackClient(&globalError);
      if (client != nullptr) {
        result.mode = opts.globalOnly ? "wasapi_loopback(global_only)"
                                      : (pid != 0 ? "wasapi_loopback(global_fallback,pid=" + std::to_string(pid) + ")"
                                                  : "wasapi_loopback(global)");
      } else {
        char buf[160];
        std::snprintf(buf, sizeof(buf), "WASAPI loopback activation failed (HRESULT 0x%08lx)",
                      static_cast<unsigned long>(globalError));
        error = buf;
        if (pid != 0 && FAILED(activationError)) {
          error += "; per-process activation also failed";
        }
      }
    } else {
      error = "Ableton Live audio process not found (start Ableton Live or pass --pid / --global-only)";
    }
  }

  if (client != nullptr) {
    std::string recordError;
    ok = RecordWithClient(client, opts.out, durationSec, &result, &recordError);
    if (!ok) error = recordError;
    client->Release();
  }

  if (coInitialized && hrCo != RPC_E_CHANGED_MODE) CoUninitialize();

  if (ok) {
    const std::string json = "{\"ok\":true,\"mode\":\"" + jsonEscape(result.mode) +
                             "\",\"sampleRate\":" + std::to_string(result.sampleRate) +
                             ",\"channels\":" + std::to_string(result.channels) + ",\"pid\":" +
                             std::to_string(pid) + ",\"out\":\"" + jsonEscape(opts.out) + "\"}";
    WriteMeta(opts.meta, json);
    std::printf("%s\n", json.c_str());
    return 0;
  }

  if (error.empty()) error = "WASAPI loopback capture failed";
  WriteMeta(opts.meta, "{\"ok\":false,\"error\":\"" + jsonEscape(error) + "\"}");
  std::fprintf(stderr, "cadence-audio-tap error: %s\n", error.c_str());
  return 1;
}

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
//   2. Explicit --global-only captures the system mix on the default render
//      endpoint and reports wasapi_loopback(global_only) in the result.
//
// The stream is initialized in shared mode with AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM
// requesting 16-bit PCM stereo at 44.1 kHz, so packets are written to the WAV
// file verbatim (same 16-bit PCM WAV layout as the macOS helper).

#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objidl.h>
#include <propidl.h>
#include <tlhelp32.h>
#include <mmreg.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audioclientactivationparams.h>

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <regex>
#include <string>
#include <vector>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "mmdevapi.lib")

namespace {

std::wstring toLower(std::wstring s) {
  std::transform(s.begin(), s.end(), s.begin(), [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
  return s;
}

std::string toUtf8(const std::wstring& value) {
  if (value.empty()) return {};
  const int wideLength = static_cast<int>(value.size());
  const int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), wideLength, nullptr, 0, nullptr, nullptr);
  if (size <= 0) return {};
  std::string utf8(size, '\0');
  if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), wideLength, utf8.data(), size, nullptr, nullptr)) {
    return {};
  }
  return utf8;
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

// MARK: - 16-bit PCM WAV writer (placeholder header, patched on close)

class WavFileWriter {
 public:
  explicit WavFileWriter(const std::wstring& path) : path_(path) {}
  ~WavFileWriter() {
    if (file_ != nullptr) {
      std::fclose(file_);
      _wremove(path_.c_str());
    }
  }

  bool Open() {
    if (_wfopen_s(&file_, path_.c_str(), L"wb") != 0 || file_ == nullptr) return false;
    const uint8_t header[44] = {};
    return std::fwrite(header, 1, sizeof(header), file_) == sizeof(header);
  }

  bool Empty() const { return dataBytes_ == 0; }

  bool Append(const void* data, size_t bytes) {
    if (file_ == nullptr) return false;
    if (bytes == 0) return true;
    const size_t written = std::fwrite(data, 1, bytes, file_);
    dataBytes_ += static_cast<uint32_t>(written);
    return written == bytes;
  }

  bool Finish() {
    if (file_ == nullptr) return false;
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
    const bool wroteHeader =
        std::fseek(file_, 0, SEEK_SET) == 0 && std::fwrite(header, 1, sizeof(header), file_) == sizeof(header);
    const bool closed = std::fclose(file_) == 0;
    file_ = nullptr;
    if (!wroteHeader || !closed) _wremove(path_.c_str());
    return wroteHeader && closed;
  }

 private:
  std::wstring path_;
  FILE* file_ = nullptr;
  uint32_t dataBytes_ = 0;
};

// MARK: - Process discovery

bool IsLiveExecutable(const std::wstring& name) {
  static const std::wregex executable(LR"(ableton live(?: [0-9]+(?:\.[0-9]+)*(?: (?:suite|standard|intro|lite))?(?: beta)?)?\.exe)");
  return std::regex_match(name, executable);
}

DWORD ResolvePidFromProcessHint(const std::wstring& hint) {
  const std::wstring needle = toLower(hint);
  const bool targetLive = needle == L"live" || needle == L"ableton live" || needle == L"ableton live.exe";
  DWORD matchedPid = 0;
  HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snapshot == INVALID_HANDLE_VALUE) return 0;

  PROCESSENTRY32W entry = {};
  entry.dwSize = sizeof(entry);
  if (Process32FirstW(snapshot, &entry)) {
    do {
      const std::wstring name = toLower(entry.szExeFile);
      if (targetLive ? name == L"ableton live.exe" : name == needle) {
        matchedPid = entry.th32ProcessID;
        break;
      }
      if (matchedPid == 0 && (targetLive ? IsLiveExecutable(name) : name == needle + L".exe")) {
        matchedPid = entry.th32ProcessID;
      }
    } while (Process32NextW(snapshot, &entry));
  }
  CloseHandle(snapshot);
  return matchedPid;
}

// MARK: - Per-process loopback activation (Windows 10 build 20348+)

class ActivationHandler final : public IActivateAudioInterfaceCompletionHandler, public IAgileObject {
 public:
  ActivationHandler() : done_(CreateEventW(nullptr, FALSE, FALSE, nullptr)) {}

  // IUnknown declares no virtual destructor, so this intentionally has no override.
  ~ActivationHandler() {
    if (client_ != nullptr) client_->Release();
    if (done_ != nullptr) CloseHandle(done_);
  }

  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
    if (ppv == nullptr) return E_POINTER;
    if (IsEqualIID(riid, __uuidof(IUnknown)) ||
        IsEqualIID(riid, __uuidof(IActivateAudioInterfaceCompletionHandler))) {
      *ppv = static_cast<IActivateAudioInterfaceCompletionHandler*>(this);
    } else if (IsEqualIID(riid, __uuidof(IAgileObject))) {
      *ppv = static_cast<IAgileObject*>(this);
    } else {
      *ppv = nullptr;
      return E_NOINTERFACE;
    }
    AddRef();
    return S_OK;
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
  if (handler->DoneEvent() == nullptr) {
    *errorOut = HRESULT_FROM_WIN32(GetLastError());
    handler->Release();
    return nullptr;
  }

  IActivateAudioInterfaceAsyncOperation* operation = nullptr;
  HRESULT hr = ActivateAudioInterfaceAsync(VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK, __uuidof(IAudioClient),
                                           &activateParams, handler, &operation);
  if (FAILED(hr)) {
    if (operation != nullptr) operation->Release();
    handler->Release();
    *errorOut = hr;
    return nullptr;
  }
  const DWORD wait = WaitForSingleObject(handler->DoneEvent(), 10000);
  if (wait != WAIT_OBJECT_0) {
    *errorOut = HRESULT_FROM_WIN32(wait == WAIT_FAILED ? GetLastError() : ERROR_TIMEOUT);
    if (operation != nullptr) operation->Release();
    handler->Release();
    return nullptr;
  }
  *errorOut = handler->Result();
  IAudioClient* client = handler->Client();
  // Client() borrowed the handler-owned reference; keep it alive past Release().
  if (client != nullptr) client->AddRef();
  if (operation != nullptr) operation->Release();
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

bool RecordWithClient(IAudioClient* client, const std::wstring& outPath, double durationSec, CaptureResult* result,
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
    *error = "failed to open output WAV for writing: " + toUtf8(outPath);
    return false;
  }

  result->sampleRate = format.nSamplesPerSec;
  result->channels = format.nChannels;

  hr = client->Start();
  if (FAILED(hr)) {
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
    while (true) {
      UINT32 packetFrames = 0;
      hr = captureClient->GetNextPacketSize(&packetFrames);
      if (FAILED(hr)) {
        char buf[96];
        std::snprintf(buf, sizeof(buf), "IAudioCaptureClient::GetNextPacketSize failed (HRESULT 0x%08lx)",
                      static_cast<unsigned long>(hr));
        *error = buf;
        ok = false;
        break;
      }
      if (packetFrames == 0) break;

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
      bool written;
      if ((flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0 || data == nullptr) {
        const std::vector<uint8_t> silence(bytes, 0);
        written = writer.Append(silence.data(), silence.size());
      } else {
        written = writer.Append(data, bytes);
      }
      const HRESULT released = captureClient->ReleaseBuffer(frames);
      if (!written || FAILED(released)) {
        *error = !written ? "failed writing captured audio to WAV" : "IAudioCaptureClient::ReleaseBuffer failed";
        ok = false;
        break;
      }
    }
    if (!ok) break;
  }

  client->Stop();
  captureClient->Release();
  CloseHandle(sampleReady);
  if (!ok) return false;

  // An idle endpoint or process can produce no packets at all. Return playable
  // silence so the normal near-silent capture guidance remains available.
  if (writer.Empty()) {
    const size_t frames = static_cast<size_t>(durationSec * format.nSamplesPerSec);
    const std::vector<uint8_t> silence(frames * format.nBlockAlign, 0);
    if (!writer.Append(silence.data(), silence.size())) {
      *error = "failed writing silent audio to WAV";
      return false;
    }
  }
  if (!writer.Finish()) {
    *error = "failed finalizing captured WAV";
    return false;
  }
  return true;
}

struct Options {
  std::wstring out;
  std::wstring meta;
  double durationSec = 8.0;
  DWORD pid = 0;
  std::wstring processHint = L"Live";
  bool noGlobal = false;
  bool globalOnly = false;
  bool help = false;
  bool invalid = false;
};

Options ParseArgs(int argc, wchar_t** argv) {
  Options opts;
  for (int i = 1; i < argc; ++i) {
    const std::wstring arg = argv[i];
    auto nextValue = [&]() -> std::wstring {
      if (i + 1 < argc) return argv[++i];
      opts.invalid = true;
      return L"";
    };
    if (arg == L"--help" || arg == L"-h") {
      opts.help = true;
    } else if (arg == L"--out") {
      opts.out = nextValue();
    } else if (arg == L"--meta") {
      opts.meta = nextValue();
    } else if (arg == L"--duration") {
      const std::wstring value = nextValue();
      wchar_t* end = nullptr;
      opts.durationSec = std::wcstod(value.c_str(), &end);
      if (value.empty() || *end != L'\0' || !std::isfinite(opts.durationSec) || opts.durationSec <= 0) opts.invalid = true;
    } else if (arg == L"--pid") {
      const std::wstring value = nextValue();
      wchar_t* end = nullptr;
      errno = 0;
      const unsigned long parsed = std::wcstoul(value.c_str(), &end, 10);
      if (value.empty() || value[0] < L'0' || value[0] > L'9' || *end != L'\0' ||
          errno == ERANGE || parsed == 0 || parsed > MAXDWORD) {
        opts.invalid = true;
      } else {
        opts.pid = static_cast<DWORD>(parsed);
      }
    } else if (arg == L"--process") {
      opts.processHint = nextValue();
      if (opts.processHint.empty()) opts.invalid = true;
    } else if (arg == L"--no-global") {
      opts.noGlobal = true;
    } else if (arg == L"--global-only") {
      opts.globalOnly = true;
    } else {
      opts.invalid = true;
    }
  }
  return opts;
}

void WriteMeta(const std::wstring& path, const std::string& json) {
  if (path.empty()) return;
  FILE* f = nullptr;
  if (_wfopen_s(&f, path.c_str(), L"wb") == 0 && f != nullptr) {
    std::fwrite(json.data(), 1, json.size(), f);
    std::fclose(f);
  }
}

const char* kUsage =
    "Usage: cadence-audio-tap --out <output.wav> [--meta <result.json>] [--duration 8] "
    "[--pid 1234] [--process Live] [--no-global] [--global-only]\n";

}  // namespace

int wmain(int argc, wchar_t** argv) {
  const Options opts = ParseArgs(argc, argv);
  if (opts.help) {
    std::fputs(kUsage, stdout);
    return 0;
  }
  if (opts.invalid || opts.out.empty() || (opts.noGlobal && opts.globalOnly)) {
    std::fputs(kUsage, stderr);
    return 2;
  }

  const double durationSec = std::max(0.5, std::min(30.0, opts.durationSec));
  const HRESULT hrCo = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  std::string error;
  CaptureResult result;
  bool ok = false;
  DWORD pid = 0;
  IAudioClient* client = nullptr;
  HRESULT activationError = S_OK;

  if (FAILED(hrCo)) {
    error = "Could not initialize COM for WASAPI loopback";
  } else if (opts.globalOnly) {
    client = ActivateGlobalLoopbackClient(&activationError);
    if (client != nullptr) {
      result.mode = "wasapi_loopback(global_only)";
    } else {
      char buf[128];
      std::snprintf(buf, sizeof(buf), "WASAPI endpoint loopback activation failed (HRESULT 0x%08lx)",
                    static_cast<unsigned long>(activationError));
      error = buf;
    }
  } else {
    pid = opts.pid != 0 ? opts.pid : ResolvePidFromProcessHint(opts.processHint);
    if (pid == 0) {
      error = "Audio process not found (start Ableton Live or pass --pid)";
    } else {
      client = ActivateProcessLoopbackClient(pid, &activationError);
      if (client != nullptr) {
        result.mode = "wasapi_process_loopback(pid=" + std::to_string(pid) + ")";
      } else {
        char buf[160];
        std::snprintf(buf, sizeof(buf),
                      "WASAPI per-process loopback failed for pid %lu (HRESULT 0x%08lx); "
                      "requires Windows 10 build 20348+",
                      static_cast<unsigned long>(pid), static_cast<unsigned long>(activationError));
        error = buf;
      }
    }
  }

  if (client != nullptr) {
    std::string recordError;
    ok = RecordWithClient(client, opts.out, durationSec, &result, &recordError);
    if (!ok) error = recordError;
    client->Release();
  }

  if (SUCCEEDED(hrCo)) CoUninitialize();

  if (ok) {
    const std::string json = "{\"ok\":true,\"mode\":\"" + jsonEscape(result.mode) +
                             "\",\"sampleRate\":" + std::to_string(result.sampleRate) +
                             ",\"channels\":" + std::to_string(result.channels) + ",\"pid\":" +
                             std::to_string(pid) + ",\"out\":\"" + jsonEscape(toUtf8(opts.out)) + "\"}";
    WriteMeta(opts.meta, json);
    std::printf("%s\n", json.c_str());
    return 0;
  }

  if (error.empty()) error = "WASAPI loopback capture failed";
  WriteMeta(opts.meta, "{\"ok\":false,\"error\":\"" + jsonEscape(error) + "\"}");
  std::fprintf(stderr, "cadence-audio-tap error: %s\n", error.c_str());
  return 1;
}

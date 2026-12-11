// SPDX-License-Identifier: MIT
#include "cover_fetch.h"
#include "app_version.h"
#include "app_log.h"
#include "network.h"
#include "safe_file.h"
#include <cstring>
#include <filesystem>
#include <fstream>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#else
#include <curl/curl.h>
#endif

namespace {
const size_t coverLimit = 4 * 1024 * 1024; // covers are small; refuse anything huge

#ifdef _WIN32
// Windows: WinHTTP (part of Windows, uses the system's certificates and proxy settings).
// HTTPS only, no redirects, 8 s to connect and 30 s per transfer, like the curl version.
struct Handle { HINTERNET h = nullptr; ~Handle() { if (h) WinHttpCloseHandle(h); } };
// The request being downloaded. Closing it from another thread makes the blocking
// WinHTTP call return at once, so closing the library never waits for a slow server.
std::atomic<HINTERNET> activeRequest{nullptr};
struct ActiveRequest { ~ActiveRequest() { if (HINTERNET h = activeRequest.exchange(nullptr)) WinHttpCloseHandle(h); } };
void cancelHttps() { if (HINTERNET h = activeRequest.exchange(nullptr)) WinHttpCloseHandle(h); }
bool httpsGet(const std::string& url, std::string& body, long& status, std::string& error, const std::atomic<bool>& stop) {
 std::wstring wurl(url.begin(), url.end()); // cover URLs are percent-encoded ASCII
 wchar_t host[256] = {}, path[4096] = {};
 URL_COMPONENTS parts{};
 parts.dwStructSize = sizeof parts;
 parts.lpszHostName = host; parts.dwHostNameLength = 255;
 parts.lpszUrlPath = path; parts.dwUrlPathLength = 4095;
 if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &parts) || parts.nScheme != INTERNET_SCHEME_HTTPS) { error = "unsupported URL"; return false; }
 std::string agent = "AI1Emu/" AI1EMU_VERSION;
 Handle session{WinHttpOpen(std::wstring(agent.begin(), agent.end()).c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
 if (!session.h) { error = "WinHttpOpen " + std::to_string(GetLastError()); return false; }
 WinHttpSetTimeouts(session.h, 8000, 8000, 30000, 30000);
 Handle connection{WinHttpConnect(session.h, host, parts.nPort, 0)};
 if (!connection.h) { error = "WinHttpConnect " + std::to_string(GetLastError()); return false; }
 HINTERNET req = WinHttpOpenRequest(connection.h, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
 if (!req) { error = "WinHttpOpenRequest " + std::to_string(GetLastError()); return false; }
 activeRequest = req;
 ActiveRequest closeRequest; // closed here, or earlier by cancelHttps()
 struct { HINTERNET h; } request{req};
 if (stop) return true;
 DWORD never = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
 WinHttpSetOption(request.h, WINHTTP_OPTION_REDIRECT_POLICY, &never, sizeof never);
 if (!WinHttpSendRequest(request.h, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(request.h, nullptr)) {
  error = "request failed " + std::to_string(GetLastError());
  return false;
 }
 DWORD code = 0, size = sizeof code;
 WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &size, WINHTTP_NO_HEADER_INDEX);
 status = long(code);
 char buffer[16384];
 for (;;) {
  if (stop) return true;
  DWORD got = 0;
  if (!WinHttpReadData(request.h, buffer, sizeof buffer, &got)) { error = "read failed " + std::to_string(GetLastError()); return false; }
  if (!got) break;
  if (body.size() + got > coverLimit) { error = "response too large"; return false; }
  body.append(buffer, got);
 }
 return true;
}
#else
void cancelHttps() {} // curl's progress callback sees stop and ends the transfer
bool httpsGet(const std::string& url, std::string& body, long& status, std::string& error, const std::atomic<bool>& stop) {
 struct Sink { std::string* data; } sink{&body};
 CURL* curl = curl_easy_init();
 if (!curl) { error = "could not create request"; return false; }
 curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
 curl_easy_setopt(curl, CURLOPT_PROTOCOLS, CURLPROTO_HTTPS);
 curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L);
 curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
 curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
 curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8L);
 curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
 curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
 curl_easy_setopt(curl, CURLOPT_USERAGENT, "AI1Emu/" AI1EMU_VERSION);
 curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, +[](char* data, size_t a, size_t b, void* p) -> size_t {
  auto& s = *static_cast<Sink*>(p);
  size_t n = a * b;
  if (s.data->size() + n > coverLimit) return 0;
  s.data->append(data, n);
  return n;
 });
 curl_easy_setopt(curl, CURLOPT_WRITEDATA, &sink);
 curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
 curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, +[](void* p, curl_off_t, curl_off_t, curl_off_t, curl_off_t) -> int { return static_cast<const std::atomic<bool>*>(p)->load() ? 1 : 0; });
 curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &stop);
 CURLcode result = curl_easy_perform(curl);
 curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
 curl_easy_cleanup(curl);
 if (result != CURLE_OK && !stop) { error = std::to_string(int(result)) + " (" + curl_easy_strerror(result) + ")"; return false; }
 return true;
}
#endif
} // namespace

CoverFetcher::~CoverFetcher() {
 { std::lock_guard<std::mutex> lock(mutex); stop = true; }
 wake.notify_all();
 cancelHttps();
 if (thread) SDL_WaitThread(thread, nullptr);
}

void CoverFetcher::add(Job job) {
 if (failed) return;
 { std::lock_guard<std::mutex> lock(mutex); queue.push_back(std::move(job)); }
 if (!thread) { thread = SDL_CreateThread(entry, "ai1-cover-fetch", this); appLog(thread ? "Covers: download thread started" : "Covers: thread failed"); }
 wake.notify_one();
}

std::vector<std::string> CoverFetcher::takeFinished() {
 std::lock_guard<std::mutex> lock(mutex);
 std::vector<std::string> out;
 out.swap(finished);
 return out;
}

int CoverFetcher::entry(void* self) { static_cast<CoverFetcher*>(self)->run(); return 0; }

void CoverFetcher::run() {
 SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW); // the library screen always comes first
 if (!networkStart()) { failed = true; appLog("Covers: no network, stopping until next launch"); return; }
 unsigned saved = 0, none = 0;
 for (;;) {
  Job job;
  {
   std::unique_lock<std::mutex> lock(mutex);
   wake.wait(lock, [this] { return stop.load() || !queue.empty(); });
   if (stop) return;
   job = std::move(queue.front());
   queue.pop_front();
  }
  struct Sink { std::string data; } sink;
  long status = 0;
  std::string error;
  bool ok = httpsGet(job.url, sink.data, status, error, stop);
  if (stop) return;
  if (!ok) { failed = true; appLog("Covers: HTTPS error " + error + ", stopping until next launch"); return; }
  std::error_code ec;
  std::filesystem::create_directories(std::filesystem::path(job.dest).parent_path(), ec);
  if (status == 404) { std::ofstream(job.dest + ".none") << "No cover on libretro-thumbnails. Add your own in covers/.\n"; appLog("Covers: none online (" + std::to_string(++none) + ")"); continue; }
  static const char png[] = "\x89PNG\r\n\x1a\n";
  if (status != 200 || sink.data.size() < 8 || std::memcmp(sink.data.data(), png, 8) != 0) { appLog("Covers: skipped, HTTP " + std::to_string(status)); continue; }
  if (safeWriteFile(job.dest + ".png", sink.data.data(), sink.data.size())) {
   std::lock_guard<std::mutex> lock(mutex);
   finished.push_back(job.dest);
   ++saved;
  }
  if (saved && saved % 10 == 1) appLog("Covers: " + std::to_string(saved) + " saved so far");
 }
}

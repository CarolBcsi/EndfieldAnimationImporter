#pragma once
#include <windows.h>
#include <tlhelp32.h>
#include <winhttp.h>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace EaiUpdater {

inline constexpr const wchar_t* kGithubLatestApiUrl =
 L"https://api.github.com/repos/kevindaze/EndfieldAnimationImporter/releases/latest";
inline constexpr const wchar_t* kGithubReleasesPageUrl =
 L"https://github.com/kevindaze/EndfieldAnimationImporter/releases/latest";

struct SemVer {
 int major = 0;
 int minor = 0;
 int patch = 0;
 std::string suffix;
 bool valid = false;
};

inline std::string TrimAscii(std::string_view raw) {
 size_t start = 0;
 while (start < raw.size() && std::isspace(static_cast<unsigned char>(raw[start]))) ++start;
 size_t end = raw.size();
 while (end > start && std::isspace(static_cast<unsigned char>(raw[end - 1]))) --end;
 return std::string(raw.substr(start, end - start));
}

inline std::string LowerAscii(std::string_view raw) {
 std::string out(raw);
 for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
 return out;
}

inline SemVer ParseVersion(std::string_view raw) {
 SemVer out{};
 std::string s = TrimAscii(raw);
 if (!s.empty() && (s[0] == 'v' || s[0] == 'V')) s.erase(0, 1);
 if (s.empty()) return out;

 size_t pos = 0;
 auto readPart = [&](int& value) -> bool {
  if (pos >= s.size() || !std::isdigit(static_cast<unsigned char>(s[pos]))) return false;
  int v = 0;
  while (pos < s.size() && std::isdigit(static_cast<unsigned char>(s[pos]))) {
   if (v > 100000) return false;
   v = v * 10 + (s[pos] - '0');
   ++pos;
  }
  value = v;
  return true;
 };

 if (!readPart(out.major)) return out;
 if (pos < s.size() && s[pos] == '.') {
  ++pos;
  if (!readPart(out.minor)) return out;
 }
 if (pos < s.size() && s[pos] == '.') {
  ++pos;
  if (!readPart(out.patch)) return out;
 }
 if (pos < s.size()) {
  if (s[pos] == '-' || s[pos] == '_' || s[pos] == ' ') {
   out.suffix = LowerAscii(TrimAscii(std::string_view(s).substr(pos + 1)));
  } else {
   return SemVer{};
  }
 }
 out.valid = true;
 return out;
}

inline bool IsNewerVersion(std::string_view current, std::string_view candidate) {
 const auto cur = ParseVersion(current);
 const auto cand = ParseVersion(candidate);
 if (!cur.valid || !cand.valid) return false;
 if (cand.major != cur.major) return cand.major > cur.major;
 if (cand.minor != cur.minor) return cand.minor > cur.minor;
 if (cand.patch != cur.patch) return cand.patch > cur.patch;
 if (cur.suffix.empty() != cand.suffix.empty()) return cand.suffix.empty();
 return false;
}

struct ReleaseInfo {
 std::string version;
 std::string tag;
 std::string htmlUrl;
 std::string downloadUrl;
 std::string assetName;
 std::string notes;
 uint64_t assetSize = 0;
 bool valid = false;
};

inline bool ParseGithubRelease(const nlohmann::json& j, ReleaseInfo& out) {
 out = {};
 if (!j.is_object()) return false;
 if (j.value("draft", false)) return false;

 out.tag = TrimAscii(j.value("tag_name", std::string{}));
 const auto parsed = ParseVersion(out.tag);
 if (!parsed.valid) return false;
 out.version = std::to_string(parsed.major) + "." + std::to_string(parsed.minor) + "." + std::to_string(parsed.patch);
 if (!parsed.suffix.empty()) out.version += "-" + parsed.suffix;

 out.htmlUrl = TrimAscii(j.value("html_url", std::string{}));
 if (!out.htmlUrl.starts_with("https://")) {
  out.htmlUrl = "https://github.com/kevindaze/EndfieldAnimationImporter/releases/latest";
 }

 std::string body = j.value("body", std::string{});
 if (body.size() > 900) {
  size_t cut = 900;
  while (cut > 0 && (static_cast<unsigned char>(body[cut]) & 0xC0) == 0x80) --cut;
  body.resize(cut);
  body += "...";
 }
 out.notes = std::move(body);

 if (j.contains("assets") && j["assets"].is_array()) {
  int bestScore = -1;
  for (const auto& asset : j["assets"]) {
   if (!asset.is_object()) continue;
   const std::string name = asset.value("name", std::string{});
   const std::string url = asset.value("browser_download_url", std::string{});
   if (name.empty() || !url.starts_with("https://")) continue;
   const std::string lower = LowerAscii(name);
   if (!lower.ends_with(".zip")) continue;
   if (lower.find("source") != std::string::npos) continue;
   int score = 1;
   if (lower.find("win-x64") != std::string::npos) score += 10;
   if (lower.find("endfieldanimationimporter") != std::string::npos) score += 5;
   if (score > bestScore) {
    bestScore = score;
    out.assetName = name;
    out.downloadUrl = url;
    out.assetSize = asset.value("size", uint64_t(0));
   }
  }
 }
 out.valid = true;
 return true;
}

inline std::wstring LowerWide(std::wstring s) {
 for (wchar_t& c : s) {
  if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c - L'A' + L'a');
 }
 return s;
}

// Strict file-preservation rule for in-place updates:
// - Never allow path traversal ("..") or absolute paths.
// - Never touch user-installed appearance mods or EFMI bridge files under mod/.
// - DO allow updating the bundled "mod/Ryu Endmin EFMI/" directory.
// - Never overwrite live runtime logs or temporary .eai-live-buffer sidecars.
inline bool ShouldUpdateRelativePath(const std::filesystem::path& rel) {
 if (rel.empty() || rel.is_absolute()) return false;
 std::vector<std::wstring> parts;
 for (const auto& part : rel) {
  const auto w = part.wstring();
  if (w.empty() || w == L".") continue;
  if (w == L"..") return false;
  parts.push_back(LowerWide(w));
 }
 if (parts.empty()) return false;

 const auto& leaf = parts.back();
 if (leaf.ends_with(L".log") || leaf.ends_with(L".eai-live-buffer")) return false;

 if (parts[0] == L"mod") {
  return parts.size() >= 2 && parts[1] == L"ryu endmin efmi";
 }
 return true;
}

inline std::filesystem::path ResolveStagedPackageRoot(const std::filesystem::path& extractDir) {
 namespace fs = std::filesystem;
 std::error_code ec;
 auto looksValid = [&](const fs::path& dir) {
  return fs::is_regular_file(dir / L"module.json", ec) &&
         fs::is_regular_file(dir / L"EAI.Launcher.exe", ec) &&
         fs::is_regular_file(dir / L"native" / L"windows-x64" / L"Endfield.Interaction.dll", ec);
 };
 if (looksValid(extractDir)) return extractDir;
 fs::path candidate;
 int dirCount = 0;
 for (const auto& entry : fs::directory_iterator(extractDir, ec)) {
  if (entry.is_directory(ec)) {
   ++dirCount;
   candidate = entry.path();
  }
 }
 if (dirCount == 1 && looksValid(candidate)) return candidate;
 return {};
}

inline bool CopyFileWithRetry(const std::filesystem::path& src,
                              const std::filesystem::path& dst,
                              int maxRetries = 40) {
 namespace fs = std::filesystem;
 std::error_code ec;
 fs::create_directories(dst.parent_path(), ec);
 auto tmp = dst;
 tmp += L".eai-upd-" + std::to_wstring(GetCurrentProcessId()) + L".tmp";
 for (int attempt = 0; attempt < maxRetries; ++attempt) {
  if (CopyFileW(src.c_str(), tmp.c_str(), FALSE)) {
   if (MoveFileExW(tmp.c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    return true;
   }
   DeleteFileW(tmp.c_str());
  }
  Sleep(100);
 }
 return false;
}

inline bool ApplyStagedFiles(const std::filesystem::path& stagedRoot,
                             const std::filesystem::path& targetRoot,
                             std::string& outError,
                             const std::filesystem::path& backupDir = {}) {
 namespace fs = std::filesystem;
 outError.clear();
 std::error_code ec;
 const auto root = ResolveStagedPackageRoot(stagedRoot);
 if (root.empty()) {
  outError = "更新檔內容不完整（缺少 module.json、EAI.Launcher.exe 或核心 DLL）";
  return false;
 }

 // Best-effort backup of existing runtime files (excluding mod/ and logs) before replacing.
 if (!backupDir.empty()) {
  fs::create_directories(backupDir, ec);
  for (const auto& relStr : {
        fs::path(L"module.json"),
        fs::path(L"EAI.Launcher.exe"),
        fs::path(L"native") / L"windows-x64" / L"Endfield.Interaction.dll"}) {
   const auto cur = targetRoot / relStr;
   if (fs::is_regular_file(cur, ec)) {
    const auto dst = backupDir / relStr;
    fs::create_directories(dst.parent_path(), ec);
    CopyFileW(cur.c_str(), dst.c_str(), FALSE);
   }
  }
 }

 for (const auto& entry : fs::recursive_directory_iterator(root, ec)) {
  if (ec) {
   outError = "讀取解壓檔案失敗";
   return false;
  }
  if (!entry.is_regular_file(ec)) continue;
  const auto rel = fs::relative(entry.path(), root, ec);
  if (ec || !ShouldUpdateRelativePath(rel)) continue;
  const auto dst = targetRoot / rel;
  if (!CopyFileWithRetry(entry.path(), dst)) {
   auto u8 = rel.u8string();
   outError = "無法寫入檔案（可能被遊戲或其他程式佔用）：" + std::string(u8.begin(), u8.end());
   return false;
  }
 }
 return true;
}

inline bool IsProcessRunning(const wchar_t* exeName) {
 HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
 if (snap == INVALID_HANDLE_VALUE) return false;
 PROCESSENTRY32W pe{sizeof(pe)};
 bool found = false;
 if (Process32FirstW(snap, &pe)) {
  do {
   if (_wcsicmp(pe.szExeFile, exeName) == 0) {
    found = true;
    break;
   }
  } while (Process32NextW(snap, &pe));
 }
 CloseHandle(snap);
 return found;
}

inline std::wstring Utf8ToWide(std::string_view s) {
 if (s.empty()) return {};
 int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
 if (n <= 0) return {};
 std::wstring out(static_cast<size_t>(n), L'\0');
 MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), n);
 return out;
}

inline HINTERNET OpenWinHttpSession(const wchar_t* userAgent) {
 HINTERNET h = WinHttpOpen(userAgent, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                           WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
 if (!h) {
  h = WinHttpOpen(userAgent, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                  WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
 }
 return h;
}

struct ScopedWinHttp {
 HINTERNET handle = nullptr;
 explicit ScopedWinHttp(HINTERNET h = nullptr) : handle(h) {}
 ~ScopedWinHttp() { if (handle) WinHttpCloseHandle(handle); }
 ScopedWinHttp(const ScopedWinHttp&) = delete;
 ScopedWinHttp& operator=(const ScopedWinHttp&) = delete;
};

inline bool CrackHttpsUrl(const std::wstring& url,
                          std::wstring& outHost,
                          INTERNET_PORT& outPort,
                          std::wstring& outPath) {
 URL_COMPONENTSW comp{sizeof(comp)};
 wchar_t hostBuf[512]{};
 wchar_t pathBuf[2048]{};
 comp.lpszHostName = hostBuf;
 comp.dwHostNameLength = static_cast<DWORD>(std::size(hostBuf));
 comp.lpszUrlPath = pathBuf;
 comp.dwUrlPathLength = static_cast<DWORD>(std::size(pathBuf));
 if (!WinHttpCrackUrl(url.c_str(), static_cast<DWORD>(url.size()), 0, &comp)) return false;
 if (comp.nScheme != INTERNET_SCHEME_HTTPS) return false;
 outHost.assign(comp.lpszHostName, comp.dwHostNameLength);
 outPort = comp.nPort;
 outPath.assign(comp.lpszUrlPath, comp.dwUrlPathLength);
 if (outPath.empty()) outPath = L"/";
 return !outHost.empty();
}

inline bool HttpGetBytes(const std::wstring& url,
                         const wchar_t* userAgent,
                         const wchar_t* extraHeaders,
                         std::string& outBody,
                         std::string& outError,
                         size_t maxBytes = 2 * 1024 * 1024) {
 outBody.clear();
 outError.clear();
 std::wstring host, path;
 INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
 if (!CrackHttpsUrl(url, host, port, path)) {
  outError = "無效的更新網址";
  return false;
 }
 ScopedWinHttp session(OpenWinHttpSession(userAgent));
 if (!session.handle) {
  outError = "無法初始化 Windows 網路模組（WinHTTP）";
  return false;
 }
 WinHttpSetTimeouts(session.handle, 8000, 8000, 10000, 15000);
 DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
 WinHttpSetOption(session.handle, WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy));

 ScopedWinHttp connect(WinHttpConnect(session.handle, host.c_str(), port, 0));
 if (!connect.handle) {
  outError = "無法連線至 GitHub 伺服器";
  return false;
 }
 ScopedWinHttp request(WinHttpOpenRequest(connect.handle, L"GET", path.c_str(), nullptr,
                                          WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                          WINHTTP_FLAG_SECURE));
 if (!request.handle) {
  outError = "無法建立更新請求";
  return false;
 }
 if (extraHeaders && *extraHeaders) {
  WinHttpAddRequestHeaders(request.handle, extraHeaders, static_cast<DWORD>(-1L),
                           WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
 }
 if (!WinHttpSendRequest(request.handle, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
     !WinHttpReceiveResponse(request.handle, nullptr)) {
  outError = "連線 GitHub 失敗或逾時（Win32 " + std::to_string(GetLastError()) + "）";
  return false;
 }
 DWORD statusCode = 0;
 DWORD statusSize = sizeof(statusCode);
 WinHttpQueryHeaders(request.handle, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                     WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX);
 if (statusCode != 200) {
  outError = "GitHub 回傳狀態碼 " + std::to_string(statusCode);
  return false;
 }

 char buffer[16384]{};
 for (;;) {
  DWORD avail = 0;
  if (!WinHttpQueryDataAvailable(request.handle, &avail)) {
   outError = "讀取更新資訊中斷";
   return false;
  }
  if (avail == 0) break;
  const DWORD toRead = (std::min)(avail, static_cast<DWORD>(sizeof(buffer)));
  DWORD read = 0;
  if (!WinHttpReadData(request.handle, buffer, toRead, &read) || read == 0) break;
  if (outBody.size() + read > maxBytes) {
   outError = "更新回應超過大小上限";
   return false;
  }
  outBody.append(buffer, read);
 }
 return true;
}

inline bool CheckLatestRelease(const std::string& currentVersion,
                               const wchar_t* userAgent,
                               ReleaseInfo& outRelease,
                               bool& outHasUpdate,
                               std::string& outError) {
 outRelease = {};
 outHasUpdate = false;
 outError.clear();
 std::string body;
 if (!HttpGetBytes(kGithubLatestApiUrl, userAgent,
                   L"Accept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2022-11-28\r\n",
                   body, outError)) {
  return false;
 }
 try {
  const auto j = nlohmann::json::parse(body);
  if (!ParseGithubRelease(j, outRelease)) {
   outError = "無法解析 GitHub 發布資訊";
   return false;
  }
  outHasUpdate = IsNewerVersion(currentVersion, outRelease.version);
  return true;
 } catch (...) {
  outError = "GitHub 回應格式異常";
  return false;
 }
}

inline bool DownloadFileHttps(const std::wstring& url,
                              const std::filesystem::path& destPath,
                              const wchar_t* userAgent,
                              uint64_t expectedBytes,
                              std::atomic<int>& progressPercent,
                              std::string& outError) {
 outError.clear();
 progressPercent.store(0, std::memory_order_relaxed);
 std::wstring host, path;
 INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
 if (!CrackHttpsUrl(url, host, port, path)) {
  outError = "無效的下載網址";
  return false;
 }
 ScopedWinHttp session(OpenWinHttpSession(userAgent));
 if (!session.handle) {
  outError = "無法初始化 Windows 網路模組";
  return false;
 }
 WinHttpSetTimeouts(session.handle, 10000, 15000, 15000, 60000);
 DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
 WinHttpSetOption(session.handle, WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy));

 ScopedWinHttp connect(WinHttpConnect(session.handle, host.c_str(), port, 0));
 if (!connect.handle) {
  outError = "無法連線下載伺服器";
  return false;
 }
 ScopedWinHttp request(WinHttpOpenRequest(connect.handle, L"GET", path.c_str(), nullptr,
                                          WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                          WINHTTP_FLAG_SECURE));
 if (!request.handle) {
  outError = "無法建立下載請求";
  return false;
 }
 if (!WinHttpSendRequest(request.handle, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
     !WinHttpReceiveResponse(request.handle, nullptr)) {
  outError = "下載連線失敗（Win32 " + std::to_string(GetLastError()) + "）";
  return false;
 }
 DWORD statusCode = 0;
 DWORD statusSize = sizeof(statusCode);
 WinHttpQueryHeaders(request.handle, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                     WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX);
 if (statusCode != 200) {
  outError = "下載伺服器回傳狀態碼 " + std::to_string(statusCode);
  return false;
 }

 uint64_t totalBytes = expectedBytes;
 wchar_t lenBuf[64]{};
 DWORD lenSize = sizeof(lenBuf);
 if (WinHttpQueryHeaders(request.handle, WINHTTP_QUERY_CONTENT_LENGTH,
                         WINHTTP_HEADER_NAME_BY_INDEX, lenBuf, &lenSize, WINHTTP_NO_HEADER_INDEX)) {
  const auto parsedLen = _wcstoui64(lenBuf, nullptr, 10);
  if (parsedLen > 0) totalBytes = parsedLen;
 }

 std::error_code ec;
 std::filesystem::create_directories(destPath.parent_path(), ec);
 std::ofstream out(destPath, std::ios::binary | std::ios::trunc);
 if (!out) {
  outError = "無法建立暫存下載檔案";
  return false;
 }

 std::vector<char> buf(65536);
 uint64_t received = 0;
 constexpr uint64_t kMaxArchiveBytes = 512ull * 1024 * 1024;
 for (;;) {
  DWORD avail = 0;
  if (!WinHttpQueryDataAvailable(request.handle, &avail)) {
   outError = "下載中斷（網路讀取失敗）";
   return false;
  }
  if (avail == 0) break;
  const DWORD toRead = (std::min)(avail, static_cast<DWORD>(buf.size()));
  DWORD read = 0;
  if (!WinHttpReadData(request.handle, buf.data(), toRead, &read) || read == 0) break;
  received += read;
  if (received > kMaxArchiveBytes) {
   outError = "下載檔案超過安全大小上限";
   return false;
  }
  out.write(buf.data(), static_cast<std::streamsize>(read));
  if (!out) {
   outError = "寫入暫存下載檔失敗";
   return false;
  }
  if (totalBytes > 0) {
   const int pct = static_cast<int>((std::min<uint64_t>)(99, (received * 100) / totalBytes));
   progressPercent.store(pct, std::memory_order_relaxed);
  }
 }
 out.flush();
 out.close();
 if (received < 1024) {
  outError = "下載檔案過小或不完整";
  return false;
 }
 progressPercent.store(100, std::memory_order_relaxed);
 return true;
}

inline std::wstring QuoteCmdArg(const std::wstring& value) {
 std::wstring result = L"\"";
 size_t slashes = 0;
 for (wchar_t c : value) {
  if (c == L'\\') {
   ++slashes;
   continue;
  }
  if (c == L'"') {
   result.append(slashes * 2 + 1, L'\\');
   result += c;
  } else {
   result.append(slashes, L'\\');
   result += c;
  }
  slashes = 0;
 }
 result.append(slashes * 2, L'\\');
 result += L'"';
 return result;
}

inline bool ExtractZipArchive(const std::filesystem::path& zipPath,
                              const std::filesystem::path& destDir,
                              std::string& outError) {
 namespace fs = std::filesystem;
 outError.clear();
 std::error_code ec;
 fs::remove_all(destDir, ec);
 fs::create_directories(destDir, ec);

 wchar_t sysDir[MAX_PATH]{};
 if (!GetSystemDirectoryW(sysDir, MAX_PATH)) {
  outError = "無法讀取系統目錄";
  return false;
 }
 const fs::path tarExe = fs::path(sysDir) / L"tar.exe";
 std::wstring cmd;
 std::wstring app;
 if (fs::is_regular_file(tarExe, ec)) {
  app = tarExe.wstring();
  cmd = QuoteCmdArg(app) + L" -xf " + QuoteCmdArg(zipPath.wstring()) + L" -C " + QuoteCmdArg(destDir.wstring());
 } else {
  const fs::path psExe = fs::path(sysDir) / L"WindowsPowerShell" / L"v1.0" / L"powershell.exe";
  if (!fs::is_regular_file(psExe, ec)) {
   outError = "系統缺少解壓縮工具（tar.exe / PowerShell）";
   return false;
  }
  auto escapeSingle = [](std::wstring s) {
   std::wstring r;
   for (wchar_t c : s) {
    if (c == L'\'') r += L"''";
    else r += c;
   }
   return r;
  };
  app = psExe.wstring();
  cmd = QuoteCmdArg(app) + L" -NoProfile -NonInteractive -Command \"Expand-Archive -LiteralPath '" +
        escapeSingle(zipPath.wstring()) + L"' -DestinationPath '" + escapeSingle(destDir.wstring()) + L"' -Force\"";
 }

 STARTUPINFOW si{sizeof(si)};
 si.dwFlags = STARTF_USESHOWWINDOW;
 si.wShowWindow = SW_HIDE;
 PROCESS_INFORMATION pi{};
 if (!CreateProcessW(app.c_str(), cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                     nullptr, destDir.c_str(), &si, &pi)) {
  outError = "無法啟動解壓縮程序（Win32 " + std::to_string(GetLastError()) + "）";
  return false;
 }
 CloseHandle(pi.hThread);
 const DWORD wait = WaitForSingleObject(pi.hProcess, 120000);
 DWORD exitCode = 1;
 if (wait == WAIT_OBJECT_0) {
  GetExitCodeProcess(pi.hProcess, &exitCode);
 } else {
  TerminateProcess(pi.hProcess, 1);
  CloseHandle(pi.hProcess);
  outError = "解壓縮逾時";
  return false;
 }
 CloseHandle(pi.hProcess);
 if (exitCode != 0) {
  outError = "更新壓縮檔解壓失敗（代碼 " + std::to_string(exitCode) + "）";
  return false;
 }
 return true;
}

} // namespace EaiUpdater

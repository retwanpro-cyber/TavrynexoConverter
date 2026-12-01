// Tavrynexo Converter - offline media converter for Windows 10/11
// Pure C++17 / Win32 / GDI+ (custom modern UI). Conversion engine: bundled local ffmpeg.exe (no internet).
#include <algorithm>
#include <atomic>
#include <cwctype>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
using std::max;
using std::min;

#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <gdiplus.h>

#include "i18n.h"

using namespace Gdiplus;

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "dwmapi.lib")

// ------------------------------------------------------------------ settings
struct Settings {
  std::wstring outDir;
  bool sameFolder = false, openAfter = false, shutdown = false, sound = true, hwaccel = true, dark = true;
  int threads = 4, jpgQ = 90, webpQ = 90, lang = 0;
  int pVideo = 0, pAudio = 0, pImage = 0;
};

static HWND g_hwnd = nullptr;
static float S = 1.0f;          // DPI scale
static float CW = 0, CH = 0;    // client size in device pixels
static Settings g_set;
static bool g_hasFF = false;

static const wchar_t* T(int id) { return STR_TABLE[id][g_set.lang]; }
static bool Rtl() { return g_set.lang == 3; }

static std::wstring ExeDir() {
  wchar_t b[MAX_PATH];
  GetModuleFileNameW(nullptr, b, MAX_PATH);
  PathRemoveFileSpecW(b);
  return b;
}
static std::wstring FindFfmpeg() {
  std::wstring d = ExeDir();
  std::wstring c[2] = { d + L"\\ffmpeg\\ffmpeg.exe", d + L"\\ffmpeg.exe" };
  for (auto& p : c) if (PathFileExistsW(p.c_str())) return p;
  return L"";
}
static const std::wstring& IniPath() {
  static std::wstring p;
  if (p.empty()) {
    wchar_t b[MAX_PATH];
    SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, b);
    std::wstring d = std::wstring(b) + L"\\Tavrynexo\\Converter";
    SHCreateDirectoryExW(nullptr, d.c_str(), nullptr);
    p = d + L"\\settings.ini";
  }
  return p;
}
static int GI(const wchar_t* k, int d) { return (int)GetPrivateProfileIntW(L"s", k, d, IniPath().c_str()); }
static void PI(const wchar_t* k, int v) { WritePrivateProfileStringW(L"s", k, std::to_wstring(v).c_str(), IniPath().c_str()); }

static void LoadSettings() {
  wchar_t loc[LOCALE_NAME_MAX_LENGTH] = L"en";
  GetUserDefaultLocaleName(loc, LOCALE_NAME_MAX_LENGTH);
  int dl = 0;
  if (!wcsncmp(loc, L"fr", 2)) dl = 1; else if (!wcsncmp(loc, L"es", 2)) dl = 2;
  else if (!wcsncmp(loc, L"ar", 2)) dl = 3; else if (!wcsncmp(loc, L"zh", 2)) dl = 4;
  g_set.lang = GI(L"lang", dl);
  if (g_set.lang < 0 || g_set.lang > 4) g_set.lang = 0;
  wchar_t vid[MAX_PATH] = L"";
  SHGetFolderPathW(nullptr, CSIDL_MYVIDEO, nullptr, 0, vid);
  std::wstring def = std::wstring(vid) + L"\\Tavrynexo Output";
  wchar_t o[MAX_PATH * 2];
  GetPrivateProfileStringW(L"s", L"outDir", def.c_str(), o, MAX_PATH * 2, IniPath().c_str());
  g_set.outDir = o;
  g_set.sameFolder = GI(L"same", 0); g_set.openAfter = GI(L"open", 0); g_set.shutdown = 0;
  g_set.sound = GI(L"sound", 1); g_set.hwaccel = GI(L"hw", 1); g_set.dark = GI(L"dark", 1);
  g_set.threads = std::clamp(GI(L"threads", 4), 1, 16);
  g_set.jpgQ = std::clamp(GI(L"jpgq", 90), 10, 100); g_set.webpQ = std::clamp(GI(L"webpq", 90), 10, 100);
  g_set.pVideo = GI(L"pv", 0); g_set.pAudio = GI(L"pa", 0); g_set.pImage = GI(L"pi", 0);
}
static void SaveSettings() {
  PI(L"lang", g_set.lang);
  WritePrivateProfileStringW(L"s", L"outDir", g_set.outDir.c_str(), IniPath().c_str());
  PI(L"same", g_set.sameFolder); PI(L"open", g_set.openAfter); PI(L"sound", g_set.sound);
  PI(L"hw", g_set.hwaccel); PI(L"dark", g_set.dark); PI(L"threads", g_set.threads);
  PI(L"jpgq", g_set.jpgQ); PI(L"webpq", g_set.webpQ);
  PI(L"pv", g_set.pVideo); PI(L"pa", g_set.pAudio); PI(L"pi", g_set.pImage);
}

// ------------------------------------------------------------------ tools / presets
struct Tool { int cat; int kind; const wchar_t* ext; int label; int conv; };
// kind: 0 = convert, 1 = "other formats" menu, 2 = coming soon.  conv: 0 video, 1 audio, 2 image
static const Tool TOOLS[] = {
  {0, 0, L"mp4", -1, 0}, {0, 0, L"mkv", -1, 0}, {0, 0, L"webm", -1, 0}, {0, 0, L"gif", -1, 0},
  {0, 1, L"", S_OTHERS, 0}, {0, 0, L"mp3", S_EXTRACT, 1},
  {0, 2, L"", S_JOIN, 0}, {0, 2, L"", S_CUT, 0}, {0, 2, L"", S_WMRM, 0},
  {1, 0, L"mp3", -1, 1}, {1, 0, L"wma", -1, 1}, {1, 0, L"m4a", -1, 1}, {1, 0, L"flac", -1, 1},
  {1, 0, L"wav", -1, 1}, {1, 1, L"", S_OTHERS, 1}, {1, 2, L"", S_MIX, 1},
  {2, 0, L"webp", -1, 2}, {2, 0, L"jpg", -1, 2}, {2, 0, L"png", -1, 2}, {2, 0, L"ico", -1, 2},
  {2, 0, L"bmp", -1, 2}, {2, 0, L"gif", -1, 2}, {2, 0, L"tif", -1, 2}, {2, 0, L"tga", -1, 2},
  {2, 2, L"", S_WMADD, 2},
  {3, 2, L"", S_PDFTOOLS, 0}, {3, 2, L"", S_OFFICE, 0}, {3, 2, L"", S_EBOOK, 0},
  {4, 2, L"", S_RIPCD, 0}, {4, 2, L"", S_DVDISO, 0}, {4, 2, L"", S_ISOCSO, 0},
};
static const int NTOOLS = (int)(sizeof(TOOLS) / sizeof(TOOLS[0]));
static const wchar_t* const OTHER_V[] = { L"avi", L"mov", L"flv", L"wmv", L"mpg", L"ts" };
static const wchar_t* const OTHER_A[] = { L"aac", L"ac3", L"ogg", L"opus" };

static std::vector<std::wstring> PresetNames(int cat) {
  if (cat == 0) return { T(S_PR_OPT), T(S_PR_HIGH), T(S_PR_HEVC), T(S_PR_MED), T(S_PR_LOW), L"4K 2160p", L"2K 1080p", L"720p", L"480p", T(S_PR_COPY) };
  if (cat == 1) return { T(S_PR_OPT), T(S_PR_HIGH), T(S_PR_MED), T(S_PR_LOW) };
  return { T(S_PR_ORIG), L"2400 × 1800", L"1024 × 768", L"640 × 480", L"320 × 240", L"176 × 144" };
}
static int& PresetRef(int conv) { return conv == 0 ? g_set.pVideo : conv == 1 ? g_set.pAudio : g_set.pImage; }

// ------------------------------------------------------------------ tasks / engine
struct Task {
  int id = 0, conv = 0, cat = 0, preset = 0, state = 0;  // state: 0 wait, 1 run, 2 done, 3 fail, 4 cancel
  std::wstring src, out, ext, err;
  double dur = 0, prog = 0;
};
static std::vector<Task> g_tasks;
static std::mutex g_mx;
static std::atomic<bool> g_running{false}, g_stop{false};
static HANDLE g_proc = nullptr;
static std::thread g_thread;
static int g_nextId = 0, g_sel = -1;

static std::wstring FileName(const std::wstring& p) { const wchar_t* f = PathFindFileNameW(p.c_str()); return f; }

static std::wstring MakeOut(const std::wstring& src, const std::wstring& ext) {
  std::wstring dir;
  if (g_set.sameFolder) { wchar_t b[MAX_PATH * 2]; wcsncpy_s(b, src.c_str(), _TRUNCATE); PathRemoveFileSpecW(b); dir = b; }
  else dir = g_set.outDir;
  SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
  std::wstring base = FileName(src);
  size_t dot = base.rfind(L'.');
  if (dot != std::wstring::npos) base = base.substr(0, dot);
  for (int n = 0;; ++n) {
    std::wstring cand = dir + L"\\" + base + (n ? L" (" + std::to_wstring(n) + L")" : L"") + L"." + ext;
    bool used = PathFileExistsW(cand.c_str()) || !_wcsicmp(cand.c_str(), src.c_str());
    for (auto& t : g_tasks) if (!_wcsicmp(t.out.c_str(), cand.c_str())) used = true;
    if (!used) return cand;
  }
}

static void AddTasks(int conv, const std::wstring& ext, const std::vector<std::wstring>& files) {
  std::lock_guard<std::mutex> l(g_mx);
  for (auto& f : files) {
    Task t; t.id = ++g_nextId; t.src = f; t.conv = conv; t.ext = ext; t.cat = conv;
    t.preset = PresetRef(conv); t.out = MakeOut(f, ext);
    g_tasks.push_back(t);
  }
}

struct Args { std::wstring pre, post; };

static Args BuildArgs(const Task& t, const Settings& s) {
  Args a;
  const std::wstring& e = t.ext; int p = t.preset;
  auto N = [](int v) { return std::to_wstring(v); };
  if (t.conv == 0) {
    if (s.hwaccel) a.pre = L"-hwaccel auto";
    if (e == L"gif") {
      int w = p == 1 ? 720 : p == 4 ? 320 : 480, fps = p == 1 ? 20 : 15;
      a.post = L"-an -vf \"fps=" + N(fps) + L",scale='min(" + N(w) + L",iw)':-1:flags=lanczos,split[s0][s1];[s0]palettegen=max_colors=256[p];[s1][p]paletteuse=dither=bayer:bayer_scale=4\" -loop 0";
      return a;
    }
    if (p == 9) { a.post = L"-map 0:v:0? -map 0:a? -c copy"; return a; }
    static const int crfTab[9] = { 22, 18, 26, 26, 30, 22, 22, 23, 24 };
    int crf = crfTab[std::clamp(p, 0, 8)];
    int h = p == 5 ? 2160 : p == 6 ? 1080 : p == 7 ? 720 : p == 8 ? 480 : p == 4 ? 720 : 0;
    std::wstring vf = h ? L"-vf \"scale=-2:'min(" + N(h) + L",ih)'\" " : L"";
    a.post = L"-map 0:v:0? -map 0:a? " + vf;
    if (e == L"webm") {
      a.post += L"-c:v libvpx-vp9 -crf " + N(crf + 8) + L" -b:v 0 -deadline good -cpu-used 3 -row-mt 1 -pix_fmt yuv420p -c:a libopus -b:a 128k";
    } else if (e == L"avi") {
      a.post += L"-c:v mpeg4 -q:v 3 -c:a libmp3lame -b:a 192k";
    } else if (e == L"wmv") {
      a.post += L"-c:v wmv2 -b:v 2500k -c:a wmav2 -b:a 192k";
    } else if (e == L"mpg") {
      a.post += L"-c:v mpeg2video -q:v 3 -c:a mp2 -b:a 192k";
    } else {
      bool hevc = (p == 2) && (e == L"mp4" || e == L"mkv" || e == L"mov" || e == L"ts");
      a.post += hevc ? L"-c:v libx265 -preset medium -crf " + N(crf) + L" -pix_fmt yuv420p -tag:v hvc1"
                     : L"-c:v libx264 -preset medium -crf " + N(crf) + L" -pix_fmt yuv420p";
      a.post += L" -c:a aac -b:a 192k";
      if (e == L"mp4" || e == L"mov") a.post += L" -movflags +faststart";
    }
    return a;
  }
  if (t.conv == 1) {
    int br = p == 1 ? 320 : p == 2 ? 128 : p == 3 ? 96 : 192;
    std::wstring b = L" -b:a " + N(br) + L"k";
    a.post = L"-vn -map 0:a:0 -map_metadata 0 ";
    if (e == L"mp3") a.post += L"-c:a libmp3lame" + b + L" -id3v2_version 3";
    else if (e == L"wma") a.post += L"-c:a wmav2" + b;
    else if (e == L"m4a") a.post += L"-c:a aac" + b;
    else if (e == L"flac") a.post += L"-c:a flac";
    else if (e == L"wav") a.post += L"-c:a pcm_s16le";
    else if (e == L"ogg") a.post += L"-c:a libvorbis" + b;
    else if (e == L"opus") a.post += L"-c:a libopus" + b;
    else if (e == L"aac") a.post += L"-c:a aac" + b + L" -f adts";
    else if (e == L"ac3") a.post += L"-c:a ac3" + b;
    return a;
  }
  // image
  static const int W[6] = { 0, 2400, 1024, 640, 320, 176 }, H[6] = { 0, 1800, 768, 480, 240, 144 };
  std::vector<std::wstring> vf;
  if (e == L"ico") vf.push_back(L"format=rgba,scale=256:256:force_original_aspect_ratio=decrease,pad=256:256:-1:-1:color=black@0");
  else if (p > 0 && p < 6) vf.push_back(L"scale='min(" + N(W[p]) + L",iw)':'min(" + N(H[p]) + L",ih)':force_original_aspect_ratio=decrease");
  if (e == L"gif") vf.push_back(L"split[s0][s1];[s0]palettegen[p];[s1][p]paletteuse");
  std::wstring f;
  for (size_t i = 0; i < vf.size(); ++i) { if (i) f += L","; f += vf[i]; }
  a.post = L"-an ";
  if (!f.empty()) a.post += L"-vf \"" + f + L"\" ";
  if (e == L"jpg") { int q = std::clamp(31 - s.jpgQ * 29 / 100, 2, 31); a.post += L"-frames:v 1 -update 1 -q:v " + N(q); }
  else if (e == L"webp") a.post += L"-c:v libwebp -quality " + N(s.webpQ);
  else if (e == L"gif") {}
  else if (e == L"ico") a.post += L"-frames:v 1";
  else a.post += L"-frames:v 1 -update 1";
  return a;
}

static double ParseTime(const char* p) {
  int h, m; double sec;
  if (sscanf_s(p, "%d:%d:%lf", &h, &m, &sec) == 3) return h * 3600.0 + m * 60.0 + sec;
  return -1;
}
static std::wstring Utf8ToW(const std::string& s) {
  if (s.empty()) return L"";
  int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
  std::wstring w(n, 0);
  MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
  return w;
}

// returns 0 ok, 1 failed, 2 canceled
static int RunTask(const Task& t, const Settings& s, double& dur, double& prog, std::wstring& err, int id) {
  std::wstring ff = FindFfmpeg();
  if (ff.empty()) { err = T(S_NOFFMPEG); return 1; }
  Args a = BuildArgs(t, s);
  std::wstring cmd = L"\"" + ff + L"\" -hide_banner -y -nostdin " + a.pre + L" -i \"" + t.src + L"\" " + a.post +
                     L" -threads " + std::to_wstring(s.threads) + L" \"" + t.out + L"\"";
  std::vector<wchar_t> buf(cmd.begin(), cmd.end()); buf.push_back(0);

  SECURITY_ATTRIBUTES sa{ sizeof(sa), nullptr, TRUE };
  HANDLE rd = nullptr, wr = nullptr;
  if (!CreatePipe(&rd, &wr, &sa, 0)) { err = L"pipe"; return 1; }
  SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
  HANDLE nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
  STARTUPINFOW si{}; si.cb = sizeof(si);
  si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
  si.hStdError = wr; si.hStdOutput = wr; si.hStdInput = nul;
  PROCESS_INFORMATION pi{};
  BOOL ok = CreateProcessW(nullptr, buf.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
  CloseHandle(wr); if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul);
  if (!ok) { CloseHandle(rd); err = L"CreateProcess failed"; return 1; }
  { std::lock_guard<std::mutex> l(g_mx); g_proc = pi.hProcess; }

  std::string acc; char chunk[4096]; DWORD n; ULONGLONG lastPost = 0;
  while (ReadFile(rd, chunk, sizeof(chunk), &n, nullptr) && n) {
    acc.append(chunk, n);
    if (dur <= 0) { size_t d = acc.find("Duration: "); if (d != std::string::npos) { double v = ParseTime(acc.c_str() + d + 10); if (v > 0) dur = v; } }
    size_t tp = acc.rfind("time=");
    if (tp != std::string::npos && dur > 0) {
      double v = ParseTime(acc.c_str() + tp + 5);
      if (v >= 0) prog = std::clamp(v / dur, 0.0, 1.0);
    }
    if (acc.size() > 8192) acc.erase(0, acc.size() - 4096);
    ULONGLONG now = GetTickCount64();
    if (now - lastPost > 150) {
      lastPost = now;
      { std::lock_guard<std::mutex> l(g_mx); for (auto& x : g_tasks) if (x.id == id) { x.dur = dur; x.prog = prog; } }
      PostMessageW(g_hwnd, WM_APP + 1, 0, 0);
    }
  }
  WaitForSingleObject(pi.hProcess, INFINITE);
  DWORD code = 1; GetExitCodeProcess(pi.hProcess, &code);
  { std::lock_guard<std::mutex> l(g_mx); g_proc = nullptr; }
  CloseHandle(pi.hProcess); CloseHandle(pi.hThread); CloseHandle(rd);

  if (g_stop) { DeleteFileW(t.out.c_str()); return 2; }
  if (code != 0) {
    DeleteFileW(t.out.c_str());
    while (!acc.empty() && (acc.back() == '\n' || acc.back() == '\r' || acc.back() == ' ')) acc.pop_back();
    size_t ls = acc.find_last_of("\r\n");
    err = Utf8ToW(ls == std::string::npos ? acc : acc.substr(ls + 1));
    if (err.size() > 160) err.resize(160);
    return 1;
  }
  prog = 1;
  return 0;
}

static void WorkerMain() {
  Settings snap = g_set;
  for (;;) {
    Task t;
    {
      std::lock_guard<std::mutex> l(g_mx);
      auto it = std::find_if(g_tasks.begin(), g_tasks.end(), [](const Task& x) { return x.state == 0; });
      if (it == g_tasks.end() || g_stop) { g_running = false; break; }
      it->state = 1; it->prog = 0; t = *it;
    }
    PostMessageW(g_hwnd, WM_APP + 1, 0, 0);
    double dur = 0, prog = 0; std::wstring err;
    int r = RunTask(t, snap, dur, prog, err, t.id);
    {
      std::lock_guard<std::mutex> l(g_mx);
      for (auto& x : g_tasks) if (x.id == t.id) { x.state = r == 0 ? 2 : r == 1 ? 3 : 4; x.err = err; x.prog = r == 0 ? 1 : prog; }
    }
    PostMessageW(g_hwnd, WM_APP + 1, 0, 0);
  }
  PostMessageW(g_hwnd, WM_APP + 2, 0, 0);
}

static void StartQueue() {
  if (g_running) return;
  bool any = false;
  { std::lock_guard<std::mutex> l(g_mx); for (auto& t : g_tasks) if (t.state == 0) any = true; }
  if (!any) return;
  if (g_thread.joinable()) g_thread.join();
  g_stop = false; g_running = true;
  g_thread = std::thread(WorkerMain);
}
static void StopQueue() {
  g_stop = true;
  std::lock_guard<std::mutex> l(g_mx);
  if (g_proc) TerminateProcess(g_proc, 1);
}

// ------------------------------------------------------------------ dialogs
static std::vector<std::wstring> OpenFiles(int conv) {
  const wchar_t* vid = L"*.mp4;*.mkv;*.avi;*.mov;*.wmv;*.flv;*.webm;*.mpg;*.mpeg;*.ts;*.m4v;*.3gp;*.vob;*.rmvb;*.gif";
  const wchar_t* aud = L"*.mp3;*.wav;*.flac;*.aac;*.m4a;*.wma;*.ogg;*.opus;*.ac3;*.mka;*.amr";
  const wchar_t* img = L"*.jpg;*.jpeg;*.png;*.bmp;*.gif;*.tif;*.tiff;*.webp;*.ico;*.tga";
  std::wstring pat = conv == 0 ? vid : conv == 1 ? std::wstring(aud) + L";" + vid : img;
  std::wstring flt = std::wstring(T(S_OPENFILES)) + L'\0' + pat + L'\0' + T(S_ALLFILES) + L'\0' + L"*.*" + L'\0';
  std::wstring buf(65536, L'\0');
  OPENFILENAMEW o{}; o.lStructSize = sizeof(o); o.hwndOwner = g_hwnd;
  o.lpstrFilter = flt.c_str(); o.lpstrFile = &buf[0]; o.nMaxFile = (DWORD)buf.size();
  o.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
  std::vector<std::wstring> files;
  if (!GetOpenFileNameW(&o)) return files;
  const wchar_t* p = buf.c_str();
  std::wstring first = p; p += first.size() + 1;
  if (!*p) { files.push_back(first); return files; }
  while (*p) { files.push_back(first + L"\\" + p); p += wcslen(p) + 1; }
  return files;
}
static bool PickFolder(std::wstring& out) {
  IFileOpenDialog* d = nullptr;
  if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&d)))) return false;
  DWORD o = 0; d->GetOptions(&o); d->SetOptions(o | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
  bool ok = false;
  if (SUCCEEDED(d->Show(g_hwnd))) {
    IShellItem* it = nullptr;
    if (SUCCEEDED(d->GetResult(&it))) {
      PWSTR p = nullptr;
      if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p))) { out = p; CoTaskMemFree(p); ok = true; }
      it->Release();
    }
  }
  d->Release();
  return ok;
}
static int Popup(const std::vector<std::wstring>& items, int checked, RectF anchor) {
  HMENU m = CreatePopupMenu();
  for (size_t i = 0; i < items.size(); ++i)
    AppendMenuW(m, MF_STRING | ((int)i == checked ? MF_CHECKED : 0), (UINT_PTR)(i + 1), items[i].c_str());
  POINT pt = { (LONG)(Rtl() ? anchor.GetRight() : anchor.X), (LONG)anchor.GetBottom() };
  ClientToScreen(g_hwnd, &pt);
  UINT fl = TPM_RETURNCMD | TPM_RIGHTBUTTON | (Rtl() ? (TPM_RIGHTALIGN | TPM_LAYOUTRTL) : 0);
  int r = (int)TrackPopupMenu(m, fl, pt.x, pt.y, 0, g_hwnd, nullptr);
  DestroyMenu(m);
  return r - 1;
}

// ------------------------------------------------------------------ drawing helpers
struct Pal { DWORD bg, panel, panel2, card, cardH, text, sub, line, accent; };
static const Pal PD = { 0x0E1121, 0x151933, 0x1A1F3D, 0x1F2547, 0x2A3160, 0xF1F3FF, 0x9AA3CC, 0x2B3260, 0x5B8CFF };
static const Pal PL = { 0xF2F4FA, 0xFFFFFF, 0xF7F8FC, 0xF4F6FC, 0xE6EBFA, 0x1B2140, 0x6B7599, 0xDDE2F0, 0x3B6EF5 };
static const Pal& P() { return g_set.dark ? PD : PL; }
static const DWORD CATC[5] = { 0x3B82F6, 0x22C55E, 0xF59E0B, 0xEF4444, 0x8B5CF6 };

static Color C(DWORD rgb, BYTE a = 255) { return Color(a, (rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255); }
static DWORD Darken(DWORD c, float k) {
  int r = (int)(((c >> 16) & 255) * k), g = (int)(((c >> 8) & 255) * k), b = (int)((c & 255) * k);
  return (r << 16) | (g << 8) | b;
}
static RectF M(float x, float y, float w, float h) {  // logical -> device, mirrored for RTL
  x *= S; y *= S; w *= S; h *= S;
  if (Rtl()) x = CW - x - w;
  return RectF(x, y, w, h);
}
static void RR(GraphicsPath& p, RectF r, float rad) {
  float d = min(rad * 2, min(r.Width, r.Height));
  p.AddArc(r.X, r.Y, d, d, 180, 90);
  p.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90);
  p.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90);
  p.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90);
  p.CloseFigure();
}
static void FillRR(Graphics& g, RectF r, float rad, Color c) { GraphicsPath p; RR(p, r, rad * S); SolidBrush b(c); g.FillPath(&b, &p); }
static void StrokeRR(Graphics& g, RectF r, float rad, Color c, float w = 1.0f) { GraphicsPath p; RR(p, r, rad * S); Pen pen(c, w * S); g.DrawPath(&pen, &p); }
static void GradRR(Graphics& g, RectF r, float rad, DWORD c) {
  GraphicsPath p; RR(p, r, rad * S);
  LinearGradientBrush b(r, C(c), C(Darken(c, 0.62f)), LinearGradientModeForwardDiagonal);
  g.FillPath(&b, &p);
}
static FontFamily* Fam() {
  static FontFamily* ff = nullptr; static int lg = -1;
  if (lg != g_set.lang) {
    delete ff;
    ff = new FontFamily(g_set.lang == 4 ? L"Microsoft YaHei UI" : L"Segoe UI");
    if (!ff->IsAvailable()) { delete ff; ff = new FontFamily(L"Arial"); }
    lg = g_set.lang;
  }
  return ff;
}
static void Txt(Graphics& g, const std::wstring& s, float px, bool bold, Color c, RectF r, int al = 0) {
  Font f(Fam(), px * S, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
  StringFormat sf;
  sf.SetFormatFlags((INT)StringFormatFlagsNoWrap | (Rtl() ? (INT)StringFormatFlagsDirectionRightToLeft : 0));
  sf.SetAlignment(al == 1 ? StringAlignmentCenter : al == 2 ? StringAlignmentFar : StringAlignmentNear);
  sf.SetLineAlignment(StringAlignmentCenter);
  sf.SetTrimming(StringTrimmingEllipsisCharacter);
  SolidBrush b(c);
  g.DrawString(s.c_str(), -1, &f, r, &sf, &b);
}
static void Glyph(Graphics& g, int cat, RectF r, Color c) {
  float w = r.Width, h = r.Height, x = r.X, y = r.Y;
  Pen pen(c, 2.2f * S); pen.SetLineJoin(LineJoinRound); pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound);
  SolidBrush b(c);
  switch (cat) {
    case 0: {
      PointF t[3] = { PointF(x + w * .40f, y + h * .32f), PointF(x + w * .40f, y + h * .68f), PointF(x + w * .70f, y + h * .50f) };
      g.FillPolygon(&b, t, 3);
      GraphicsPath p; RR(p, RectF(x + w * .16f, y + h * .16f, w * .68f, h * .68f), 5 * S); g.DrawPath(&pen, &p);
      break; }
    case 1:
      g.FillEllipse(&b, x + w * .22f, y + h * .60f, w * .22f, h * .18f);
      g.FillEllipse(&b, x + w * .56f, y + h * .52f, w * .22f, h * .18f);
      g.DrawLine(&pen, x + w * .42f, y + h * .66f, x + w * .42f, y + h * .26f);
      g.DrawLine(&pen, x + w * .76f, y + h * .58f, x + w * .76f, y + h * .18f);
      g.DrawLine(&pen, x + w * .42f, y + h * .26f, x + w * .76f, y + h * .18f);
      break;
    case 2: {
      g.FillEllipse(&b, x + w * .62f, y + h * .20f, w * .15f, h * .15f);
      PointF m1[3] = { PointF(x + w * .14f, y + h * .78f), PointF(x + w * .42f, y + h * .38f), PointF(x + w * .64f, y + h * .78f) };
      PointF m2[3] = { PointF(x + w * .48f, y + h * .78f), PointF(x + w * .68f, y + h * .52f), PointF(x + w * .88f, y + h * .78f) };
      g.FillPolygon(&b, m1, 3); g.FillPolygon(&b, m2, 3);
      break; }
    case 3: {
      GraphicsPath p; RR(p, RectF(x + w * .26f, y + h * .14f, w * .48f, h * .72f), 4 * S); g.DrawPath(&pen, &p);
      for (int i = 0; i < 3; ++i) g.DrawLine(&pen, x + w * .36f, y + h * (.36f + i * .15f), x + w * .64f, y + h * (.36f + i * .15f));
      break; }
    default:
      g.DrawEllipse(&pen, x + w * .16f, y + h * .16f, w * .68f, h * .68f);
      g.FillEllipse(&b, x + w * .43f, y + h * .43f, w * .14f, h * .14f);
      break;
  }
}

// ------------------------------------------------------------------ hit testing
struct Hit { RectF r; int id, arg; };
enum { H_CAT = 1, H_TOOL, H_START, H_STOP, H_REMOVE, H_CLEAR, H_OPENOUT, H_SETTINGS, H_BACK, H_LANG, H_THEME,
       H_PRESET, H_TOGGLE, H_STEP, H_CHGOUT, H_ROW };
static std::vector<Hit> g_hits;
static int g_hid = 0, g_harg = 0;
static RectF g_qRect;
static int g_cat = 0, g_view = 0;  // view 0 = main, 1 = settings
static float g_scroll = 0;
static int g_lastConv = -1; static std::wstring g_lastExt;

static void AddHit(RectF r, int id, int arg = 0) { g_hits.push_back({ r, id, arg }); }
static bool IsHover(int id, int arg) { return g_hid == id && g_harg == arg; }

static void Button(Graphics& g, RectF r, const std::wstring& txt, bool primary, int id, int arg = 0, bool enabled = true, float px = 13) {
  bool hov = enabled && IsHover(id, arg);
  if (primary) FillRR(g, r, 9, enabled ? C(P().accent, hov ? 225 : 255) : C(P().accent, 90));
  else { FillRR(g, r, 9, C(hov ? P().cardH : P().card, enabled ? 255 : 140)); StrokeRR(g, r, 9, C(P().line)); }
  Txt(g, txt, px, true, primary ? Color(255, 255, 255, 255) : C(enabled ? P().text : P().sub), r, 1);
  if (enabled) AddHit(r, id, arg);
}

// ------------------------------------------------------------------ screens
static const float HEADER = 64, SIDE = 232, STATUSH = 34;

static void DrawHeader(Graphics& g, float LW) {
  const Pal& p = P();
  SolidBrush pb(C(p.panel)); g.FillRectangle(&pb, 0.f, 0.f, CW, HEADER * S);
  Pen lp(C(p.line), 1.f); g.DrawLine(&lp, 0.f, HEADER * S, CW, HEADER * S);
  RectF logo = M(20, 12, 40, 40);
  GradRR(g, logo, 11, 0x5B8CFF);
  Glyph(g, 0, logo, Color(255, 255, 255, 255));
  Txt(g, L"Tavrynexo Converter", 18, true, C(p.text), M(72, 9, 420, 28), 0);
  Txt(g, T(S_SUBTITLE), 11.5f, false, C(p.sub), M(72, 34, 420, 20), 0);
  // right side buttons
  float x = LW - 20 - 40;
  RectF rs = M(x, 12, 40, 40);
  FillRR(g, rs, 10, C(IsHover(H_SETTINGS, 0) ? p.cardH : p.card)); StrokeRR(g, rs, 10, C(p.line));
  {
    Font f(L"Segoe UI Symbol", 20 * S, FontStyleRegular, UnitPixel);
    StringFormat sf; sf.SetAlignment(StringAlignmentCenter); sf.SetLineAlignment(StringAlignmentCenter);
    SolidBrush b(C(p.text)); g.DrawString(L"\u2699", -1, &f, rs, &sf, &b);
  }
  AddHit(rs, H_SETTINGS);
  x -= 48;
  RectF rt = M(x, 12, 40, 40);
  FillRR(g, rt, 10, C(IsHover(H_THEME, 0) ? p.cardH : p.card)); StrokeRR(g, rt, 10, C(p.line));
  {
    float cx = rt.X + rt.Width / 2, cy = rt.Y + rt.Height / 2, rad = 8 * S;
    Pen pen(C(p.text), 2 * S); g.DrawEllipse(&pen, cx - rad, cy - rad, rad * 2, rad * 2);
    SolidBrush b(C(p.text)); g.FillPie(&b, cx - rad, cy - rad, rad * 2, rad * 2, 90, 180);
  }
  AddHit(rt, H_THEME);
  x -= 76;
  static const wchar_t* codes[5] = { L"EN", L"FR", L"ES", L"AR", L"中文" };
  Button(g, M(x, 12, 68, 40), std::wstring(codes[g_set.lang]) + L" ▾", false, H_LANG);
}

static void DrawSidebar(Graphics& g, float LH) {
  const Pal& p = P();
  RectF sb = M(0, HEADER, SIDE, LH - HEADER - STATUSH);
  SolidBrush b(C(p.panel2)); g.FillRectangle(&b, sb);
  static const int names[5] = { S_CAT_VIDEO, S_CAT_AUDIO, S_CAT_IMAGE, S_CAT_DOC, S_CAT_DISC };
  for (int i = 0; i < 5; ++i) {
    float y = HEADER + 16 + i * 60;
    RectF r = M(12, y, SIDE - 24, 52);
    bool sel = (g_cat == i && g_view == 0), hov = IsHover(H_CAT, i);
    if (sel || hov) FillRR(g, r, 12, C(sel ? p.card : p.cardH, sel ? 255 : 160));
    if (sel) { RectF bar = M(12, y + 12, 4, 28); FillRR(g, bar, 2, C(CATC[i])); }
    RectF ic = M(26, y + 8, 36, 36);
    GradRR(g, ic, 10, CATC[i]); Glyph(g, i, ic, Color(255, 255, 255, 255));
    Txt(g, T(names[i]), 14.5f, sel, C(sel ? p.text : p.sub), M(74, y, SIDE - 98, 52), 0);
    AddHit(r, H_CAT, i);
  }
  Button(g, M(16, LH - STATUSH - 16 - 44, SIDE - 32, 44), T(S_OPENOUT), false, H_OPENOUT);
}

static float DrawTools(Graphics& g, float x, float y, float w) {
  const Pal& p = P();
  static const int names[5] = { S_CAT_VIDEO, S_CAT_AUDIO, S_CAT_IMAGE, S_CAT_DOC, S_CAT_DISC };
  Txt(g, std::wstring(T(S_TOOLS)) + L" · " + T(names[g_cat]), 16, true, C(p.text), M(x, y, w - 260, 34), 0);
  if (g_cat <= 2) {
    auto nm = PresetNames(g_cat); int idx = std::clamp(PresetRef(g_cat), 0, (int)nm.size() - 1);
    Button(g, M(x + w - 250, y, 250, 34), std::wstring(T(S_QUALITY)) + L": " + nm[idx] + L" ▾", false, H_PRESET, 0, true, 12.5f);
  }
  const float cw = 140, ch = 112, gap = 14;
  int cols = std::max(1, (int)((w + gap) / (cw + gap)));
  float cy = y + 46; int k = 0;
  for (int i = 0; i < NTOOLS; ++i) {
    if (TOOLS[i].cat != g_cat) continue;
    const Tool& t = TOOLS[i];
    int col = k % cols, row = k / cols; ++k;
    float cx = x + col * (cw + gap), ry = cy + row * (ch + gap);
    RectF r = M(cx, ry, cw, ch);
    bool soon = t.kind == 2, hov = !soon && IsHover(H_TOOL, i);
    FillRR(g, r, 14, C(hov ? p.cardH : p.card, soon ? 150 : 255));
    StrokeRR(g, r, 14, hov ? C(CATC[t.cat]) : C(p.line), hov ? 1.5f : 1.f);
    RectF badge = M(cx + (cw - 54) / 2, ry + 12, 54, 46);
    GradRR(g, badge, 12, soon ? Darken(CATC[t.cat], 0.8f) : CATC[t.cat]);
    Glyph(g, t.conv == 1 && t.cat == 0 ? 1 : t.cat, badge, Color(255, 255, 255, soon ? 170 : 255));
    std::wstring label;
    if (t.label >= 0) label = T(t.label);
    else { label = t.ext; for (auto& ch2 : label) ch2 = (wchar_t)towupper(ch2); label = L"→ " + label; if (Rtl()) label = label.substr(2) + L" ←"; }
    if (t.kind == 0 && t.label < 0) {
      // ext chip on badge
      std::wstring e = t.ext; for (auto& c2 : e) c2 = (wchar_t)towupper(c2);
      RectF chip = M(cx + (cw - 54) / 2 + 20, ry + 12 + 32, 40, 16);
      FillRR(g, chip, 8, C(0x0B0E1C, 230));
      Txt(g, e, 9.5f, true, Color(255, 255, 255, 255), chip, 1);
    }
    Txt(g, label, 13, true, C(soon ? p.sub : p.text), M(cx + 6, ry + 62, cw - 12, 22), 1);
    if (soon) Txt(g, T(S_SOON), 10.5f, false, C(CATC[t.cat]), M(cx + 6, ry + 84, cw - 12, 20), 1);
    else if (t.kind == 1) Txt(g, g_cat == 0 ? L"AVI · MOV · FLV" : L"AAC · AC3 · OGG", 10.5f, false, C(p.sub), M(cx + 6, ry + 84, cw - 12, 20), 1);
    else if (t.label >= 0 && t.kind == 0) { std::wstring e = t.ext; for (auto& c2 : e) c2 = (wchar_t)towupper(c2); Txt(g, L"→ " + e, 10.5f, false, C(p.sub), M(cx + 6, ry + 84, cw - 12, 20), 1); }
    if (!soon) AddHit(r, H_TOOL, i);
  }
  int rows = (k + cols - 1) / cols;
  return cy + rows * (ch + gap);
}

static void DrawQueue(Graphics& g, float x, float y, float w, float h, const std::vector<Task>& q) {
  const Pal& p = P();
  RectF pr = M(x, y, w, h);
  FillRR(g, pr, 14, C(p.panel)); StrokeRR(g, pr, 14, C(p.line));
  int n = (int)q.size(), waiting = 0;
  bool selOk = false;
  for (auto& t : q) { if (t.state == 0) ++waiting; if (t.id == g_sel && t.state != 1) selOk = true; }
  bool running = g_running;
  Txt(g, std::wstring(T(S_QUEUE)) + L"  (" + std::to_wstring(n) + L")", 15, true, C(p.text), M(x + 20, y, 220, 56), 0);
  const float bw = 100; float bx = x + w - 16 - (4 * bw + 3 * 8);
  Button(g, M(bx, y + 11, bw, 34), T(S_START), true, H_START, 0, !running && waiting > 0);
  Button(g, M(bx + bw + 8, y + 11, bw, 34), T(S_STOP), false, H_STOP, 0, running);
  Button(g, M(bx + 2 * (bw + 8), y + 11, bw, 34), T(S_REMOVE), false, H_REMOVE, 0, selOk);
  Button(g, M(bx + 3 * (bw + 8), y + 11, bw, 34), T(S_CLEAR), false, H_CLEAR, 0, n > 0);
  Pen lp(C(p.line), 1.f);
  RectF sep = M(x, y + 56, w, 1); g.DrawLine(&lp, sep.X, sep.Y, sep.GetRight(), sep.Y);

  const float RH = 58;
  RectF view = M(x + 1, y + 57, w - 2, h - 58);
  g_qRect = view;
  if (n == 0) {
    Txt(g, T(S_DROPHINT), 14, false, C(p.sub), M(x, y + 57, w, h - 57), 1);
    return;
  }
  float maxScroll = std::max(0.f, n * RH - (h - 58));
  g_scroll = std::clamp(g_scroll, 0.f, maxScroll);
  g.SetClip(view);
  for (int i = 0; i < n; ++i) {
    const Task& t = q[i];
    float ry = y + 58 - g_scroll + i * RH;
    if (ry + RH < y + 58 || ry > y + h) continue;
    RectF rr = M(x + 8, ry + 2, w - 16, RH - 4);
    bool sel = t.id == g_sel, hov = IsHover(H_ROW, t.id);
    if (sel || hov) FillRR(g, rr, 10, C(sel ? p.card : p.panel2));
    RectF ic = M(x + 18, ry + 11, 36, 36);
    GradRR(g, ic, 9, CATC[t.conv == 1 ? 1 : t.conv == 2 ? 2 : 0]);
    Glyph(g, t.conv, ic, Color(255, 255, 255, 255));
    float textW = w - 18 - 46 - 290;
    Txt(g, FileName(t.src), 13, true, C(p.text), M(x + 64, ry + 6, textW, 24), 0);
    std::wstring ex = t.ext; for (auto& c2 : ex) c2 = (wchar_t)towupper(c2);
    bool fail = t.state == 3;
    Txt(g, fail && !t.err.empty() ? t.err : (L"→ " + FileName(t.out)), 11, false, fail ? C(0xEF4444) : C(p.sub), M(x + 64, ry + 29, textW, 22), 0);
    // progress
    float px0 = x + w - 16 - 270;
    RectF bar = M(px0, ry + 25, 170, 8);
    FillRR(g, bar, 4, C(p.line));
    double pr2 = t.state == 2 ? 1.0 : t.state == 1 ? t.prog : 0.0;
    DWORD col = t.state == 2 ? 0x22C55E : t.state == 3 ? 0xEF4444 : p.accent;
    if (pr2 > 0.005) FillRR(g, M(px0, ry + 25, (float)(170 * pr2), 8), 4, C(col));
    std::wstring st;
    switch (t.state) {
      case 0: st = T(S_WAITING); break;
      case 1: st = t.dur > 0 ? std::to_wstring((int)(t.prog * 100)) + L"%" : L"…"; break;
      case 2: st = T(S_DONE); break;
      case 3: st = T(S_FAILED); break;
      default: st = T(S_CANCELED); break;
    }
    Txt(g, st, 12, true, C(t.state == 2 ? 0x22C55E : t.state == 3 ? 0xEF4444 : t.state == 1 ? p.accent : p.sub), M(px0 + 182, ry + 12, 88, 34), 2);
    RectF hv; RectF::Intersect(hv, rr, view);
    if (hv.Width > 0 && hv.Height > 0) AddHit(hv, H_ROW, t.id);
  }
  g.ResetClip();
}

static void DrawSettings(Graphics& g, float x, float y, float w, float h) {
  const Pal& p = P();
  Button(g, M(x, y, 96, 36), L"‹ " + std::wstring(T(S_BACK)), false, H_BACK);
  Txt(g, T(S_SETTINGS), 18, true, C(p.text), M(x + 112, y, 300, 36), 0);
  float py = y + 50;
  RectF pr = M(x, py, w, h - 50);
  FillRR(g, pr, 14, C(p.panel)); StrokeRR(g, pr, 14, C(p.line));
  const float RH = 42; float ry = py + 6;
  auto label = [&](int s) { Txt(g, T(s), 13.5f, false, C(p.text), M(x + 20, ry, w - 300, RH), 0); };
  auto sepline = [&]() { Pen lp(C(p.line), 1.f); RectF s = M(x + 16, ry + RH, w - 32, 1); g.DrawLine(&lp, s.X, s.Y, s.GetRight(), s.Y); };
  // output folder
  Txt(g, T(S_OPENOUT), 13.5f, false, C(p.text), M(x + 20, ry, 150, RH), 0);
  Txt(g, g_set.outDir, 11.5f, false, C(p.sub), M(x + 170, ry, w - 170 - 130, RH), 0);
  Button(g, M(x + w - 16 - 100, ry + 5, 100, 32), T(S_CHANGE), false, H_CHGOUT);
  sepline(); ry += RH;
  const int tg[6] = { S_SAMEDIR, S_OPENAFTER, S_SHUTDOWN, S_SOUND, S_HWACCEL, S_DARK };
  bool* tv[6] = { &g_set.sameFolder, &g_set.openAfter, &g_set.shutdown, &g_set.sound, &g_set.hwaccel, &g_set.dark };
  for (int i = 0; i < 6; ++i) {
    label(tg[i]);
    bool on = *tv[i];
    RectF pill = M(x + w - 16 - 46, ry + 9, 46, 24);
    FillRR(g, pill, 12, on ? C(p.accent) : C(p.line));
    RectF knob = M(x + w - 16 - 46 + (on ? 24 : 2), ry + 11, 20, 20);
    SolidBrush kb(Color(255, 255, 255, 255)); g.FillEllipse(&kb, knob);
    AddHit(M(x + 16, ry, w - 32, RH), H_TOGGLE, i);
    sepline(); ry += RH;
  }
  const int sv[3] = { S_THREADS, S_JPGQ, S_WEBPQ };
  int* vals[3] = { &g_set.threads, &g_set.jpgQ, &g_set.webpQ };
  for (int i = 0; i < 3; ++i) {
    label(sv[i]);
    float sx = x + w - 16 - 130;
    Button(g, M(sx, ry + 7, 28, 28), L"−", false, H_STEP, i * 2, true, 15);
    Txt(g, std::to_wstring(*vals[i]), 13.5f, true, C(p.text), M(sx + 30, ry, 70, RH), 1);
    Button(g, M(sx + 102, ry + 7, 28, 28), L"+", false, H_STEP, i * 2 + 1, true, 15);
    sepline(); ry += RH;
  }
  label(S_LANG);
  Button(g, M(x + w - 16 - 160, ry + 5, 160, 32), std::wstring(LANG_NAMES[g_set.lang]) + L" ▾", false, H_LANG);
}

static void DrawStatus(Graphics& g, float LW, float LH, int n) {
  const Pal& p = P();
  SolidBrush b(C(p.panel)); g.FillRectangle(&b, 0.f, (LH - STATUSH) * S, CW, STATUSH * S);
  Pen lp(C(p.line), 1.f); g.DrawLine(&lp, 0.f, (LH - STATUSH) * S, CW, (LH - STATUSH) * S);
  Txt(g, g_set.sameFolder ? std::wstring(T(S_SAMEDIR)) : g_set.outDir, 11.5f, false, C(p.sub), M(16, LH - STATUSH, LW * 0.5f, STATUSH), 0);
  std::wstring r = std::wstring(T(S_FILES)) + L": " + std::to_wstring(n) + L"   ·   " + T(S_THREADS) + L": " + std::to_wstring(g_set.threads);
  if (!g_hasFF) Txt(g, T(S_NOFFMPEG), 11.5f, true, C(0xEF4444), M(LW * 0.35f, LH - STATUSH, LW * 0.35f, STATUSH), 1);
  Txt(g, r, 11.5f, false, C(p.sub), M(LW - 16 - 340, LH - STATUSH, 340, STATUSH), 2);
}

static void Render(Graphics& g) {
  const Pal& p = P();
  g_hits.clear();
  g.SetSmoothingMode(SmoothingModeAntiAlias);
  g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
  g.Clear(C(p.bg));
  float LW = CW / S, LH = CH / S;
  std::vector<Task> snap;
  { std::lock_guard<std::mutex> l(g_mx); snap = g_tasks; }
  float cx = SIDE + 20, cwid = LW - SIDE - 40;
  if (g_view == 0) {
    float ty = HEADER + 18;
    float bottom = DrawTools(g, cx, ty, cwid);
    float qy = bottom + 4, qh = LH - STATUSH - 16 - qy;
    if (qh < 140) qh = 140;
    DrawQueue(g, cx, qy, cwid, qh, snap);
  } else {
    DrawSettings(g, cx, HEADER + 18, cwid, LH - HEADER - STATUSH - 34);
  }
  DrawSidebar(g, LH);
  DrawHeader(g, LW);
  DrawStatus(g, LW, LH, (int)snap.size());
}

static void PaintWindow(HWND hwnd) {
  PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps);
  RECT rc; GetClientRect(hwnd, &rc);
  CW = (float)rc.right; CH = (float)rc.bottom;
  if (rc.right > 0 && rc.bottom > 0) {
    HDC mdc = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
    HGDIOBJ old = SelectObject(mdc, bmp);
    { Graphics g(mdc); Render(g); }
    BitBlt(hdc, 0, 0, rc.right, rc.bottom, mdc, 0, 0, SRCCOPY);
    SelectObject(mdc, old); DeleteObject(bmp); DeleteDC(mdc);
  }
  EndPaint(hwnd, &ps);
}

// ------------------------------------------------------------------ commands
static void ApplyTheme() {
  BOOL v = g_set.dark ? TRUE : FALSE;
  DwmSetWindowAttribute(g_hwnd, 20, &v, sizeof(v));
}
static void OpenOutputFolder() {
  SHCreateDirectoryExW(nullptr, g_set.outDir.c_str(), nullptr);
  ShellExecuteW(nullptr, L"open", g_set.outDir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
static void PickAndAdd(int conv, const std::wstring& ext) {
  g_lastConv = conv; g_lastExt = ext;
  auto f = OpenFiles(conv);
  if (!f.empty()) AddTasks(conv, ext, f);
}

static void OnCommand(int id, int arg, RectF rc) {
  switch (id) {
    case H_CAT: g_cat = arg; g_view = 0; g_scroll = 0; break;
    case H_TOOL: {
      const Tool& t = TOOLS[arg];
      if (t.kind == 0) PickAndAdd(t.conv, t.ext);
      else if (t.kind == 1) {
        std::vector<std::wstring> items;
        if (t.conv == 0) for (auto e : OTHER_V) items.push_back(e); else for (auto e : OTHER_A) items.push_back(e);
        for (auto& s : items) for (auto& c : s) c = (wchar_t)towupper(c);
        int r = Popup(items, -1, rc);
        if (r >= 0) PickAndAdd(t.conv, t.conv == 0 ? OTHER_V[r] : OTHER_A[r]);
      }
      break; }
    case H_START: StartQueue(); break;
    case H_STOP: StopQueue(); break;
    case H_REMOVE: {
      std::lock_guard<std::mutex> l(g_mx);
      g_tasks.erase(std::remove_if(g_tasks.begin(), g_tasks.end(), [](const Task& t) { return t.id == g_sel && t.state != 1; }), g_tasks.end());
      break; }
    case H_CLEAR: {
      std::lock_guard<std::mutex> l(g_mx);
      g_tasks.erase(std::remove_if(g_tasks.begin(), g_tasks.end(), [](const Task& t) { return t.state != 1; }), g_tasks.end());
      g_scroll = 0; break; }
    case H_OPENOUT: OpenOutputFolder(); break;
    case H_SETTINGS: g_view = 1; break;
    case H_BACK: g_view = 0; SaveSettings(); break;
    case H_LANG: {
      std::vector<std::wstring> items(LANG_NAMES, LANG_NAMES + 5);
      int r = Popup(items, g_set.lang, rc);
      if (r >= 0) { g_set.lang = r; SaveSettings(); SetWindowTextW(g_hwnd, L"Tavrynexo Converter"); }
      break; }
    case H_THEME: g_set.dark = !g_set.dark; ApplyTheme(); SaveSettings(); break;
    case H_PRESET: {
      auto nm = PresetNames(g_cat);
      int r = Popup(nm, PresetRef(g_cat), rc);
      if (r >= 0) { PresetRef(g_cat) = r; SaveSettings(); }
      break; }
    case H_TOGGLE: {
      bool* tv[6] = { &g_set.sameFolder, &g_set.openAfter, &g_set.shutdown, &g_set.sound, &g_set.hwaccel, &g_set.dark };
      *tv[arg] = !*tv[arg];
      if (arg == 5) ApplyTheme();
      SaveSettings(); break; }
    case H_STEP: {
      int which = arg / 2, dir = (arg % 2) ? 1 : -1;
      if (which == 0) g_set.threads = std::clamp(g_set.threads + dir, 1, 16);
      else if (which == 1) g_set.jpgQ = std::clamp(g_set.jpgQ + dir * 5, 10, 100);
      else g_set.webpQ = std::clamp(g_set.webpQ + dir * 5, 10, 100);
      SaveSettings(); break; }
    case H_CHGOUT: { std::wstring f; if (PickFolder(f)) { g_set.outDir = f; SaveSettings(); } break; }
    case H_ROW: g_sel = arg; break;
  }
  InvalidateRect(g_hwnd, nullptr, FALSE);
}

static const Hit* HitAt(int x, int y) {
  for (int i = (int)g_hits.size() - 1; i >= 0; --i)
    if (g_hits[i].r.Contains((REAL)x, (REAL)y)) return &g_hits[i];
  return nullptr;
}

static void OnFinished() {
  bool anyDone = false;
  { std::lock_guard<std::mutex> l(g_mx); for (auto& t : g_tasks) if (t.state == 2) anyDone = true; }
  if (g_stop || !anyDone) return;
  if (g_set.sound) MessageBeep(MB_ICONINFORMATION);
  if (g_set.openAfter) OpenOutputFolder();
  if (g_set.shutdown) {
    ShellExecuteW(nullptr, L"open", L"shutdown.exe", L"/s /t 60 /c \"Tavrynexo Converter\"", nullptr, SW_HIDE);
  }
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
    case WM_CREATE:
      g_hwnd = hwnd;
      S = GetDpiForWindow(hwnd) / 96.0f;
      DragAcceptFiles(hwnd, TRUE);
      ApplyTheme();
      return 0;
    case WM_DPICHANGED: {
      S = HIWORD(wp) / 96.0f;
      RECT* r = (RECT*)lp;
      SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
      return 0; }
    case WM_GETMINMAXINFO: {
      MINMAXINFO* m = (MINMAXINFO*)lp;
      m->ptMinTrackSize.x = (LONG)(980 * S); m->ptMinTrackSize.y = (LONG)(700 * S);
      return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: PaintWindow(hwnd); return 0;
    case WM_SIZE: InvalidateRect(hwnd, nullptr, FALSE); return 0;
    case WM_MOUSEMOVE: {
      const Hit* h = HitAt(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
      int nid = h ? h->id : 0, narg = h ? h->arg : 0;
      if (nid != g_hid || narg != g_harg) { g_hid = nid; g_harg = narg; InvalidateRect(hwnd, nullptr, FALSE); }
      TRACKMOUSEEVENT te{ sizeof(te), TME_LEAVE, hwnd, 0 }; TrackMouseEvent(&te);
      return 0; }
    case WM_MOUSELEAVE: g_hid = 0; g_harg = 0; InvalidateRect(hwnd, nullptr, FALSE); return 0;
    case WM_SETCURSOR:
      if (LOWORD(lp) == HTCLIENT) { SetCursor(LoadCursor(nullptr, g_hid ? IDC_HAND : IDC_ARROW)); return TRUE; }
      break;
    case WM_LBUTTONUP: {
      const Hit* h = HitAt(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
      if (h) { Hit c = *h; OnCommand(c.id, c.arg, c.r); }
      return 0; }
    case WM_MOUSEWHEEL: {
      POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) }; ScreenToClient(hwnd, &pt);
      if (g_view == 0 && g_qRect.Contains((REAL)pt.x, (REAL)pt.y)) {
        g_scroll -= GET_WHEEL_DELTA_WPARAM(wp) / 120.0f * 58.0f;
        if (g_scroll < 0) g_scroll = 0;
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0; }
    case WM_DROPFILES: {
      HDROP d = (HDROP)wp; UINT n = DragQueryFileW(d, 0xFFFFFFFF, nullptr, 0);
      std::vector<std::wstring> files;
      for (UINT i = 0; i < n; ++i) {
        wchar_t b[MAX_PATH * 2]; DragQueryFileW(d, i, b, MAX_PATH * 2);
        if (!(GetFileAttributesW(b) & FILE_ATTRIBUTE_DIRECTORY)) files.push_back(b);
      }
      DragFinish(d);
      int conv = g_lastConv; std::wstring ext = g_lastExt;
      if (conv < 0) { conv = g_cat <= 2 ? g_cat : 0; ext = conv == 0 ? L"mp4" : conv == 1 ? L"mp3" : L"jpg"; }
      if (!files.empty()) { AddTasks(conv, ext, files); InvalidateRect(hwnd, nullptr, FALSE); }
      return 0; }
    case WM_APP + 1: InvalidateRect(hwnd, nullptr, FALSE); return 0;
    case WM_APP + 2: InvalidateRect(hwnd, nullptr, FALSE); OnFinished(); return 0;
    case WM_DESTROY:
      SaveSettings();
      g_stop = true;
      { std::lock_guard<std::mutex> l(g_mx); if (g_proc) TerminateProcess(g_proc, 1); }
      if (g_thread.joinable()) g_thread.join();
      PostQuitMessage(0);
      return 0;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nShow) {
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  GdiplusStartupInput gsi; ULONG_PTR tok = 0;
  GdiplusStartup(&tok, &gsi, nullptr);
  LoadSettings();
  g_hasFF = !FindFfmpeg().empty();

  WNDCLASSEXW wc{}; wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = WndProc; wc.hInstance = hInst; wc.lpszClassName = L"TavrynexoConverterWnd";
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hIcon = LoadIcon(hInst, MAKEINTRESOURCE(1)); wc.hIconSm = wc.hIcon;
  RegisterClassExW(&wc);

  HWND hw = CreateWindowExW(0, wc.lpszClassName, L"Tavrynexo Converter", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                            CW_USEDEFAULT, CW_USEDEFAULT, 1240, 800, nullptr, nullptr, hInst, nullptr);
  float s = GetDpiForWindow(hw) / 96.0f;
  SetWindowPos(hw, nullptr, 0, 0, (int)(1240 * s), (int)(800 * s), SWP_NOMOVE | SWP_NOZORDER);
  ShowWindow(hw, nShow); UpdateWindow(hw);

  MSG m;
  while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
  GdiplusShutdown(tok);
  CoUninitialize();
  return (int)m.wParam;
}

/*
 * Custom Deskflow -- helper the core runs as the logged-in user (Windows)
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 *
 * The core may run as the system, which Windows keeps from seeing copied files and from dragging
 * into the user's programs. The core starts this helper in the user's session instead:
 *
 *   deskflow-user-helper files
 *     Prints the files on the clipboard, one UTF-8 path per line.
 *
 *   deskflow-user-helper drag <list file>
 *     Puts a small window under the cursor and prints "ready". When the left button goes down on
 *     it, starts a drag of the files listed in <list file> (UTF-8, one path per line). The list is
 *     read each time a program asks for the files, so the core can rewrite it while they arrive.
 *     Ends when the drag ends, or after a while without a press.
 *
 *   deskflow-user-helper edge
 *     While the left button is held, puts thin windows along the screen edges that catch a drag of
 *     files: prints "files<TAB>path<TAB>path..." when one reaches an edge, "nofiles" when it goes
 *     away or ends there (it is never dropped on them). Ends when its input closes.
 */

#include <windows.h>

#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {

std::string toUtf8(const std::wstring &text)
{
  if (text.empty()) {
    return {};
  }
  const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
  std::string out(size, '\0');
  WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size, nullptr, nullptr);
  return out;
}

std::wstring fromUtf8(const std::string &text)
{
  if (text.empty()) {
    return {};
  }
  const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
  std::wstring out(size, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size);
  return out;
}

void say(const std::string &line)
{
  std::fputs((line + "\n").c_str(), stdout);
  std::fflush(stdout);
}

// ---- files ----

int printClipboardFiles()
{
  bool open = false;
  for (int attempt = 0; attempt < 10 && !open; ++attempt) {
    open = OpenClipboard(nullptr);
    if (!open) {
      Sleep(20);
    }
  }
  if (!open) {
    return 1;
  }
  if (auto drop = static_cast<HDROP>(GetClipboardData(CF_HDROP)); drop != nullptr) {
    const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
    for (UINT i = 0; i < count; ++i) {
      const UINT length = DragQueryFileW(drop, i, nullptr, 0);
      std::wstring path(length, L'\0');
      DragQueryFileW(drop, i, path.data(), length + 1);
      say(toUtf8(path));
    }
  }
  CloseClipboard();
  return 0;
}

// ---- drag ----

std::wstring g_listFile;
bool g_pressed = false;
DWORD g_started = 0;
constexpr UINT_PTR kFollowTimer = 1;
constexpr DWORD kWaitForPress = 8000;
constexpr int kWindowSize = 48;

std::vector<std::wstring> readList()
{
  std::ifstream in(g_listFile, std::ios::binary);
  std::stringstream text;
  text << in.rdbuf();
  std::vector<std::wstring> paths;
  std::string line;
  while (std::getline(text, line)) {
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    if (!line.empty()) {
      paths.push_back(fromUtf8(line));
    }
  }
  return paths;
}

HGLOBAL makeDropFiles(const std::vector<std::wstring> &paths)
{
  size_t chars = 1;
  for (const auto &path : paths) {
    chars += path.size() + 1;
  }
  HGLOBAL memory = GlobalAlloc(GHND, sizeof(DROPFILES) + chars * sizeof(wchar_t));
  if (memory == nullptr) {
    return nullptr;
  }
  auto *drop = static_cast<DROPFILES *>(GlobalLock(memory));
  drop->pFiles = sizeof(DROPFILES);
  drop->fWide = TRUE;
  auto *names = reinterpret_cast<wchar_t *>(reinterpret_cast<char *>(drop) + sizeof(DROPFILES));
  for (const auto &path : paths) {
    std::copy(path.begin(), path.end(), names);
    names += path.size() + 1; // GHND zeroed the separators and the final terminator
  }
  GlobalUnlock(memory);
  return memory;
}

UINT preferredDropEffectFormat()
{
  static const UINT format = RegisterClipboardFormatW(CFSTR_PREFERREDDROPEFFECT);
  return format;
}

class DataObject : public IDataObject
{
public:
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **object) override
  {
    if (iid == IID_IUnknown || iid == IID_IDataObject) {
      *object = static_cast<IDataObject *>(this);
      AddRef();
      return S_OK;
    }
    *object = nullptr;
    return E_NOINTERFACE;
  }
  ULONG STDMETHODCALLTYPE AddRef() override
  {
    return InterlockedIncrement(&m_refs);
  }
  ULONG STDMETHODCALLTYPE Release() override
  {
    const ULONG refs = InterlockedDecrement(&m_refs);
    if (refs == 0) {
      delete this;
    }
    return refs;
  }

  HRESULT STDMETHODCALLTYPE GetData(FORMATETC *format, STGMEDIUM *medium) override
  {
    if (QueryGetData(format) != S_OK) {
      return DV_E_FORMATETC;
    }
    HGLOBAL memory = nullptr;
    if (format->cfFormat == CF_HDROP) {
      const auto paths = readList();
      if (paths.empty()) {
        return DV_E_FORMATETC; // the files did not arrive: nothing to drop
      }
      memory = makeDropFiles(paths);
    } else {
      memory = GlobalAlloc(GHND, sizeof(DWORD));
      if (memory != nullptr) {
        *static_cast<DWORD *>(GlobalLock(memory)) = DROPEFFECT_COPY;
        GlobalUnlock(memory);
      }
    }
    if (memory == nullptr) {
      return E_OUTOFMEMORY;
    }
    medium->tymed = TYMED_HGLOBAL;
    medium->hGlobal = memory;
    medium->pUnkForRelease = nullptr;
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE GetDataHere(FORMATETC *, STGMEDIUM *) override
  {
    return E_NOTIMPL;
  }
  HRESULT STDMETHODCALLTYPE QueryGetData(FORMATETC *format) override
  {
    if ((format->cfFormat == CF_HDROP || format->cfFormat == preferredDropEffectFormat()) &&
        (format->tymed & TYMED_HGLOBAL) && format->dwAspect == DVASPECT_CONTENT) {
      return S_OK;
    }
    return DV_E_FORMATETC;
  }
  HRESULT STDMETHODCALLTYPE GetCanonicalFormatEtc(FORMATETC *, FORMATETC *out) override
  {
    out->ptd = nullptr;
    return E_NOTIMPL;
  }
  HRESULT STDMETHODCALLTYPE SetData(FORMATETC *, STGMEDIUM *, BOOL) override
  {
    return E_NOTIMPL;
  }
  HRESULT STDMETHODCALLTYPE EnumFormatEtc(DWORD direction, IEnumFORMATETC **formats) override
  {
    if (direction != DATADIR_GET) {
      return E_NOTIMPL;
    }
    FORMATETC list[] = {
        {CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL},
        {static_cast<CLIPFORMAT>(preferredDropEffectFormat()), nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL},
    };
    return SHCreateStdEnumFmtEtc(2, list, formats);
  }
  HRESULT STDMETHODCALLTYPE DAdvise(FORMATETC *, DWORD, IAdviseSink *, DWORD *) override
  {
    return OLE_E_ADVISENOTSUPPORTED;
  }
  HRESULT STDMETHODCALLTYPE DUnadvise(DWORD) override
  {
    return OLE_E_ADVISENOTSUPPORTED;
  }
  HRESULT STDMETHODCALLTYPE EnumDAdvise(IEnumSTATDATA **) override
  {
    return OLE_E_ADVISENOTSUPPORTED;
  }

private:
  LONG m_refs = 1;
};

class DropSource : public IDropSource
{
public:
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **object) override
  {
    if (iid == IID_IUnknown || iid == IID_IDropSource) {
      *object = static_cast<IDropSource *>(this);
      AddRef();
      return S_OK;
    }
    *object = nullptr;
    return E_NOINTERFACE;
  }
  ULONG STDMETHODCALLTYPE AddRef() override
  {
    return InterlockedIncrement(&m_refs);
  }
  ULONG STDMETHODCALLTYPE Release() override
  {
    const ULONG refs = InterlockedDecrement(&m_refs);
    if (refs == 0) {
      delete this;
    }
    return refs;
  }
  HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL escape, DWORD keys) override
  {
    if (escape) {
      return DRAGDROP_S_CANCEL;
    }
    if ((keys & MK_LBUTTON) == 0) {
      return DRAGDROP_S_DROP;
    }
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD) override
  {
    return DRAGDROP_S_USEDEFAULTCURSORS;
  }

private:
  LONG m_refs = 1;
};

void followCursor(HWND window)
{
  POINT cursor{};
  GetCursorPos(&cursor);
  SetWindowPos(
      window, HWND_TOPMOST, cursor.x - kWindowSize / 2, cursor.y - kWindowSize / 2, kWindowSize, kWindowSize,
      SWP_NOACTIVATE | SWP_SHOWWINDOW
  );
}

void runDrag(HWND window)
{
  // out of the way, so the drop lands on what is under it
  ShowWindow(window, SW_HIDE);
  auto *data = new DataObject;
  auto *source = new DropSource;
  DWORD effect = DROPEFFECT_NONE;
  const HRESULT result = DoDragDrop(data, source, DROPEFFECT_COPY, &effect);
  data->Release();
  source->Release();
  say(result == DRAGDROP_S_DROP && effect != DROPEFFECT_NONE ? "dropped" : "not dropped");
}

LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
  switch (message) {
  case WM_MOUSEACTIVATE:
    return MA_NOACTIVATE;

  case WM_LBUTTONDOWN:
    if (!g_pressed) {
      g_pressed = true;
      KillTimer(window, kFollowTimer);
      runDrag(window);
      PostQuitMessage(0);
    }
    return 0;

  case WM_TIMER:
    if (GetTickCount() - g_started > kWaitForPress) {
      say("no press");
      PostQuitMessage(0);
    } else {
      followCursor(window);
    }
    return 0;

  default:
    return DefWindowProcW(window, message, wParam, lParam);
  }
}

int drag(const std::wstring &listFile)
{
  g_listFile = listFile;
  if (FAILED(OleInitialize(nullptr))) {
    say("cannot start ole");
    return 1;
  }

  WNDCLASSW windowClass{};
  windowClass.lpfnWndProc = windowProc;
  windowClass.hInstance = GetModuleHandleW(nullptr);
  windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  windowClass.lpszClassName = L"CustomDeskflowDrag";
  RegisterClassW(&windowClass);

  // almost transparent, yet it takes the press (a fully transparent window lets clicks through)
  HWND window = CreateWindowExW(
      WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE, windowClass.lpszClassName, L"", WS_POPUP,
      0, 0, kWindowSize, kWindowSize, nullptr, nullptr, windowClass.hInstance, nullptr
  );
  if (window == nullptr) {
    say("cannot create window");
    OleUninitialize();
    return 1;
  }
  SetLayeredWindowAttributes(window, 0, 1, LWA_ALPHA);
  followCursor(window);
  g_started = GetTickCount();
  SetTimer(window, kFollowTimer, 10, nullptr);
  say("ready");

  MSG message{};
  while (GetMessageW(&message, nullptr, 0, 0) > 0) {
    TranslateMessage(&message);
    DispatchMessageW(&message);
  }
  DestroyWindow(window);
  OleUninitialize();
  return 0;
}

// ---- edge ----

constexpr int kEdgeThickness = 3;
constexpr UINT_PTR kButtonTimer = 2;
HWND g_edges[4] = {};
bool g_edgesShown = false;
bool g_dragInside = false;
DWORD g_lastHeld = 0;
constexpr DWORD kHideAfter = 300;

// a line the core writes to its log
void logLine(const std::string &text)
{
  POINT cursor{};
  GetCursorPos(&cursor);
  say("log " + text + " at " + std::to_string(cursor.x) + "," + std::to_string(cursor.y));
}
std::string g_reported = "nofiles";

void report(const std::string &line)
{
  if (line != g_reported) {
    g_reported = line;
    say(line);
  }
}

std::string filesOf(IDataObject *data)
{
  FORMATETC format{CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
  STGMEDIUM medium{};
  if (data == nullptr || FAILED(data->GetData(&format, &medium))) {
    return {};
  }
  std::string line;
  if (auto drop = static_cast<HDROP>(GlobalLock(medium.hGlobal)); drop != nullptr) {
    const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
    for (UINT i = 0; i < count; ++i) {
      const UINT length = DragQueryFileW(drop, i, nullptr, 0);
      std::wstring path(length, L'\0');
      DragQueryFileW(drop, i, path.data(), length + 1);
      line += "\t" + toUtf8(path);
    }
    GlobalUnlock(medium.hGlobal);
  }
  ReleaseStgMedium(&medium);
  return line.empty() ? std::string() : "files" + line;
}

class EdgeTarget : public IDropTarget
{
public:
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **object) override
  {
    if (iid == IID_IUnknown || iid == IID_IDropTarget) {
      *object = static_cast<IDropTarget *>(this);
      AddRef();
      return S_OK;
    }
    *object = nullptr;
    return E_NOINTERFACE;
  }
  ULONG STDMETHODCALLTYPE AddRef() override
  {
    return InterlockedIncrement(&m_refs);
  }
  ULONG STDMETHODCALLTYPE Release() override
  {
    const ULONG refs = InterlockedDecrement(&m_refs);
    if (refs == 0) {
      delete this;
    }
    return refs;
  }
  HRESULT STDMETHODCALLTYPE DragEnter(IDataObject *data, DWORD, POINTL, DWORD *effect) override
  {
    const auto files = filesOf(data);
    m_hasFiles = !files.empty();
    g_dragInside = true;
    logLine(m_hasFiles ? "drag of files entered an edge" : "drag without files entered an edge");
    if (m_hasFiles) {
      report(files);
    }
    *effect = m_hasFiles ? (*effect & DROPEFFECT_COPY) : DROPEFFECT_NONE;
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE DragOver(DWORD, POINTL, DWORD *effect) override
  {
    *effect = m_hasFiles ? (*effect & DROPEFFECT_COPY) : DROPEFFECT_NONE;
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE DragLeave() override
  {
    m_hasFiles = false;
    g_dragInside = false;
    logLine("drag left the edge");
    report("nofiles");
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE Drop(IDataObject *, DWORD, POINTL, DWORD *effect) override
  {
    // the drag went on to the other computer (or was let go at the edge): nothing is dropped here
    m_hasFiles = false;
    g_dragInside = false;
    logLine("drag let go at the edge");
    *effect = DROPEFFECT_NONE;
    report("nofiles");
    return S_OK;
  }

private:
  LONG m_refs = 1;
  bool m_hasFiles = false;
};

void placeEdges(bool show)
{
  const int x = GetSystemMetrics(SM_XVIRTUALSCREEN);
  const int y = GetSystemMetrics(SM_YVIRTUALSCREEN);
  const int w = GetSystemMetrics(SM_CXVIRTUALSCREEN);
  const int h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
  const RECT rects[4] = {
      {x, y, x + kEdgeThickness, y + h},         // left
      {x + w - kEdgeThickness, y, x + w, y + h}, // right
      {x, y, x + w, y + kEdgeThickness},         // top
      {x, y + h - kEdgeThickness, x + w, y + h}, // bottom
  };
  for (int i = 0; i < 4; ++i) {
    SetWindowPos(
        g_edges[i], HWND_TOPMOST, rects[i].left, rects[i].top, rects[i].right - rects[i].left,
        rects[i].bottom - rects[i].top, SWP_NOACTIVATE | (show ? SWP_SHOWWINDOW : SWP_HIDEWINDOW)
    );
  }
  g_edgesShown = show;
  logLine(show ? "edges shown" : "edges hidden");
}

DWORD WINAPI watchInput(void *thread)
{
  char buffer[64];
  DWORD read = 0;
  while (ReadFile(GetStdHandle(STD_INPUT_HANDLE), buffer, sizeof(buffer), &read, nullptr) && read > 0) {
  }
  PostThreadMessageW(static_cast<DWORD>(reinterpret_cast<uintptr_t>(thread)), WM_QUIT, 0, 0);
  return 0;
}

LRESULT CALLBACK edgeProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
  if (message == WM_MOUSEACTIVATE) {
    return MA_NOACTIVATE;
  }
  return DefWindowProcW(window, message, wParam, lParam);
}

int edge()
{
  if (FAILED(OleInitialize(nullptr))) {
    say("cannot start ole");
    return 1;
  }

  WNDCLASSW windowClass{};
  windowClass.lpfnWndProc = edgeProc;
  windowClass.hInstance = GetModuleHandleW(nullptr);
  windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  windowClass.lpszClassName = L"CustomDeskflowEdge";
  RegisterClassW(&windowClass);

  auto *target = new EdgeTarget;
  for (auto &window : g_edges) {
    // almost transparent, yet drags find it (a fully transparent window lets them through)
    window = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE, windowClass.lpszClassName, L"",
        WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, windowClass.hInstance, nullptr
    );
    SetLayeredWindowAttributes(window, 0, 1, LWA_ALPHA);
    RegisterDragDrop(window, target);
  }

  const DWORD thread = GetCurrentThreadId();
  CloseHandle(CreateThread(nullptr, 0, watchInput, reinterpret_cast<void *>(static_cast<uintptr_t>(thread)), 0, nullptr));
  SetTimer(nullptr, kButtonTimer, 30, nullptr);
  say("ready");

  MSG message{};
  while (GetMessageW(&message, nullptr, 0, 0) > 0) {
    if (message.message == WM_TIMER && message.hwnd == nullptr) {
      // the edges are there only while the left button is held, so they never take a click
      // shown while the button is held; hidden once it was up for a moment and no drag is on them,
      // so a brief misread of the button never pulls them from under a drag
      const bool held = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
      if (held) {
        g_lastHeld = GetTickCount();
      }
      if (held && !g_edgesShown) {
        placeEdges(true);
      } else if (!held && g_edgesShown && !g_dragInside && GetTickCount() - g_lastHeld > kHideAfter) {
        placeEdges(false);
      }
      continue;
    }
    TranslateMessage(&message);
    DispatchMessageW(&message);
  }

  for (auto window : g_edges) {
    RevokeDragDrop(window);
    DestroyWindow(window);
  }
  target->Release();
  OleUninitialize();
  return 0;
}

} // namespace

int wmain(int argc, wchar_t **argv)
{
  const std::wstring mode = argc > 1 ? argv[1] : L"";
  if (mode == L"files") {
    return printClipboardFiles();
  }
  if (mode == L"drag" && argc > 2) {
    return drag(argv[2]);
  }
  if (mode == L"edge") {
    return edge();
  }
  say("usage: deskflow-user-helper files | drag <list file> | edge");
  return 2;
}

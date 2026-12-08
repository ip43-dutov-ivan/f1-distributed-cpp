#include "Ui.h"

#include <commctrl.h>

#include <algorithm>
#include <format>

namespace {

constexpr int kInitialSize = 0;
constexpr int kMinSize = 0;
constexpr WPARAM kMaxTextLimit = 0;
constexpr WPARAM kNoUndo = FALSE;
constexpr WPARAM kRedrawOn = TRUE;
constexpr WPARAM kRedrawOff = FALSE;
constexpr WPARAM kTextStart = 0;
constexpr int kNullTerminator = 1;
constexpr int kStatePartPadding = 24;
constexpr int kMinStatePart = 120;
constexpr int kMinNoticePart = 100;
constexpr int kLastPartEdge = -1;
constexpr int kStatusPartCount = 2;
constexpr WPARAM kStatePart = 0;
constexpr WPARAM kNoticePart = 1;
constexpr int kClassNameChars = 16;
constexpr size_t kLogMaxChars = 1000000;
constexpr size_t kLogTrimChars = 100000;
constexpr wchar_t kLineFeed = L'\n';
constexpr const wchar_t* kLineBreak = L"\r\n";
constexpr const wchar_t* kEditClass = L"EDIT";
constexpr const wchar_t* kNoText = L"";
constexpr DWORD kStatusBarStyle = WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP;
constexpr DWORD kLogStyle = WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY;

struct FontHolder {
    HFONT font = nullptr;

    ~FontHolder() {
        if (font) DeleteObject(font);
    }
};

FontHolder g_uiFont;

HFONT UiFont() {
    if (!g_uiFont.font) {
        NONCLIENTMETRICSW metrics{};
        metrics.cbSize = sizeof(metrics);
        if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, metrics.cbSize, &metrics, kNoFlags)) {
            g_uiFont.font = CreateFontIndirectW(&metrics.lfMessageFont);
        }
    }
    return g_uiFont.font ? g_uiFont.font : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
}

void ApplyFont(HWND window) {
    SendMessageW(window, WM_SETFONT, reinterpret_cast<WPARAM>(UiFont()), static_cast<LPARAM>(kRedraw));
}

HMENU ControlId(CommandId id) {
    return reinterpret_cast<HMENU>(static_cast<INT_PTR>(id));
}

HWND CreateChild(DWORD exStyle, const wchar_t* className, const wchar_t* text, DWORD style, HWND parent,
    HINSTANCE instance, HMENU id) {
    return CreateWindowExW(exStyle, className, text, style, kInitialSize, kInitialSize, kInitialSize,
        kInitialSize, parent, id, instance, nullptr);
}

std::wstring ReadWindowText(HWND window) {
    int length = GetWindowTextLengthW(window);
    std::wstring text(length, L'\0');
    GetWindowTextW(window, text.data(), length + kNullTerminator);
    return text;
}

const wchar_t* Marker(LogKind kind) {
    switch (kind) {
    case LogKind::Sent: return L"→ ";
    case LogKind::Received: return L"← ";
    case LogKind::Error: return L"! ";
    case LogKind::Info: break;
    }
    return kNoText;
}

std::wstring Timestamp() {
    SYSTEMTIME now;
    GetLocalTime(&now);
    return std::format(L"[{:02}:{:02}:{:02}] ", now.wHour, now.wMinute, now.wSecond);
}

size_t NextLineStart(const std::wstring& text, size_t from) {
    size_t position = text.find(kLineFeed, from);
    return position == std::wstring::npos ? text.size() : position + 1;
}

bool IsScrolledToBottom(HWND edit) {
    SCROLLINFO info{};
    info.cbSize = sizeof(info);
    info.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    if (!GetScrollInfo(edit, SB_VERT, &info)) return true;
    return info.nPos + static_cast<int>(info.nPage) > info.nMax;
}

int MeasureText(HWND window, const std::wstring& text) {
    HDC dc = GetDC(window);
    if (!dc) return kMinSize;
    HGDIOBJ previous = SelectObject(dc, UiFont());
    SIZE size{};
    GetTextExtentPoint32W(dc, text.c_str(), static_cast<int>(text.size()), &size);
    SelectObject(dc, previous);
    ReleaseDC(window, dc);
    return size.cx;
}

}

HBRUSH PaintReadOnlyEdit(HDC dc, HWND control) {
    wchar_t className[kClassNameChars] = {};
    GetClassNameW(control, className, kClassNameChars);
    if (lstrcmpiW(className, kEditClass) != 0) return nullptr;
    if ((GetWindowLongPtrW(control, GWL_STYLE) & ES_READONLY) == 0) return nullptr;
    SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
    SetBkColor(dc, GetSysColor(COLOR_WINDOW));
    return GetSysColorBrush(COLOR_WINDOW);
}

bool LogView::Create(HWND parent, HINSTANCE instance) {
    edit_ = CreateChild(WS_EX_CLIENTEDGE, kEditClass, nullptr, kLogStyle, parent, instance, nullptr);
    if (!edit_) return false;
    SendMessageW(edit_, EM_LIMITTEXT, kMaxTextLimit, kUnusedLParam);
    ApplyFont(edit_);
    return true;
}

void LogView::Move(int x, int y, int width, int height) {
    MoveWindow(edit_, x, y, width, height, kRedraw);
}

size_t LogView::TrimOldest(size_t incoming) {
    size_t length = static_cast<size_t>(GetWindowTextLengthW(edit_));
    if (length + incoming <= kLogMaxChars) return 0;
    std::wstring text = ReadWindowText(edit_);
    size_t excess = length + incoming - kLogMaxChars + kLogTrimChars;
    size_t cut = excess >= text.size() ? text.size() : NextLineStart(text, excess);
    SendMessageW(edit_, EM_SETSEL, kTextStart, static_cast<LPARAM>(cut));
    SendMessageW(edit_, EM_REPLACESEL, kNoUndo, reinterpret_cast<LPARAM>(kNoText));
    return cut;
}

void LogView::Append(LogKind kind, const std::wstring& text) {
    std::wstring entry = Timestamp() + Marker(kind) + text + kLineBreak;
    SendMessageW(edit_, WM_SETREDRAW, kRedrawOff, kUnusedLParam);

    bool follow = IsScrolledToBottom(edit_);
    DWORD selectionStart = 0;
    DWORD selectionEnd = 0;
    SendMessageW(edit_, EM_GETSEL, reinterpret_cast<WPARAM>(&selectionStart), reinterpret_cast<LPARAM>(&selectionEnd));
    LRESULT firstLine = SendMessageW(edit_, EM_GETFIRSTVISIBLELINE, kUnusedWParam, kUnusedLParam);
    size_t firstChar = static_cast<size_t>(SendMessageW(edit_, EM_LINEINDEX, static_cast<WPARAM>(firstLine), kUnusedLParam));

    size_t removed = TrimOldest(entry.size());
    LRESULT length = GetWindowTextLengthW(edit_);
    SendMessageW(edit_, EM_SETSEL, static_cast<WPARAM>(length), static_cast<LPARAM>(length));
    SendMessageW(edit_, EM_REPLACESEL, kNoUndo, reinterpret_cast<LPARAM>(entry.c_str()));

    auto shifted = [removed](size_t position) { return position > removed ? position - removed : size_t{0}; };
    SendMessageW(edit_, EM_SETSEL, shifted(selectionStart), static_cast<LPARAM>(shifted(selectionEnd)));
    if (follow) {
        SendMessageW(edit_, WM_VSCROLL, SB_BOTTOM, kUnusedLParam);
    } else {
        LRESULT wanted = SendMessageW(edit_, EM_LINEFROMCHAR, shifted(firstChar), kUnusedLParam);
        LRESULT current = SendMessageW(edit_, EM_GETFIRSTVISIBLELINE, kUnusedWParam, kUnusedLParam);
        SendMessageW(edit_, EM_LINESCROLL, kUnusedWParam, wanted - current);
    }

    SendMessageW(edit_, WM_SETREDRAW, kRedrawOn, kUnusedLParam);
    InvalidateRect(edit_, nullptr, kRedraw);
}

bool StatusBar::Create(HWND parent, HINSTANCE instance, CommandId id) {
    bar_ = CreateChild(kNoExStyle, STATUSCLASSNAMEW, nullptr, kStatusBarStyle, parent, instance, ControlId(id));
    if (!bar_) return false;
    ApplyFont(bar_);
    Resize();
    return true;
}

void StatusBar::Resize() {
    SendMessageW(bar_, WM_SIZE, kUnusedWParam, kUnusedLParam);
    UpdateParts();
}

void StatusBar::UpdateParts() {
    RECT client{};
    GetClientRect(bar_, &client);
    int widest = client.right - kMinNoticePart;
    int stateEdge = std::max(kMinStatePart, std::min(stateWidth_ + kStatePartPadding, widest));
    int parts[kStatusPartCount] = {stateEdge, kLastPartEdge};
    SendMessageW(bar_, SB_SETPARTS, kStatusPartCount, reinterpret_cast<LPARAM>(parts));
}

int StatusBar::Height() const {
    RECT bounds{};
    GetWindowRect(bar_, &bounds);
    return bounds.bottom - bounds.top;
}

void StatusBar::SetState(const std::wstring& text) {
    stateWidth_ = MeasureText(bar_, text);
    UpdateParts();
    SendMessageW(bar_, SB_SETTEXTW, kStatePart, reinterpret_cast<LPARAM>(text.c_str()));
}

void StatusBar::SetNotice(const std::wstring& text) {
    SendMessageW(bar_, SB_SETTEXTW, kNoticePart, reinterpret_cast<LPARAM>(text.c_str()));
}

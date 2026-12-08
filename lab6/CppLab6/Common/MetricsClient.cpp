#include "MetricsClient.h"

#include "App.h"
#include "SharedChannel.h"
#include "Ui.h"
#include "Win32Error.h"

#include <algorithm>

namespace {

constexpr int kWindowWidth = 420;
constexpr int kWindowHeight = 320;
constexpr int kMinWindowWidth = 380;
constexpr int kMinWindowHeight = 300;

constexpr CommandId kCommandExit = 100;
constexpr CommandId kCommandSend = 102;
constexpr CommandId kControlStatusBar = 104;

constexpr MenuItem kFileItems[] = {{kCommandExit, L"Exit"}};
constexpr MenuItem kClientItems[] = {{kCommandSend, L"Send Metrics\tCtrl+Enter"}};
constexpr MenuPopup kMenus[] = {{L"File", kFileItems}, {L"Client", kClientItems}};

constexpr const wchar_t* kTextTargetPrefix = L"Проєкція: ";
constexpr const wchar_t* kTextHint = L"Client → Send Metrics, щоб надіслати дані";
constexpr const wchar_t* kTextSentOk = L"Записано у проєкцію";
constexpr const wchar_t* kTextNoServer = L"Проєкцію не знайдено: сервер не запущено";
constexpr const wchar_t* kTextQueueFull = L"Усі комірки зайняті: сервер ще не прочитав дані";

std::wstring DescribeSendError(DWORD code) {
    switch (code) {
    case ERROR_FILE_NOT_FOUND: return kTextNoServer;
    case ERROR_NOT_ENOUGH_QUOTA: return kTextQueueFull;
    }
    return DescribeWin32Error(code);
}

class MetricsClient : public AppWindow {
public:
    explicit MetricsClient(Collector collect) : collect_(collect) {}

    bool OnCreate(HWND window) override;
    void OnSize(int width, int height) override;
    void OnCommand(WPARAM wParam, LPARAM lParam) override;

private:
    void Send();

    Collector collect_;
    HWND window_ = nullptr;
    LogView log_;
    StatusBar status_;
};

bool MetricsClient::OnCreate(HWND window) {
    window_ = window;
    HINSTANCE instance = GetModuleHandleW(nullptr);
    if (!log_.Create(window, instance)) return false;
    if (!status_.Create(window, instance, kControlStatusBar)) return false;
    if (!InstallMenuBar(window, kMenus)) return false;
    status_.SetState(std::wstring(kTextTargetPrefix) + kMappingName);
    status_.SetNotice(kTextHint);
    return true;
}

void MetricsClient::OnSize(int width, int height) {
    status_.Resize();
    const int logWidth = std::max(width - 2 * kMargin, 0);
    const int logHeight = std::max(height - status_.Height() - 2 * kMargin, 0);
    log_.Move(kMargin, kMargin, logWidth, logHeight);
}

void MetricsClient::OnCommand(WPARAM wParam, LPARAM) {
    switch (LOWORD(wParam)) {
    case kCommandExit:
        DestroyWindow(window_);
        break;
    case kCommandSend:
        Send();
        break;
    }
}

void MetricsClient::Send() {
    const std::wstring metrics = collect_(window_);
    const DWORD error = SendToChannel(metrics);
    if (error != ERROR_SUCCESS) {
        const std::wstring description = DescribeSendError(error);
        log_.Append(LogKind::Error, description);
        status_.SetNotice(description);
        return;
    }
    log_.Append(LogKind::Sent, metrics);
    status_.SetNotice(kTextSentOk);
}

}

int RunMetricsClient(HINSTANCE instance, int showCommand, const ClientProfile& profile, Collector collect) {
    const RECT area = WorkArea();
    const int rightmost = std::max(static_cast<int>(area.left), static_cast<int>(area.right) - kWindowWidth);
    const int x = std::min(static_cast<int>(area.left) + profile.windowOffsetX, rightmost);
    const WindowSpec spec{profile.className, profile.title, x, area.top, kWindowWidth, kWindowHeight,
        kMinWindowWidth, kMinWindowHeight};
    const Shortcut shortcuts[] = {SendShortcut(kCommandSend)};
    MetricsClient app(collect);
    return RunApp(instance, showCommand, spec, app, shortcuts);
}

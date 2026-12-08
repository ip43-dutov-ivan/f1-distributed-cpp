#include "../Common/App.h"
#include "../Common/SharedChannel.h"
#include "../Common/Ui.h"
#include "../Common/Win32Error.h"

#include <algorithm>
#include <format>
#include <string>

namespace {

constexpr wchar_t kWindowClass[] = L"Lab6Server";
constexpr wchar_t kWindowTitle[] = L"Server";

constexpr wchar_t kCaptionMenuFile[] = L"File";
constexpr wchar_t kCaptionMenuMapping[] = L"FileMapping";
constexpr wchar_t kCaptionExit[] = L"Exit";
constexpr wchar_t kCaptionStart[] = L"Start";
constexpr wchar_t kCaptionRead[] = L"Read\tF5";
constexpr wchar_t kCaptionStop[] = L"Stop";
constexpr wchar_t kCaptionAutoRead[] = L"Auto Read";

constexpr wchar_t kTextStateAuto[] = L"Запущено · автоматичне читання · отримано: {}";
constexpr wchar_t kTextStateManual[] = L"Запущено · читання за командою · отримано: {}";
constexpr wchar_t kTextStateStopped[] = L"Зупинено · отримано: {}";
constexpr wchar_t kTextHintStopped[] = L"FileMapping → Start, щоб створити проєкцію";
constexpr wchar_t kTextHintAuto[] = L"Очікування змін у проєкції…";
constexpr wchar_t kTextHintManual[] = L"FileMapping → Read (F5), щоб прочитати дані";
constexpr wchar_t kTextStarted[] = L"Проєкцію створено: {}";
constexpr wchar_t kTextStopped[] = L"Проєкцію закрито";
constexpr wchar_t kTextNothingNew[] = L"Нових даних немає";
constexpr wchar_t kTextAlreadyRunning[] = L"Проєкція вже існує: запущено інший сервер";

constexpr CommandId kCommandExit = 101;
constexpr CommandId kCommandStart = 102;
constexpr CommandId kCommandRead = 103;
constexpr CommandId kCommandStop = 104;
constexpr CommandId kCommandAutoRead = 105;
constexpr CommandId kControlStatusBar = 106;

constexpr int kWindowWidth = 820;
constexpr int kWindowHeight = 420;
constexpr int kMinWindowWidth = 560;
constexpr int kMinWindowHeight = 300;
constexpr int kClientRowHeight = 320;
constexpr int kNoSize = 0;

constexpr MenuItem kFileItems[] = {{kCommandExit, kCaptionExit}};
constexpr MenuItem kMappingItems[] = {{kCommandStart, kCaptionStart}, {kCommandRead, kCaptionRead},
    {kCommandStop, kCaptionStop}, {kCommandAutoRead, kCaptionAutoRead}};
constexpr MenuPopup kMenus[] = {{kCaptionMenuFile, kFileItems}, {kCaptionMenuMapping, kMappingItems}};

class ServerApp : public AppWindow {
public:
    bool OnCreate(HWND window) override;
    void OnSize(int width, int height) override;
    void OnCommand(WPARAM wParam, LPARAM lParam) override;
    void OnChange() override;
    void OnDestroy() override;

private:
    void Start();
    void Stop();
    void ReadOnRequest();
    void ToggleAutoRead();
    void StartWatching();
    void Show(const ChannelServer::ReadResult& result);
    void ReportError(const std::wstring& text);
    void Refresh();

    HWND window_ = nullptr;
    LogView log_;
    StatusBar status_;
    ChannelServer channel_;
    size_t received_ = 0;
    bool autoRead_ = true;
    bool created_ = false;
};

bool ServerApp::OnCreate(HWND window) {
    window_ = window;
    HINSTANCE instance = GetModuleHandleW(nullptr);
    if (!log_.Create(window, instance)) return false;
    if (!status_.Create(window, instance, kControlStatusBar)) return false;
    if (!InstallMenuBar(window, kMenus)) return false;
    created_ = true;
    Refresh();
    return true;
}

void ServerApp::OnSize(int width, int height) {
    status_.Resize();
    const int logWidth = std::max(width - 2 * kMargin, kNoSize);
    const int logHeight = std::max(height - status_.Height() - 2 * kMargin, kNoSize);
    log_.Move(kMargin, kMargin, logWidth, logHeight);
}

void ServerApp::OnCommand(WPARAM wParam, LPARAM) {
    switch (LOWORD(wParam)) {
    case kCommandExit:
        DestroyWindow(window_);
        break;
    case kCommandStart:
        Start();
        break;
    case kCommandRead:
        ReadOnRequest();
        break;
    case kCommandStop:
        Stop();
        break;
    case kCommandAutoRead:
        ToggleAutoRead();
        break;
    }
}

void ServerApp::OnChange() {
    if (autoRead_ && channel_.IsOpen()) Show(channel_.Read());
}

void ServerApp::OnDestroy() {
    channel_.Shutdown();
}

void ServerApp::Start() {
    if (channel_.IsOpen()) return;
    const DWORD error = channel_.Create();
    if (error != ERROR_SUCCESS) {
        ReportError(error == ERROR_ALREADY_EXISTS ? kTextAlreadyRunning : DescribeWin32Error(error));
        return;
    }
    log_.Append(LogKind::Info, std::format(kTextStarted, kMappingName));
    if (autoRead_) StartWatching();
    Refresh();
}

void ServerApp::Stop() {
    if (!channel_.IsOpen()) return;
    Show(channel_.Shutdown());
    log_.Append(LogKind::Info, kTextStopped);
    Refresh();
}

void ServerApp::ReadOnRequest() {
    if (!channel_.IsOpen()) return;
    const ChannelServer::ReadResult result = channel_.Read();
    if (result.messages.empty() && result.error == ERROR_SUCCESS) log_.Append(LogKind::Info, kTextNothingNew);
    Show(result);
}

void ServerApp::ToggleAutoRead() {
    autoRead_ = !autoRead_;
    if (channel_.IsOpen()) {
        if (autoRead_) {
            StartWatching();
            Show(channel_.Read());
        } else {
            channel_.Unwatch();
        }
    }
    Refresh();
}

void ServerApp::StartWatching() {
    const DWORD error = channel_.Watch(window_, kChangeMessage);
    if (error == ERROR_SUCCESS) return;
    autoRead_ = false;
    ReportError(DescribeWin32Error(error));
}

void ServerApp::Show(const ChannelServer::ReadResult& result) {
    for (const std::wstring& message : result.messages) {
        ++received_;
        log_.Append(LogKind::Received, message);
    }
    if (result.error != ERROR_SUCCESS) ReportError(DescribeWin32Error(result.error));
    else if (!result.messages.empty()) Refresh();
}

void ServerApp::ReportError(const std::wstring& text) {
    log_.Append(LogKind::Error, text);
    status_.SetNotice(text);
}

void ServerApp::Refresh() {
    if (!created_) return;
    const bool open = channel_.IsOpen();
    SetCommandEnabled(window_, kCommandStart, !open);
    SetCommandEnabled(window_, kCommandRead, open);
    SetCommandEnabled(window_, kCommandStop, open);
    CheckMenuItem(GetMenu(window_), kCommandAutoRead, MF_BYCOMMAND | (autoRead_ ? MF_CHECKED : MF_UNCHECKED));
    const wchar_t* state = !open ? kTextStateStopped : autoRead_ ? kTextStateAuto : kTextStateManual;
    status_.SetState(std::vformat(state, std::make_wformat_args(received_)));
    status_.SetNotice(!open ? kTextHintStopped : autoRead_ ? kTextHintAuto : kTextHintManual);
}

}

int APIENTRY wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int showCommand) {
    const RECT area = WorkArea();
    const int lowest = std::max(static_cast<int>(area.top), static_cast<int>(area.bottom) - kWindowHeight);
    const int y = std::min(static_cast<int>(area.top) + kClientRowHeight, lowest);
    const WindowSpec spec{kWindowClass, kWindowTitle, area.left, y, kWindowWidth, kWindowHeight,
        kMinWindowWidth, kMinWindowHeight};
    const Shortcut shortcuts[] = {{VK_F5, FVIRTKEY, kCommandRead}};
    ServerApp app;
    return RunApp(instance, showCommand, spec, app, shortcuts);
}

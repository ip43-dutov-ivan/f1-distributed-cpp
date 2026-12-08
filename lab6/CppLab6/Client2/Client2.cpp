#include "../Common/MetricsClient.h"

#include <format>

namespace {

constexpr const wchar_t* kWindowClass = L"Lab6Client2";
constexpr const wchar_t* kWindowTitle = L"Client 2";
constexpr int kWindowOffsetX = 420;

class ScreenContext {
public:
    explicit ScreenContext(HWND window) : window_(window), dc_(GetDC(window)) {}
    ~ScreenContext() {
        if (dc_) ReleaseDC(window_, dc_);
    }
    ScreenContext(const ScreenContext&) = delete;
    ScreenContext& operator=(const ScreenContext&) = delete;

    int Caps(int index) const {
        return dc_ ? GetDeviceCaps(dc_, index) : 0;
    }

private:
    HWND window_;
    HDC dc_;
};

std::wstring CollectMetrics(HWND window) {
    ScreenContext screen(window);
    return std::format(
        L"Клієнт 2 | висота рядка стану (SM_CYEDGE): {} px | "
        L"ширина панелі повідомлень (SM_CXEDGE): {} px | "
        L"DPI по горизонталі (LOGPIXELSX): {}",
        GetSystemMetrics(SM_CYEDGE), GetSystemMetrics(SM_CXEDGE), screen.Caps(LOGPIXELSX));
}

}

int APIENTRY wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int showCommand) {
    return RunMetricsClient(instance, showCommand, {kWindowClass, kWindowTitle, kWindowOffsetX}, CollectMetrics);
}

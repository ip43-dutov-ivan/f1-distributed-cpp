#include "../Common/MetricsClient.h"

#include <winioctl.h>

#include <format>
#include <string>

namespace {

constexpr const wchar_t* kWindowClass = L"Lab6Client1";
constexpr const wchar_t* kWindowTitle = L"Client 1";
constexpr int kWindowOffsetX = 0;
constexpr unsigned long long kBytesPerMiB = 1024 * 1024;
constexpr int kDriveLetters = 26;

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

bool IsOnUsbBus(wchar_t letter) {
    const std::wstring path = std::format(L"\\\\.\\{}:", letter);
    HANDLE volume = CreateFileW(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0,
        nullptr);
    if (volume == INVALID_HANDLE_VALUE) return false;
    STORAGE_PROPERTY_QUERY query{StorageDeviceProperty, PropertyStandardQuery, {}};
    STORAGE_DEVICE_DESCRIPTOR device{};
    DWORD returned = 0;
    BOOL ok = DeviceIoControl(volume, IOCTL_STORAGE_QUERY_PROPERTY, &query, sizeof(query), &device,
        sizeof(device), &returned, nullptr);
    CloseHandle(volume);
    return ok && device.BusType == BusTypeUsb;
}

// A drive counts as external if it is removable, or fixed but on the USB bus:
// USB hard disks report DRIVE_FIXED, so the drive type alone would miss them.
// An empty card reader slot may still count, and Thunderbolt or eSATA disks do not.
std::wstring ExternalDrives() {
    std::wstring found;
    const DWORD mask = GetLogicalDrives();  // bit 0 is A:, bit 1 is B:, and so on
    for (int i = 0; i < kDriveLetters; ++i) {
        if ((mask & (1u << i)) == 0) continue;
        const wchar_t letter = static_cast<wchar_t>(L'A' + i);
        const std::wstring root = std::format(L"{}:\\", letter);
        const UINT type = GetDriveTypeW(root.c_str());
        const bool external = type == DRIVE_REMOVABLE || (type == DRIVE_FIXED && IsOnUsbBus(letter));
        if (external) found += std::format(L" {}:", letter);
    }
    return found.empty() ? L"немає" : L"є," + found;
}

std::wstring RamSize() {
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    if (!GlobalMemoryStatusEx(&memory)) return L"невідомо";
    return std::format(L"{} МіБ", memory.ullTotalPhys / kBytesPerMiB);
}

std::wstring CollectMetrics(HWND window) {
    ScreenContext screen(window);
    return std::format(
        L"Клієнт 1 | обсяг оперативної пам'яті (GlobalMemoryStatusEx): {} | "
        L"зовнішній диск (GetDriveType): {} | "
        L"ширина екрана (HORZRES): {} px",
        RamSize(), ExternalDrives(), screen.Caps(HORZRES));
}

}

int APIENTRY wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int showCommand) {
    return RunMetricsClient(instance, showCommand, {kWindowClass, kWindowTitle, kWindowOffsetX}, CollectMetrics);
}

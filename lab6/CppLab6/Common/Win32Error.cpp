#include "Win32Error.h"

#include <cwctype>
#include <format>

namespace {

constexpr DWORD kMessageBufferSize = 512;

std::wstring SystemMessage(DWORD code) {
    wchar_t buffer[kMessageBufferSize];
    DWORD length = FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code,
        MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), buffer, kMessageBufferSize, nullptr);
    std::wstring message(buffer, length);
    while (!message.empty() && std::iswspace(message.back())) message.pop_back();
    return message;
}

}

std::wstring DescribeWin32Error(DWORD code) {
    std::wstring message = SystemMessage(code);
    if (message.empty()) return std::format(L"Код помилки {}", code);
    return std::format(L"{} (код {})", message, code);
}

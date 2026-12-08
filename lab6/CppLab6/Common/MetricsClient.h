#pragma once

#include "Win.h"

#include <string>

struct ClientProfile {
    const wchar_t* className;
    const wchar_t* title;
    int windowOffsetX;
};

using Collector = std::wstring (*)(HWND);

int RunMetricsClient(HINSTANCE instance, int showCommand, const ClientProfile& profile, Collector collect);

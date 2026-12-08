#pragma once

#include "Win.h"

#include <string>

using CommandId = int;

inline constexpr int kMargin = 8;

enum class LogKind { Info, Sent, Received, Error };

HBRUSH PaintReadOnlyEdit(HDC dc, HWND control);

class LogView {
public:
    bool Create(HWND parent, HINSTANCE instance);
    void Move(int x, int y, int width, int height);
    void Append(LogKind kind, const std::wstring& text);

private:
    size_t TrimOldest(size_t incoming);

    HWND edit_ = nullptr;
};

class StatusBar {
public:
    bool Create(HWND parent, HINSTANCE instance, CommandId id);
    void Resize();
    int Height() const;
    void SetState(const std::wstring& text);
    void SetNotice(const std::wstring& text);

private:
    void UpdateParts();

    HWND bar_ = nullptr;
    int stateWidth_ = 0;
};

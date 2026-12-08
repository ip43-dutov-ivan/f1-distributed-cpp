#pragma once

#include "Win.h"

#include <cstddef>
#include <string>
#include <vector>

inline constexpr wchar_t kMappingName[] = L"Local\\Lab6Mapping";
inline constexpr std::size_t kSlotCount = 4;
inline constexpr std::size_t kSlotCapacity = 1024;

struct SharedBlock;

// The kernel objects and the view that both sides of the channel hold.
class SharedChannel {
public:
    SharedChannel() = default;
    ~SharedChannel();
    SharedChannel(const SharedChannel&) = delete;
    SharedChannel& operator=(const SharedChannel&) = delete;

    DWORD Create();
    DWORD Open();
    void Close();
    bool IsOpen() const;

protected:
    DWORD MapView();

    HANDLE mapping_ = nullptr;
    HANDLE mutex_ = nullptr;
    HANDLE changed_ = nullptr;
    SharedBlock* block_ = nullptr;
};

class ChannelServer : public SharedChannel {
public:
    struct ReadResult {
        std::vector<std::wstring> messages;
        DWORD error = ERROR_SUCCESS;
    };

    ~ChannelServer();

    ReadResult Read();
    // Returns what was still unread and makes later sends fail.
    ReadResult Shutdown();
    // Posts message to window after every client write until Unwatch().
    DWORD Watch(HWND window, UINT message);
    void Unwatch();

private:
    static void CALLBACK OnChanged(void* context, BOOLEAN timedOut);
    ReadResult Drain(bool closing);

    HANDLE wait_ = nullptr;
    HWND window_ = nullptr;
    UINT message_ = 0;
};

// ERROR_FILE_NOT_FOUND: no server. ERROR_NOT_ENOUGH_QUOTA: all slots are unread.
DWORD SendToChannel(const std::wstring& text);

#include "SharedChannel.h"

#include <algorithm>
#include <cstdint>

namespace {

constexpr wchar_t kMutexName[] = L"Local\\Lab6Mutex";
constexpr wchar_t kEventName[] = L"Local\\Lab6Changed";
constexpr DWORD kLockTimeoutMs = 2000;

class MutexLock {
public:
    explicit MutexLock(HANDLE mutex) : mutex_(mutex) {
        DWORD result = WaitForSingleObject(mutex_, kLockTimeoutMs);
        // An abandoned mutex is still acquired, and the counters only advance after a slot is complete.
        if (result == WAIT_OBJECT_0 || result == WAIT_ABANDONED) return;
        error_ = result == WAIT_TIMEOUT ? ERROR_TIMEOUT : GetLastError();
    }
    ~MutexLock() {
        if (error_ == ERROR_SUCCESS) ReleaseMutex(mutex_);
    }
    MutexLock(const MutexLock&) = delete;
    MutexLock& operator=(const MutexLock&) = delete;

    DWORD Error() const {
        return error_;
    }

private:
    HANDLE mutex_;
    DWORD error_ = ERROR_SUCCESS;
};

}

struct SharedSlot {
    std::uint32_t length;
    wchar_t text[kSlotCapacity];
};

// A new mapping is zero-filled, which is the empty queue.
struct SharedBlock {
    std::uint32_t closed;
    std::uint32_t written;
    std::uint32_t read;
    SharedSlot slots[kSlotCount];
};

SharedChannel::~SharedChannel() {
    Close();
}

DWORD SharedChannel::Create() {
    Close();
    mutex_ = CreateMutexW(nullptr, FALSE, kMutexName);
    if (!mutex_) return GetLastError();
    changed_ = CreateEventW(nullptr, FALSE, FALSE, kEventName);
    if (!changed_) return GetLastError();
    // Created last, so a client that finds the mapping also finds the mutex and the event.
    mapping_ = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(SharedBlock),
        kMappingName);
    DWORD error = GetLastError();
    if (!mapping_ || error == ERROR_ALREADY_EXISTS) {
        Close();
        return error;
    }
    return MapView();
}

DWORD SharedChannel::Open() {
    Close();
    mapping_ = OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, kMappingName);
    if (!mapping_) return GetLastError();
    mutex_ = OpenMutexW(SYNCHRONIZE | MUTEX_MODIFY_STATE, FALSE, kMutexName);
    if (!mutex_) return GetLastError();
    changed_ = OpenEventW(EVENT_MODIFY_STATE, FALSE, kEventName);
    if (!changed_) return GetLastError();
    return MapView();
}

DWORD SharedChannel::MapView() {
    block_ = static_cast<SharedBlock*>(MapViewOfFile(mapping_, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedBlock)));
    if (block_) return ERROR_SUCCESS;
    DWORD error = GetLastError();
    Close();
    return error;
}

void SharedChannel::Close() {
    if (block_) UnmapViewOfFile(block_);
    if (mapping_) CloseHandle(mapping_);
    if (changed_) CloseHandle(changed_);
    if (mutex_) CloseHandle(mutex_);
    block_ = nullptr;
    mapping_ = nullptr;
    changed_ = nullptr;
    mutex_ = nullptr;
}

bool SharedChannel::IsOpen() const {
    return block_ != nullptr;
}

ChannelServer::~ChannelServer() {
    Unwatch();
}

ChannelServer::ReadResult ChannelServer::Read() {
    return Drain(false);
}

ChannelServer::ReadResult ChannelServer::Shutdown() {
    Unwatch();
    ReadResult result = Drain(true);
    Close();
    return result;
}

ChannelServer::ReadResult ChannelServer::Drain(bool closing) {
    ReadResult result;
    if (!IsOpen()) return result;
    MutexLock lock(mutex_);
    result.error = lock.Error();
    if (result.error != ERROR_SUCCESS) return result;

    std::uint32_t pending = std::min<std::uint32_t>(block_->written - block_->read, kSlotCount);
    for (std::uint32_t i = 0; i < pending; ++i) {
        const SharedSlot& slot = block_->slots[(block_->written - pending + i) % kSlotCount];
        result.messages.emplace_back(slot.text, std::min<std::size_t>(slot.length, kSlotCapacity));
    }
    block_->read = block_->written;
    if (closing) block_->closed = 1;
    return result;
}

DWORD ChannelServer::Watch(HWND window, UINT message) {
    if (wait_) return ERROR_SUCCESS;
    window_ = window;
    message_ = message;
    if (RegisterWaitForSingleObject(&wait_, changed_, OnChanged, this, INFINITE, WT_EXECUTEDEFAULT)) {
        return ERROR_SUCCESS;
    }
    wait_ = nullptr;
    return GetLastError();
}

void ChannelServer::Unwatch() {
    if (!wait_) return;
    // INVALID_HANDLE_VALUE blocks until a running callback returns.
    UnregisterWaitEx(wait_, INVALID_HANDLE_VALUE);
    wait_ = nullptr;
}

void CALLBACK ChannelServer::OnChanged(void* context, BOOLEAN) {
    const auto* server = static_cast<const ChannelServer*>(context);
    PostMessageW(server->window_, server->message_, 0, 0);
}

DWORD SendToChannel(const std::wstring& text) {
    if (text.size() > kSlotCapacity) return ERROR_MESSAGE_EXCEEDS_MAX_SIZE;

    class Client : public SharedChannel {
    public:
        DWORD Write(const std::wstring& message) {
            {
                MutexLock lock(mutex_);
                if (lock.Error() != ERROR_SUCCESS) return lock.Error();
                if (block_->closed) return ERROR_FILE_NOT_FOUND;
                if (block_->written - block_->read >= kSlotCount) return ERROR_NOT_ENOUGH_QUOTA;
                SharedSlot& slot = block_->slots[block_->written % kSlotCount];
                slot.length = static_cast<std::uint32_t>(message.size());
                std::copy(message.begin(), message.end(), slot.text);
                ++block_->written;
            }
            return SetEvent(changed_) ? ERROR_SUCCESS : GetLastError();
        }
    };

    Client client;
    DWORD error = client.Open();
    return error == ERROR_SUCCESS ? client.Write(text) : error;
}

#pragma once
#include "switch08_wire_v006.h"
#include "../SWITCH06/switch06_win32_v001.h"
#include <string>
namespace switch08::native {
using switch06::win::Handle;
using switch06::win::require;
inline std::wstring endpoint(Identity id) {
    wchar_t name[160];
    swprintf_s(name, L"\\\\.\\pipe\\KJA_SWITCH08_%lu_%llu", id.pid, static_cast<unsigned long long>(id.birth));
    return name;
}
inline bool hex_digest(const wchar_t* text, switch06::Digest& out) {
    if (!text || wcslen(text) != 64) return false;
    for (unsigned i = 0; i < 32; ++i) {
        unsigned x = 0;
        for (unsigned n = 0; n < 2; ++n) {
            auto c = text[i * 2 + n];
            unsigned d = c >= L'0' && c <= L'9'   ? unsigned(c - L'0')
                         : c >= L'a' && c <= L'f' ? unsigned(c - L'a' + 10)
                                                  : 16;
            if (d > 15) return false;
            x = (x << 4) | d;
        }
        out[i] = static_cast<unsigned char>(x);
    }
    return switch06::nonzero(out);
}
// A persistent OVERLAPPED and buffer own every outstanding IO. No blocking desktop input, socket, DLL load, remote
// native call, process-name adoption or launch exists.
class Server {
    Handle pipe_, event_;
    OVERLAPPED ov_{};
    Frame buffer_{};
    enum class State { empty, connecting, reading, writing, ready, fault };
    State state_ = State::empty;
    DWORD transferred_ = 0;
    bool pending_ = false;
    bool begin(bool write) {
        ResetEvent(event_.h);
        ov_ = {};
        ov_.hEvent = event_.h;
        transferred_ = 0;
        const BOOL ok = write ? WriteFile(pipe_.h, &buffer_, sizeof(buffer_), &transferred_, &ov_)
                              : ReadFile(pipe_.h, &buffer_, sizeof(buffer_), &transferred_, &ov_);
        pending_ = !ok && GetLastError() == ERROR_IO_PENDING;
        if (!ok && !pending_) {
            state_ = State::fault;
            return false;
        }
        state_ = write ? State::writing : State::reading;
        return true;
    }
    bool complete() {
        if (pending_) {
            if (!GetOverlappedResult(pipe_.h, &ov_, &transferred_, FALSE)) {
                if (GetLastError() == ERROR_IO_INCOMPLETE) return false;
                state_ = State::fault;
                return false;
            }
            pending_ = false;
        }
        if (transferred_ != sizeof(Frame)) {
            state_ = State::fault;
            return false;
        }
        return true;
    }

public:
    Server() = default;
    Server(const Server&) = delete;
    ~Server() {
        if (pipe_ && pending_) {
            CancelIoEx(pipe_.h, &ov_);
            DWORD n = 0;
            GetOverlappedResult(pipe_.h, &ov_, &n, TRUE);
        }
    }
    bool start(Identity self) {
        if (state_ != State::empty) return state_ != State::fault;
        try {
            pipe_ = switch06::win::pipe_server(endpoint(self));
            event_ = Handle(CreateEventW(nullptr, TRUE, FALSE, nullptr));
            require(bool(event_), "SW08 endpoint event");
            ov_.hEvent = event_.h;
            const BOOL ok = ConnectNamedPipe(pipe_.h, &ov_);
            const auto error = ok ? ERROR_SUCCESS : GetLastError();
            pending_ = !ok && error == ERROR_IO_PENDING;
            if (!ok && error != ERROR_PIPE_CONNECTED && !pending_) {
                state_ = State::fault;
                return false;
            }
            state_ = State::connecting;
            return true;
        } catch (...) {
            state_ = State::fault;
            return false;
        }
    }
    bool read(Frame& frame) {
        if (state_ == State::connecting) {
            if (pending_) {
                DWORD n = 0;
                if (!GetOverlappedResult(pipe_.h, &ov_, &n, FALSE)) {
                    if (GetLastError() == ERROR_IO_INCOMPLETE) return false;
                    state_ = State::fault;
                    return false;
                }
                pending_ = false;
            }
            if (!begin(false)) return false;
        }
        if (state_ == State::writing) {
            if (!complete()) return false;
            if (!begin(false)) return false;
        }
        if (state_ != State::reading || !complete()) return false;
        frame = buffer_;
        state_ = State::ready;
        return true;
    }
    bool reply(const Frame& frame) {
        if (state_ != State::ready) return false;
        buffer_ = frame;
        return begin(true);
    }
    DWORD client_pid() {
        ULONG pid = 0;
        return GetNamedPipeClientProcessId(pipe_.h, &pid) ? DWORD(pid) : 0;
    }
    bool fault() const { return state_ == State::fault; }
};
inline Handle connect(Identity target) {
    auto p = CreateFileW(endpoint(target).c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                         FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
    Handle handle(p);
    require(bool(handle), "SW08 exact endpoint unavailable");
    ULONG pid = 0;
    require(GetNamedPipeServerProcessId(handle.h, &pid) && pid == target.pid, "SW08 kernel server identity");
    DWORD mode = PIPE_READMODE_MESSAGE;
    require(SetNamedPipeHandleState(handle.h, &mode, nullptr, nullptr) != 0, "SW08 message mode");
    return handle;
}
inline bool exchange(HANDLE pipe, Frame& f, std::uint64_t end) {
    const auto now = GetTickCount64();
    if (now >= end) return false;
    auto remaining = DWORD(end - now);
    if (!switch06::win::io(pipe, true, &f, sizeof(f), remaining)) return false;
    const auto next = GetTickCount64();
    return next < end && switch06::win::io(pipe, false, &f, sizeof(f), DWORD(end - next));
}
}

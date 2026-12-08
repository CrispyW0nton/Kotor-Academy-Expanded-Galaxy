// Included after INPUT02 bridge globals; game thread only. Raw press precedes the context latch.
#include "jump13r_core_v004.h"
namespace jump13r_bridge {
using namespace kja_jump13r;
bool enabled = true, down = false;
uint32_t serial = 0;
HANDLE handle = nullptr;
Shared* shared = nullptr;
Request request{};
Status observed[Count]{};
uint64_t retry = 0;
bool open() {
    if (shared) return true;
    if (GetTickCount64() < retry) return false;
    retry = GetTickCount64() + 1000;
    char name[128]{};
    strcpy_s(name, MappingName);
    char suffix[48]{};
    DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
    if (n >= sizeof(suffix)) return false;
    for (DWORD i = 0; i < n; ++i)
        if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
              (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_'))
            return false;
    if (n) {
        strcat_s(name, ".");
        strcat_s(name, suffix);
    }
    handle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name);
    if (!handle) return false;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(handle);
        handle = nullptr;
        return false;
    }
    shared = (Shared*)switch08::ipc::map_slot(handle, shared, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared),
                                              "jump13r_bridge_v004.inl:18", [] {
                                                  retry = 0;
                                                  return open();
                                              });
    if (!shared) {
        CloseHandle(handle);
        handle = nullptr;
        return false;
    }
    memset(shared, 0, sizeof(*shared));
    shared->version = Version;
    shared->size = sizeof(*shared);
    MemoryBarrier();
    shared->magic = Magic;
    return true;
}
void feedback(uint32_t reason) {
    static uint64_t next = 0;
    const uint64_t now = GetTickCount64();
    if (!enabled || now < next || !host.foreground || host.gui || host.paused || k2_scripted_scene ||
        !host.player_valid)
        return;
    if (reason != NoJumpZone && reason != AscentBlocked && reason != NoLanding && reason != Helpless && reason != Droid)
        return;
    next = now + 250;
    const bool ok = kja_vfx_native::sound_gain("kfp1_tick", host.feet, 15, .12f);
    log("JUMP13R feedback reason=%s cue=kfp1_tick gain=0.12 played=%d", reason_name(reason), int(ok));
}
void configure(const wchar_t* ini) {
    enabled = GetPrivateProfileIntW(L"kja", L"jump13r", 1, ini) != 0;
    log("JUMP13R config enabled=%d window_ms=150 ring=8 rollback=jump13r_0_on_both_sides", int(enabled));
}
void tick(bool physical, Reason gate, uint32_t actor, uint32_t epoch) {
    const uint64_t now = kja::now(), freq = kja::frequency();
    const bool edge = physical && !down;
    down = physical;
    const bool channel = open();
    if (enabled && edge) {
        if (++serial == 0) ++serial;
        const unsigned slot = serial % Count;
        const Press old = request.presses[slot];
        if (old.id && observed[slot].result == Buffered)
            log("JUMP13R press id=%u result=refused reason=superseded side=bridge", old.id);
        request.presses[slot] = {serial, actor, epoch, uint32_t(channel ? gate : ChannelFault), now};
        observed[slot] = {serial, hard(Reason(request.presses[slot].gate)) ? Refused : Buffered,
                          request.presses[slot].gate, 0, now};
        log("JUMP13R press id=%u result=%s reason=%s side=bridge actor=%08x epoch=%u raw_qpc=%llu", serial,
            result_name(observed[slot].result), reason_name(observed[slot].reason), actor, epoch, now);
        if (observed[slot].result == Refused) feedback(observed[slot].reason);
    }
    if (!channel) return;
    Response response{};
    bool coherent = false;
    for (int n = 0; n < 8; ++n) {
        const auto seq = shared->ja.seq;
        if (seq & 1) continue;
        MemoryBarrier();
        memcpy(&response, &shared->ja, sizeof(response));
        MemoryBarrier();
        if (seq == shared->ja.seq) {
            coherent = true;
            break;
        }
    }
    for (unsigned i = 0; i < Count; ++i) {
        auto& o = observed[i];
        const auto& p = request.presses[i];
        const auto& s = response.states[i];
        if (!p.id) continue;
        if (coherent && s.id == p.id && s.result >= Buffered && s.result <= Refused && s.reason <= ChannelFault &&
            s.qpc >= p.qpc && s.qpc <= now && (s.result != o.result || s.reason != o.reason) && o.result == Buffered) {
            o = s;
            log("JUMP13R press id=%u result=%s reason=%s side=bridge_ack", s.id, result_name(s.result),
                reason_name(s.reason));
            if (s.result == Refused) feedback(s.reason);
        }
        if (o.result == Buffered && now >= p.qpc && now - p.qpc > freq * (WindowMs + 250) / 1000) {
            o = {p.id, Refused, NoAck, 0, now};
            log("JUMP13R press id=%u result=refused reason=peer_no_ack side=bridge", p.id);
        }
    }
    request.frame = frame;
    request.qpc = now;
    request.enabled = enabled ? 1 : 0;
    request.physical_down = physical ? 1 : 0;
    request.actor = actor;
    request.epoch = epoch;
    request.gate = uint32_t(gate);
    request.head = serial;
    auto* seq = (volatile LONG*)&shared->k2.seq;
    InterlockedIncrement(seq);
    MemoryBarrier();
    memcpy((char*)&shared->k2 + 4, (char*)&request + 4, sizeof(request) - 4);
    MemoryBarrier();
    InterlockedIncrement(seq);
}
}

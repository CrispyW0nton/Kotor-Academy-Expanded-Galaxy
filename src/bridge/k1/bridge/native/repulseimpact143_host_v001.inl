// Included by forcevisible139_host after live. Only the native client area owns the burst.
#include "repulseimpact143_policy_v001.h"

namespace forcevisible139_host {
inline repulseimpact143::Gate impact_gate;
inline uint32_t impact_row = 0;
inline bool impact_fault = false;

inline void configure_impact(const wchar_t* ini) {
    impact_row = 0;
    const auto row = GetPrivateProfileIntW(L"kja", L"repulse_impact143_row", 0, ini);
    if (!row) {
        log("REPULSEIMPACT143 config enabled=0 reason=unpinned_provider");
        return;
    }

    wchar_t table_hash[66]{};
    const auto length = GetPrivateProfileStringW(L"kja", L"repulse_impact143_table_sha256", L"", table_hash,
                                                 static_cast<DWORD>(std::size(table_hash)), ini);
    std::wstring directory(ini);
    const auto slash = directory.find_last_of(L"\\/");
    if (slash == std::wstring::npos || row > 65535 || length != 64) {
        log("REPULSEIMPACT143 config enabled=0 reason=invalid_provider_pin");
        return;
    }
    directory.resize(slash);
    directory += L"\\..\\Override\\";
    std::string expected_table(table_hash, table_hash + length);
    std::string actual;
    uint64_t bytes = 0;
    const auto matches_file = [&](const wchar_t* name, const std::string& expected, uint64_t size) {
        return kja_modrt::sha256_file((directory + name).c_str(), actual, bytes) && actual == expected &&
               (size == UINT64_MAX || bytes == size);
    };
    constexpr auto mdl_sha = "f8c6398917a1d76d074bb85997a30d526f614afe0fc7d4715ea01e04cb431975";
    constexpr auto mdx_sha = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";
    if (!matches_file(L"visualeffects.2da", expected_table, UINT64_MAX) ||
        !matches_file(L"bo_footdust.mdl", mdl_sha, 5660) || !matches_file(L"bo_footdust.mdx", mdx_sha, 0)) {
        log("REPULSEIMPACT143 config enabled=0 row=%u reason=provider_hash_mismatch", row);
        return;
    }
    impact_row = row;
    log("REPULSEIMPACT143 config enabled=1 row=%u model=bo_footdust table_sha256=%s", row, expected_table.c_str());
}

inline int play_impact(const Slot& slot, float floor_z) {
    __try {
        const auto& p = slot.permit;
        const auto client_actor = kja_fb::ccreature(p.actor);
        if (!client_actor || client_actor != kja_vfx_native::creature(kja_vfx_native::client()) ||
            kja_vfx_native::areaId(p.actor) != p.area)
            return 0;
        const auto& a = slot.sample.a;
        return kja_mobfx::area_vfx_raw(impact_row, a.x, a.y, floor_z);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

inline void frame_impact(bool interrupted) {
    if (!impact_row || impact_fault || GetCurrentThreadId() != game_thread) return;
    const auto now = GetTickCount();
    const auto& cb = combat_stream.state;
    if (!impact_gate.observe(!interrupted && enabled && live(), cb.player_id, cb.area_id, cb.host_epoch, now)) return;

    // FORCEPLAY67 publishes the ring one JA unit above its solid-floor trace. The native Basilisk emitter uses the
    // floor itself. Keep the ring lift and remove it only from the emitter socket in the current module scale.
    const float units = shared ? shared->units_per_metre : 0.f;
    if (!std::isfinite(units) || units < 10.f || units > 1000.f) return;
    Slot chosen{};
    auto& channel = kjfp::channel();
    if (!channel.lock()) return;
    const auto& state = *channel.p;
    if (state.pid == GetCurrentProcessId() && kjfp::fresh(state) && state.castrow == repulseimpact143::spell &&
        state.area == cb.area_id && state.player == cb.player_id) {
        if (const auto* visual = view(false)) {
            for (const auto& slot : visual->slots) {
                const auto& p = slot.permit;
                if (!p.serial || p.kind != kjfp::repulse || p.target != state.player || p.epoch != cb.host_epoch ||
                    p.generation != cb.host_epoch || ff01::value(p.payload) != 18 || !sample_ok(slot, now))
                    continue;
                const auto& event = state.events[(p.serial - 1u) % 64u];
                if (event.phase != ff01::Request || !matches(p, state, event)) continue;
                const auto& n = slot.sample.b;
                if (!impact_gate.take(p.cast, p.born, slot.sample.stamp, now, n.x, n.y, n.z)) continue;
                chosen = slot;
                break;
            }
        }
    }
    channel.unlock();
    if (!chosen.permit.serial) return;

    const float floor_z = chosen.sample.a.z - 1.f / units;
    const auto result = play_impact(chosen, floor_z);
    if (result < 0) impact_fault = true;
    const auto& p = chosen.permit;
    const auto& s = chosen.sample;
    log("REPULSEIMPACT143 submit spell=305 cast=%u serial=%u actor=%08x area=%08x epoch=%u row=%u "
        "native=%d damage=0 pos=(%.3f,%.3f,%.3f) ring_z=%.3f units=%.3f normal=(%.3f,%.3f,%.3f) age_ms=%u",
        p.cast, p.serial, p.actor, p.area, p.epoch, impact_row, result, double(s.a.x), double(s.a.y), double(floor_z),
        double(s.a.z), double(units), double(s.b.x), double(s.b.y), double(s.b.z), unsigned(now - s.stamp));
}
}

// Included after the bridge camera and fitted pack owners. Runs on the game thread.
#include "jetgren236_policy.h"
#include "jettravel243_nozzle_v001.h"

namespace blaster13n {
void hunter_jet_pulse(const hunterav162::Position (&)[2], const hunterav162::Position (&)[2], uint32_t, float,
                      uint32_t);
void hunter_jet_track50(uint32_t, const hunterav162::Position (&)[2], const hunterav162::Position (&)[2]);
void jet_landing361(hunterav162::Position);
void jet_ignite361(const hunterav162::Position (&)[2]);
}

namespace hunterav162_host {
using namespace ::hunterav162;
namespace ch = kja_calo_host;
namespace hn = kja_holster01_native;
static_assert(npcSlots == kja_calo::Slots, "HUNTERAV162 NPC slot mismatch");

constexpr const wchar_t* names[] = {L"takeoff.wav", L"loop.wav", L"land.wav"};
constexpr uint32_t sampleRate = 22050;
struct Bank {
    std::vector<BYTE> clips[3];
    IXAudio2* engine = nullptr;
    IXAudio2MasteringVoice* master = nullptr;
    uint64_t retry_after = 0;
    float volume = .75f;
    uint64_t nextVolume = 0;

    bool load(unsigned cue, const std::wstring& directory) {
        const auto path = directory + names[cue];
        HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) return false;
        DWORD size = GetFileSize(file, nullptr), count = 0;
        auto& bytes = clips[cue];
        if (size <= 44 || size > 440000 || (size & 1u)) {
            CloseHandle(file);
            return false;
        }
        bytes.resize(size);
        const bool read = !bytes.empty() && ReadFile(file, bytes.data(), size, &count, nullptr);
        CloseHandle(file);
        if (!read || count != size) return false;
        auto u32 = [&](unsigned offset) {
            uint32_t value = 0;
            std::memcpy(&value, bytes.data() + offset, sizeof value);
            return value;
        };
        return !std::memcmp(bytes.data(), "RIFF", 4) && u32(4) == size - 8 &&
               !std::memcmp(bytes.data() + 8, "WAVEfmt ", 8) && u32(16) == 16 && u32(20) == 0x00010001 &&
               u32(24) == sampleRate && u32(28) == sampleRate * 2 && u32(32) == 0x00100002 &&
               !std::memcmp(bytes.data() + 36, "data", 4) && u32(40) == size - 44;
    }

    bool open() {
        if (master) return true;
        const auto now = GetTickCount64();
        if (now < retry_after) return false;
        retry_after = now + 5000;
        wchar_t executable[MAX_PATH]{};
        const auto len = GetModuleFileNameW(nullptr, executable, MAX_PATH);
        if (!len || len >= MAX_PATH) return false;
        auto* slash = wcsrchr(executable, L'\\');
        if (!slash) return false;
        slash[1] = 0;
        const auto directory = std::wstring(executable) + L".kja\\runtime\\hunterav162\\";
        for (unsigned cue = 0; cue < 3; ++cue) {
            if (load(cue, directory)) continue;
            log("HUNTERAV162 bank=missing_or_invalid cue=%u", cue);
            return false;
        }
        const auto module = LoadLibraryExW(L"xaudio2_9.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        using Create = HRESULT(WINAPI*)(IXAudio2**, UINT32, XAUDIO2_PROCESSOR);
        const auto create = module ? reinterpret_cast<Create>(GetProcAddress(module, "XAudio2Create")) : nullptr;
        if (!create || FAILED(create(&engine, 0, XAUDIO2_DEFAULT_PROCESSOR)) ||
            FAILED(
                engine->CreateMasteringVoice(&master, 2, sampleRate, 0, nullptr, nullptr, AudioCategory_GameEffects))) {
            if (engine) {
                engine->Release();
                engine = nullptr;
            }
            if (module) FreeLibrary(module);
            log("HUNTERAV162 bank=device_unavailable");
            return false;
        }
        log("HUNTERAV162 bank=ready route=host_xaudio2 stereo=2 voices_max=16 pcm_bytes=%u",
            unsigned(clips[0].size() + clips[1].size() + clips[2].size() - 132));
        return true;
    }

    void updateVolume() {
        const auto now = GetTickCount64();
        if (now < nextVolume) return;
        nextVolume = now + 1000;
        const unsigned percent = GetPrivateProfileIntW(L"Sound Options", L"Sound Effects Volume", 75, game_ini);
        volume = std::min(100u, percent) * .01f;
    }
};
Bank bank;
Channel hostChannel;
Position eye{}, right{1, 0, 0};

struct VoiceSet {
    IXAudio2SourceVoice* voice[3]{};
    Playback playback;
    unsigned slot = 0;
    uint32_t loggedMount = 0;
    uint64_t plumeAt = 0;
    uint32_t lastDraw = ~0u, flightArea = 0, flightSerial = 0, loggedFlight = 0;
    uint64_t flightStamp = 0;
    Key flightKey{}, loggedFlightKey{};
    Position attached[2]{}, attachedAxis[2]{};
    const char* attachedRoute = nullptr;
    bool lastTwin = false;
    Key mountKey{};

    HRESULT update(IXAudio2SourceVoice* source, Position p) {
        const auto gain = stereo(p, eye, right);
        const float matrix[] = {gain.left * bank.volume, gain.right * bank.volume};
        return source->SetOutputMatrix(bank.master, 1, 2, matrix);
    }
    void play(unsigned cue, Position p) {
        if (!bank.open()) return;
        const WAVEFORMATEX format{WAVE_FORMAT_PCM, 1, sampleRate, sampleRate * 2, 2, 16, 0};
        auto& source = voice[cue];
        const bool player = slot == playerSlot;
        // The device may negotiate a mastering rate different from the WAV rate.
        const UINT32 voiceFlags = XAUDIO2_VOICE_NOPITCH;
        const HRESULT created = bank.engine->CreateSourceVoice(&source, &format, voiceFlags);
        if (player) {
            XAUDIO2_VOICE_DETAILS details{};
            bank.master->GetVoiceDetails(&details);
            log("PLAYERGEAR256 jet_audio stage=create actor=%08x epoch=%u serial=%u cue=%u source_hz=%u master_hz=%u hr=%08lx",
                playback.key.actor, playback.key.epoch, playback.serial, cue, sampleRate, details.InputSampleRate,
                static_cast<unsigned long>(created));
        }
        if (FAILED(created)) {
            if (!player) log("HUNTERFLIGHT256 jet_voice slot=%u cue=%u hr=%08x", slot, cue, unsigned(created));
            return;
        }
        const auto& clip = bank.clips[cue];
        XAUDIO2_BUFFER buffer{};
        buffer.Flags = XAUDIO2_END_OF_STREAM;
        buffer.AudioBytes = UINT32(clip.size() - 44);
        buffer.pAudioData = clip.data() + 44;
        if (cue == 1) buffer.LoopCount = XAUDIO2_LOOP_INFINITE;
        const bool ok = SUCCEEDED(update(source, p)) && SUCCEEDED(source->SubmitSourceBuffer(&buffer)) &&
                        SUCCEEDED(source->Start());
        log("HUNTERAV162 channel=%u cue=%u actor=%08x serial=%u started=%d xyz=%.3f,%.3f,%.3f", slot, cue,
            playback.key.actor, playback.serial, int(ok), p.x, p.y, p.z);
        if (!ok) {
            source->DestroyVoice();
            source = nullptr;
        }
    }
    void start(Position p) {
        play(0, p);
        play(1, p);
    }
    void land(Position p) { play(2, p); }
    void move(Position p) {
        for (auto* source : voice)
            if (source) update(source, p);
    }
    void stop() {
        for (unsigned cue = 0; cue < 3; ++cue) {
            auto& source = voice[cue];
            if (!source) continue;
            source->Stop();
            source->FlushSourceBuffers();
            source->DestroyVoice();
            source = nullptr;
            log("HUNTERAV162 channel=%u cue=%u actor=%08x serial=%u stopped=1", slot, cue, playback.key.actor,
                playback.serial);
        }
    }
};
VoiceSet voices[slots];

bool worldNozzle(uintptr_t gob, const char* name, Position& position, Position& exhaust) {
    __try {
        using Pose = int(__thiscall*)(void*, const char*, kja_vec3*, float*);
        kja_vec3 p{NAN, NAN, NAN};
        float q[4]{};
        if (!gob || !kja_vfx_native::vf<Pose>(gob, 0x98)(kja_vfx_native::ptr(gob), name, &p, q)) return false;
        position = {p.x, p.y, p.z};
        float norm = 0;
        for (float c : q) norm += c * c;
        if (!finite(position) || !std::isfinite(norm) || norm < .98f || norm > 1.02f) return false;
        // The fitted pack space is Z-up. Its authored nozzle exits toward local -Z.
        const float w = q[0], x = q[1], y = q[2], z = q[3];
        exhaust = {-2 * (x * z + w * y), -2 * (y * z - w * x), -1 + 2 * (x * x + y * y)};
        return finite(exhaust);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool nozzles(uintptr_t gob, bool npc, Position (&at)[2], Position (&axis)[2]) {
    return worldNozzle(gob, npc ? "cj_nozzle_l" : "nozzle_l", at[0], axis[0]) &&
           worldNozzle(gob, npc ? "cj_nozzle_r" : "nozzle_r", at[1], axis[1]) &&
           jettravel243::mouthPair({at[0].x, at[0].y, at[0].z}, {at[1].x, at[1].y, at[1].z},
                                   {axis[0].x, axis[0].y, axis[0].z}, {axis[1].x, axis[1].y, axis[1].z});
}

#include "nozzle_runtime.inl"

void captureNpc(unsigned i, uintptr_t body, uint32_t renderFrame) {
    if (i >= npcSlots || GetCurrentThreadId() != game_thread) return;
    auto& voice = voices[i];
    auto& rt = kja_enemy::runtime;
    const auto& slot = rt.slot[i];
    auto& pack = ch::packs[i];
    const Key mounted{rt.out.host_epoch, slot.grant.object_id, slot.grant.generation, slot.grant.owner_epoch};
    const auto now = ::hunterav162::clock(), frequency = kja::frequency();
    if (!frequency || voice.lastDraw == renderFrame || !voice.flightSerial || voice.flightArea != rt.area ||
        !(voice.flightKey == mounted) || !fresh(voice.flightStamp, now, frequency) || slot.gob_frame != renderFrame ||
        slot.gob != body || body != pack.body ||
        !pack.key.same({mounted.host, mounted.actor, mounted.generation, mounted.epoch}) || !pack.thrust ||
        !pack.packReady || !pack.packSkinned || !ch::current(pack))
        return;
    voice.lastDraw = renderFrame;
    const auto child = pack.registry.rec[0].child;
    if ((!pack.registry.mine(pack.body, child) || !ch::packScene(pack.body, child))) {
        voice.attachedRoute = nullptr;
        return;
    }
    // Runtime.skin has just committed body transforms and updated dependent Gob anchors. Establish the final fitted
    // part once before reading mouths.
    const auto fit = ch::hunterPack(i, pack);
    if ((!pack.io.placed(child, fit) && !pack.io.place(child, fit)) || !pack.io.placed(child, fit)) {
        voice.attachedRoute = nullptr;
        return;
    }
    voice.attachedRoute = npcNozzles(i, pack, child, voice.attached, voice.attachedAxis, &fit);
    if (!voice.attachedRoute) return;
    blaster13n::hunter_jet_track50(0x100u + uint32_t(i), voice.attached, voice.attachedAxis);
    if (voice.plumeAt && now < voice.plumeAt) return;
    voice.plumeAt = now + frequency / 20;
    struct NozzleMotion {
        Position at{};
        uint64_t stamp = 0;
        float thrust = .6f;
    };
    static NozzleMotion motion[npcSlots]{};
    auto& last = motion[i];
    const auto at = voice.attached[0];
    float target = 1.25f;
    if (voice.loggedFlight == voice.flightSerial && voice.loggedFlightKey == mounted && last.stamp &&
        now > last.stamp && now - last.stamp < frequency / 4) {
        const float speed = std::hypot(std::hypot(at.x - last.at.x, at.y - last.at.y), at.z - last.at.z) *
                            float(frequency) / float(now - last.stamp);
        target = std::clamp(.6f + .09f * speed, .6f, 1.25f);
    } else
        last.thrust = target;
    last.at = at;
    last.stamp = now;
    last.thrust += .4f * (target - last.thrust);
    blaster13n::hunter_jet_pulse(voice.attached, voice.attachedAxis, mounted.actor ^ voice.flightSerial ^ uint32_t(now),
                                 last.thrust, 0x100u + uint32_t(i));
    if (voice.loggedFlight != voice.flightSerial || !(voice.loggedFlightKey == mounted)) {
        voice.loggedFlight = voice.flightSerial;
        voice.loggedFlightKey = mounted;
        const auto& a = voice.attached[0];
        const auto& b = voice.attached[1];
        log("JETNOZZLE241 rendered host=%u actor=%08x gen=%u epoch=%u serial=%u render=%u body_feet_z=%.3f "
            "left=%.3f,%.3f,%.3f right=%.3f,%.3f,%.3f route=%s",
            mounted.host, mounted.actor, mounted.generation, mounted.epoch, voice.flightSerial, renderFrame,
            slot.feet.z, a.x, a.y, a.z, b.x, b.y, b.z, voice.attachedRoute);
    }
}

// Player visuals retain their own fitted or legacy owner.
struct PlayerFX {
    uint64_t next = 0;
    uint32_t native[4]{};
    void clear(bool world) {
        for (auto& effect : native) {
            if (world && effect) {
                __try {
                    kja_vfx_native::destroy(effect);
                } __except (EXCEPTION_EXECUTE_HANDLER) {}
            }
            effect = 0;
        }
        next = 0;
    }
    void update(const Position (&at)[2], const Position (&axis)[2]) {
        const auto now = GetTickCount64();
        if (now < next) return;
        clear(true);
        next = now + 100;
        for (unsigned i = 0; i < 2; ++i) {
            const kja_vec3 p{at[i].x, at[i].y, at[i].z}, d{axis[i].x, axis[i].y, axis[i].z};
            __try {
                native[2 * i] = kja_vfx_native::make("fx_flame01", p, d, 1, 115);
                native[2 * i + 1] = kja_vfx_native::make("plc_smoke", p, d, 1, 115);
            } __except (EXCEPTION_EXECUTE_HANDLER) {}
        }
    }
};
PlayerFX playerFx;

namespace hc = kja_holster01;

constexpr struct PlayerPackFit {
    const char* body;
    hc::TRS mount;
} player_pack_fits[] = {
    {"c_gammorean", {{0, -0.407716, 0.200000}, {1, 0, 0, 0}}},
    {"c_gammoreanp", {{0, -0.407757, 0.200000}, {1, 0, 0, 0}}},
    {"c_jawa", {{0, -0.154469, 0.112624}, {1, 0, 0, 0}}},
    {"cl000d5251776d1", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl01b35ccb2d0ef", {{0, -0.160476, 0.129389}, {1, 0, 0, 0}}},
    {"cl0396151683a51", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cl0444e1f172d9f", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl049360a1359f0", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl081484e3a97b5", {{0, -0.178230, 0.126909}, {1, 0, 0, 0}}},
    {"cl0846f4b3c1620", {{0, -0.159172, 0.129389}, {1, 0, 0, 0}}},
    {"cl0856dbd12dba1", {{0, -0.157408, 0.129389}, {1, 0, 0, 0}}},
    {"cl0893f4edda906", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl0978f7b4c6d70", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cl0991aba369e7f", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cl0b9d56a34bac7", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cl0b9e4a15ef042", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl0bfb626b07a80", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl0c9cf984f99ac", {{0, -0.159747, 0.129389}, {1, 0, 0, 0}}},
    {"cl0dbba9d1c5ecb", {{0, -0.177458, 0.129389}, {1, 0, 0, 0}}},
    {"cl0e25a7411b01e", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl0fa90c59b4bb3", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cl0fc0d557072c9", {{0, -0.199196, 0.126909}, {1, 0, 0, 0}}},
    {"cl0fe2172e33333", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl13141ce3fa137", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl141cbe4d2ecad", {{0, -0.197305, 0.129389}, {1, 0, 0, 0}}},
    {"cl14dcad66d31ab", {{0, -0.159747, 0.129389}, {1, 0, 0, 0}}},
    {"cl1562f24a52b80", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cl160926eda1c26", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl163c585527817", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl1703cd231da24", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl17bb89bff84fc", {{0, -0.159172, 0.129389}, {1, 0, 0, 0}}},
    {"cl182fcbc6d94cb", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl183b5c16a25a9", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl18dd1d4eefb6d", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cl19a362cfbb442", {{0, -0.177458, 0.129389}, {1, 0, 0, 0}}},
    {"cl1a12864688953", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cl1af97e468276a", {{0, -0.199196, 0.126909}, {1, 0, 0, 0}}},
    {"cl1bc851a450c4a", {{0, -0.157408, 0.129389}, {1, 0, 0, 0}}},
    {"cl1bf080379ee76", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl1d5e7ca513ed8", {{0, -0.159747, 0.129389}, {1, 0, 0, 0}}},
    {"cl1e066d74c6427", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cl1e1ecbe30dea0", {{0, -0.143433, 0.126909}, {1, 0, 0, 0}}},
    {"cl1eae67f385066", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cl1ebad917d6a96", {{0, -0.199196, 0.126909}, {1, 0, 0, 0}}},
    {"cl1f5c4eab2a200", {{0, -0.159172, 0.129389}, {1, 0, 0, 0}}},
    {"cl1fe43d4e7589a", {{0, -0.151054, 0.129389}, {1, 0, 0, 0}}},
    {"cl20c63bc0f08bc", {{0, -0.178230, 0.126909}, {1, 0, 0, 0}}},
    {"cl226e0fb9d1148", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cl2276013cb4eed", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl228313f1867bc", {{0, -0.151054, 0.129389}, {1, 0, 0, 0}}},
    {"cl231073b96e85a", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cl277e95d01a89d", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl278bbafbb011a", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cl27c2f79521f0b", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl27f4a6d31bd91", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cl282bdb86531b3", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl2876662aa756d", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl28a4fbd28882a", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl2971321681061", {{0, -0.159747, 0.129389}, {1, 0, 0, 0}}},
    {"cl2a477e432e683", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cl2abaee736b26e", {{0, -0.160476, 0.129389}, {1, 0, 0, 0}}},
    {"cl2adb53fd2eb37", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cl2b047d63b7891", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl2f3499a94554d", {{0, -0.199196, 0.126909}, {1, 0, 0, 0}}},
    {"cl2f60108e41cd6", {{0, -0.199196, 0.126909}, {1, 0, 0, 0}}},
    {"cl2fcda221b132b", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl2ffb926c26f8b", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cl300f3555b4db9", {{0, -0.159172, 0.129389}, {1, 0, 0, 0}}},
    {"cl304561a1fa2d8", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cl30cba23a71983", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cl30f16aae14844", {{0, -0.197305, 0.129389}, {1, 0, 0, 0}}},
    {"cl3132a21f28428", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cl32a7a7d354e2b", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cl32d58fd9ceac4", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cl3364a9917d719", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl33e3626fb7ab3", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cl3505311daf5f8", {{0, -0.157408, 0.129389}, {1, 0, 0, 0}}},
    {"cl355aa53288b10", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl356a88f427c43", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cl368c226c8533b", {{0, -0.178230, 0.126909}, {1, 0, 0, 0}}},
    {"cl36b72bdf088be", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl3790a21fb4715", {{0, -0.159172, 0.129389}, {1, 0, 0, 0}}},
    {"cl37b4c34bdaeca", {{0, -0.157408, 0.129389}, {1, 0, 0, 0}}},
    {"cl37da069a56961", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cl381a67c9a528b", {{0, -0.151054, 0.129389}, {1, 0, 0, 0}}},
    {"cl3861882cf10f3", {{0, -0.178230, 0.126909}, {1, 0, 0, 0}}},
    {"cl389000cdfc04d", {{0, -0.199196, 0.126909}, {1, 0, 0, 0}}},
    {"cl3951c5c18610a", {{0, -0.159172, 0.129389}, {1, 0, 0, 0}}},
    {"cl3c1725227e6eb", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl3cb0183736ada", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cl3f624e8e141f1", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl3fa6478f1fbd5", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cl40fae063d0f20", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cl410f57350ac2c", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl41abf4df87975", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cl41d11bdb0b372", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cl41fbfcf43a7c6", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl42059a2702484", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cl42b77a4a96478", {{0, -0.159747, 0.129389}, {1, 0, 0, 0}}},
    {"cl445ba9ea21b3b", {{0, -0.151054, 0.129389}, {1, 0, 0, 0}}},
    {"cl45a0219854016", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl470102905b6f4", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl48234aef62b70", {{0, -0.159747, 0.129389}, {1, 0, 0, 0}}},
    {"cl482a075e87a76", {{0, -0.143433, 0.126909}, {1, 0, 0, 0}}},
    {"cl489eff0ce0b55", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl493805b4b0534", {{0, -0.178230, 0.126909}, {1, 0, 0, 0}}},
    {"cl4960cd2bb2558", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl4a096fa84ac28", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl4a71fd2b86705", {{0, -0.159172, 0.129389}, {1, 0, 0, 0}}},
    {"cl4b5cf76ac175c", {{0, -0.177458, 0.129389}, {1, 0, 0, 0}}},
    {"cl4bed46c140c7a", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl4beeb604df1d0", {{0, -0.160476, 0.129389}, {1, 0, 0, 0}}},
    {"cl4d0f890074548", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cl4dc0dbac96043", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cl4de741207e6e2", {{0, -0.160476, 0.129389}, {1, 0, 0, 0}}},
    {"cl4f6e92cbba8bc", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl4f811a8d43c31", {{0, -0.199196, 0.126909}, {1, 0, 0, 0}}},
    {"cl50ce4e195618c", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl51c633e587a5f", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cl51f8fe79e5e00", {{0, -0.178230, 0.126909}, {1, 0, 0, 0}}},
    {"cl5324c23d5a9fe", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl535110734b69b", {{0, -0.160476, 0.129389}, {1, 0, 0, 0}}},
    {"cl536fc48a83045", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cl53930af3dbb32", {{0, -0.157408, 0.129389}, {1, 0, 0, 0}}},
    {"cl54f81b09d558c", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cl55d0f41964a14", {{0, -0.199196, 0.126909}, {1, 0, 0, 0}}},
    {"cl57747950aa04a", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl582904f9051bc", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cl58c753980c679", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cl59a17effae44d", {{0, -0.157408, 0.129389}, {1, 0, 0, 0}}},
    {"cl5b6cf238e1e5c", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl5c52f8fce91f1", {{0, -0.159747, 0.129389}, {1, 0, 0, 0}}},
    {"cl5c98a50ae18b1", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl5cf94672161f0", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl5d183d3402338", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl5d2365504bfe1", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cl5d75d9ec42d55", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl5e59e174e7761", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cl5f34f41499eef", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl5f4b0caed091a", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl600237ab10a1c", {{0, -0.159747, 0.129389}, {1, 0, 0, 0}}},
    {"cl61ab633902450", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cl61dda87ff926a", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cl62dbd49a4a946", {{0, -0.159747, 0.129389}, {1, 0, 0, 0}}},
    {"cl64cdacd930d80", {{0, -0.159172, 0.129389}, {1, 0, 0, 0}}},
    {"cl65919b106d35c", {{0, -0.157408, 0.129389}, {1, 0, 0, 0}}},
    {"cl65d60eea0527b", {{0, -0.159172, 0.129389}, {1, 0, 0, 0}}},
    {"cl65d8530c6382f", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl666fee0511e6a", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl66e1a9016ef13", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cl673215226c591", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl6793a5e2ad55d", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cl68282815ee3df", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cl68d49806b988c", {{0, -0.151054, 0.129389}, {1, 0, 0, 0}}},
    {"cl68e6fe34fc3e2", {{0, -0.199196, 0.126909}, {1, 0, 0, 0}}},
    {"cl6a50f1287411b", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl6b954dafd5794", {{0, -0.157408, 0.129389}, {1, 0, 0, 0}}},
    {"cl6d30da9415b39", {{0, -0.197305, 0.129389}, {1, 0, 0, 0}}},
    {"cl6daa7f7764f4b", {{0, -0.178230, 0.126909}, {1, 0, 0, 0}}},
    {"cl6dd9d841d5335", {{0, -0.157408, 0.129389}, {1, 0, 0, 0}}},
    {"cl6e8accf2f942a", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cl6ea1fc8d31b83", {{0, -0.151054, 0.129389}, {1, 0, 0, 0}}},
    {"cl6ea6032506c73", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl6ed70ff5427a8", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cl6fc590fc40df8", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cl712f177b0c886", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl71579a728462c", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl71bd7becb16be", {{0, -0.143433, 0.126909}, {1, 0, 0, 0}}},
    {"cl71c31158c3560", {{0, -0.143433, 0.126909}, {1, 0, 0, 0}}},
    {"cl72119518b08a8", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cl735ed22607d59", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cl73615014a19ed", {{0, -0.143433, 0.126909}, {1, 0, 0, 0}}},
    {"cl7392f67d88409", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl743abdc74b8fd", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl762f2cb8395ab", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl7766c51ffd66d", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cl78df499c2f049", {{0, -0.197305, 0.129389}, {1, 0, 0, 0}}},
    {"cl797a7f60e3405", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl797d11e48c271", {{0, -0.151054, 0.129389}, {1, 0, 0, 0}}},
    {"cl79ec3d206a673", {{0, -0.143433, 0.126909}, {1, 0, 0, 0}}},
    {"cl7ab9fc0b9ff0e", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl7ca1266e185e5", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cl7da1af02cfb49", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl7de4d240ab4ca", {{0, -0.159172, 0.129389}, {1, 0, 0, 0}}},
    {"cl7dfbcffe03464", {{0, -0.177458, 0.129389}, {1, 0, 0, 0}}},
    {"cl7e0b0ec02080b", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cl7e4946a67a2ef", {{0, -0.143433, 0.126909}, {1, 0, 0, 0}}},
    {"cl7e500ba8cf69f", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cl7f6ca9cd3bc9f", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl7fe9b8af3ef8a", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cl7fea9818fe3ba", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl8138eee98338b", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl816aa8526bcb8", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cl84eaa0339697c", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl852182b410e83", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cl87419b490d59c", {{0, -0.159747, 0.129389}, {1, 0, 0, 0}}},
    {"cl87ef1f921bc06", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cl88976407f074a", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cl890a28325e909", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cl8bbe458407769", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cl8ce68660d9e75", {{0, -0.159747, 0.129389}, {1, 0, 0, 0}}},
    {"cl8e3ab0b327dc3", {{0, -0.199196, 0.126909}, {1, 0, 0, 0}}},
    {"cl8ebba6e6578a7", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cl8ee2416488bc0", {{0, -0.143433, 0.126909}, {1, 0, 0, 0}}},
    {"cl8f0eab36985b4", {{0, -0.157408, 0.129389}, {1, 0, 0, 0}}},
    {"cl90ed513f117b9", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cl92789b5ce7251", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl9516b8371ce69", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cl95a376941271d", {{0, -0.177458, 0.129389}, {1, 0, 0, 0}}},
    {"cl972fb4f6551bb", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cl98494fc375e3a", {{0, -0.143433, 0.126909}, {1, 0, 0, 0}}},
    {"cl98bbdc4a56b8e", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cl9a7b859b9da86", {{0, -0.178230, 0.126909}, {1, 0, 0, 0}}},
    {"cl9a8114c21d474", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cl9af6bbe77b406", {{0, -0.178230, 0.126909}, {1, 0, 0, 0}}},
    {"cl9afa7abeaa29a", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl9b41b6a798e2a", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cl9ba5e970915cd", {{0, -0.199196, 0.126909}, {1, 0, 0, 0}}},
    {"cl9bdfd90737675", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl9c900887d4890", {{0, -0.178230, 0.126909}, {1, 0, 0, 0}}},
    {"cl9db88314b08ab", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cl9dc1d1f8b3084", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cl9e7b4424e0b24", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cl9e817cde77fd9", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cl9ef31011cfb58", {{0, -0.197305, 0.129389}, {1, 0, 0, 0}}},
    {"cl9f1d6ea1e0fed", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cl9f7314a39dd9d", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cl9f823742dc8d9", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cla04931fe3c7cb", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cla0ba78f4aecdc", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cla0e8d240f4d3a", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cla23e155b49419", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cla2d5a3dbf1fe7", {{0, -0.178230, 0.126909}, {1, 0, 0, 0}}},
    {"cla3303694470d5", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cla34424ddf0a44", {{0, -0.159172, 0.129389}, {1, 0, 0, 0}}},
    {"cla438662be5004", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cla4b81098d446a", {{0, -0.160476, 0.129389}, {1, 0, 0, 0}}},
    {"cla55f76e638b33", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cla59ab020bf58c", {{0, -0.143433, 0.126909}, {1, 0, 0, 0}}},
    {"cla74abeef254cf", {{0, -0.151054, 0.129389}, {1, 0, 0, 0}}},
    {"cla76952747c719", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cla77627bc99cc0", {{0, -0.199196, 0.126909}, {1, 0, 0, 0}}},
    {"cla828d01917850", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cla8307c732bfbf", {{0, -0.151054, 0.129389}, {1, 0, 0, 0}}},
    {"cla8df6727a1bd0", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cla99f8dc88d248", {{0, -0.178230, 0.126909}, {1, 0, 0, 0}}},
    {"claadff58e56c0b", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"clab314a7d717cf", {{0, -0.157408, 0.129389}, {1, 0, 0, 0}}},
    {"clacdb5856ead39", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"clad940cf5f5834", {{0, -0.157408, 0.129389}, {1, 0, 0, 0}}},
    {"cladde6674b97ce", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"claef6ba7c5b7de", {{0, -0.151054, 0.129389}, {1, 0, 0, 0}}},
    {"claf69624400550", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"clb03437f4ddad9", {{0, -0.160476, 0.129389}, {1, 0, 0, 0}}},
    {"clb05a66a58b86e", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"clb067ebf8467a1", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"clb17d3aa4f54ca", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"clb275d37109101", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"clb2f67802134a0", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"clb3077bbb63f98", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"clb528268f44beb", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"clb56567c959d8d", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"clb5a263a473e43", {{0, -0.199196, 0.126909}, {1, 0, 0, 0}}},
    {"clb5f2b8968a51b", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"clb68693ec0f913", {{0, -0.159747, 0.129389}, {1, 0, 0, 0}}},
    {"clb6cd686fc2f92", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"clba03e4247d886", {{0, -0.143433, 0.126909}, {1, 0, 0, 0}}},
    {"clba0692b3e59e9", {{0, -0.157408, 0.129389}, {1, 0, 0, 0}}},
    {"clbb31c379dead7", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"clbc0d93282bb54", {{0, -0.143433, 0.126909}, {1, 0, 0, 0}}},
    {"clbc2a6188e817f", {{0, -0.178230, 0.126909}, {1, 0, 0, 0}}},
    {"clbd89f8232f954", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"clbf6d3cfdb1eb7", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"clc0c1256f47a74", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"clc0c5ad6e458b4", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"clc12b22d9b6c48", {{0, -0.151054, 0.129389}, {1, 0, 0, 0}}},
    {"clc1b3d3f1f8f4d", {{0, -0.157408, 0.129389}, {1, 0, 0, 0}}},
    {"clc231da6b0f561", {{0, -0.178230, 0.126909}, {1, 0, 0, 0}}},
    {"clc23b21bdd7cb9", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"clc3e25a5a99ab8", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"clc43bf96d5711d", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"clc53bab2adbf3f", {{0, -0.151054, 0.129389}, {1, 0, 0, 0}}},
    {"clc66fe29ef3f27", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"clc6805c495f8ec", {{0, -0.143433, 0.126909}, {1, 0, 0, 0}}},
    {"clc6bf4ff9f918a", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"clc71b5161c108a", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"clc79774d7c73ab", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"clc8b82fe578e25", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"clc90074ac9ab0a", {{0, -0.159172, 0.129389}, {1, 0, 0, 0}}},
    {"clc91ecaebec25d", {{0, -0.151054, 0.129389}, {1, 0, 0, 0}}},
    {"clc97b40e642790", {{0, -0.177458, 0.129389}, {1, 0, 0, 0}}},
    {"clc9aa7c4e8b9eb", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"clc9ea345ffad87", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"clcaf896343ca55", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"clcbcd8d6051a4b", {{0, -0.178230, 0.126909}, {1, 0, 0, 0}}},
    {"clcc4ed24b571e7", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"clcca12abcae3ce", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"clccbb9cecd2588", {{0, -0.159172, 0.129389}, {1, 0, 0, 0}}},
    {"clcd6e2a2640bd8", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"clcdbc850020216", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"clcddbbafd580ba", {{0, -0.197305, 0.129389}, {1, 0, 0, 0}}},
    {"clce9f87d322171", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"clcf93181a1145b", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"clcfc170d0e0a30", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cld05f64fd2bfb1", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cld1d97d6a69bf6", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cld208383d48993", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cld25315559d8c3", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cld27265d757ca7", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cld2dfdb4c98fb9", {{0, -0.159747, 0.129389}, {1, 0, 0, 0}}},
    {"cld385aa85e1a3b", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cld3ec1f163aafe", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cld3f851d9f473a", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cld5277801627b6", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cld59505e6ba77f", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cld5f61562a61cd", {{0, -0.199196, 0.126909}, {1, 0, 0, 0}}},
    {"cld67f845d6de4b", {{0, -0.143433, 0.126909}, {1, 0, 0, 0}}},
    {"cld897427ac682e", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cld907eec42e3e5", {{0, -0.160476, 0.129389}, {1, 0, 0, 0}}},
    {"cld9d23b3abb6ee", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"clda9b20f969c04", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cldad1f4dc83c72", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cldad32c6f85724", {{0, -0.159172, 0.129389}, {1, 0, 0, 0}}},
    {"cldb36941e87a39", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cldb3b08ff0cf73", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cldb45098f3217e", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cldb8158b7f0606", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"cldc0af2b92f6d3", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"cldc9ef1974b82a", {{0, -0.177458, 0.129389}, {1, 0, 0, 0}}},
    {"cldcd0e222161d2", {{0, -0.159747, 0.129389}, {1, 0, 0, 0}}},
    {"cldd1f7a45a67dd", {{0, -0.157408, 0.129389}, {1, 0, 0, 0}}},
    {"clddf37348ddba7", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"clde57f479f9955", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cldfa3efa6276d3", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cle09de4da6205c", {{0, -0.143433, 0.126909}, {1, 0, 0, 0}}},
    {"cle0c8f0a05ba93", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cle161409f45a79", {{0, -0.197305, 0.129389}, {1, 0, 0, 0}}},
    {"cle3bfd4d04f358", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cle3c985e59b094", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"cle427a6edba78a", {{0, -0.178230, 0.126909}, {1, 0, 0, 0}}},
    {"cle4867db7ba079", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cle72da2045d840", {{0, -0.159747, 0.129389}, {1, 0, 0, 0}}},
    {"cle746eaaa617f1", {{0, -0.143433, 0.126909}, {1, 0, 0, 0}}},
    {"cle74e5bdda9cfc", {{0, -0.151054, 0.129389}, {1, 0, 0, 0}}},
    {"cle77921167dd47", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cle79a269d438fa", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"cle8894c1f43167", {{0, -0.151054, 0.129389}, {1, 0, 0, 0}}},
    {"cle8f6a8aa68752", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"cle9ea0373c3d42", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"clea6d3651a247b", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"cleb3e9936addc8", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"clebb05bfe76849", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"clecf8467e39342", {{0, -0.177458, 0.129389}, {1, 0, 0, 0}}},
    {"clee7ee691ea59e", {{0, -0.143433, 0.126909}, {1, 0, 0, 0}}},
    {"clefbf7954767fd", {{0, -0.199196, 0.126909}, {1, 0, 0, 0}}},
    {"clf0b6def59d436", {{0, -0.199196, 0.126909}, {1, 0, 0, 0}}},
    {"clf0e22552d2fcc", {{0, -0.199196, 0.126909}, {1, 0, 0, 0}}},
    {"clf195826a26e6a", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"clf1e20a4258936", {{0, -0.159172, 0.129389}, {1, 0, 0, 0}}},
    {"clf3367613d0397", {{0, -0.197305, 0.129389}, {1, 0, 0, 0}}},
    {"clf445c1511e185", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"clf4c53d94557d8", {{0, -0.159172, 0.129389}, {1, 0, 0, 0}}},
    {"clf592ec5c4f04d", {{0, -0.178230, 0.126909}, {1, 0, 0, 0}}},
    {"clf5ac6c1dd1b21", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"clf71ae2e952eb8", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"clf7c403223afe3", {{0, -0.195672, 0.126909}, {1, 0, 0, 0}}},
    {"clf878da83c99bb", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"clf8973ba58a0c0", {{0, -0.168212, 0.126909}, {1, 0, 0, 0}}},
    {"clf912598349d07", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"clf98290f2a2041", {{0, -0.157408, 0.129389}, {1, 0, 0, 0}}},
    {"clfa24fc3ca798f", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"clfce63b74d2ee8", {{0, -0.151054, 0.129389}, {1, 0, 0, 0}}},
    {"clfcf9cadaf4ff9", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"clfe5a0bb26f4dd", {{0, -0.133619, 0.126909}, {1, 0, 0, 0}}},
    {"clfe85ed2650748", {{0, -0.170660, 0.129389}, {1, 0, 0, 0}}},
    {"clff00915c56e58", {{0, -0.196715, 0.126909}, {1, 0, 0, 0}}},
    {"clff01b6c4b4dcd", {{0, -0.159747, 0.129389}, {1, 0, 0, 0}}},
    {"clffc6110d9641d", {{0, -0.180511, 0.126909}, {1, 0, 0, 0}}},
    {"kja_durom_pc", {{0, -0.150782, 0.129389}, {1, 0, 0, 0}}},
    {"kja_rodm_pc", {{0, -0.153105, 0.162117}, {1, 0, 0, 0}}},
    {"kja_tranm_pc", {{0, -0.165700, 0.133012}, {1, 0, 0, 0}}},
    {"kja_w2f_black", {{0, -0.158858, 0.130987}, {1, 0, 0, 0}}},
    {"kja_w2f_brown", {{0, -0.158858, 0.130987}, {1, 0, 0, 0}}},
    {"kja_w2f_gingr", {{0, -0.158858, 0.130987}, {1, 0, 0, 0}}},
    {"kja_w2f_gold", {{0, -0.158858, 0.130987}, {1, 0, 0, 0}}},
    {"kja_w2f_grey", {{0, -0.158858, 0.130987}, {1, 0, 0, 0}}},
    {"kja_w2f_umber", {{0, -0.158858, 0.130987}, {1, 0, 0, 0}}},
    {"kja_w2m_black", {{0, -0.261084, 0.153476}, {1, 0, 0, 0}}},
    {"kja_w2m_brown", {{0, -0.261084, 0.153476}, {1, 0, 0, 0}}},
    {"kja_w2m_gingr", {{0, -0.261084, 0.153476}, {1, 0, 0, 0}}},
    {"kja_w2m_gold", {{0, -0.261084, 0.153476}, {1, 0, 0, 0}}},
    {"kja_w2m_grey", {{0, -0.261084, 0.153476}, {1, 0, 0, 0}}},
    {"kja_w2m_umber", {{0, -0.261084, 0.153476}, {1, 0, 0, 0}}},
    {"kja_wkf_auburn", {{0, -0.212438, 0.130987}, {1, 0, 0, 0}}},
    {"kja_wkf_brown", {{0, -0.212438, 0.130987}, {1, 0, 0, 0}}},
    {"kja_wkf_dark", {{0, -0.212438, 0.130987}, {1, 0, 0, 0}}},
    {"kja_wkf_grey", {{0, -0.212438, 0.130987}, {1, 0, 0, 0}}},
    {"kja_wkm_auburn", {{0, -0.281160, 0.153476}, {1, 0, 0, 0}}},
    {"kja_wkm_brown", {{0, -0.281160, 0.153476}, {1, 0, 0, 0}}},
    {"kja_wkm_dark", {{0, -0.281160, 0.153476}, {1, 0, 0, 0}}},
    {"kja_wkm_grey", {{0, -0.281160, 0.153476}, {1, 0, 0, 0}}},
    {"kja_wookf_pc", {{0, -0.162634, 0.130987}, {1, 0, 0, 0}}},
    {"kja_wookm_pc", {{0, -0.203092, 0.153476}, {1, 0, 0, 0}}},
    {"l_jawa", {{0, -0.132936, 0.112624}, {1, 0, 0, 0}}},
    {"l_wookie", {{0, -0.191116, 0.153476}, {1, 0, 0, 0}}},
    {"l_wookief", {{0, -0.170044, 0.130987}, {1, 0, 0, 0}}},
    {"n_duros", {{0, -0.150782, 0.129389}, {1, 0, 0, 0}}},
    {"n_gammorean", {{0, -0.407757, 0.200000}, {1, 0, 0, 0}}},
    {"n_rodian", {{0, -0.153105, 0.162117}, {1, 0, 0, 0}}},
    {"n_trandoshan", {{0, -0.165700, 0.133012}, {1, 0, 0, 0}}},
    {"n_wookief", {{0, -0.162634, 0.130987}, {1, 0, 0, 0}}},
    {"n_wookiem", {{0, -0.203092, 0.153476}, {1, 0, 0, 0}}},
    {"p_hanharr", {{0, -0.203155, 0.153476}, {1, 0, 0, 0}}},
    {"p_kreiabb", {{0, -0.217306, 0.126909}, {1, 0, 0, 0}}},
    {"p_visasbb", {{0, -0.162453, 0.126909}, {1, 0, 0, 0}}},
    {"p_zaalbar", {{0, -0.219917, 0.153406}, {1, 0, 0, 0}}},
    {"pmbam", {{0, -0.142804, 0.129389}, {1, 0, 0, 0}}},
    {"pmbom", {{0, -0.195991, 0.129389}, {1, 0, 0, 0}}},
    {"sch_trando", {{0, -0.182532, 0.152964}, {1, 0, 0, 0}}},
    {"PFBOM", {{0, -0.191, 0.153}, {1, 0, 0, 0}}},
    {"PMBIM", {{0, -0.189, 0.153}, {1, 0, 0, 0}}},
    {"PFBIM", {{0, -0.199, 0.153}, {1, 0, 0, 0}}},
    {"PMBJM", {{0, -0.213, 0.153}, {1, 0, 0, 0}}},
    {"PFBJM", {{0, -0.233, 0.153}, {1, 0, 0, 0}}},
    {"PMBJL", {{0, -0.217, 0.153}, {1, 0, 0, 0}}},
    {"PFBJL", {{0, -0.239, 0.153}, {1, 0, 0, 0}}},
};
// The equipped jet belt and current player receipt drive the installed pack. Reuse the NPC pack's native attachment and
// typed particle branches.
ch::Pack playerPack;
uint32_t playerPackArea = 0;
const char* playerSocket = "torsoupr_g";

struct PlayerExhaust {
    Key key{};
    uint32_t area = 0, serial = 0;
    uint64_t stamp = 0, next = 0;
    uintptr_t child = 0;
    Position at[2]{}, axis[2]{};
    const char* route = nullptr;
    bool logged = false;
};
PlayerExhaust playerExhaust;

const char* playerFittedNozzles(uintptr_t child, Position (&at)[2], Position (&axis)[2]) {
    using hc::TRS;
    const auto& record = playerPack.registry.rec[0];
    char model[33]{};
    if (!hn::model_name(child, model) || !hc::ieq(model, record.model) || !hc::ieq(model, "hp151_bd_idle"))
        return nullptr;
    TRS l{}, r{};
    hc::V point[2]{}, direction[2]{};
    const char* route = "parts";
    if (partPose(child, "cj_nozzle_l", l) && partPose(child, "cj_nozzle_r", r)) {
        point[0] = l.p;
        point[1] = r.p;
        direction[0] = hc::rotate(l.q, {0, 0, -1});
        direction[1] = hc::rotate(r.q, {0, 0, -1});
    }
    if (!jettravel243::mouthPair(point[0], point[1], direction[0], direction[1])) {
        TRS socket{};
        if (!partPose(playerPack.body, record.hook, socket) ||
            !jettravel243::fittedMouths(socket, playerPack.mount, point, direction))
            return nullptr;
        route = "fitted_model";
    }
    for (unsigned side = 0; side < 2; ++side) {
        const auto pos = point[side], exhaust = direction[side];
        at[side] = {float(pos.x), float(pos.y), float(pos.z)};
        axis[side] = {float(exhaust.x), float(exhaust.y), float(exhaust.z)};
    }
    return route;
}

bool playerAirSteering(bool actionAllowed, uint32_t actor, uint32_t area, uint32_t epoch, const kja_ja_block* peer) {
    if (!actionAllowed || !peer || !(peer->flags & KJA_JA_RUNNING) ||
        (peer->flags & (KJA_JA_DEAD | KJA_JA_PAUSED | KJA_JA_FOLLOWING | KJA_JA_ON_GROUND)))
        return false;
    const Key key{GetCurrentProcessId(), actor, 1, epoch};
    Event e{};
    if (!hostChannel.open(true) || !hostChannel.read(playerSlot, e)) return false;
    const auto now = ::hunterav162::clock(), frequency = kja::frequency();
    bhgear02_host::Worn worn{};
    return key.valid() && e.key == key && e.area == area && e.serial && e.phase == powered &&
           fresh(e.stamp, now, frequency) && fresh(peer->qpc, now, frequency) && bhgear02_host::enabled &&
           !bhgear02_host::fault && bhgear02_host::sample(actor, area, worn, true) && worn.belt == 1;
}
struct PlayerNozzles {
    kja_calo::Key key{};
    uint32_t area = 0;
    uint64_t stamp = 0;
    Position local[2]{}, axis[2]{};
};
PlayerNozzles playerNozzles;

const hc::TRS* playerPackFit(const char* model) {
    for (const auto& row : player_pack_fits)
        if (hc::ieq(row.body, model)) return &row.mount;
    return nullptr;
}

void retirePlayerPack(bool usableWorld) {
    playerExhaust = {};
    if (!playerPack.key.id) return;
    const bool current = usableWorld && !hn::context.faulted && ch::current(playerPack);
    ch::releasePack(playerPack, current, usableWorld ? "player_gear_or_context" : "world_gone");
    playerPack.key = {};
    playerPack.body = 0;
    playerPackArea = 0;
    playerNozzles = {};
    playerPack.identity = {};
    playerPack.refused = playerPack.packProbed = playerPack.thrust = false;
    playerPack.packEvents = 0;
}

uintptr_t fittedPlayerPack(bool usableWorld, bool equipped, Key key, uint32_t area) {
    if (!usableWorld || !equipped || !hn::guard()) {
        retirePlayerPack(usableWorld);
        return 0;
    }
    const kja_calo::Key owner{key.host, key.actor, key.generation, key.epoch};
    // A door, a dialogue or a scene only moves the combat epoch on. Same wearer, same area, same body = same pack: take
    // the new epoch and keep the attachment (its revision is that epoch).
    if (playerPack.key.id && owner.epoch && playerPack.key.epoch != owner.epoch && playerPack.key.host == owner.host &&
        playerPack.key.id == owner.id && playerPack.key.generation == owner.generation && playerPackArea == area &&
        ch::current(playerPack)) {
        static unsigned kept = 0;
        if (++kept <= 6)
            log("JETKEEP46 pack kept actor=%08x epoch=%u->%u", owner.id, playerPack.key.epoch, owner.epoch);
        playerPack.key = owner;
        for (auto& record : playerPack.registry.rec)
            if (record.child) record.revision = owner.epoch;
    }
    if (!playerPack.key.same(owner) || playerPackArea != area || !ch::current(playerPack)) {
        retirePlayerPack(usableWorld);
        const auto body = mdjet13s1::body_now(key.actor);
        char model[33]{};
        const auto root = body ? hn::root(body) : kja_fpv01::Root{};
        if (!root.part || !hn::model_name(body, model)) return 0;
        const auto* mount = playerPackFit(model);
        playerPack.key = owner;
        playerPackArea = area;
        playerPack.body = body;
        playerPack.identity = root;
        playerSocket = "torsoupr_g";
        hc::TRS generic{};
        if (!mount) {
            hc::TRS chest{}, left{}, right{};
            for (const char* bone :
                 {"torsoupr_g", "chest_g", "spine2", "torso_g", "spine", "chest", "spine1", "spine_02", "spine_03"}) {
                if (!partPose(body, bone, chest)) continue;
                double width = .38;
                if ((partPose(body, "lbicep_g", left) && partPose(body, "rbicep_g", right)) ||
                    (partPose(body, "lcollar_g", left) && partPose(body, "rcollar_g", right))) {
                    width = std::hypot(std::hypot(left.p.x - right.p.x, left.p.y - right.p.y), left.p.z - right.p.z);
                    if (!std::isfinite(width)) continue;
                }
                width = std::clamp(width, .24, .80);
                generic = {{0, -(.045 + .33 * width), std::clamp(.38 * width, .10, .20)}, {1, 0, 0, 0}};
                playerSocket = bone;
                mount = &generic;
                break;
            }
        }
        if (!mount) {
            playerPack.refused = true;
            log("PLAYERJET mounted actor=%08x body=%s reason=no_torso_anchor", key.actor, model);
            return 0;
        }
        playerPack.mount = *mount;
    }
    if (playerPack.refused) return 0;
    hc::Socket socket{};
    socket.ok = true;
    socket.hook = playerSocket;
    socket.trs = playerPack.mount;
    // Keep the durable fitted visual attached. The external render pulse is the sole flight plume owner, so retain the
    // provider whose built-in thrust is off.
    if (!ch::bindPack(playerPack, socket, "hp151_bd_idle", "hp151_bd_thrust", false)) return 0;
    return playerPack.registry.rec[0].child;
}

void before_skin(uintptr_t gob) {
    // Checked only for the one attachment that belongs to this player.
    if (!playerPack.registry.owned(gob) || !party02_writes_allowed() || hn::context.faulted ||
        !ch::current(playerPack) || !playerPack.registry.mine(playerPack.body, gob) ||
        !ch::packScene(playerPack.body, gob))
        return;
    const auto scene = kja_script::read();
    if (scene.loading || scene.no_world || scene.fault) return;
    const bool placed = playerPack.io.placed(gob, playerPack.mount) ||
                        (playerPack.io.place(gob, playerPack.mount) && playerPack.io.placed(gob, playerPack.mount));
    if (placed && !playerPack.packSkinned) {
        playerPack.packSkinned = true;
        const auto& record = playerPack.registry.rec[0];
        ch::packEvent(playerPack, "pre_skin", "placed", record.model, record.hook, false);
    }
    auto& p = playerExhaust;
    if (GetCurrentThreadId() != game_thread || !placed || !p.serial || p.child != gob || p.area != playerPackArea ||
        !playerPack.key.same({p.key.host, p.key.actor, p.key.generation, p.key.epoch}))
        return;
    const auto now = ::hunterav162::clock(), frequency = kja::frequency();
    if (!fresh(p.stamp, now, frequency)) return;
    p.route = playerFittedNozzles(gob, p.at, p.axis);
    if (!p.route) return;
    blaster13n::hunter_jet_track50(1u, p.at, p.axis); // Every skin pass, so the flame is drawn at this frame's nozzles
    if (now < p.next) return;
    p.next = now + frequency / 30; // Was 20 a second
    blaster13n::hunter_jet_pulse(p.at, p.axis, p.key.actor ^ p.serial ^ uint32_t(now), bhgear02_host::hudThrust, 1u);
    if (!p.logged) {
        p.logged = true;
        log("JETTRAVEL243 player_exhaust host=%u actor=%08x epoch=%u serial=%u "
            "model=hp151_bd_idle route=%s left=%.3f,%.3f,%.3f right=%.3f,%.3f,%.3f",
            p.key.host, p.key.actor, p.key.epoch, p.serial, p.route, p.at[0].x, p.at[0].y, p.at[0].z, p.at[1].x,
            p.at[1].y, p.at[1].z);
    }
}

// Run after the ordinary root/attachment position and skeleton updates.
void capture_nozzles(uintptr_t gob, kja_vec3 renderedFeet) {
    if (!playerPack.packSkinned || !playerPack.registry.owned(gob) || !playerPack.registry.mine(playerPack.body, gob) ||
        !kja::finite(renderedFeet))
        return;
    Position at[2]{}, axis[2]{};
    if (!nozzles(gob, true, at, axis)) return;
    PlayerNozzles sample{};
    for (unsigned i = 0; i < 2; ++i) {
        const Position delta{at[i].x - renderedFeet.x, at[i].y - renderedFeet.y, at[i].z - renderedFeet.z};
        if (!finite(delta) || std::hypot(delta.x, delta.y) > .9f || delta.z < .35f || delta.z > 2.5f) return;
        sample.local[i] = delta;
        // The installed hp151 nozzle's native emitter exits along local +Z.
        sample.axis[i] = {-axis[i].x, -axis[i].y, -axis[i].z};
    }
    const auto& l = at[0];
    const auto& r = at[1];
    const float width = std::hypot(std::hypot(l.x - r.x, l.y - r.y), l.z - r.z);
    if (width < .23f || width > .31f) return;
    sample.key = playerPack.key;
    sample.area = playerPackArea;
    sample.stamp = ::hunterav162::clock();
    playerNozzles = sample;
}

void frame(bool usableWorld, bool world, bool playerAllowed, uint32_t actor, uint32_t area, uint32_t epoch,
           const kja_ja_block* peer) {
    if (GetCurrentThreadId() != game_thread) return;
    // Resolve audio files and initialize XAudio at the menu or during loading. On the first takeoff this took 393 ms
    // and the peer withdrew the flight lease.
    if (native_enabled && !bank.master && !usableWorld) {
        const auto start = GetTickCount64();
        const bool opened = bank.open();
        log("HUNTERAV234 prewarm ready=%d elapsed_ms=%llu", int(opened), GetTickCount64() - start);
    }
    auto& rt = kja_enemy::runtime;
    kja_fpmuzzle::Camera camera{};
    const bool ready = world && native_enabled && hostChannel.open(true);
    bool listener = ready && gunworld01::camera(1, 1, camera);
    if (listener) {
        eye = {float(camera.eye.x), float(camera.eye.y), float(camera.eye.z)};
        const auto length = std::hypot(camera.forward.x, camera.forward.y);
        if (length > 1.e-4) right = {float(camera.forward.y / length), float(-camera.forward.x / length), 0};
    }
    if (listener) bank.updateVolume();
    const auto now = ::hunterav162::clock(), frequency = kja::frequency();
    for (unsigned i = 0; i < slots; ++i) {
        auto& voice = voices[i];
        voice.slot = i;
        Key key{};
        uintptr_t gob = 0;
        bool eligible = false, typedPlayerPack = false, freshPlayerFeet = false, wearing = false;
        kja_vec3 feet{};
        const bool npc = i < npcSlots;
        uint32_t expectedArea = area;
        if (ready && npc) {
            auto& p = ch::packs[i];
            const auto& s = rt.slot[i];
            expectedArea = rt.area;
            key = {rt.out.host_epoch, s.grant.object_id, s.grant.generation, s.grant.owner_epoch};
            feet = s.feet;
            eligible = rt.in.requested && rt.in.action && rt.in.focus && !rt.in.paused && !rt.in.gui &&
                       !rt.in.scripted && rt.peer_fresh && rt.owner.slot[i].state == KJA_NPC_OWNED && s.active_echo &&
                       !s.transform_only && s.grant.hp > 0 && !kja_stun::held(s.effects.mask) &&
                       !(s.status.flags & (KJA_NPC_S_KNOCKDOWN | KJA_NPC_S_HELD)) && p.packReady &&
                       p.key.same({key.host, key.actor, key.generation, key.epoch}) && ch::current(p);
            if (eligible && p.registry.mine(p.body, p.registry.rec[0].child) &&
                ch::packScene(p.body, p.registry.rec[0].child))
                gob = p.registry.rec[0].child;
        } else if (!npc && (ready || (usableWorld && native_enabled))) {
            key = {GetCurrentProcessId(), actor, 1, epoch};
            feet = host.feet;
            bhgear02_host::Worn worn{};
            // Worn = on the back, also at a door, in a dialogue, a scene, a menu or a pause. Flying needs the live
            // world.
            wearing = actor && actor != 0x7f000000u && area && area != 0x7f000000u && bhgear02_host::enabled &&
                      !bhgear02_host::fault && bhgear02_host::sample(actor, area, worn, true) && worn.belt == 1;
            eligible = ready && playerAllowed && wearing;
            if (wearing)
                for (auto& a : mdjet13s1::actors) {
                    if (a.id == actor && a.area == area && mdjet13s1::current(a) &&
                        a.registry.mine(a.body, a.registry.rec[0].child) &&
                        ch::packScene(a.body, a.registry.rec[0].child)) {
                        gob = a.registry.rec[0].child;
                        break;
                    }
                }
        }
        Event event{};
        const bool matched = ready && hostChannel.read(i, event) && event.key == key &&
                             (!npc ? event.area == expectedArea : event.area == 0) && event.phase <= canceled;
        const bool allowed = eligible && matched && fresh(event.stamp, now, frequency);
        if (!npc) {
            const auto equippedPack =
                fittedPlayerPack(usableWorld, wearing && key.valid() && !gob && !fpv01_boundary(), key, area);
            if (equippedPack) {
                gob = equippedPack;
                typedPlayerPack = true;
            }
            const bool power = allowed && event.serial && event.phase == powered && typedPlayerPack;
            if (allowed && event.serial && event.phase == powered)
                kja_pose::jet_flight50 = now; // The body leans while the jet is lit
            auto& p = playerExhaust;
            if (!power || !(p.key == key) || p.area != area || p.child != gob || p.serial != event.serial) p = {};
            if (power) {
                p.key = key;
                p.area = area;
                p.serial = event.serial;
                p.child = gob;
                p.stamp = event.stamp;
            }
            freshPlayerFeet = allowed && peer && kja::valid_pose(*peer) && fresh(peer->qpc, now, frequency) &&
                              !(peer->flags & (KJA_JA_DEAD | KJA_JA_PAUSED | KJA_JA_FOLLOWING));
            if (freshPlayerFeet) feet = peer->feet_k2;
        }
        Position nozzle[2]{}, axis[2]{};
        const char* mountRoute = nullptr;
        if (npc) {
            const bool poweredNow = allowed && gob && event.serial && event.phase == powered && ch::packs[i].thrust;
            if (!poweredNow || voice.flightSerial != event.serial || !(voice.flightKey == key) ||
                voice.flightArea != expectedArea) {
                voice.attachedRoute = nullptr;
                voice.lastDraw = ~0u;
                voice.plumeAt = 0;
            }
            voice.flightKey = key;
            voice.flightArea = expectedArea;
            voice.flightStamp = poweredNow ? event.stamp : 0;
            voice.flightSerial = poweredNow ? event.serial : 0;
            if (allowed && voice.attachedRoute) {
                mountRoute = voice.attachedRoute;
                for (unsigned j = 0; j < 2; ++j) {
                    nozzle[j] = voice.attached[j];
                    axis[j] = voice.attachedAxis[j];
                }
            }
        }
        if (typedPlayerPack && playerExhaust.route) {
            mountRoute = playerExhaust.route;
            for (unsigned j = 0; j < 2; ++j) {
                nozzle[j] = playerExhaust.at[j];
                axis[j] = playerExhaust.axis[j];
            }
        }
        const bool mounted =
            allowed && (npc || typedPlayerPack ? mountRoute != nullptr : nozzles(gob, false, nozzle, axis));
        Position at{feet.x, feet.y, feet.z + .85f};
        if (mounted)
            at = {.5f * (nozzle[0].x + nozzle[1].x), .5f * (nozzle[0].y + nozzle[1].y),
                  .5f * (nozzle[0].z + nozzle[1].z)};
        if (allowed && event.serial && event.phase == powered &&
            (!(voice.mountKey == key) || voice.loggedMount != event.serial || voice.lastTwin != mounted)) {
            voice.lastTwin = mounted;
            voice.mountKey = key;
            voice.loggedMount = event.serial;
            log("HUNTERAV162 mount actor=%08x gen=%u epoch=%u serial=%u slot=%u twin=%d left=%.3f,%.3f,%.3f right=%.3f,%.3f,%.3f route=%s",
                key.actor, key.generation, key.epoch, event.serial, i, int(mounted), nozzle[0].x, nozzle[0].y,
                nozzle[0].z, nozzle[1].x, nozzle[1].y, nozzle[1].z,
                mountRoute ? mountRoute : (typedPlayerPack || npc ? "unavailable" : "legacy_player"));
        }
        // Let the native timed visual expire on a cut or area change. The ID is refreshed only while its owner, area,
        // pointer and short lease match.
        struct Heat {
            Key key{};
            uint32_t area = 0, id = 0, stamp = 0;
            uintptr_t instance = 0;
        };
        static Heat heat[slots]{};
        auto& lamp = heat[i];
        const DWORD tick = GetTickCount();
        if (allowed && mounted && event.serial && event.phase == powered && (npc || !fpv01_boundary())) {
            if (!(lamp.key == key) || lamp.area != expectedArea || tick - lamp.stamp >= 60) {
                const kja_vec3 pos{at.x, at.y, at.z - .06f};
                const auto obj = (lamp.key == key && lamp.area == expectedArea && tick - lamp.stamp < 150 && lamp.id)
                                     ? kja_vfx_native::projectile(lamp.id)
                                     : 0;
                if (obj && obj == lamp.instance) {
                    kja_vfx_native::position(obj, pos);
                    kja_vfx_native::at<uint32_t>(obj, 0x120) = 160;
                } else {
                    lamp.id =
                        0; // 355: jg361_heat.mdl (hand-built light model) crashes the engine loader at the first ignition (dump 01dd7fe8968515a4)
                    lamp.instance = lamp.id ? kja_vfx_native::projectile(lamp.id) : 0;
                }
                lamp.key = key;
                lamp.area = expectedArea;
                lamp.stamp = tick;
            }
        } else
            lamp = {};
        static Key ignitionOwner[slots]{};
        static uint32_t ignitionSerial[slots]{};
        if (allowed && mounted && event.serial && event.phase == powered && (npc || !fpv01_boundary()) &&
            (ignitionSerial[i] != event.serial || !(ignitionOwner[i] == key))) {
            ignitionSerial[i] = event.serial;
            ignitionOwner[i] = key;
            blaster13n::jet_ignite361(nozzle);
        }
        static uint32_t puffSerial[slots]{};
        static Key puffOwner[slots]{};
        if (allowed && event.serial && event.phase == landed && (npc || !fpv01_boundary()) &&
            (puffSerial[i] != event.serial || !(puffOwner[i] == key))) {
            puffSerial[i] = event.serial;
            puffOwner[i] = key;
            blaster13n::jet_landing361({feet.x, feet.y, feet.z + .06f});
        }
        voice.playback.sample(voice, key, matched ? event.serial : 0, event.phase, listener && allowed && (!npc || gob),
                              at);
        if (!npc) {
            if (!typedPlayerPack && allowed && mounted && event.serial && event.phase == powered)
                playerFx.update(nozzle, axis);
            else
                playerFx.clear(world);
        }
    }
}
} // namespace hunterav162_host

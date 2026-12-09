// JR01 game-thread presentation. Uses the same world camera and scoped GL state as FORCEVISIBLE139. The backend
// receives positions from VFX01 only.
namespace wristvis233_host {
using namespace kja_wristvis233;
using kja_fpmuzzle::V;
using kja_fpmuzzle::vec;
using kja_fpmuzzle::Camera;

Tracks tracks;
Media media;
bool admitted = false, draw_fault = false;
kja_int03_hud::Overlay previous = nullptr;
uint64_t qpc_hz = 0;
unsigned last_draw = ~0u;

inline V cross(V a, V b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline V unit(V v, V fallback = {0, 0, 1}) {
    const auto length = kja_fpmuzzle::length(v);
    return length > 1e-6 ? v * (1. / length) : fallback;
}

inline V right(V forward) {
    return unit(cross(forward, {0, 0, 1}), {1, 0, 0});
}

struct Audio {
    struct Voice {
        IXAudio2SourceVoice* source = nullptr;
        Key id{};
        V position{};
        Sound cue = launch_sound;
    };
    std::array<Voice, max_rockets + max_bursts> voices{};
    IXAudio2* engine = nullptr;
    IXAudio2MasteringVoice* mastering = nullptr;
    V eye{}, ear{1, 0, 0};
    uint64_t volume_stamp = 0;
    float volume = .75f;
    uint64_t retry_after = 0;
    bool listener = false;

    bool open() {
        if (mastering) return true;
        const auto now = GetTickCount64();
        if (now < retry_after) return false;
        retry_after = now + 5000;
        const auto dll = LoadLibraryExW(L"xaudio2_9.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        using Create = HRESULT(WINAPI*)(IXAudio2**, UINT32, XAUDIO2_PROCESSOR);
        const auto create = dll ? reinterpret_cast<Create>(GetProcAddress(dll, "XAudio2Create")) : nullptr;
        if (create && SUCCEEDED(create(&engine, 0, XAUDIO2_DEFAULT_PROCESSOR)) &&
            SUCCEEDED(
                engine->CreateMasteringVoice(&mastering, 2, rate, 0, nullptr, nullptr, AudioCategory_GameEffects))) {
            XAUDIO2_VOICE_DETAILS details{};
            mastering->GetVoiceDetails(&details);
            log("WRISTAUDIO247 route=host_xaudio2 pcm_hz=%u master_hz=%u channels=%u", rate, details.InputSampleRate,
                details.InputChannels);
            return true;
        }
        if (engine) {
            engine->Release();
            engine = nullptr;
        }
        if (dll) FreeLibrary(dll);
        log("WRISTVIS233 audio_device_unavailable");
        return false;
    }

    static void stop(Voice& v) {
        if (v.source) v.source->DestroyVoice();
        v = {};
    }

    void reset() {
        for (auto& v : voices) stop(v);
        listener = false;
    }

    void stop_loop(const Key& id) {
        for (auto& v : voices)
            if (v.source && v.cue == flight_loop && v.id == id) stop(v);
    }

    HRESULT pan(Voice& v) {
        float gains[2] = {volume * .5f, volume * .5f};
        if (listener) {
            const auto p = v.position - eye;
            const double distance = kja_fpmuzzle::length(p);
            const double pan = std::clamp(kja_fpmuzzle::dot(unit(p, {}), ear), -1., 1.);
            const double gain = volume * std::max(0., 1. - distance / 32.);
            gains[0] = float(gain * std::sqrt(.5 * (1. - pan)));
            gains[1] = float(gain * std::sqrt(.5 * (1. + pan)));
        }
        return v.source->SetOutputMatrix(mastering, 1, 2, gains);
    }

    void update(const Camera* camera = nullptr) {
        if (camera) {
            eye = camera->eye;
            ear = right(camera->forward);
            listener = true;
        }
        const auto now = GetTickCount64();
        if (mastering && now >= volume_stamp) {
            volume_stamp = now + 1000;
            const auto v = GetPrivateProfileIntW(L"Sound Options", L"Sound Effects Volume", 75, game_ini);
            volume = .01f * float(std::min(100u, v));
        }
        for (auto& v : voices) {
            if (!v.source) continue;
            if (v.cue == flight_loop) {
                auto* flight = tracks.find(v.id);
                if (!flight) {
                    stop(v);
                    continue;
                }
                v.position = vec(flight->recent().position);
            } else {
                XAUDIO2_VOICE_STATE state{};
                v.source->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
                if (!state.BuffersQueued) {
                    stop(v);
                    continue;
                }
            }
            pan(v);
        }
    }

    bool play(const Key& id, V position, Sound cue) {
        if (!open()) return false;
        update();
        for (auto& v : voices) {
            if (v.source) continue;
            const WAVEFORMATEX format{WAVE_FORMAT_PCM, 1, rate, rate * 2, 2, 16, 0};
            // XAudio2 can round the mastering rate (22050 to 22100 Hz on this host). Allow sample-rate conversion while
            // keeping per-voice pitch control disabled.
            HRESULT hr = engine->CreateSourceVoice(&v.source, &format, XAUDIO2_VOICE_NOPITCH);
            if (FAILED(hr)) {
                log("WRISTAUDIO247 missile=%u cue=%u stage=create hr=0x%08lx", id.projectile, unsigned(cue),
                    static_cast<unsigned long>(hr));
                return false;
            }
            v.id = id;
            v.position = position;
            v.cue = cue;
            const auto& pcm = media.sounds[cue];
            XAUDIO2_BUFFER buffer{};
            buffer.Flags = XAUDIO2_END_OF_STREAM;
            buffer.AudioBytes = UINT32(pcm.size());
            buffer.pAudioData = pcm.data();
            if (cue == flight_loop) buffer.LoopCount = XAUDIO2_LOOP_INFINITE;
            const char* stage = "matrix";
            hr = pan(v);
            if (SUCCEEDED(hr)) {
                stage = "submit";
                hr = v.source->SubmitSourceBuffer(&buffer);
            }
            if (SUCCEEDED(hr)) {
                stage = "start";
                hr = v.source->Start();
            }
            if (SUCCEEDED(hr)) return true;
            log("WRISTAUDIO247 missile=%u cue=%u stage=%s hr=0x%08lx", id.projectile, unsigned(cue), stage,
                static_cast<unsigned long>(hr));
            stop(v);
            return false;
        }
        log("WRISTAUDIO247 missile=%u cue=%u stage=pool_full", id.projectile, unsigned(cue));
        return false;
    }
} audio;

inline bool ready() {
    return admitted && !draw_fault && GetCurrentThreadId() == game_thread && forcevisible139_host::live();
}

inline void reset(bool stream_changed) {
    tracks.reset(stream_changed);
    audio.reset();
}

inline void maintain() {
    tracks.expire(GetTickCount64());
    audio.update();
}

inline void event(const kja_vfx_event& e) {
    if (!ready() || !qpc_hz) return;
    const auto qpc = kja_vfx::clock();
    if (!e.qpc || e.qpc > qpc || qpc - e.qpc > qpc_hz * flight_ms / 1000) return;
    const auto now = GetTickCount64();
    const auto latency = (qpc - e.qpc) * 1000 / qpc_hz;
    if (latency > now || !tracks.accept(e, now - latency, now)) return;
    const auto id = key(e);
    bool sound = false;
    if (e.kind == KJA_VFX_FIRE) {
        sound = audio.play(id, vec(e.position), launch_sound);
        const bool loop = audio.play(id, vec(e.position), flight_loop);
        log("WRISTVIS233 loop missile=%u started=%d", id.projectile, int(loop));
    } else if (e.kind == KJA_VFX_IMPACT || e.kind == KJA_VFX_END) {
        audio.stop_loop(id);
        if (e.kind == KJA_VFX_IMPACT) sound = audio.play(id, vec(e.position), blast_sound);
    }
    if (e.kind != KJA_VFX_MOVE)
        log("WRISTVIS233 event=%u session=%llu epoch=%u missile=%u actor=%08x gen=%u lease=%u cue=%u peer_ms=%u pos=%.3f,%.3f,%.3f vel=%.3f,%.3f,%.3f sound=%d",
            e.kind, static_cast<unsigned long long>(vfx01.session), e.epoch, id.projectile, id.actor, id.generation,
            id.lease, id.cue, e.sim_ms, e.position.x, e.position.y, e.position.z, e.velocity.x, e.velocity.y,
            e.velocity.z, int(sound));
}

struct Textures {
    HGLRC context = nullptr;
    std::array<GLuint, texture_count> id{};

    bool prepare() {
        const auto current = wglGetCurrentContext();
        if (current == context && glIsTexture(id.front())) return true;
        context = current;
        id = {};
        glGenTextures(GLsizei(id.size()), id.data());
        for (unsigned i = 0; i < id.size(); ++i) {
            if (!id[i]) return false;
            const auto& image = media.images[i];
            glBindTexture(GL_TEXTURE_2D, id[i]);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812f);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812f);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, GLsizei(image.w), GLsizei(image.h), 0, GL_RGBA, GL_UNSIGNED_BYTE,
                         image.rgba.data());
        }
        return true;
    }
} textures;

inline void vert(V v) {
    glVertex3d(v.x, v.y, v.z);
}

inline void mesh(const Flight& flight) {
    constexpr double to_metres = 1. / 36.;
    const auto& sample = flight.recent();
    const auto forward = unit(vec(flight.moving_velocity));
    // Use the stock zero-roll basis (up projection) and quarter degree/ms spin.
    const auto side = right(forward) * -1.;
    const auto vertical = cross(forward, side);
    const auto spin = (flight.moving_sim_ms % 1440u) * (3.141592653589793 / 720.);
    const auto y = side * std::cos(spin) + vertical * std::sin(spin);
    const auto z = cross(forward, y);
    const auto origin = vec(sample.position);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glBindTexture(GL_TEXTURE_2D, textures.id[skin]);
    glColor4f(1, 1, 1, 1);
    glBegin(GL_TRIANGLES);
    for (const auto& v : media.mesh) {
        glTexCoord2f(v.s, v.t);
        vert(origin + (forward * v.x + y * v.y + z * v.z) * to_metres);
    }
    glEnd();
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
}

inline void quad(unsigned image, const V (&p)[4], float alpha, bool additive) {
    glBindTexture(GL_TEXTURE_2D, textures.id[image]);
    glBlendFunc(GL_SRC_ALPHA, additive ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1, 1, 1, alpha);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0);
    vert(p[0]);
    glTexCoord2f(1, 0);
    vert(p[1]);
    glTexCoord2f(1, 1);
    vert(p[2]);
    glTexCoord2f(0, 1);
    vert(p[3]);
    glEnd();
}

inline void card(const Camera& c, unsigned image, V origin, double radius, float alpha, bool additive) {
    const auto x = right(c.forward) * radius;
    const auto y = cross(x, c.forward);
    quad(image, {origin - x + y, origin + x + y, origin + x - y, origin - x - y}, alpha, additive);
}

inline void tail(const Camera& c, unsigned image, V a, V b, double radius, float alpha, bool additive) {
    const auto side = unit(cross(b - a, c.eye - (a + b) * .5), right(c.forward)) * radius;
    quad(image, {a - side, a + side, b + side, b - side}, alpha, additive);
}

inline void trail(const Camera& c, const Flight& flight, uint64_t now) {
    if (!flight.moving_now()) return;
    const auto& sample = flight.recent();
    const auto head = vec(sample.position);
    const auto forward = unit(vec(sample.velocity));
    const auto nozzle = head - forward * (8. / 36.);
    tail(c, jet, nozzle, nozzle - forward * .74, .085, .78f, true);
    card(c, flare, nozzle, .29, .31f, true);
    card(c, fire2 + (flight.sim_ms / 17u) % 3u, nozzle - forward * .14, .10, .60f, true);
    for (size_t i = flight.count; i > 1; --i) {
        const auto& older = flight.recent(i - 1);
        const auto& newer = flight.recent(i - 2);
        const auto age = now - older.stamp;
        if (age >= trail_ms) continue;
        const double t = double(age) / trail_ms;
        const auto a = vec(older.position) - unit(vec(older.velocity)) * .30;
        const auto b = vec(newer.position) - unit(vec(newer.velocity)) * .30;
        if (kja_fpmuzzle::length(b - a) > .005) tail(c, smoke, b, a, .045 + .18 * t, float(.34 * (1. - t)), false);
        card(c, smoke, a, .07 + .15 * t, float(.45 * (1. - t)), false);
    }
}

inline void burst(const Camera& c, const Burst& b, uint64_t now) {
    const auto age = now - b.born;
    const auto p = vec(b.position);
    const auto forward = unit(vec(b.direction));
    if (b.kind == KJA_VFX_FIRE) {
        const float alpha = float(1. - double(age) / muzzle_ms);
        tail(c, muzzle1, p, p + forward * .64, .15, alpha, true);
        card(c, muzzle2, p + forward * .12, .23, alpha, true);
        return;
    }
    const auto centre = p + forward * .16;
    const double frame_time = double(age) * .009; // slower_rocket_explosion shader
    const unsigned image = unsigned(frame_time);
    if (image < 7) {
        const auto mix = float(frame_time - image);
        const double radius = .30 + std::min(1.10, double(age) * .003);
        card(c, blast1 + image, centre, radius, 1.f - mix, true);
        if (image < 6) card(c, blast1 + image + 1, centre, radius, mix, true);
    }
    if (age >= 160) {
        const double fade = 1. - double(age) / impact_ms;
        const auto rise = V{0, 0, .5} * (1. - fade);
        card(c, steam, centre + rise, .65 + .50 * (1. - fade), float(.55 * fade), true);
    }
}

// The station never logged host_mesh / host_burst / render_fault for an accepted rocket, so each silent refusal on the
// draw path logs once per reason, only while a flight or burst is waiting to be drawn.
unsigned refused63 = 0;
inline bool pending63() {
    for (const auto& flight : tracks.flights)
        if (flight.count) return true;
    for (const auto& b : tracks.bursts)
        if (b.kind) return true;
    return false;
}
inline void refuse63(unsigned bit, const char* why, int a = 0, int b = 0) {
    if (refused63 & bit) return;
    refused63 |= bit;
    log("WRISTFIX63 draw_refused why=%s a=%d b=%d pending=%d", why, a, b, int(pending63()));
}
inline void gate63() {
    if (!admitted || !pending63()) return;
    if (draw_fault)
        refuse63(1u, "draw_fault");
    else if (GetCurrentThreadId() != game_thread)
        refuse63(2u, "thread");
    else if (!forcevisible139_host::live())
        refuse63(4u, "forcevisible139_not_live");
    else if (!vfx01.wasActive)
        refuse63(8u, "vfx01_inactive");
    else if (last_draw != frame && !wglGetCurrentContext())
        refuse63(16u, "no_gl_context");
}

inline bool render() {
    GLint vp[4]{}, depth = 0, buffer = 0, fbo = 0;
    glGetIntegerv(GL_VIEWPORT, vp);
    glGetIntegerv(GL_DRAW_BUFFER, &buffer);
    glGetIntegerv(GL_DEPTH_BITS, &depth);
    if (kja_sabervfx05_gl::proc("glBindFramebuffer") || kja_sabervfx05_gl::proc("glBindFramebufferEXT"))
        glGetIntegerv(0x8ca6, &fbo);
    Camera camera{};
    if (fbo) {
        refuse63(32u, "framebuffer_bound", fbo);
        return false;
    } // Same gate, one reason per line
    if (depth <= 0) {
        refuse63(64u, "no_depth_bits", depth);
        return false;
    }
    if (buffer != GL_BACK && buffer != GL_BACK_LEFT) {
        refuse63(128u, "draw_buffer", buffer);
        return false;
    }
    if (vp[2] < 320 || vp[3] < 240) {
        refuse63(256u, "viewport", vp[2], vp[3]);
        return false;
    }
    if (!gunworld01::camera(vp[2], vp[3], camera)) {
        refuse63(512u, "camera", vp[2], vp[3]);
        return false;
    }
    audio.update(&camera);
    bool submitted = false;
    const auto now = GetTickCount64();
    tracks.expire(now);
    kja_sabervfx05_gl::render(camera, [&](auto&) {
        if (!textures.prepare()) {
            refuse63(1024u, "textures");
            return;
        }
        glEnable(GL_TEXTURE_2D);
        for (auto& flight : tracks.flights) {
            if (!flight.count) continue;
            mesh(flight);
            if (!flight.drawn)
                log("WRISTVIS233 host_mesh missile=%u cue=%u triangles=%u viewport=%dx%d depth=%d",
                    flight.id.projectile, flight.id.cue, triangle_count, vp[2], vp[3], depth);
            flight.drawn = true;
        }
        for (const auto& flight : tracks.flights)
            if (flight.count) trail(camera, flight, now);
        for (auto& b : tracks.bursts) {
            if (!b.kind) continue;
            burst(camera, b, now);
            if (!b.drawn)
                log("WRISTVIS233 host_burst event=%u missile=%u cue=%u viewport=%dx%d", b.kind, b.id.projectile,
                    b.id.cue, vp[2], vp[3]);
            b.drawn = true;
        }
        submitted = true;
    });
    if (!submitted) refuse63(2048u, "sabervfx05_render_skipped");
    return submitted;
}

inline bool draw_seh() {
    __try {
        if (render()) last_draw = frame;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline void overlay(uintptr_t mi, float dt) {
    if (ready() && vfx01.wasActive && last_draw != frame && wglGetCurrentContext()) {
        tracks.expire(GetTickCount64());
        bool visible = false;
        for (const auto& flight : tracks.flights) visible |= flight.count != 0;
        for (const auto& b : tracks.bursts) visible |= b.kind != 0;
        if (visible && !draw_seh()) {
            draw_fault = true;
            reset(false);
            log("WRISTVIS233 render_fault");
        }
    } else
        gate63(); // Say why a waiting flight is not drawn
    if (previous) previous(mi, dt);
}

inline bool load_media() {
    wchar_t executable[MAX_PATH]{};
    const auto n = GetModuleFileNameW(nullptr, executable, MAX_PATH);
    if (!n || n >= MAX_PATH) return false;
    auto* slash = wcsrchr(executable, L'\\');
    if (!slash) return false;
    slash[1] = 0;
    const auto path = std::wstring(executable) + L"patches\\kja_wrist_primary_v001.bin";
    FILE* file = nullptr;
    if (_wfopen_s(&file, path.c_str(), L"rb") || !file) return false;
    const bool valid = media.read(file);
    fclose(file);
    return valid;
}

inline void configure(const wchar_t* ini) {
    if (!GetPrivateProfileIntW(L"kja", L"wristvis233", 0, ini)) return;
    LARGE_INTEGER frequency{};
    if (QueryPerformanceFrequency(&frequency)) qpc_hz = frequency.QuadPart;
    admitted = qpc_hz && load_media();
    log("WRISTVIS233 bank=%s route=host_world", admitted ? "ready" : "missing_or_invalid");
    if (!admitted) return;
    vfx01.wrist_ready = ready;
    vfx01.wrist_event = event;
    vfx01.wrist_reset = reset;
    vfx01.wrist_maintain = maintain;
    previous = kja_hud02::runtime.overlay;
    kja_hud02::runtime.overlay = overlay;
}
}

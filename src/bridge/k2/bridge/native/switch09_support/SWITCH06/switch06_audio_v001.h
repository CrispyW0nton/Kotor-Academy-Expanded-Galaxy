#pragma once
#include <windows.h>
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <endpointvolume.h>
#include <vector>
namespace switch06::audio {
template <class T> struct Com {
    T* p = nullptr;
    ~Com() {
        if (p) p->Release();
    }
    T** out() { return &p; }
};
// E1 owns a disposable hidden process. This fence never restores/unmutes on failure or destruction. EXP2 uses its
// separate snapshot/restore adapter and is deliberately not bound to E1.
inline bool mute_and_verify_own_sessions() {
    Com<IMMDeviceEnumerator> devices;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
                                __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(devices.out()))))
        return false;
    Com<IMMDeviceCollection> endpoints;
    if (FAILED(devices.p->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, endpoints.out()))) return false;
    UINT n = 0;
    if (FAILED(endpoints.p->GetCount(&n))) return false;
    for (UINT i = 0; i < n; ++i) {
        Com<IMMDevice> endpoint;
        Com<IAudioSessionManager2> manager;
        Com<IAudioSessionEnumerator> sessions;
        if (FAILED(endpoints.p->Item(i, endpoint.out())) ||
            FAILED(endpoint.p->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr,
                                        reinterpret_cast<void**>(manager.out()))) ||
            FAILED(manager.p->GetSessionEnumerator(sessions.out())))
            return false;
        int count = 0;
        if (FAILED(sessions.p->GetCount(&count))) return false;
        for (int j = 0; j < count; ++j) {
            Com<IAudioSessionControl> control;
            Com<IAudioSessionControl2> identity;
            Com<ISimpleAudioVolume> volume;
            if (FAILED(sessions.p->GetSession(j, control.out())) ||
                FAILED(control.p->QueryInterface(__uuidof(IAudioSessionControl2),
                                                 reinterpret_cast<void**>(identity.out()))))
                return false;
            DWORD pid = 0;
            if (FAILED(identity.p->GetProcessId(&pid))) return false;
            if (pid != GetCurrentProcessId()) continue;
            if (FAILED(
                    control.p->QueryInterface(__uuidof(ISimpleAudioVolume), reinterpret_cast<void**>(volume.out()))) ||
                FAILED(volume.p->SetMute(TRUE, nullptr)))
                return false;
            BOOL muted = FALSE;
            if (FAILED(volume.p->GetMute(&muted)) || !muted) return false;
        }
    }
    return true;
}
}

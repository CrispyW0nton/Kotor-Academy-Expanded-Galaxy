#pragma once
// The stock peer exposes narrow cvar strings. Explicit cvars keep that ABI.
// Resolve its portable defaults with wide Windows APIs for Unicode installs.
#ifdef KJA_PATH347_IMPLEMENTATION
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cwchar>
namespace kja_paths347 {
template<class Fn> Fn api(const char* module, const char* name) {
    HMODULE handle{};
    return GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,module,&handle)
        ? reinterpret_cast<Fn>(GetProcAddress(handle,name)) : nullptr;
}
inline bool path(wchar_t (&out)[MAX_PATH], const wchar_t* leaf, bool host) {
    static auto filename=api<decltype(&GetModuleFileNameW)>("kernel32.dll","GetModuleFileNameW");
    HMODULE self{};
    if (!filename || !GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT |
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,reinterpret_cast<LPCSTR>(&path),&self)) return false;
    const DWORD size=filename(self,out,MAX_PATH);
    if (!size || size>=MAX_PATH) return false;
    size_t end=size;
    while (end && out[end-1]!=L'\\') --end;
    if (!end) return false;
    // Base may be under either the JA root or the user's JA home.
    const bool base=end>=5 && (out[end-5]|32)==L'b' && (out[end-4]|32)==L'a' &&
        (out[end-3]|32)==L's' && (out[end-2]|32)==L'e' && (end==5 || out[end-6]==L'\\');
    const wchar_t* prefix=host ? (base ? L"..\\..\\game\\" : L"..\\game\\") : L"";
    while (*prefix && end<MAX_PATH-1) out[end++]=*prefix++;
    while (*leaf && end<MAX_PATH-1) out[end++]=*leaf++;
    out[end]=0;
    return !*prefix && !*leaf;
}
}
int KJA_PeerOption347(const char* override_path, const wchar_t* leaf, const char* key, int fallback) {
    if (override_path && *override_path) return GetPrivateProfileIntA("kja",key,fallback,override_path);
    static auto get=kja_paths347::api<decltype(&GetPrivateProfileIntW)>("kernel32.dll","GetPrivateProfileIntW");
    wchar_t absolute[MAX_PATH]{}, name[64]{}; size_t i=0;
    for (; key[i] && i+1<sizeof(name)/sizeof(*name); ++i) name[i]=static_cast<unsigned char>(key[i]);
    return get && !key[i] && kja_paths347::path(absolute,leaf,true) ?
        get(L"kja",name,fallback,absolute) : fallback;
}
bool KJA_EntityAscii347(char (&ascii)[260]) {
    wchar_t file[MAX_PATH]{};
    if (!kja_paths347::path(file,L"nofreeentities.txt",false)) return false;
    for (size_t i=0; file[i]; ++i) {
        if (file[i]>127) return false;
        ascii[i]=static_cast<char>(file[i]);
    }
    return true;
}
FILE* KJA_EntityDump347() {
    wchar_t file[MAX_PATH]{};
    using Open=FILE* (__cdecl*)(const wchar_t*,const wchar_t*);
    static auto open=kja_paths347::api<Open>("ucrtbase.dll","_wfopen");
    return open && kja_paths347::path(file,L"nofreeentities.txt",false) ? open(file,L"w") : nullptr;
}
#else
#include <cstdio>
int KJA_PeerOption347(const char* override_path,const wchar_t* leaf,const char* key,int fallback);
bool KJA_EntityAscii347(char (&out)[260]);
FILE* KJA_EntityDump347();
#endif


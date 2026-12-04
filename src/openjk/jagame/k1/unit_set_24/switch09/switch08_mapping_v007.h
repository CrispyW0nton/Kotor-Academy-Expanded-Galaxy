#pragma once
#if defined(__cplusplus)
// Force-include in BRIDGE and every JA translation unit for the candidate only.
// No existing shared wire layout/reserved byte is changed. The old generation's
// process and bridge views must be gone before a new namespace can be selected.
#include <windows.h>
#include <array>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <utility>
#include <cwchar>
#include <string>
#include <functional>

namespace switch08 { namespace ipc {
struct LastError {DWORD value=0;bool active=false;~LastError(){if(active)SetLastError(value);}};
struct Spec { bool valid=false,create=false,wide=false;DWORD protect=0,high=0,low=0,access=0;std::string name;std::wstring wname; };
struct Opened {HANDLE handle=nullptr;Spec spec;};
struct Slot {
    void* handle_slot=nullptr;void* view_slot=nullptr;
    HANDLE (*get_handle)(void*)=nullptr;const void* (*get_view)(void*)=nullptr;
    void (*clear_handle)(void*)=nullptr;void (*clear_view)(void*)=nullptr;
    const char* owner=nullptr;
    std::function<bool()> initialize;
    Spec spec;DWORD access=0,high=0,low=0;SIZE_T bytes=0;bool released=false;
    void (*set_handle)(void*,HANDLE)=nullptr;void (*set_view)(void*,void*)=nullptr;
};
// SWITCH10: C++14 template static members retain one registry per linked module.
// Do not use TU-local statics: all units must release the same tracked views.
template<class Tag=void> struct RegistryStorage {
    static std::array<Opened,256> opened;
    static SRWLOCK lock;
    static std::array<Slot,128> slots;
    static bool overflow;
};
template<class Tag> std::array<Opened,256> RegistryStorage<Tag>::opened{};
template<class Tag> SRWLOCK RegistryStorage<Tag>::lock=SRWLOCK_INIT;
template<class Tag> std::array<Slot,128> RegistryStorage<Tag>::slots{};
template<class Tag> bool RegistryStorage<Tag>::overflow=false;
inline std::array<Opened,256>& opened(){return RegistryStorage<>::opened;}
inline SRWLOCK& lock(){return RegistryStorage<>::lock;}
inline std::array<Slot,128>& slots(){return RegistryStorage<>::slots;}
inline bool& overflow(){return RegistryStorage<>::overflow;}
inline unsigned count(){unsigned n=0;for(auto& s:slots())if(s.handle_slot&&(s.get_handle(s.handle_slot)||s.get_view(s.view_slot)))++n;return n;}
template<class T>inline void bind(HANDLE& handle,T*& view,const char* owner){
    if(!handle||!view)return;
    AcquireSRWLockExclusive(&lock());
    for(auto& s:slots())if(s.handle_slot==&handle&&s.view_slot==&view){ReleaseSRWLockExclusive(&lock());return;}
    for(auto& s:slots())if(!s.handle_slot){
        s.handle_slot=&handle;s.view_slot=&view;
        s.get_handle=
            +[](void* p)->HANDLE{return *static_cast<HANDLE*>(p);};
        s.get_view=+[](void* p)->const void*{return *static_cast<T**>(p);};
        s.clear_handle=+[](void* p){*static_cast<HANDLE*>(p)=nullptr;};
        s.clear_view=+[](void* p){*static_cast<T**>(p)=nullptr;};s.owner=owner;
        s.set_handle=+[](void* p,HANDLE h){*static_cast<HANDLE*>(p)=h;};
        s.set_view=+[](void* p,void* v){*static_cast<T**>(p)=static_cast<T*>(v);};
        ReleaseSRWLockExclusive(&lock());return;
    }
    overflow()=true;ReleaseSRWLockExclusive(&lock());
}
inline BOOL WINAPI unmap(const void* view){
    const BOOL ok=::UnmapViewOfFile(view);if(!ok)return ok;
    AcquireSRWLockExclusive(&lock());
    for(auto& s:slots())if(s.handle_slot&&s.get_view(s.view_slot)==view){
        s.clear_view(s.view_slot);if(!s.get_handle(s.handle_slot))s={};
    }
    ReleaseSRWLockExclusive(&lock());return ok;
}
inline BOOL WINAPI close(HANDLE handle){
    const BOOL ok=::CloseHandle(handle);if(!ok)return ok;
    AcquireSRWLockExclusive(&lock());
    for(auto& s:slots())if(s.handle_slot&&s.get_handle(s.handle_slot)==handle){
        s.clear_handle(s.handle_slot);if(!s.get_view(s.view_slot))s={};
    }
    for(auto& o:opened())if(o.handle==handle)o={};
    ReleaseSRWLockExclusive(&lock());return ok;
}
inline bool release_all(bool workers_joined,bool peer_handle_signalled){
    if(!workers_joined||!peer_handle_signalled)return false;
    AcquireSRWLockExclusive(&lock());bool ok=!overflow();
    for(auto& s:slots())if(s.handle_slot){
        const auto p=s.get_view(s.view_slot);const auto h=s.get_handle(s.handle_slot);
        if(p){if(!::UnmapViewOfFile(p)){ok=false;continue;}s.clear_view(s.view_slot);}
        if(h){if(!::CloseHandle(h)){ok=false;continue;}s.clear_handle(s.handle_slot);}
        if(!s.spec.valid)ok=false;
        s.released=true;for(auto& o:opened())if(o.handle==h)o={};
    }
    ok=ok&&count()==0;ReleaseSRWLockExclusive(&lock());return ok;
}
inline bool known_mapping(const char* name){
    return name&&!std::strncmp(name,"Local\\",6)&&(std::strstr(name,"KotorJABridge")||!std::strncmp(name,"Local\\KJA.holster13s1.v1",24));
}
inline bool suffix(std::string& out){
    char text[80]{};const auto n=GetEnvironmentVariableA("KJA_SWITCH08_NAMESPACE",text,sizeof(text));
    if(!n){out.clear();return true;}if(n>=sizeof(text)||std::strncmp(text,"SW08_",5))return false;
    for(DWORD i=0;i<n;++i)if(!((text[i]>='0'&&text[i]<='9')||(text[i]>='A'&&text[i]<='Z')||
        (text[i]>='a'&&text[i]<='z')||text[i]=='_'))return false;
    out.assign(text,n);return true;
}
inline bool renamed(const char* input,std::string& out){
    if(!input)return true;out=input;if(!known_mapping(input))return true;
    std::string tail;if(!suffix(tail))return false;if(!tail.empty())out+='.'+tail;
    return out.size()<512;
}
inline bool renamed(const wchar_t* input,std::wstring& out){
    if(!input)return true;out=input;std::string narrow;
    for(auto p=input;*p;++p){if(*p>127)return true;narrow+=char(*p);}
    std::string name;if(!renamed(narrow.c_str(),name))return false;out.assign(name.begin(),name.end());return true;
}
inline void remember(HANDLE h,Spec spec){
    if(!h||!spec.valid)return;const auto error=GetLastError();AcquireSRWLockExclusive(&lock());
    for(auto& o:opened())if(!o.handle){o.handle=h;o.spec=std::move(spec);ReleaseSRWLockExclusive(&lock());SetLastError(error);return;}
    overflow()=true;ReleaseSRWLockExclusive(&lock());SetLastError(error);
}
template<class T>inline void adopt(HANDLE& h,T*& p,DWORD access,DWORD high,DWORD low,SIZE_T bytes,const char* owner,std::function<bool()> initialize={}){
    bind(h,p,owner);AcquireSRWLockExclusive(&lock());
    for(auto& s:slots())if(s.handle_slot==&h&&s.view_slot==&p){for(auto& o:opened())if(o.handle==h)s.spec=o.spec;
        s.access=access;s.high=high;s.low=low;s.bytes=bytes;s.released=false;if(initialize)s.initialize=std::move(initialize);}ReleaseSRWLockExclusive(&lock());
}
template<class T>inline LPVOID map_slot(HANDLE& h,T*& p,DWORD access,DWORD high,DWORD low,SIZE_T bytes,const char* owner,std::function<bool()> initialize={}){
    void* result=::MapViewOfFile(h,access,high,low,bytes);if(!result)return nullptr;
    const auto error=GetLastError();p=static_cast<T*>(result);bind(h,p,owner);AcquireSRWLockExclusive(&lock());
    for(auto& s:slots())if(s.handle_slot==&h&&s.view_slot==&p){
        for(auto& o:opened())if(o.handle==h)s.spec=o.spec;
        s.access=access;s.high=high;s.low=low;s.bytes=bytes;s.released=false;if(initialize)s.initialize=std::move(initialize);
    }
    ReleaseSRWLockExclusive(&lock());SetLastError(error);return result;
}
inline HANDLE WINAPI create_a(HANDLE file,LPSECURITY_ATTRIBUTES security,DWORD protect,DWORD high,DWORD low,LPCSTR name){
    LastError preserve;
    std::string actual;if(!renamed(name,actual)){SetLastError(ERROR_INVALID_NAME);return nullptr;}
    auto h=::CreateFileMappingA(file,security,protect,high,low,name?actual.c_str():nullptr);preserve.value=GetLastError();preserve.active=true;
    Spec s;s.valid=file==INVALID_HANDLE_VALUE&&known_mapping(name);s.create=true;s.protect=protect;s.high=high;s.low=low;if(name)s.name=name;remember(h,std::move(s));return h;
}
inline HANDLE WINAPI create_w(HANDLE file,LPSECURITY_ATTRIBUTES security,DWORD protect,DWORD high,DWORD low,LPCWSTR name){
    LastError preserve;
    std::wstring actual;if(!renamed(name,actual)){SetLastError(ERROR_INVALID_NAME);return nullptr;}
    auto h=::CreateFileMappingW(file,security,protect,high,low,name?actual.c_str():nullptr);preserve.value=GetLastError();preserve.active=true;
    std::string narrow;if(name)for(auto p=name;*p&&*p<128;++p)narrow+=char(*p);
    Spec s;s.valid=file==INVALID_HANDLE_VALUE&&known_mapping(narrow.c_str());s.create=true;s.wide=true;s.protect=protect;s.high=high;s.low=low;if(name)s.wname=name;remember(h,std::move(s));return h;
}
inline HANDLE WINAPI open_a(DWORD access,BOOL inherit,LPCSTR name){
    LastError preserve;
    std::string actual;if(!renamed(name,actual)){SetLastError(ERROR_INVALID_NAME);return nullptr;}
    auto h=::OpenFileMappingA(access,inherit,name?actual.c_str():nullptr);preserve.value=GetLastError();preserve.active=true;
    Spec s;s.valid=name!=nullptr;s.access=access;if(name)s.name=name;remember(h,std::move(s));return h;
}
inline HANDLE WINAPI open_w(DWORD access,BOOL inherit,LPCWSTR name){
    LastError preserve;
    std::wstring actual;if(!renamed(name,actual)){SetLastError(ERROR_INVALID_NAME);return nullptr;}
    auto h=::OpenFileMappingW(access,inherit,name?actual.c_str():nullptr);preserve.value=GetLastError();preserve.active=true;
    std::string narrow;if(name)for(auto p=name;*p&&*p<128;++p)narrow+=char(*p);
    Spec s;s.valid=name!=nullptr;s.wide=true;s.access=access;if(name)s.wname=name;remember(h,std::move(s));return h;
}
inline bool reopen(bool writers){
    bool ok=!overflow();
    // UI thread only, after all workers joined. API wrappers may take the registry lock().
    for(auto& s:slots())if(s.handle_slot&&s.released&&s.spec.create==writers){
        if(s.initialize){auto initialize=s.initialize;if(!initialize()||!s.get_handle(s.handle_slot)||!s.get_view(s.view_slot))ok=false;continue;}
        const auto& r=s.spec;HANDLE h=nullptr;
        if(r.create)h=r.wide?create_w(INVALID_HANDLE_VALUE,nullptr,r.protect,r.high,r.low,r.wname.c_str()):create_a(INVALID_HANDLE_VALUE,nullptr,r.protect,r.high,r.low,r.name.c_str());
        else h=r.wide?open_w(r.access,FALSE,r.wname.c_str()):open_a(r.access,FALSE,r.name.c_str());
        if(!h){ok=false;continue;}auto p=::MapViewOfFile(h,s.access,s.high,s.low,s.bytes);
        if(!p){close(h);ok=false;continue;}s.set_handle(s.handle_slot,h);s.set_view(s.view_slot,p);s.released=false;
    }
    return ok;
}
inline bool select_namespace(std::uint64_t session,std::uint64_t generation,bool old_released){
    if(!session||!generation||!old_released||overflow()||count())return false;
    char text[80];sprintf_s(text,"SW08_%016llx_%016llx",static_cast<unsigned long long>(session),static_cast<unsigned long long>(generation));
    return SetEnvironmentVariableA("KJA_SWITCH08_NAMESPACE",text)!=0;
}
} } // namespace switch08::ipc
#define CreateFileMappingA switch08::ipc::create_a
#define CreateFileMappingW switch08::ipc::create_w
#define OpenFileMappingA switch08::ipc::open_a
#define OpenFileMappingW switch08::ipc::open_w
#define UnmapViewOfFile switch08::ipc::unmap
#define CloseHandle switch08::ipc::close

#endif // __cplusplus

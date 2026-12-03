#pragma once
#include <array>
#include <cstdint>
namespace kja_c4_attach {
// Only children returned by our factory enter this registry. The parent is an
// identity used for matching; cleanup never dereferences a retained parent.
struct Record {uintptr_t creature=0,head=0,child=0;unsigned row=0;};
template<class IO> class Registry {
    IO& io;
    std::array<Record,64> entries{};
public:
    bool faulted=false;
    explicit Registry(IO& native):io(native){}
    unsigned size()const {unsigned n=0;for(const auto& r:entries)n+=r.child!=0;return n;}
    bool release(Record& r) {
        if(!r.child)return true;
        const auto child=r.child;r={}; // retire before native callbacks can reenter
        if(!io.dispose(child)){faulted=true;return false;}return true;
    }
    void before_creature(uintptr_t who){for(auto& r:entries)if(r.creature==who)release(r);}
    void before_head(uintptr_t head){for(auto& r:entries)if(r.head==head)release(r);}
    bool attach(uintptr_t who,uintptr_t head,unsigned row,const char* model,const char* hook) {
        before_creature(who);
        if(faulted||!who||!head||!model||!*model)return false;
        Record* free=nullptr;for(auto& r:entries)if(!r.child){free=&r;break;}
        if(!free||!io.exists(model)||!io.part(head,hook))return false;
        const auto child=io.create(model);if(!child)return false;
        *free={who,head,child,row};
        if(!io.attach(child,head,hook)||!io.animate(child)){release(*free);return false;}
        return true;
    }
};
}

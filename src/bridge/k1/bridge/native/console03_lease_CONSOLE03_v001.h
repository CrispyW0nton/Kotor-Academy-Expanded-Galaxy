#pragma once
namespace kja_console03 {
struct RefillClock {
 bool on=false;uint64_t due=0;
 void set(bool value,uint64_t now){on=value;due=now;}
 void release(){on=false;due=0;}
 bool ready(uint64_t now,bool admitted){if(!on||!admitted||now<due)return false;due=now+1000;return true;}
};
}

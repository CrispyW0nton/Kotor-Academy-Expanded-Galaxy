// Included by GRENADE01 before its repository scan. All calls are on the game thread.
bool foreground();
namespace bhgear02_host {
bool ordnance243_row(uintptr_t actor, uint16_t kind, uint32_t& item, uint16_t& count);
bool ordnance243_release(uint32_t actor, uint32_t area, uint32_t epoch, uint32_t item, bool tracking,
                         ordnance243::Aim aim, uint64_t edge);
bool ordnance243_paid_flame_removal(uint32_t actor, uint32_t area, uint32_t epoch, uintptr_t previous);
bool playerOrdnanceBlocked();
uint32_t hook361(uintptr_t body, uint32_t carried);
const char* rocketHint361(uintptr_t body);
bool stun361(uintptr_t body);
void fireStun361(uintptr_t body);
bool whip57Row(uintptr_t body);
void fireWhip57(uintptr_t body); // The whipcord
void configureWhip57(const wchar_t* ini);
void whip57Frame(bool usable, DWORD actor);
bool dart57Row(uintptr_t body, uint16_t& count);
void fireDart57(uintptr_t body); // Toxic Darts
void configureG5(const wchar_t* ini);
void g5Frame(DWORD actor);
bool bolt57Row(uintptr_t body, uint32_t& item, uint8_t& property);
void fireBolt57(uintptr_t body);
void ordnance243_cancel(uint32_t actor, uint32_t area, uint32_t epoch);
}
namespace ordnance_host {
namespace input = quick_ordnance;
input::Keyboard keyboard;
input::WindowEdges windowEdges;
int pickerWidth = 0, pickerHeight = 0;
bool pickerDrawn = false;
input::Pointer pointer, rightPointer;
struct Context {
    uintptr_t body = 0;
    uint32_t actor = 0, area = 0, epoch = 0, equipment = 0;
    uintptr_t right = 0, left = 0, belt = 0, armor = 0, rightHand = 0, leftHand = 0;
    bool operator==(const Context& b) const {
        return body == b.body && actor == b.actor && area == b.area && epoch == b.epoch && equipment == b.equipment &&
               right == b.right && left == b.left && belt == b.belt && armor == b.armor && rightHand == b.rightHand &&
               leftHand == b.leftHand;
    }
};
Context context;
bool admitted = false, seeded = false, customFlameKey = false;
bhwire::FlameInput flameInput;
DWORD flameContext = 1;
bool (*flightSteering)(uint32_t actor, uint32_t area, uint32_t epoch) = nullptr;
uint64_t admittedAt = 0, missingSince = 0, missingAltSince = 0;
struct Fire {
    uint16_t spell = 0;
    bool aimed = false;
    uint64_t when = 0, held = 0;
    ordnance243::Aim aim;
    bool aimValid = false;
};
Fire fire;
const char* hint = "No usable ordnance";
uint32_t hookSerial = 0, hookItem = 0;
bool stunHeld = false;
uint64_t stunAt = 0;
uint16_t armed = 0, highlight = 0;
uint32_t mouseX = 0, mouseY = 0;
float cursorX = .5f, cursorY = .5f;
bool cursorActive = false;
int wheelRemainder = 0;
uint32_t wheelLast = 0;
uintptr_t worn(uintptr_t inventory, uint32_t slot) {
    return reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x6d0620)(inventory, slot);
}
Context live();
void interrupt();
bool paidFlameRemoval(const Context& before, const Context& after);
void contextAt(bool gate, uint64_t now);
bool windowMessage(UINT message, WPARAM key, LPARAM bits);
void windowBlur();
}

bool grenade01_gate(const kja_script::Sample& s);
void grenade01_end_aim();
void grenade01_scan();
void grenade01_toast(const char* note, unsigned ms);

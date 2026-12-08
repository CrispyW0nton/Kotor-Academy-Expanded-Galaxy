#pragma once
namespace kja_console03 {
struct Pin {
    int slot;
    uintptr_t at;
    const char* bytes;
    const char* name;
};
inline const Pin pins[] = {{372, 0x677e90, "\x55\x8b\xec\x6a\xff\x68\xeb\xf4", "EffectDamageForcePoints"},
                           {49, 0x67e810, "\x55\x8b\xec\x83\xec\x2c\x89\x4d", "GetCurrentHitPoints"},
                           {50, 0x67e810, "\x55\x8b\xec\x83\xec\x2c\x89\x4d", "GetMaxHitPoints"},
                           {55, 0x67e9a0, "\x55\x8b\xec\x83\xec\x1c\x89\x4d", "GetCurrentForcePoints"},
                           {56, 0x67ea50, "\x55\x8b\xec\x83\xec\x14\x89\x4d", "GetMaxForcePoints"},
                           {78, 0x674f20, "\x55\x8b\xec\x6a\xff\x68\x5b\x4f", "EffectHeal"},
                           {126, 0x687590, "\x55\x8b\xec\x83\xec\x10\x89\x4d", "GetPartyMemberCount"},
                           {220, 0x66d780, "\x55\x8b\xec\x83\xec\x5c\x89\x4d", "ApplyEffectToObject"},
                           {322, 0x68ad70, "\x55\x8b\xec\x83\xec\x20\x89\x4d", "GiveGoldToCreature"},
                           {373, 0x677fb0, "\x55\x8b\xec\x6a\xff\x68\xeb\xf4", "EffectHealForcePoints"},
                           {394, 0x692b80, "\x55\x8b\xec\x83\xec\x20\x89\x4d", "SetXP"},
                           {395, 0x68acb0, "\x55\x8b\xec\x83\xec\x20\x89\x4d", "GetXP"},
                           {418, 0x67de50, "\x55\x8b\xec\x83\xec\x30\x89\x4d", "GetGold"},
                           {577, 0x6874f0, "\x55\x8b\xec\x83\xec\x1c\x89\x4d", "GetPartyMemberByIndex"},
                           {784, 0x67e590, "\x55\x8b\xec\x83\xec\x24\x89\x4d", "GetSpellAcquired"},
                           {787, 0x6884b0, "\x55\x8b\xec\x83\xec\x2c\x89\x4d", "GrantSpell"},
                           {801, 0x69a0c0, "\x55\x8b\xec\x83\xec\x34\x89\x4d", "SetBonusForcePoints"},
                           {803, 0x69a300, "\x55\x8b\xec\x83\xec\x1c\x89\x4d", "GetBonusForcePoints"},
                           {166, 0x67e730, "\x55\x8b\xec\x83\xec\x24\x89\x4d", "GetHitDice"}};
struct CodePin {
    uintptr_t at;
    const char* bytes;
};
inline const CodePin code_pins[] = {
    {0x71aef0, "\x55\x8b\xec\x83\xec\x08\x89\x4d"}, {0x6fdaf0, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b"},
    {0x6fd9a0, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b"}, {0x6fd9c0, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b"},
    {0x6fdb10, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b"}, {0x6fda00, "\x55\x8b\xec\x51\x89\x4d\xfc\x51"},
    {0x6ff450, "\x55\x8b\xec\x83\xec\x20\x89\x4d"}, {0x71b1d0, "\x55\x8b\xec\x83\xec\x10\x89\x4d"},
    {0x733780, "\x55\x8b\xec\x83\xec\x08\x89\x4d"}, {0x69dea0, "\x55\x8b\xec\x6a\xff\x68\x15\xb2"}};
}

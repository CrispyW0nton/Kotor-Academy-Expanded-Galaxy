#pragma once
#include <cstdint>
#include <cstddef>
namespace kja_trabort_native {
struct Pin {
    uintptr_t address;
    const char* bytes;
    size_t size;
};
inline const Pin code_pins[] = {
    {0x7110d0, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\xfc\xc7\x00", 12},
    {0x7111a0, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\xfc\xc7\x00", 12},
    {0x712970, "\x55\x8b\xec\x6a\xff\x68\xc8\xf9\x95\x00\x64\xa1", 12},
    {0x712b60, "\x55\x8b\xec\x83\xec\x0c\x89\x4d\xf4\xc7\x45\xf8", 12},
    {0x713010, "\x55\x8b\xec\x51\x89\x4d\xfc\x83\x7d\x08\x00\x75", 12},
    {0x7111e0, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\xfc\x50\x8b", 12},
    {0x711200, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\x0c\x50\x8b", 12},
    {0x7112b0, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\xfc\x50\x8b", 12},
    {0x78cf90, "\x55\x8b\xec\x51\x89\x4d\xfc\xb8\x01\x00\x00\x00", 12},
    {0x6fd8d0, "\x55\x8b\xec\x83\xec\x08\x89\x4d\xf8\x83\x7d\x08", 12},
    {0x7022a0, "\x55\x8b\xec\x83\xec\x10\x89\x4d\xf4\x83\x7d\x08", 12},
    {0x7024a6, "\x8b\x45\xf4\xc7\x40\x1c\x03\x00\x00\x00\x8b\x4d", 12},
    {0x6ff450, "\x55\x8b\xec\x83\xec\x20\x89\x4d\xe8\x8b\x45\xe8", 12},
    {0x51c8f0, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\xfc\x8b\x48", 12},
    {0x51c100, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\x08\x50\x8b", 12},
};
struct Handler {
    int id;
    uintptr_t address;
    const char* bytes;
};
inline const Handler handlers[] = {
    {24, 0x67a070, "\x55\x8b\xec\x6a\xff\x68\xa8\x96"},  // GetArea
    {27, 0x687840, "\x55\x8b\xec\x83\xec\x24\x89\x4d"},  // GetPosition
    {42, 0x686910, "\x55\x8b\xec\x83\xec\x14\x89\x4d"},  // GetIsObjectValid
    {61, 0x688ed0, "\x55\x8b\xec\x6a\xff\x68\x68\xa6"},  // GetStringLowerCase
    {106, 0x6867a0, "\x55\x8b\xec\x83\xec\x20\x89\x4d"}, // GetObjectType
    {151, 0x67b3b0, "\x55\x8b\xec\x83\xec\x40\x89\x4d"}, // GetDistanceBetween
    {168, 0x689560, "\x55\x8b\xec\x6a\xff\x68\xb8\xab"}, // GetTag
    {200, 0x685500, "\x55\x8b\xec\x6a\xff\x68\x20\xa5"}, // GetObjectByTag
    {210, 0x6839a0, "\x55\x8b\xec\x6a\xff\x68\x98\xa4"}, // GetModuleFileName
    {213, 0x682f50, "\x55\x8b\xec\x6a\xff\x68\x28\xa4"}, // GetLocation
    {229, 0x683d40, "\x55\x8b\xec\x6a\xff\x68\xf1\xa4"}, // GetNearestObjectByTag
    {241, 0x670760, "\x55\x8b\xec\x83\xec\x7c\x89\x4d"}, // DestroyObject
    {243, 0x66f990, "\x55\x8b\xec\x6a\xff\x68\x7c\x9e"}, // CreateObject
};
struct Resource {
    const char* name;
    uint16_t type;
    uint32_t size;
    const char* sha;
};
inline const Resource resources[] = {
    {"kja_tafix", 2010, 3092, "0513df89e9572036f07d33eacaa7f2e683609dc9b0d6a33ceba4356a017a4df2"},
    {"k_trans_abort", 2044, 1938, "98a66076e189df2b1321f291cf68e0ca2c3ebba70acd6b791a1260651a341578"},
    {"wp_transabort", 2058, 628, "fa2606c2b91c5173954ddd6a6dd562133ae7646882c5dff472530792775c3c40"},
    {"k_transabort", 2029, 3888, "45ef527f1cc299cea4155de304a508274afc44a69860d3ae67e068a315f81f7e"},
    {"k_trg_transfail", 2010, 166, "f3174cce8cd3e5c0fdac60041d9e17d0605bd3631f77897b27ff0aafaebd1044"},
    {"k_trg_transfail1", 2010, 172, "a370a52afb99785c072449829bba6897db3665785a37cd92392818b57b22a315"},
};
}

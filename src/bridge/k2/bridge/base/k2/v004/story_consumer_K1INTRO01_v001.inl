// Included by the existing exact-byte-gated VERT02 owner.
inline bool k1intro_story_consumer = false;

inline bool k1intro_active_dialogue_panel(uint32_t panel) {
    const auto app = *reinterpret_cast<const uintptr_t*>(0xa1b4a4);
    const auto client = app ? kja_vert_native::field<uintptr_t>(app, 4) : 0;
    const auto internal = client ? kja_vert_native::field<uintptr_t>(client, 4) : 0;
    const auto gui = internal ? kja_vert_native::field<uintptr_t>(internal, 0x40) : 0;
    // ShowConversation (0x007bfb10) sets +c8 before adding its selected panel.
    return panel && gui && kja_vert_native::field<uint32_t>(gui, 0xc8) &&
           panel == kja_vert_native::field<uintptr_t>(gui, 0x3c);
}

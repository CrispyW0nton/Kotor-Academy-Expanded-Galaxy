// Included at the SPAWNPICK declarations seam; no new native hook.
bool spawnui02 = true, spawnui02_scope = true, spawnui02_direct = true, spawnui02_drag = true, spawnui02_skin = true,
     spawnui02_ai = true, spawnui02_teams = true, spawnui02_hotkey = true;
bool spawnui02_ai_on = true, spawnui02_player = false;
int spawnui02_mode = 0, spawnui02_left = 0, spawnui02_large_left = 0;
std::string spawnui02_capacity = "waiting for stable world";
void spawnui02_configure(const wchar_t*);
bool spawnui02_execute(const std::string&);
void spawnui02_tick();
bool spawnui02_message(UINT, WPARAM, LPARAM);
void spawnui02_draw(float, float);
const char* spawnui02_thumbnail(const char*, float, float, float);
bool spawnui02_thumbnail_similar(const char*);
void spawnui02_shutdown();
void spawnui02_spawned(uint32_t, uint32_t, uintptr_t, bool);
bool spawnui02_ally(const kja_testkit_native::Vm&, uint32_t, uint32_t, int&);
bool spawnui02_arena(const char* utc) {
    return spawnui02 && spawnui02_scope && kja_spawnall::enabled && kja_spawnall::arena_template(utc);
}

extern bool su02_font_ready;
bool spawnui02_key_free();
bool spawnui02_search(const kja_spawnui::Meta&, const std::string&);
void spawnui02_refilter();

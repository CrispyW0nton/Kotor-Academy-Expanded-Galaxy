#pragma once
namespace mdmove13s1_bridge {
extern bool mdcombat;
void claim_inputs(const wchar_t*, kja_input::MenuKey, kja_input::MenuKey, const kja_ranged_mode_key::Reserved&);
bool hud_values(int&, int&, int&);
void configure(const wchar_t*);
void tick(bool);
bool command(const std::string&);
void after(const kja_cb_event&, int, const kja_cb::NativeVerdict&);
}

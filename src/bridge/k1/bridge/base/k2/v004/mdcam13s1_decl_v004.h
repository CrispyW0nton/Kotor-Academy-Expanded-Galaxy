// MDCAM13S1 v001 declarations, before bridge native bodies.
#pragma once
#include "mdcam13s1_core_v002.h"
#include "../../protocol/kja_camera_core_CAM03_v002.h"
namespace {
void mdcam13s1_configure(const wchar_t*);
void mdcam13s1_claim(const wchar_t*);
void mdcam13s1_tick();
void mdcam13s1_service();
void mdcam13s1_before(uintptr_t);
void mdcam13s1_after(uintptr_t);
bool mdcam13s1_neck_hide();
bool mdcam13s1_hud_hidden();
bool mdcam13s1_console(const std::string&);
bool mdcam13s1_message(UINT,WPARAM,LPARAM);
void mdcam13s1_pause_delivered();
bool mdcam13s1_pause_pending();
void mdcam13s1_keys();
bool mdcam13s1_photo_capture();
void mdcam13s1_filter_keys(kja::KeyEvent**,uint32_t*);
void mdcam13s1_prepare(kja_cam03::Input&,kja_cam03::Style&,kja_cam03::Style&,kja_cam03::Style&,const kja_ja_block&);
}

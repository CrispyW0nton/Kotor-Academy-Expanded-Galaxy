// Declarations included before CONSOLE01/02. No catalog or browser row ownership.
#include "spawnpick_policy_SPAWNPICK01_v001.h"
#include "spawnnear_policy_SPAWNPICK2_v001.h"
bool spawnnear_enabled = true;
float spawnnear_max = 12.f;
bool spawnnear_use();
bool spawnnear_confirm(const devcon_native::Position&, unsigned, int, kja_vec3, float, const char*&);
extern bool spawnnear_relaxed355;
void spawnnear_failed(const devcon_native::Position&, unsigned, int, bool);
void spawnnear_retry_tick();
void spawnnear_pack_failed(const devcon_native::Position&, const uint32_t*, const uintptr_t*, unsigned, unsigned);
#include "spawnui_metadata_SPAWNUI01_v002.h"
bool spawnui_enabled = true;
#include "spawnui02_declarations_v002.inl"
void su02_start();
void spawnui02_gl_service();
void spawnui_configure(const wchar_t*);
bool spawnui_open(const std::string&);
bool spawnui_message(UINT, WPARAM, LPARAM);
void spawnui_shutdown();
void spawnui_draw(float, float);
bool spawnpick_enabled = false;
struct SpawnpickBatch {
    bool active = false;
    int count = 0;
    float yaw[7]{};
    kja_vec3 points[7]{}, actual[7]{};
    float actual_radius[7]{};
    kja_vec3 eye{};
    float range = 0;
};
SpawnpickBatch spawnpick_batch;
bool spawnpick_arm(size_t);
void spawnpick_count(int);
bool spawnpick_execute(const std::string&);
void spawnpick_tick();
bool spawnpick_overlay();
void spawnpick_draw(float, float);
bool spawnpick_scan(unsigned);
uintptr_t cam_module();

bool spawnpick_confirm(int n, kja_vec3 actual, float radius, const char*& why) {
    if (!spawnpick_batch.active) return true;
    if (n < 0 || n >= spawnpick_batch.count || !std::isfinite(radius) || radius <= 0) {
        why = "invalid_actual_dimensions";
        return false;
    }
    if (!kja_spawnpick::within_range({actual.x, actual.y, actual.z},
                                     {spawnpick_batch.eye.x, spawnpick_batch.eye.y, spawnpick_batch.eye.z},
                                     spawnpick_batch.range)) {
        why = "actual_position_exceeds_range";
        return false;
    }
    for (int j = 0; j < n; ++j)
        if (hypotf(actual.x - spawnpick_batch.actual[j].x, actual.y - spawnpick_batch.actual[j].y) <
            radius + spawnpick_batch.actual_radius[j] + .05f) {
            why = "actual_batch_overlap";
            return false;
        }
    spawnpick_batch.actual[n] = actual;
    spawnpick_batch.actual_radius[n] = radius;
    return true;
}

void spawnpick_created(const char*, int, uint32_t, kja_vec3);

bool spawnpick_browser_arm(size_t);

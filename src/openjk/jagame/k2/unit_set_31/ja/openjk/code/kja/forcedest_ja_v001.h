#pragma once

// Shared by the SP event consumer and the cgame scene pass.
void CG_ForceDestClear();
void CG_ForceDestStage(unsigned cast, unsigned stage, const vec3_t feet, float radius);
void CG_ForceDestDraw();

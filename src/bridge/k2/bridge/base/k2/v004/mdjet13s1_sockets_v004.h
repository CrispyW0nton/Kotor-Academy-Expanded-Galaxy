#pragma once
// Original MDJET13S1 CPU candidates only; assets_qualified remains 0.
namespace mdjet13s1_fit {
struct Row {
    const char* body;
    const char* hook;
    kja_holster01::TRS trs;
    bool cpu_ok;
};
inline const Row rows[] = {
    {"P_MandaloreBB",
     "torsoupr_g",
     {{0.000000000, -0.167476918, 0.145925439}, {1.000000000, 0.000000000, 0.000000000, 0.000000000}},
     true},
    {"P_MandaloreBD",
     "torsoupr_g",
     {{0.000000000, -0.167476918, 0.145925439}, {1.000000000, 0.000000000, 0.000000000, 0.000000000}},
     true},
    {"N_Mandalorian",
     "torsoupr_g",
     {{0.000000000, -0.182476918, 0.135925439}, {1.000000000, 0.000000000, 0.000000000, 0.000000000}},
     true},
};
}

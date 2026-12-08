// FLIGHT305 product identities. Generated seals must be rebuilt into the host.
#pragma once
namespace kja::flight_pins306 {
inline constexpr char exe[] = "80196048a0e740b84fe16d1616812e6b9ef5cc88e251e352d3d833a07fc2cb23"; // kja_dxun_flight.exe
inline constexpr char setup[] =
    "053f50889e4678c8a1ef046a0cf0241801565e98a2d4617db6b2829f1cbea7f7"; // SPACEINST1.manifest
inline constexpr char stage[] =
    "76c88d1387c9b499e648829bbfb374ed20618eba824e64ffafe71524624282ab"; // content/dxun/manifest.json
inline constexpr char local[] =
    "a5a00e1199cd8e8aa5c843724b9663feda66951c87febdbe303d92e0a62072e3"; // content/dxun/LOCAL_INPUTS_v001.json
inline constexpr char k1_taris_escape_v1_pack[] =
    "de9bf4150b1b98b6c9804754bf07e7acb9c68b7c692e11658c9ed45ab978a685"; // content/packs/authored/k1.taris_escape.v1.zip
inline constexpr char k1_taris_escape_v1_scene[] =
    "2d2ed1f3c743b951f6f2475eca6b05561000d86e2e566bab2ed38609dfa19e23"; // content/packs/authored/k1.taris_escape.v1.zip!mission.json
inline constexpr char k1_leviathan_escape_v1_pack[] =
    "2fd5c0d989b4b77233c60613dbaa90794f5cdbd9a41e1a25d68fb7622e434f93"; // content/packs/authored/k1.leviathan_escape.v1.zip
inline constexpr char k1_leviathan_escape_v1_scene[] =
    "eb7bd2e9d542b6072d851914c699d658a57efec66025e6f7ec1784e4449e19cc"; // content/packs/authored/k1.leviathan_escape.v1.zip!mission.json
inline constexpr char k1_unknown_world_arrival_v1_pack[] =
    "2c1ea16b758559f5ae2768fed883c4e24ed6563a0081162ea96b9107b2193234"; // content/packs/authored/k1.unknown_world_arrival.v1.zip
inline constexpr char k1_unknown_world_arrival_v1_scene[] =
    "0cf96d952b26b5eeb3a2539c5700ec244616646eab767ed46173ba2f124d7395"; // content/packs/authored/k1.unknown_world_arrival.v1.zip!mission.json
inline constexpr char k1_hk47_simulation_v1_pack[] =
    "94b225fe575655ca12d7c28cd062a06c43569d8e730e2e8ed4fc2cdbec92283a"; // content/packs/authored/k1.hk47_simulation.v1.zip
inline constexpr char k1_hk47_simulation_v1_scene[] =
    "7faed11d4267f5aa8707ce61dfae82dfd1a12e774ceac9884b90876f1d935b97"; // content/packs/authored/k1.hk47_simulation.v1.zip!mission.json
inline constexpr char k1_travel_sith_v1_tatooine_6_pack[] =
    "bc25a29383f0a008a6ceba99c29dee6a3c03982688b735238af29831cab7fe2d"; // content/packs/travel/k1.travel_sith.v1.tatooine.6.zip
inline constexpr char k1_travel_sith_v1_tatooine_6_scene[] =
    "6cd72c39dfd6876870bae1ee1d59fa0609a0bd4b2ec52b4dcc34aa60997b7c43"; // content/packs/travel/k1.travel_sith.v1.tatooine.6.zip!mission.json
inline constexpr char k1_travel_pursuer_v1_korriban_0_pack[] =
    "e39a3d84b0dc538666e838fa3295786ad029afc127101698ed8d8cafdda035d7"; // content/packs/travel/k1.travel_pursuer.v1.korriban.0.zip
inline constexpr char k1_travel_pursuer_v1_korriban_0_scene[] =
    "75d7e0c5bb84adc2861b724925faf1f69ee9383e8acf64a7b69ef27d505e2ae7"; // content/packs/travel/k1.travel_pursuer.v1.korriban.0.zip!mission.json
inline constexpr char k1_travel_pursuer_v1_deepspace_0_pack[] =
    "7b6543638e8e8f499cbb7f12d320257b00d89cbd3fcbb26b3f71d1fca40d1af5"; // content/packs/travel/k1.travel_pursuer.v1.deepspace.0.zip
inline constexpr char k1_travel_pursuer_v1_deepspace_0_scene[] =
    "12843f1c60ac79aa3e5073e85d13e4e8a36ad9011134e45b2a0f7d79de40ad56"; // content/packs/travel/k1.travel_pursuer.v1.deepspace.0.zip!mission.json
inline bool allBound() {
    const char* const seals[] = {
        exe,
        setup,
        stage,
        local,
        k1_taris_escape_v1_pack,
        k1_taris_escape_v1_scene,
        k1_leviathan_escape_v1_pack,
        k1_leviathan_escape_v1_scene,
        k1_unknown_world_arrival_v1_pack,
        k1_unknown_world_arrival_v1_scene,
        k1_hk47_simulation_v1_pack,
        k1_hk47_simulation_v1_scene,
        k1_travel_sith_v1_tatooine_6_pack,
        k1_travel_sith_v1_tatooine_6_scene,
        k1_travel_pursuer_v1_korriban_0_pack,
        k1_travel_pursuer_v1_korriban_0_scene,
        k1_travel_pursuer_v1_deepspace_0_pack,
        k1_travel_pursuer_v1_deepspace_0_scene,
    };
    for (const char* value : seals) {
        unsigned digits = 0;
        bool nonzero = false;
        while (value[digits]) {
            const char ch = value[digits++];
            if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f'))) return false;
            nonzero |= ch != '0';
        }
        if (digits != 64 || !nonzero) return false;
    }
    return true;
}
}

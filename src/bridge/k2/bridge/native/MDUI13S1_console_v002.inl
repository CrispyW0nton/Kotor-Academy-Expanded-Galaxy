// Included after console02_changed_tab and queue, before console02_execute.
std::string md13s1_binding(const char* id) {
    const int key = input01.special(id);
    std::string s = kja_input::key_name(key);
    if (key >= 0 && key < kja_input::key_count) {
        const auto owner = input01.owners[kja_input::Action][key];
        if (owner == kja_input::K2 || owner == kja_input::Blocked) s += " (unavailable in JKA mode)";
    }
    return s;
}
bool md13s1_console_execute(const std::string& text) {
    const auto parsed = kja_devcon::parse(text);
    if (parsed.words.empty()) return false;
    const auto cmd = kja_devcon::lower(parsed.words[0]);
    if (cmd != "guide" && cmd != "emote" && cmd != "mdmaster" && cmd != "mdpad") return false;
    if (!parsed.error.empty()) {
        console02_result("MDUI13S1 refused: " + parsed.error);
        return true;
    }
    if (cmd == "guide") {
        if (!md13s1_guide) {
            console02_result("Combat Guide disabled: md13s1_combat_guide=0");
            return true;
        }
        if (parsed.words.size() != 1) {
            console02_result("Usage: guide");
            return true;
        }
        console02_changed_tab(5);
        console02_result("Combat Guide - bindings read from the current resolved INPUT01 map");
        return true;
    }
    if (cmd == "emote") {
        if (!md13s1_emotes) {
            console02_result("Emotes disabled: md13s1_emotes=0");
            return true;
        }
        if (parsed.words.size() == 1) {
            console02_changed_tab(6);
            return true;
        }
        if (parsed.words.size() == 2) {
            const auto id = kja_devcon::lower(parsed.words[1]);
            if (id == "stop") {
                md13s1_emote_request = -1;
                md13s1_emote_stop("console");
                console02_result("Emote cancelled");
                return true;
            }
            for (int i = 0; i < int(std::size(kja_mdui13s1::emotes)); ++i)
                if (id == kja_mdui13s1::emotes[i].id) {
                    md13s1_emote_request = i;
                    md13s1_emote_requested = GetTickCount64();
                    console02_result("Emote queued: " + id +
                                     ". Close F6; third person, grounded, still and out of combat required.");
                    return true;
                }
        }
        console02_result("Usage: emote [salute|bow|greet|stop]");
        return true;
    }
    if (cmd == "mdmaster") {
        if (!md13s1_volume) {
            console02_result("Volume sync disabled: md13s1_volume=0");
            return true;
        }
        int value = 0;
        if (parsed.words.size() != 2 || !kja_devcon::integer(parsed.words[1], 0, 100, value)) {
            console02_result(
                "Usage: mdmaster <0..100> (JKA master only; K2 has Music/Voiceover/Effects/Movie sliders)");
            return true;
        }
        wchar_t ini[MAX_PATH]{}, number[8]{};
        path(ini, L"kja_bridge.ini");
        swprintf_s(number, L"%d", value);
        if (!WritePrivateProfileStringW(L"kja", L"md13s1_master_pct", number, ini)) {
            console02_result("JKA master refused: setting could not be saved");
            return true;
        }
        md13s1_master = value;
        console02_result("JKA master: " + std::to_string(value) + "%; native K2 sliders unchanged");
        return true;
    }
    if (parsed.words.size() != 1) {
        console02_result("Usage: mdpad");
        return true;
    }
    console02_result(
        std::string("XInput JKA adapter: ") + (md13s1_gamepad ? "enabled" : "disabled") +
        "; LS move, RS look, RT attack, LB/RB select Force, Y cast, Back+Start request mode toggle; release controls on activation.");
    return true;
}
std::vector<std::string> md13s1_guide_lines() {
    std::vector<std::string> out = {
        "COMBAT GUIDE - KOTOR ACADEMY",
        "JKA movement and contact; KOTOR II decides every hit, save, cost and damage roll.",
        "Controls below come from the current resolved bindings, including your overrides."};
    for (const auto& row : std::initializer_list<std::pair<const char*, const char*>>{
             {"Move forward / back", "forward"},
             {"Move left", "left"},
             {"Move right", "right"},
             {"Move back", "back"},
             {"Jump (landing safety applies)", "jump"},
             {"Crouch", "crouch"},
             {"Walk", "walk"},
             {"Attack / interact when holstered", "attack"},
             {"Alternate attack / kick where allowed", "altattack"},
             {"Weapon toggle (holster owner)", "saber"},
             {"Flourish / draw", "flourish"},
             {"Cast selected Force power", "cast"},
             {"Previous target", "targetprev"},
             {"Next target", "targetnext"},
             {"Camera view", "camera"},
             {"Free look modifier", "freelook"},
             {"Pause", "pause"},
             {"Live Combat mode toggle", "toggle"},
             {"Saber style", "style"},
             {"Sprint (when enabled)", "mdsprint"},
             {"Dash (when enabled)", "mddash"}})
        out.emplace_back(std::string(row.first) + ": " + md13s1_binding(row.second));
    out.emplace_back("Look: mouse. Force selection: " + md13s1_binding("forcewheel") +
                     "; the HUD shows the selected power, cost and any refusal.");
    out.emplace_back("ROLLS AND COMBAT FEEDBACK");
    out.emplace_back("A JKA swing or bolt contact asks K2 for an attack roll. Contact is not a guaranteed hit.");
    out.emplace_back(
        "K2 applies attack bonuses, defense, criticals, resistance and damage; keep watching native HP, FP, target health and combat messages.");
    out.emplace_back(
        "Force selection offers your K2-known powers. K2 checks target, range, armor, resources and saves before applying an effect.");
    if (mdmove13s1_bridge::mdcombat) {
        out.emplace_back("Guard " + md13s1_binding("mdguard") + " / Fall " + md13s1_binding("mdfall") + " / Dash " +
                         md13s1_binding("mddash"));
        out.emplace_back(
            "Hold Guard to scatter a deflection. Hold Attack with Guard to aim. One meter mark shows guard, two show aim.");
        out.emplace_back(
            "Hold Fall to slow descent. Move and tap Dash with Fall held for a dash jump. In air, move and tap Dash at jump rank 3.");
    } else
        out.emplace_back(
            "No manual blocking or block meter. Automatic defenses remain governed by the existing K2/JKA combat path.");
    out.emplace_back(
        "A red evasion tell means move out of the attack. Ordinary attacks do not gain an evasion-only red tell.");
    out.emplace_back(
        "Menus, dialogue, loading and classic K2 control suspend action input. Close menus and release held buttons before resuming.");
    out.emplace_back(
        "JKA master: mdmaster 0..100. K2 Music, Voiceover and Effects sliders are read live when volume sync is enabled.");
    out.emplace_back(
        "Emotes: emote opens a quick menu; emote salute / bow / greet queues a K2 animation. Combat, movement or attack cancels it.");
    out.emplace_back(
        "GAMEPAD (when md13s1_gamepad=1): left stick move, right stick look, RT attack; LB/RB select Force, Y cast.");
    out.emplace_back(
        "Back+Start requests the existing mode toggle. No input injection or replacement of K2's controller API; release controls after switching.");
    return out;
}

const char* md13s1_native_guide() {
    static std::string text;
    text.clear();
    for (const auto& line : md13s1_guide_lines()) {
        text += line;
        text += '\n';
    }
    return text.c_str();
}

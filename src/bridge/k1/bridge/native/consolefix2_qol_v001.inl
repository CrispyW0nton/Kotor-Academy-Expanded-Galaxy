// Search every console layer before their exact-command-only help dispatch.
std::map<std::string, std::string> consolefix2_help_rows() {
    std::map<std::string, std::string> rows;
    for (const auto& r : kja_devcon::commands) rows[r.name] = r.usage;
    for (const auto& r : kja_console01::rows) rows[r.name] = r.usage;
    for (const char* s : {"items", "killall", "clear", "tame", "tp", "hud", "speed", "unlock", "bind", "unbind"})
        rows[s] = kja_console02::help(s);
    for (const char* s : {"giveforms", "takeforms", "formnext", "formprev"})
        rows[s] =
            "giveforms/takeforms saber|force|all; formnext/formprev [saber|force|all]; takeforms removes even originally learned forms";
    for (const char* s : {"fp", "givepower", "takepower", "heal", "xp", "level", "credits"})
        rows[s] = kja_console03::help(s);
    for (const char* s :
         {"editor",    "kse",        "who",   "identity", "name",  "gender",  "portrait", "appearance", "soundset",
          "classes",   "attributes", "attr",  "skills",   "feats", "powers",  "vitals",   "align",      "economy",
          "inventory", "equipment",  "party", "global",   "local", "journal", "world",    "saveonly",   "undo"})
        rows[s] = kja_console04::usage(s);
    rows["fp"] = "Force points: " + rows["fp"];
    rows["powers"] = "Force powers/forms: " + rows["powers"];
    if (consolefix3_enabled) {
        rows["spawn"] =
            "spawn <name> [1..7] | spawn raw <resref> [1..7] [neutral] | spawn route <native|flyer> [n] | spawn route list";
        rows["spawnutc"] = "spawnutc <resref> [1..7] [neutral] | native creature template, tracked by clear";
    }
    rows["god"] += " | native K2 invulnerability";
    rows["help"] = "help [word] | case-insensitive search of every command name and usage";
    rows["status"] = "status | god wanted/plot, noclip, heal auto, fp inf, module and K2 position";
    rows["equip"] =
        "equip <slot> <resref|tag> | NOT DONE: native action completion, cancellation and full displaced-slot undo unqualified";
    rows["unequip"] =
        "unequip <slot> | NOT DONE: native action completion, cancellation and full displaced-slot undo unqualified";
    for (const char* s : {"warp", "exec"})
        if (strcmp(s, "warp") || !console05_warp_allowed()) rows[s] += " | REFUSED by restricted CONSOLE01";
    console05_help_rows(rows); // K2 native commands and k2 <command>
    rows["shot"] += " | REFUSED by CONSOLE02";
    return rows;
}
bool consolefix2_execute(const std::string& text) {
    const auto parsed = kja_devcon::parse(text);
    if (parsed.words.empty()) return false;
    const auto cmd = kja_devcon::lower(parsed.words[0]);
    if (cmd != "help" && cmd != "status" && cmd != "equip" && cmd != "unequip") return false;
    if (!parsed.error.empty()) {
        console02_result(cmd + " refused: " + parsed.error);
        return true;
    }
    if (cmd == "equip" || cmd == "unequip") {
        console02_result(cmd + " refused: " + consolefix2_help_rows()[cmd]);
        return true;
    }
    if (cmd == "help") {
        if (parsed.words.size() > 2) {
            console02_result("help refused: usage help [word]");
            return true;
        }
        const auto query = parsed.words.size() == 2 ? kja_devcon::lower(parsed.words[1]) : std::string();
        unsigned found = 0;
        const auto rows = consolefix2_help_rows();
        for (const auto& row : rows)
            if (query.empty() || kja_devcon::lower(row.first + " " + row.second).find(query) != std::string::npos) {
                ++found;
                console02_result("help " + row.first + ": " + row.second);
            }
        console02_result("help matches=" + std::to_string(found) + " query=\"" + query + "\"");
        return true;
    }
    if (parsed.words.size() != 1) {
        console02_result("status refused: usage status");
        return true;
    }
    devcon_native::Position p{};
    const bool world = devcon_native::position(p);
    int plot = -1;
    kja_testkit_native::Vm vm{};
    if (world && devcon_native::idle() && kja_testkit_native::open(vm) == kja_testkit_native::Open::ok)
        console01_native::plot(vm, p.actor, false, plot);
    const auto& response = console01_response;
    const bool peer = world && CW::fresh(response.qpc) && response.session == console01_session &&
                      response.actor == p.actor && response.area == p.area && response.epoch == console01_epoch;
    char b[512];
    snprintf(
        b, sizeof b,
        "status god_wanted=%d plot=%d noclip=%s heal_auto=%d fp_inf=%d module=%s actor=%08x K2_m=(%.3f,%.3f,%.3f) world=%d (-1/unknown means no fresh readback)",
        int(console01_persistent_god ? console01_god_wanted : console01_god), plot,
        peer ? (response.noclip ? "on" : "off") : "unknown", int(console03_lease.heal.on), int(console03_lease.fp.on),
        world ? p.module : "unavailable", p.actor, p.point.x, p.point.y, p.point.z, int(world));
    console02_result(b);
    return true;
}

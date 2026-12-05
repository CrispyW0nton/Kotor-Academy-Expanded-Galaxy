#pragma once

namespace bhgear {
struct GearKeys {
    bool use = false;
    bool next = false;
    bool reel = false;
    bool menu = false;
};

struct GearKeyEdges {
    GearKeys prior{};
    bool primed = false;

    void sample(GearKeys now, Buttons& buttons, Host& host) {
        if (primed) {
            const bool open = now.menu && !prior.menu;
            const bool select = now.next && !prior.next;
            if (open) buttons.dispatch("menu", "", host);
            if (select && !open) {
                const bool menu = buttons.menu;
                buttons.next(host);
                buttons.menu = menu;
            }
            if (!now.use) buttons.release();
            if (now.use && !prior.use && !open && !select) buttons.down(host);
            buttons.reeling = now.reel && buttons.held;
        }
        prior = now;
        primed = true;
    }
};
}

// Included inside ff01_sp. The host visual permit supplies generation and
// scope. CB01 supplies the same actor's current collision body and position.
struct NativeRockRequest {
    kjfp::Event event;
    unsigned deadline;
};
static NativeRockRequest native_rock_request{};

static forcevisible139::Permit rock_permit(const kjfp::Event& e) {
    auto& c = kjfp::channel();
    if (!c.lock()) return {};
    forcevisible139::Permit permit{};
    const auto& state = *c.p;
    if (kjfp::fresh(state)) {
        if (const auto* view = forcevisible139::view(false)) {
            const auto& p = view->slots[e.serial%8].permit;
            if (forcevisible139::matches(p,state,e) && p.generation && p.epoch &&
                GetTickCount()-p.born < 160u) permit = p;
        }
    }
    c.unlock();
    return permit;
}

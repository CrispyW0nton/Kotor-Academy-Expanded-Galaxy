// Included as K2 enemy runtime methods over the ANIMWIRE01 HK combat candidate.
unsigned animwire02Model(uintptr_t gob) {
    if (!gob) return 0;
    __try {
        const auto model = kja_droid_native::at<uintptr_t>(gob, 0x84);
        if (!model) return 0;
        const auto* name = reinterpret_cast<const char*>(model + 8);
        // The isolated asset keeps the original HK slam clips and event timing.
        if (!_strnicmp(name, hkcombat187::model, 32)) name = "p_hk47";
        for (unsigned i = 1; i < kja_animwire02::modelCount; ++i)
            if (!_strnicmp(name, kja_animwire02::models[i].name, 32)) return i;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    return 0;
}

bool animwire02CrossedHit(uintptr_t gob, const kja_droid_native::Clip& lease, int markerMs) {
    __try {
        const auto run = kja_droid_native::owned_run(gob, lease);
        if (!run) return false;
        // K2 Steam/Aspyr Gob::PlayAnimation 004e3270 initializes the run's float playhead at +0x10 from the requested
        // start time.
        const float phase = kja_droid_native::at<float>(run, 0x10);
        return std::isfinite(phase) && phase <= 60.f && phase * 1000.f + .5f >= markerMs;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

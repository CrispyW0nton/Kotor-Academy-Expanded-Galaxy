# Basilisk casting-state compatibility

Qualified for the Steam Aspyr LAA executable whose SHA is in the manifest.

The native creature branch of `863650` leaves abstract casting loop IDs
10017–10019 unchanged. Unlike the humanoid branch, it never maps them to rows
63/65/67. They are outside the installed animation table. Client update
`777E30` only consumes queued animations when its current animation is looping,
or resets a completed fire-and-forget animation. Both classifications fail for
the unmapped IDs, leaving the Basilisk visually idle and its queue accumulating.

The bridge changes only the resolver's stack argument for model type2 and the
exact null-terminated model name `c_bslkenemy`. It uses the same rows as the
native humanoid mapping. Existing casting clips already exist in the model.
It does not alter the animation queue, force poses, select targets, or change
projectile behavior. The original eight bytes are replayed after the hook.

Build from this directory with `../create-patch.bat BasiliskAnimationBridgeK2`
and environment `SKIP_PAUSE=1`. Install only with the game closed and through
a backed-up transaction. Keep the EXE fingerprint and hook-byte gates.

Retail evidence, 2026-09-27: the full combat test played three complete 6.6s
`bo_airburst` animations, with measured chassis lift and return to ground, then
resumed cannon attacks. Claw and slam animations also played. Maximum queue
count2, compared with138 stuck requests before the repair. User confirmed the
animation now works. Evidence is in CustomPatches/KOTOR2 Research,
MountedEnemiesK2/RuntimeAnimation_20260923/combat-overhaul-v12.

Do not remove this repair when addressing the separate barrage tracer-path
issue reported immediately afterward.

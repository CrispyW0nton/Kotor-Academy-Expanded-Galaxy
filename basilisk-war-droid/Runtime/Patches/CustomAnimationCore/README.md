# Custom Animation Core

Experimental Issue #98 patch scaffold for making additional model animations callable by engine consumers.

The first pass exposes a small exported registry that downstream patches can use to reserve animation names and map gameplay tuples to animation labels:

- `RegisterAnimation(const char* name) -> uint16_t`
- `RegisterAnimationWithId(const char* name, uint16_t id) -> bool`
- `MapWeaponAction(uint8_t weaponType, uint8_t actionKind, const char* animName) -> bool`
- `MapResolverAnimation(uint8_t resolverFamily, uint8_t key1, uint8_t key2, const char* animName) -> bool`
- `MapAnimationIdOverride(uint16_t fromId, uint16_t toId) -> bool`
- `MapPlayAnimationNameOverride(const char* fromName, const char* toName) -> bool`
- `MapPlayAnimationNameRandomOverride(const char* fromName, const char* toName,
  uint32_t numerator, uint32_t denominator) -> bool`
- `MapPlayAnimationNameRandomChoice(const char* fromName,
  const char* primaryName, const char* alternateName,
  uint32_t alternateNumerator, uint32_t denominator) -> bool`
- `ConfigureTimedPlayAnimationSetAligned(const char* sourceName,
  const char* const* choices, uint32_t choiceCount, uint32_t cycleMilliseconds,
  uint32_t minimumCycles, uint32_t maximumCycles, float blendSeconds) -> bool`
- `SynchronizeTimedPlayAnimationSets(const char* const* sourceNames,
  uint32_t sourceCount, uint32_t synchronizationGroupId) -> bool`
- `GetPlayAnimationResolutionSequence() -> uint32_t`
- `GetPlayAnimationResolutionAfter(const char* originalName,
  uint32_t afterSequence, char* resolvedName, uint32_t capacity,
  uint32_t maxAgeMilliseconds) -> bool`
- `LookupRegisteredAnim(uint8_t weaponType, uint8_t actionKind) -> const char*`
- `LookupRegisteredResolverAnim(uint8_t resolverFamily, uint8_t key1, uint8_t key2) -> const char*`
- `LookupAnimationId(const char* name) -> uint16_t`
- `LookupAnimationNameById(uint16_t id) -> const char*`
- `ClearCustomAnimationRegistry() -> void`

Registry rules for the v0 prototype:

- `RegisterAnimationWithId` is the recommended path until the loader can append
  rows to `animations.2da`.
- Registering the same name with the same ID is idempotent.
- Registering the same name with a different ID fails.
- Registering a different name with an already-used ID fails.
- `MapResolverAnimation` only accepts names that are already registered.
- `MapAnimationIdOverride` only accepts target IDs that are already registered.
- Direct play-name overrides may target any animation name. The model/supermodel
  chain is allowed to prove whether that name exists at runtime.
- Random play-name overrides make the substitution with the requested
  `numerator/denominator` probability. A failed roll keeps the original name;
  the same model-chain availability gate still protects a successful roll.
- Random choices select between two custom animation names. The alternate uses
  the requested probability and the primary is the fallback; both still pass
  through the model-chain availability gate.
- A roll is reused for 75 milliseconds because KOTOR resolves one playback
  request separately for the body, head, and weapon models. This keeps all
  attached models on the same random variant without correlating later uses.
- The resolution sequence/readback API lets a consumer synchronize secondary
  effects, such as reference audio, to the name the playback hook actually
  selected rather than making a second independent random roll.
- Aligned timed sets switch only at configured whole-cycle multiples. Reissued
  source requests retain the current scheduled choice instead of rerolling.
- Synchronization groups require every source set to have the same ordered
  choices, interval, cycle step, and blend. Active group members then share one
  choice generation and one switch boundary; a late member joins the current
  choice and becomes frame-aligned at the next group transition.
- The compatible-body weapon profile reports `0 = blade`, `1 = lightsaber`,
  `2 = single-pistol model`, and `3 = unknown`. Pistol classification uses the
  shared `pstl` marker because some equipped items create both a base blaster
  model (for example `w_blstrpstl_015`) and an auxiliary pistol model (for
  example `w_DsrptPstl_001`). This prevents the latter from overwriting the
  ranged profile as a melee blade.
  The generic `w_HldOBlst` locomotion helper is intentionally ignored because
  it does not distinguish pistols from rifles; the `g1` ready/flourish family
  establishes the precise single-pistol profile and running preserves it.
- `MapWeaponAction` is retained as a compatibility wrapper for family `0`
  mappings.

Resolver families are `0 = any`, `1 = melee`, and `2 = ranged`. Resolver keys
currently support `0xff` as a wildcard. Lookup order is family exact match,
family key wildcards, then the same sequence against the `any` family. This
exists so the smoke-test patch can prove the hook path before the parameter
semantics are fully named.

The first K1 prototype hooks the fallback/default return paths in:

- `CSWCCreature::UpdateMeleeAttackData`
- `CSWCCreature::UpdateRangedAttackData`
- `CSWCAnimBase::GetAnimationName`
- `CSWCAnimBase::SetAnimation`

When vanilla falls through to the combat default paths, the hook resolves the
raw resolver tuple through the family-aware resolver map and swaps the returned
animation ID if a registered mapping exists. This preserves vanilla hardcoded
cases while creating an experimental escape hatch for unhandled tuples.
These combat epilogue hooks are non-returning: they restore KPM's wrapper-saved
state and emulate the stolen game epilogue directly because the overwritten
bytes include `RET` instructions.

When `CSWCAnimBase::GetAnimationName` cannot resolve an ID through
`animations.2da`, the hook checks the registry by ID. On a hit, it writes the
registered animation name into the function's output `CExoString` and resumes
the vanilla success path. On a miss, it resumes the vanilla failure path.

`CSWCAnimBase::SetAnimation` is hooked at function entry so development patches
can remap a vanilla animation ID to a registered custom ID before playback is
forwarded to the concrete animation implementation. Live testing showed vanilla
idle and locomotion IDs are not safe proof points because remapping them can
leave run/walk state stuck, so the current smoke test leaves those IDs alone.
The hook remains useful for narrowly scoped scripted or interaction-based test
triggers. In the current asset pipeline, a malformed MDL animation block can
still crash earlier during model/animation footprint setup.

Until the loader hook can inject rows into `animations.2da`, downstream patches
should use `RegisterAnimationWithId` with an ID that is already valid in the
active `animations.2da` file. `RegisterAnimation` still exists for the future
loader-backed path, but auto-assigned IDs are not safe for release content yet.

`Patches/CustomAnimationSmokeTest` is the current development harness. It
registers proof ID `10000`, installs the family-agnostic wildcard resolver
mapping, and resolves observed save-load animation IDs back to the registered
name through the `GetAnimationName` bypass. A live control run mapped those same
IDs to vanilla `dance` and reached both `Base PlayAnimation` and
`Gob::PlayAnimation`, proving the registry/name path. The intended custom target
is currently `kpmwin1`; if it visually A-poses while the same IDs can play
`dance`, the remaining issue is the exported MDL animation payload rather than
the KPM hook path.

The prototype supports the existing K1 1.03 targets plus the original K2 Steam
Aspyr executable. The current development mod list's K2 executable fingerprint
is also accepted after verifying that its PE layout and the complete
`Model::FindAnimation`, `AnimRun::Constructor`, and `Gob::PlayAnimation` code
regions are byte-identical to the original executable. The modded executable's
unrelated shader/data changes do not move or alter these hooks.

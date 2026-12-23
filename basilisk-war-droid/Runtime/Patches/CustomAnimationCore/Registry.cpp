#include "Registry.h"
#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <mutex>
#include <string>

namespace {
std::mutex registryMutex;
constexpr uint16_t InvalidAnimationId = 0xffff;
constexpr uint16_t FirstDynamicAnimationId = 65000;
std::atomic<uint32_t> randomState{
    static_cast<uint32_t>(
        std::chrono::high_resolution_clock::now().time_since_epoch().count()
    ) | 1u
};

uint32_t NextRandomValue() {
    uint32_t state = randomState.load(std::memory_order_relaxed);
    for (;;) {
        uint32_t next = state;
        next ^= next << 13;
        next ^= next >> 17;
        next ^= next << 5;
        if (next == 0) {
            next = 0x9e3779b9u;
        }
        if (randomState.compare_exchange_weak(
                state,
                next,
                std::memory_order_relaxed,
                std::memory_order_relaxed
            )) {
            return next;
        }
    }
}

std::string NormalizeLookupKey(const char* value) {
    std::string key(value ? value : "");
    std::transform(
        key.begin(),
        key.end(),
        key.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); }
    );
    return key;
}

std::string BuildModelPlayOverrideKey(const char* modelName, const char* fromName) {
    return NormalizeLookupKey(modelName) + "\n" + NormalizeLookupKey(fromName);
}
}

bool ResolverKey::operator==(const ResolverKey& other) const {
    return family == other.family && key1 == other.key1 && key2 == other.key2;
}

size_t ResolverKeyHash::operator()(const ResolverKey& key) const {
    return (static_cast<size_t>(key.family) << 16)
        | (static_cast<size_t>(key.key1) << 8)
        | key.key2;
}

CustomAnimationRegistry& CustomAnimationRegistry::Instance() {
    static CustomAnimationRegistry registry;
    return registry;
}

uint16_t CustomAnimationRegistry::RegisterAnimation(const char* name) {
    if (!name || !*name) {
        return InvalidAnimationId;
    }

    std::lock_guard<std::mutex> lock(registryMutex);

    const std::string key(name);
    auto existing = nameToId.find(key);
    if (existing != nameToId.end()) {
        return existing->second;
    }

    while (nextId != InvalidAnimationId && idToName.find(nextId) != idToName.end()) {
        ++nextId;
    }

    if (nextId == InvalidAnimationId) {
        return InvalidAnimationId;
    }

    const uint16_t id = nextId++;
    nameToId.emplace(key, id);
    idToName.emplace(id, key);
    return id;
}

bool CustomAnimationRegistry::RegisterAnimationWithId(const char* name, uint16_t id) {
    if (!name || !*name || id == InvalidAnimationId) {
        return false;
    }

    std::lock_guard<std::mutex> lock(registryMutex);

    const std::string key(name);
    auto existing = nameToId.find(key);
    if (existing != nameToId.end()) {
        return existing->second == id;
    }

    auto existingId = idToName.find(id);
    if (existingId != idToName.end() && existingId->second != key) {
        return false;
    }

    nameToId.emplace(key, id);
    idToName.emplace(id, key);
    if (id >= nextId && id < InvalidAnimationId) {
        nextId = static_cast<uint16_t>(id + 1);
    }
    return true;
}

bool CustomAnimationRegistry::MapWeaponAction(uint8_t weaponType, uint8_t actionKind, const char* animName) {
    return MapResolverAnimation(
        static_cast<uint8_t>(AnimationResolverFamily::Any),
        weaponType,
        actionKind,
        animName
    );
}

bool CustomAnimationRegistry::MapResolverAnimation(
    uint8_t resolverFamily,
    uint8_t key1,
    uint8_t key2,
    const char* animName
) {
    if (!animName || !*animName) {
        return false;
    }

    const uint16_t id = LookupAnimationId(animName);
    if (id == InvalidAnimationId) {
        return false;
    }

    std::lock_guard<std::mutex> lock(registryMutex);
    resolverToName[{ resolverFamily, key1, key2 }] = animName;
    return true;
}

bool CustomAnimationRegistry::MapAnimationIdOverride(uint16_t fromId, uint16_t toId) {
    if (fromId == InvalidAnimationId || toId == InvalidAnimationId) {
        return false;
    }

    std::lock_guard<std::mutex> lock(registryMutex);
    if (idToName.find(toId) == idToName.end()) {
        return false;
    }

    animationIdOverrides[fromId] = toId;
    return true;
}

bool CustomAnimationRegistry::MapPlayAnimationNameOverride(const char* fromName, const char* toName) {
    if (!fromName || !*fromName || !toName || !*toName) {
        return false;
    }

    std::lock_guard<std::mutex> lock(registryMutex);
    playAnimationNameOverrides[fromName] = toName;
    randomPlayAnimationNameOverrides.erase(fromName);
    return true;
}

bool CustomAnimationRegistry::MapPlayAnimationNameRandomOverride(
    const char* fromName,
    const char* toName,
    uint32_t numerator,
    uint32_t denominator
) {
    if (!fromName || !*fromName || !toName || !*toName
            || denominator == 0 || numerator == 0 || numerator > denominator) {
        return false;
    }

    std::lock_guard<std::mutex> lock(registryMutex);
    randomPlayAnimationNameOverrides[fromName] = {
        "", toName, numerator, denominator, 0, false
    };
    playAnimationNameOverrides.erase(fromName);
    return true;
}

bool CustomAnimationRegistry::MapPlayAnimationNameRandomChoice(
    const char* fromName,
    const char* primaryName,
    const char* alternateName,
    uint32_t alternateNumerator,
    uint32_t denominator
) {
    if (!fromName || !*fromName || !primaryName || !*primaryName
            || !alternateName || !*alternateName || denominator == 0
            || alternateNumerator == 0 || alternateNumerator >= denominator) {
        return false;
    }

    std::lock_guard<std::mutex> lock(registryMutex);
    randomPlayAnimationNameOverrides[fromName] = {
        primaryName,
        alternateName,
        alternateNumerator,
        denominator,
        0,
        false,
    };
    playAnimationNameOverrides.erase(fromName);
    return true;
}

bool CustomAnimationRegistry::UnmapPlayAnimationNameOverride(const char* fromName) {
    if (!fromName || !*fromName) {
        return false;
    }

    std::lock_guard<std::mutex> lock(registryMutex);
    const size_t deterministicRemoved = playAnimationNameOverrides.erase(fromName);
    const size_t randomRemoved = randomPlayAnimationNameOverrides.erase(fromName);
    return deterministicRemoved != 0 || randomRemoved != 0;
}

bool CustomAnimationRegistry::MapPlayAnimationNameOverrideForModel(
    const char* modelName,
    const char* fromName,
    const char* toName
) {
    if (!modelName || !*modelName || !fromName || !*fromName || !toName || !*toName) {
        return false;
    }

    std::lock_guard<std::mutex> lock(registryMutex);
    playAnimationNameOverridesByModel[BuildModelPlayOverrideKey(modelName, fromName)] = toName;
    return true;
}

const char* CustomAnimationRegistry::LookupRegisteredAnim(uint8_t weaponType, uint8_t actionKind) {
    return LookupRegisteredResolverAnim(
        static_cast<uint8_t>(AnimationResolverFamily::Any),
        weaponType,
        actionKind
    );
}

const char* CustomAnimationRegistry::LookupRegisteredResolverAnim(
    uint8_t resolverFamily,
    uint8_t key1,
    uint8_t key2
) {
    std::lock_guard<std::mutex> lock(registryMutex);

    const ResolverKey candidates[] = {
        { resolverFamily, key1, key2 },
        { resolverFamily, key1, WildcardKey },
        { resolverFamily, WildcardKey, key2 },
        { resolverFamily, WildcardKey, WildcardKey },
        { static_cast<uint8_t>(AnimationResolverFamily::Any), key1, key2 },
        { static_cast<uint8_t>(AnimationResolverFamily::Any), key1, WildcardKey },
        { static_cast<uint8_t>(AnimationResolverFamily::Any), WildcardKey, key2 },
        { static_cast<uint8_t>(AnimationResolverFamily::Any), WildcardKey, WildcardKey },
    };

    for (const ResolverKey& candidate : candidates) {
        auto existing = resolverToName.find(candidate);
        if (existing != resolverToName.end()) {
            return existing->second.c_str();
        }
    }

    return nullptr;
}

uint16_t CustomAnimationRegistry::LookupAnimationIdOverride(uint16_t fromId) {
    if (fromId == InvalidAnimationId) {
        return InvalidAnimationId;
    }

    std::lock_guard<std::mutex> lock(registryMutex);

    auto existing = animationIdOverrides.find(fromId);
    if (existing == animationIdOverrides.end()) {
        return InvalidAnimationId;
    }
    return existing->second;
}

const char* CustomAnimationRegistry::LookupPlayAnimationNameOverride(const char* fromName) {
    if (!fromName || !*fromName) {
        return nullptr;
    }

    std::lock_guard<std::mutex> lock(registryMutex);

    auto existing = playAnimationNameOverrides.find(fromName);
    if (existing != playAnimationNameOverrides.end()) {
        return existing->second.c_str();
    }

    auto random = randomPlayAnimationNameOverrides.find(fromName);
    return random == randomPlayAnimationNameOverrides.end()
        ? nullptr
        : random->second.toName.c_str();
}

const char* CustomAnimationRegistry::LookupPlayAnimationNameOverrideForModel(
    const char* modelName,
    const char* fromName
) {
    if (!fromName || !*fromName) {
        return nullptr;
    }

    std::lock_guard<std::mutex> lock(registryMutex);

    if (modelName && *modelName) {
        auto modelSpecific = playAnimationNameOverridesByModel.find(
            BuildModelPlayOverrideKey(modelName, fromName)
        );
        if (modelSpecific != playAnimationNameOverridesByModel.end()) {
            return modelSpecific->second.c_str();
        }
    }

    auto generic = playAnimationNameOverrides.find(fromName);
    if (generic != playAnimationNameOverrides.end()) {
        return generic->second.c_str();
    }

    auto random = randomPlayAnimationNameOverrides.find(fromName);
    return random == randomPlayAnimationNameOverrides.end()
        ? nullptr
        : random->second.toName.c_str();
}

const char* CustomAnimationRegistry::ResolvePlayAnimationNameOverrideForModel(
    const char* modelName,
    const char* fromName
) {
    if (!fromName || !*fromName) {
        return nullptr;
    }

    std::lock_guard<std::mutex> lock(registryMutex);

    if (modelName && *modelName) {
        auto modelSpecific = playAnimationNameOverridesByModel.find(
            BuildModelPlayOverrideKey(modelName, fromName)
        );
        if (modelSpecific != playAnimationNameOverridesByModel.end()) {
            return modelSpecific->second.c_str();
        }
    }

    auto deterministic = playAnimationNameOverrides.find(fromName);
    if (deterministic != playAnimationNameOverrides.end()) {
        return deterministic->second.c_str();
    }

    auto random = randomPlayAnimationNameOverrides.find(fromName);
    if (random == randomPlayAnimationNameOverrides.end()) {
        return nullptr;
    }
    RandomPlayAnimationOverride& choice = random->second;
    const uint64_t nowMilliseconds = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()
        ).count()
    );
    // One creature request reaches the resolver separately for its body and
    // attached head/weapon models. Reuse the roll briefly so every model in
    // that playback transaction receives the same custom animation family.
    bool alternate = choice.cachedAlternate;
    if (!choice.cachedAtMilliseconds
            || nowMilliseconds - choice.cachedAtMilliseconds > 75u) {
        alternate = (NextRandomValue() % choice.denominator) < choice.numerator;
        choice.cachedAtMilliseconds = nowMilliseconds;
        choice.cachedAlternate = alternate;
    }
    if (alternate) {
        return choice.toName.c_str();
    }
    return choice.fallbackName.empty() ? nullptr : choice.fallbackName.c_str();
}

uint16_t CustomAnimationRegistry::LookupAnimationId(const char* name) {
    if (!name || !*name) {
        return InvalidAnimationId;
    }

    std::lock_guard<std::mutex> lock(registryMutex);

    auto existing = nameToId.find(name);
    if (existing == nameToId.end()) {
        return InvalidAnimationId;
    }
    return existing->second;
}

const char* CustomAnimationRegistry::LookupAnimationNameById(uint16_t id) {
    if (id == InvalidAnimationId) {
        return nullptr;
    }

    std::lock_guard<std::mutex> lock(registryMutex);

    auto existing = idToName.find(id);
    if (existing == idToName.end()) {
        return nullptr;
    }
    return existing->second.c_str();
}

void CustomAnimationRegistry::Clear() {
    std::lock_guard<std::mutex> lock(registryMutex);
    nameToId.clear();
    idToName.clear();
    resolverToName.clear();
    animationIdOverrides.clear();
    playAnimationNameOverrides.clear();
    playAnimationNameOverridesByModel.clear();
    randomPlayAnimationNameOverrides.clear();
    nextId = FirstDynamicAnimationId;
}

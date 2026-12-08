#pragma once
// Internal source-only helper: no exported layout/observer identity change.
#include <cstdint>
#include <cstdio>
namespace kja_s1_root_route {
enum class Command : uint32_t { none = 0, plan = 1, admit = 2, stop = 3, report = 4 };
enum class Result { delegated, refused, handled };
constexpr bool equal(const char* a, const char* b) {
    if (!a || !b) return false;
    for (; *a && *a == *b; ++a, ++b) {}
    return *a == *b;
}
constexpr Command parse(const char* s) {
    return equal(s, "hair observer root plan")     ? Command::plan
           : equal(s, "hair observer root admit")  ? Command::admit
           : equal(s, "hair observer root stop")   ? Command::stop
           : equal(s, "hair observer root report") ? Command::report
                                                   : Command::none;
}
template <class Delegate, class Run>
Result dispatch(const char* text, bool owner_thread, bool exact, bool console_open, bool busy, Delegate delegate,
                Run run) {
    const auto command = parse(text);
    if (command == Command::none) {
        delegate();
        return Result::delegated;
    }
    if (!owner_thread || !exact || !console_open || (command == Command::report && busy)) return Result::refused;
    return run(command) ? Result::handled : Result::refused;
}
constexpr unsigned ring_capacity = 64, line_bytes = 384, max_lines = 66, max_output_bytes = line_bytes * max_lines;
template <class Status, class Snapshot, class Read, class Log>
bool report(uint32_t pid, uint32_t thread, bool owner_thread, bool exact, bool console_open, Snapshot snapshot,
            Read read, Log log) {
    if (!pid || !thread || !owner_thread || !exact || !console_open) return false;
    Status status{};
    if (!snapshot(&status) || !status.configured || status.busy) return false;
    if (status.last.serial && status.last.native_thread != thread) return false;
    char line[line_bytes]{};
    const auto last = status.last.serial, first = last > ring_capacity ? last - ring_capacity + 1 : uint64_t(1);
    std::snprintf(
        line, sizeof line,
        "JR01 REPORT begin pid=%u thread=%u revision=%llu enabled=%u faulted=%u busy=0 attempts=%llu delivered=%llu refused=%llu faults=%llu first=%llu last=%llu identities=unknown completion=unknown",
        pid, thread, (unsigned long long)status.revision, unsigned(status.enabled), unsigned(status.faulted),
        (unsigned long long)status.attempts, (unsigned long long)status.delivered, (unsigned long long)status.refused,
        (unsigned long long)status.faults, (unsigned long long)(last ? first : 0), (unsigned long long)last);
    log(line);
    unsigned emitted = 0, missing = 0;
    for (uint64_t serial = first; last && serial <= last && emitted + missing < ring_capacity; ++serial) {
        auto event = status.last;
        if (!read(serial, &event) || event.serial != serial || event.native_thread != thread) {
            ++missing;
            continue;
        }
        char model[33]{};
        constexpr char hex[] = "0123456789abcdef";
        for (unsigned i = 0; i < 16; ++i) {
            const auto byte = static_cast<unsigned char>(event.native_model.bytes[i]);
            model[i * 2] = hex[byte >> 4];
            model[i * 2 + 1] = hex[byte & 15];
        }
        std::snprintf(
            line, sizeof line,
            "JR01 REPORT event serial=%llu thread=%u site=%08x resume=%08x slot=%08x callee=%08x exact_text=%u raw_fe=%08x raw_type=%08x origin=%u resref16=%s actor_known=%u area_known=%u head_generation_known=%u",
            (unsigned long long)event.serial, event.native_thread, event.site_rva, event.resume_rva, event.call_slot,
            event.native_call_rva, unsigned(event.native_call_in_exact_text), event.raw_fe, event.raw_model_type,
            unsigned(event.origin), model, unsigned(event.actor_known), unsigned(event.area_known),
            unsigned(event.head_generation_known));
        log(line);
        ++emitted;
        if (serial == ~uint64_t(0)) break;
    }
    std::snprintf(
        line, sizeof line,
        "JR01 REPORT end pid=%u thread=%u revision=%llu emitted=%u missing=%u evicted_before=%llu bounds=64/384 no_mutation=1",
        pid, thread, (unsigned long long)status.revision, emitted, missing, (unsigned long long)(last ? first - 1 : 0));
    log(line);
    return true;
}
}

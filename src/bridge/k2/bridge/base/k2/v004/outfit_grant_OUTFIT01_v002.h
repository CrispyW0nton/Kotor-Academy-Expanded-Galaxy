#pragma once
#include "outfit_grant_OUTFIT01_v001.h"
#include "chargen_choices_RACE01UI_v001.h"
namespace kja_outfit_grant {
// Register receive with ChoiceHandoff::subscribe(Consumer::outfit,...). The integrator must fill event from the SAME
// verified first-ENGAGE before dispatch. No registration or native lifecycle inference happens automatically here.
template <class IO> struct Sink {
    Config config;
    Event event;
    Consumer consumer;
    IO& io;
    Result last = Result::ignored;
    explicit Sink(IO& adapter) : io(adapter) {}
    static bool marker_succeeded(Result r) {
        return r == Result::already_present || r == Result::granted || r == Result::equipped || r == Result::occupied ||
               r == Result::equip_fault;
    }
    static bool receive(void* context, const kja_chargen_choices::ChargenChoices& choices) {
        if (!context) return false;
        auto& self = *static_cast<Sink*>(context);
        if (!self.consumer.commit(choices_from(choices))) return false;
        // A native provenance implementation is required to supply this matching epoch.
        self.last = self.consumer.on_engage(self.config, self.event, self.io);
        return marker_succeeded(self.last);
    }
    Result subsequent_engage(const Event& e) {
        event = e;
        last = consumer.on_engage(config, event, io);
        return last;
    }
    void cancel_or_load() {
        consumer.cancel_or_load();
        event = Event{};
        last = Result::ignored;
    }
};
}

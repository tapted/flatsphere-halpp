#pragma once

#include "espbase/esp_result.hpp"
#include "halpp/audio/es8311.hpp"
#include "halpp/audio/mixer.hpp"

class AudioSystem
{
public:
    constexpr AudioSystem() : mixer_(speaker_) {}

    // Refcounted TX lifecycle: multiple concurrent streams share one active Mixer/Speaker.
    // end_tx(true) forces teardown for deep sleep.
    EspResult<> begin_tx();
    EspResult<> end_tx(bool powerdown = false);
    int tx_refcount() const;

    constexpr halpp::audio::Mixer& mixer() { return mixer_; }
    constexpr halpp::audio::Speaker& speaker() { return speaker_; }

private:
    halpp::Es8311 speaker_;
    halpp::audio::Mixer mixer_;
    int tx_refcount_ = 0;
};

constinit extern AudioSystem audio_system;

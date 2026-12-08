#pragma once

#include "halpp/boards/waveshare_185c_v2.hpp"

namespace halpp::board
{

    struct config : boards::Waveshare185CV2
    {
        struct Audio : boards::Waveshare185CV2::Audio
        {
            // Match sanoTTS output (22050 Hz mono 16-bit PCM) directly with no resampling.
            static constexpr uint32_t SAMPLE_RATE = 22050;
            static constexpr uint32_t MIC_SAMPLE_RATE = SAMPLE_RATE;
            static constexpr bool IS_STEREO = false;
            static constexpr i2s_slot_mode_t SLOT_MODE = I2S_SLOT_MODE_MONO;
            // TX-only for now (no mic active); avoids allocating an unused RX channel.
            static constexpr gpio_num_t PIN_DATA_IN = GPIO_NUM_NC;
        };
    };

} // namespace halpp::board

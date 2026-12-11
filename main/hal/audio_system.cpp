#include "hal/audio_system.hpp"

#include <mutex>

namespace
{
    std::mutex& tx_mutex()
    {
        static std::mutex m;
        return m;
    }
} // namespace

constinit AudioSystem audio_system;

EspResult<> AudioSystem::begin_tx()
{
    std::lock_guard<std::mutex> lock(tx_mutex());
    if (tx_refcount_ == 0)
    {
        if (EspError err = mixer_.begin())
        {
            return err;
        }
    }
    ++tx_refcount_;
    return ESP_OK;
}

EspResult<> AudioSystem::end_tx(bool powerdown)
{
    std::lock_guard<std::mutex> lock(tx_mutex());
    if (powerdown)
    {
        tx_refcount_ = 0;
        mixer_.end();
        return speaker_.end_tx(true);
    }
    if (tx_refcount_ <= 0)
    {
        return ESP_OK;
    }
    if (--tx_refcount_ == 0)
    {
        mixer_.end();
        return speaker_.end_tx(false);
    }
    return ESP_OK;
}

int AudioSystem::tx_refcount() const
{
    std::lock_guard<std::mutex> lock(tx_mutex());
    return tx_refcount_;
}

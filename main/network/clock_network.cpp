#include "network/clock_network.hpp"

#include <atomic>
#include <ctime>
#include <esp_log.h>

#include "espbase/main_loop.hpp"
#include "halpp/display/dpp_overlay.hpp"
#include "halpp/network/default_network.hpp"
#include "halpp/rtc/pcf85063.hpp"

namespace flatsphere
{
    namespace
    {
        constexpr char TAG[] = "ClockNetwork";

        void sync_rtc_from_system_time(void*)
        {
            time_t now;
            struct tm timeinfo{};
            time(&now);
            localtime_r(&now, &timeinfo);

            if (EspError err = halpp::Pcf85063A::default_instance().set_datetime(&timeinfo))
            {
                err.log(TAG, "Failed to update RTC from NTP");
                return;
            }
            ESP_LOGI(TAG, "Updated RTC from NTP: %04d-%02d-%02d %02d:%02d:%02d",
                     timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
                     timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
        }

        class ClockNetwork final : public DefaultNetwork
        {
        public:
            constexpr ClockNetwork() = default;

            void provision(const std::string& qrcode) override
            {
                dpp_overlay_.show(qrcode);
            }

            void network_ready(const esp_netif_ip_info_t& ip_info) override
            {
                DefaultNetwork::network_ready(ip_info);
                dpp_overlay_.dismiss();
            }

        private:
            halpp::display::DppOverlay dpp_overlay_;
        };

        constinit ClockNetwork clock_network;
        std::atomic<bool> ntp_synced{false};
    } // namespace

    void start_network()
    {
        DefaultNetwork::time_sync_callback = [](struct timeval* /*tv*/)
        {
            ntp_synced.store(true, std::memory_order_release);
            main_loop.push_func(sync_rtc_from_system_time);
        };
        clock_network.start().log_error(TAG, "network.start()");
    }

    bool is_ntp_synced()
    {
        return ntp_synced.load(std::memory_order_acquire);
    }

} // namespace flatsphere

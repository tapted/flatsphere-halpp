#pragma once

namespace flatsphere
{

    // Starts Wi-Fi, SNTP (DHCP NTP server with pool.ntp.org fallback), RTC sync on NTP update,
    // and the LVGL DPP QR provisioning overlay when no Wi-Fi credentials are configured.
    void start_network();

    // Returns true once at least one SNTP time synchronization has completed.
    bool is_ntp_synced();

} // namespace flatsphere

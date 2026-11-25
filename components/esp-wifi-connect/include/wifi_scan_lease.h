#ifndef WIFI_SCAN_LEASE_H_
#define WIFI_SCAN_LEASE_H_

/**
 * Active scan result lease (the single system-wide coordination point).
 *
 * ESP-IDF: the AP table of a given WIFI_EVENT_SCAN_DONE can be taken only once by esp_wifi_scan_get_ap_records.
 * Consumers such as WifiStation must skip fetching the table while IsHeld(), leaving the results to the lease holder;
 * when skipping they should still maintain their own scan timers to avoid gaps during the lease.
 *
 * The holder (e.g. factory-test standalone scan) must ensure: TryAcquire -> scan_stop -> scan_start -> fetch table in handler -> Release.
 * Release on every failure path; holding the lease long-term across modules is forbidden.
 */
namespace WifiScanLease {

bool TryAcquire(const char* owner_tag);
void Release();
bool IsHeld();

}  // namespace WifiScanLease

#endif  // WIFI_SCAN_LEASE_H_

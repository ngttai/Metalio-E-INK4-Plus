#pragma once

#include <string>

/**
 * Persistence of OTA "ignore this upgrade" (NVS).
 * Stores the ignored target firmware version; the confirm dialog is not shown again at boot for the same version.
 * "Remind me next time" does not write here.
 */
namespace OtaIgnore {

std::string Get();
void Set(const std::string& firmware_version);
void Clear();
bool IsIgnored(const std::string& firmware_version);

}  // namespace OtaIgnore

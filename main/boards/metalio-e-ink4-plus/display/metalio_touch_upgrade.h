#pragma once
#include <stdbool.h>

/**
 * @brief Check and upgrade touch firmware after EPD/I2C init and before touch sampling and background tasks start
 * @return true if upgrade is disabled, no update is needed or the upgrade succeeded; false on failure
 */
bool MetalioTouch_UpgradeOnBoot();

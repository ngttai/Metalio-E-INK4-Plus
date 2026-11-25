#pragma once
#include <lvgl.h>
#include "app_store/app_store.h"

class AppStoreScreen {
public:
    /** @brief Create the app store and installed app management page */
    static lv_obj_t* Create();
    /** @brief On standby, cancel in-flight requests and release the network keep-alive; restore foreground keep-alive after wake */
    static void SetStandby(bool standby);
    /** @brief Asynchronously open the specified local app */
    static void Launch(const AppStore::Item& item);
};

#include "wallpaper_screen/wallpaper_screen.h"
#include "wallpaper_screen/wallpaper_screen_priv.h"
#include "wallpaper_screen/wallpaper_active.h"
#include "wallpaper_screen/preview/wallpaper_adjust.h"
#include "wallpaper_screen/wallpaper_list.h"
#include "wallpaper_screen/wallpaper_multi.h"
#include "wallpaper_screen/preview/wallpaper_preview.h"
#include "wallpaper_screen/wallpaper_ui_helpers.h"

#include <lvgl.h>
#include <algorithm>
#include <cstring>
#include <esp_log.h>

#include "assets/lang_config.h"
#include "SdCardManager.hpp"
#include "screen_common.h"
#include "vk_key_handler.h"
#include "vk_page_repeat.h"

static bool s_return_to_reading = false; // Exit target for the reading settings entry
static bool s_return_requested = false; // Perform the requested return after save completes

bool Wallpaper_ReturnToReading(bool request) {
    if (!s_return_to_reading) return false;
    s_return_requested |= request;
    if (s_return_requested && !Wallpaper_State().workers.enable_busy.load()) {
        s_return_requested = false;
        ScreenNavigateBack();
    }
    return true;
}

WallpaperUiState& Wallpaper_State() {
    static WallpaperUiState s;
    return s;
}

void AsyncCloseWallpaperDialog(void* /*user_data*/) {
    Wallpaper_CloseDialog();
}

void AsyncExitAdjustMode(void* /*user_data*/) {
    ExitAdjustMode(true);
}

void AsyncClosePreview(void* /*user_data*/) {
    ESP_LOGI(TAG, "async ClosePreview begin");
    ClosePreview();
    ESP_LOGI(TAG, "async ClosePreview done");
}

void ShowMode(UiMode mode) {
    Wallpaper_State().mode = mode;
    if (Wallpaper_State().ui.list_body != nullptr) {
        if (mode == UiMode::kList) {
            lv_obj_clear_flag(Wallpaper_State().ui.list_body, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(Wallpaper_State().ui.list_body, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (Wallpaper_State().ui.preview_body != nullptr) {
        if (mode == UiMode::kPreview) {
            lv_obj_clear_flag(Wallpaper_State().ui.preview_body, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(Wallpaper_State().ui.preview_body, LV_OBJ_FLAG_HIDDEN);
        }
    }
    RefreshWpFooterMode();
}

bool WallpaperPageRepeatStep(int page_delta) {
    if (page_delta == 0 || Wallpaper_State().mode != UiMode::kList) {
        return false;
    }
    const int last = std::max(0, Wallpaper_ListPageCount() - 1);
    int next = Wallpaper_State().list.list_page + page_delta;
    if (next < 0) {
        next = 0;
    } else if (next > last) {
        next = last;
    }
    if (next == Wallpaper_State().list.list_page) {
        return false;
    }
    Wallpaper_State().list.list_page = next;
    RequestWallpaperListRebuild(true);
    return page_delta < 0 ? Wallpaper_State().list.list_page > 0 : Wallpaper_State().list.list_page < last;
}

static bool CancelWallpaperBatchForKey(const char* key) {
    if (!key || Wallpaper_State().mode != UiMode::kList ||
        (!Wallpaper_State().list.multi && !Wallpaper_State().workers.delete_busy.load()) ||
        (std::strcmp(key, "vk_prev") != 0 && std::strcmp(key, "vk_home") != 0)) {
        return false;
    }
    if (!ScreenLvAsync([](void*) { OnWpMultiCancel(nullptr); })) {
        ESP_LOGW(TAG, "batch cancel UI delivery unavailable");
    }
    return true;
}

bool Wallpaper_OnVkKeyLongPress(const char* key) {
    if (CancelWallpaperBatchForKey(key)) {
        return true;
    }
    if (s_return_to_reading && key && std::strcmp(key, "vk_home") == 0) {
        Wallpaper_ReturnToReading(true);
        return true;
    }
    return VkPageRepeatTryStart(key, WallpaperPageRepeatStep);
}

bool Wallpaper_OnVkKeyPressUp(const char* key) {
    return VkPageRepeatOnPressUp(key);
}

bool Wallpaper_OnVkKey(const char* key) {
    if (key == nullptr) {
        return false;
    }
    if (CancelWallpaperBatchForKey(key)) return true;
    if (Wallpaper_State().mode == UiMode::kPreview) {
        // Close the dialog first, keep the current preview
        if (Wallpaper_State().ui.dialog_mask != nullptr &&
            (std::strcmp(key, "vk_prev") == 0 || std::strcmp(key, "vk_home") == 0)) {
            ScreenLvAsync(AsyncCloseWallpaperDialog);
            return true;
        }
        // Adjust mode: Back/Home exits adjust first (discarding unsaved transform), not closing the preview directly
        if (Wallpaper_State().preview.adjust_open &&
            (std::strcmp(key, "vk_prev") == 0 || std::strcmp(key, "vk_home") == 0)) {
            if (Wallpaper_State().workers.save_busy.load()) {
                ++Wallpaper_State().epoch;
            }
            ScreenLvAsync(AsyncExitAdjustMode);
            return true;
        }
        // Detail page: vk_home / vk_prev both return to the grid (not directly to the system home)
        if (std::strcmp(key, "vk_prev") == 0 || std::strcmp(key, "vk_home") == 0) {
            ESP_LOGI(TAG, "%s preview -> queue ClosePreview", key);
            ScreenLvAsync(AsyncClosePreview);
            return true;
        }
        if (std::strcmp(key, "vk_next") == 0) {
            return true;
        }
        return false;
    }
    if (std::strcmp(key, "vk_prev") == 0) {
        if (Wallpaper_State().list.list_page > 0) {
            --Wallpaper_State().list.list_page;
            ESP_LOGI(TAG, "vk_prev list -> page %d queue rebuild", Wallpaper_State().list.list_page + 1);
            RequestWallpaperListRebuild(true);
            return true;
        }
        if (Wallpaper_ReturnToReading(true)) return true;
        return false;
    }
    if (std::strcmp(key, "vk_next") == 0) {
        if (Wallpaper_State().list.list_page + 1 < Wallpaper_ListPageCount()) {
            ++Wallpaper_State().list.list_page;
            ESP_LOGI(TAG, "vk_next list -> page %d queue rebuild", Wallpaper_State().list.list_page + 1);
            RequestWallpaperListRebuild(true);
        } else {
            ESP_LOGI(TAG, "vk_next list already last page=%d", Wallpaper_State().list.list_page + 1);
        }
        return true;
    }
    if (s_return_to_reading && std::strcmp(key, "vk_home") == 0) {
        Wallpaper_ReturnToReading(true);
        return true;
    }
    return false;
}

void Wallpaper_OnScreenDeleted(lv_event_t* e) {
    if (lv_event_get_target(e) != Wallpaper_State().ui.screen) {
        return;
    }
    CancelWallpaperDirectory();
    Wallpaper_State().screen_alive = false;
    ++Wallpaper_State().epoch;  // Invalidate in-flight preview/thumb/enable/delete/save callbacks
    CancelThumbFill();
    // First tear down widgets referencing RasterImage; the thumbnail cache is reused in-process so the next app entry avoids a white screen
    DetachRasterUsers();
    ClearPreviewImage();
    Wallpaper_State().preview.idx = -1;
    Wallpaper_State().mode = UiMode::kList;
    Wallpaper_State().list.multi = false;
    Wallpaper_State().preview.adjust_open = false;
    ResetOrientState();
    Wallpaper_State().list.selected.clear();
    Wallpaper_State().list.suppress_click_until_us = 0;
    Wallpaper_State().list.suppress_click_idx = -1;
    Wallpaper_State().workers.delete_cancel.store(true);
    ScreenPaintCoalesceReset(&Wallpaper_State().wp_check_paint);
    ScreenPaintCoalesceReset(&Wallpaper_State().wallpaper_paint);
    Wallpaper_State().ui = {};
}

lv_obj_t* WallpaperScreen::Create() {
    s_return_to_reading = false;
    s_return_requested = false;
    // Old screen may still be in async delete: tear down references first, increment epoch to drop in-flight tasks; thumbnails are reused per file
    Wallpaper_State().workers.delete_cancel.store(true);
    CancelWallpaperDirectory();
    Wallpaper_State().screen_alive = false;
    ++Wallpaper_State().epoch;
    CancelThumbFill();
    DetachRasterUsers();
    ClearPreviewImage();
    Wallpaper_State().ui = {};
    Wallpaper_State().mode = UiMode::kList;
    Wallpaper_State().list.list_page = 0;
    Wallpaper_State().preview.idx = -1;
    Wallpaper_State().list.multi = false;
    Wallpaper_State().preview.adjust_open = false;
    ResetOrientState();
    Wallpaper_State().list.selected.clear();
    Wallpaper_State().list.suppress_click_until_us = 0;
    Wallpaper_State().list.suppress_click_idx = -1;
    ScreenPaintCoalesceReset(&Wallpaper_State().wp_check_paint);
    ScreenPaintCoalesceReset(&Wallpaper_State().wallpaper_paint);

    Wallpaper_State().sd_ready = SdCardManager::GetInstance().IsMounted() && SdEnsureAppLayout();
    // Do not read NVS in the LVGL task: use only the in-memory cache / SD fallback; NVS is hydrated in the background.
    RefreshActiveName();
    if (Wallpaper_State().sd_ready) {
        CollectWallpapers();
    } else {
        Wallpaper_State().list.files.clear();
        Wallpaper_State().list.thumbs.clear();
    }
    Wallpaper_State().list.selected.clear();

    ScreenSetIsHome(false);

    lv_obj_t* scr = lv_obj_create(nullptr);
    Wallpaper_DisableScroll(scr);
    lv_obj_set_style_bg_color(scr, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_text_font(scr, Wallpaper_UiFont(), 0);
    lv_obj_set_style_text_color(scr, lv_color_black(), 0);
    Wallpaper_State().ui.screen = scr;
    lv_obj_add_event_cb(scr, Wallpaper_OnScreenDeleted, LV_EVENT_DELETE, nullptr);

    EpdStatusBar status = ScreenCreateStatusBar(scr);
    Wallpaper_State().ui.status_label = status.status_label;
    if (status.status_label) {
        lv_label_set_text(status.status_label, Lang::Strings::HOME_APP_WALLPAPER);
    }
    if (status.notification_label) {
        lv_obj_add_flag(status.notification_label, LV_OBJ_FLAG_HIDDEN);
    }

    Wallpaper_State().list.body_h = LV_VER_RES - status.height - kFooterH;
    Wallpaper_State().list.list_per_page = kGridCols * kGridRows;
    // Nine cells evenly divide the usable width/height (still fills with larger spacing; no longer squash covers to 4:3)
    Wallpaper_State().list.grid_cell_w = (Wallpaper_ContentWidth() - kGridColGap * (kGridCols - 1)) / kGridCols;
    {
        const lv_coord_t usable = Wallpaper_State().list.body_h - kPad * 2;
        lv_coord_t cover_h = (usable - kGridRowGap * (kGridRows - 1)) / kGridRows;
        if (cover_h < 72) {
            cover_h = 72;
        }
        Wallpaper_State().list.grid_cover_h = cover_h;
    }

    BuildListBody(scr, status.height);
    BuildPreviewBody(scr, status.height);
    BuildFooter(scr);

    Wallpaper_State().decode_paused.store(false);
    Wallpaper_State().screen_alive = true;
    RebuildListPage();
    ShowMode(UiMode::kList);
    // Hydrate NVS -> cache in the background, then lv_async refresh the power-off/standby markers
    Wallpaper_RequestHydrateFromNvs(OnActiveHydrated, nullptr);

    VkKey_AttachScreen(scr, kScreenId,
                       VkKeyScreenDesc{WallpaperScreen::Create, Wallpaper_OnVkKey, nullptr, nullptr, nullptr,
                                       nullptr, Wallpaper_OnVkKeyLongPress, Wallpaper_OnVkKeyPressUp});
    return scr;
}

lv_obj_t* WallpaperScreen::CreateForReading() {
    auto* screen = Create();
    s_return_to_reading = true;
    VkKey_SetScreenFactory(kScreenId, CreateForReading);
    return screen;
}

bool Wallpaper_DecodeCancelled(void* context) {
    const auto* token = static_cast<const WallpaperDecodeToken*>(context);
    auto& state = Wallpaper_State();
    return !state.screen_alive.load() || state.decode_paused.load() ||
        token->epoch != state.epoch.load() || token->generation != state.decode_generation.load();
}

void WallpaperScreen::SetDecodePaused(bool paused) {
    auto& state = Wallpaper_State();
    state.decode_paused.store(paused);
    if (!state.screen_alive.load()) return;
    if (paused) {
        Wallpaper_CloseDialog();
        state.decode_generation.fetch_add(1);
        CancelThumbFill();
    } else if (state.mode == UiMode::kPreview) {
        UpdateEnableButtonUi();
        UpdateAdjustUi();
        if (state.preview.raster == nullptr) ScheduleLoadPreview(state.preview.idx);
    } else {
        ScheduleThumbFill();
    }
}

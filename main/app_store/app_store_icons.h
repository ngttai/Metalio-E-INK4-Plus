#pragma once
#include <array>
#include <cstdio>
#include <memory>
#include <lvgl.h>

namespace AppStore { struct Item; }
namespace AppStoreIcons {
struct Icon {
    alignas(4) std::array<unsigned char, 2056> pixels{}; // LVGL palette and monochrome pixels
    lv_image_dsc_t image{}; // References pixel data in the same object
};
/** @brief Return the app store embedded icon or the generic icon */
const lv_image_dsc_t* Source(const char* app_id);
/** @brief Return the icon bundled in the app ELF, using the generic icon if missing */
const lv_image_dsc_t* Source(const AppStore::Item& item);
/** @brief Set the icon source; pre-scale the 128-pixel monochrome icon to 1-128 pixels, freed with the widget */
void SetSource(lv_obj_t* image, const void* source, int edge);
/** @brief Decode a version 1 XZIC monochrome icon resource */
std::shared_ptr<const Icon> Decode(const unsigned char* data, size_t size);
/** @brief Read the icon from the ELF non-executable resource segment without loading or running the app */
std::shared_ptr<const Icon> ReadElf(FILE* file, size_t size);
}

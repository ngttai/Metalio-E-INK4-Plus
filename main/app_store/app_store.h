#pragma once
#include <atomic>
#include <memory>
#include <string>
#include <vector>
#include <cJSON.h>
#include <esp_elf.h>

namespace AppStoreIcons { struct Icon; }

namespace AppStore {
struct Item {
    std::string id; // Server package identifier
    std::string app_id; // Stable app identifier
    std::string installed_name; // Local install directory and ELF file name prefix
    std::string name; // Chinese name
    std::string name_en; // English name
    std::string summary; // Chinese summary
    std::string summary_en; // English summary
    std::string category; // Chinese category
    std::string category_en; // English category
    std::string description; // Chinese description
    std::string description_en; // English description
    std::string languages; // Comma-separated supported language codes
    std::string provider; // App provider name
    std::string release_notes; // Chinese release notes
    std::string release_notes_en; // English release notes
    std::string uploaded_at; // Upload time of this version, RFC 3339
    std::string version; // Three-part numeric version
    std::string sha256; // ELF content digest
    std::shared_ptr<const AppStoreIcons::Icon> icon; // Icon from the ELF; copies share immutable data
    size_t size = 0; // ELF byte count
};
/** @brief Read and restore the installed app manifest without network requests */
bool Scan(std::vector<Item>& items, std::string& error);
struct CatalogPage {
    size_t number = 1; // Current page, starting at one
    size_t total = 0; // Total number of compatible apps online
    bool expired = false; // Request snapshot expired; the first page must be refreshed
    bool more = false; // Whether there is a next page
    std::string revision; // Stable catalog snapshot
};
/** @brief Get a single page of compatible apps from the server */
bool Fetch(const std::string& server, std::vector<Item>& items, std::string& error, const std::atomic<bool>& cancelled, CatalogPage* page = nullptr);
/** @brief Query a compatible new version of the given app without changing local install state */
bool CheckUpdate(const std::string& server, const Item& current, Item& candidate, bool& available, std::string& error, const std::atomic<bool>& cancelled);
/** @brief Get details of the given version; on offline failure local info is kept */
bool Detail(const std::string& server, Item& item, std::string& error, const std::atomic<bool>& cancelled);
struct Progress {
    std::atomic<size_t> bytes{0}; // Bytes written to SD
    std::atomic<size_t> total{0}; // Total bytes of the current package
    std::atomic<bool> verifying{false}; // Validating or committing the install
};
/** @brief Download, strictly validate and switch the installed version */
bool Install(const std::string& server, const Item& item, std::string& error, const std::atomic<bool>& cancelled, Progress* progress = nullptr);
/** @brief Delete the local app and its install files */
bool Remove(const Item& item, std::string& error);
/** @brief Validate the local ELF and read/relocate on demand, loading only what execution needs */
bool Load(const Item& item, esp_elf_t& elf, std::string& error);
/** @brief Read on demand from the ELF non-loaded resource section; returns bytes read, zero on failure */
size_t ReadAsset(const Item& item, size_t offset, void* buffer, size_t length);
/** @brief Query the byte size of the ELF non-loaded resource section; zero if no resources */
size_t AssetSize(const Item& item);
/** @brief Resolve the host file and bounded region of the app resource section, without exposing file handles to the ELF */
bool LocateAsset(const Item& item, std::string& path, size_t& offset, size_t& length);
/** @brief Compare three-part numeric versions */
bool Newer(const std::string& candidate, const std::string& current);
/** @brief Check and normalize the local server base URL */
bool NormalizeServer(std::string& server);
/** @brief Return the app name for the current language */
const char* Name(const Item& item);
}

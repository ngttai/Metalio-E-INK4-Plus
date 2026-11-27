#include "standby_screen/standby_classic_priv.h"

#include "standby_classic_priv.h"
#include "standby_classic_weather_fetch.h"
#include "standby_classic_weather_store.h"
#include "screen_common.h"
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>

#include <cJSON.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lvgl.h>

#include "api_endpoints.h"
#include "api_http.h"
#include "assets/lang_config.h"
#include "board.h"

void StandbyClassic_NotifyWeatherListeners() {
    for (int i = 0; i < kMaxWeatherListeners; ++i) {
        if (StandbyClassic_weather_listeners[i] != nullptr) {
            StandbyClassic_weather_listeners[i]();
        }
    }
}

static void AsyncApplyWeatherUi(void* /*p*/) {
    StandbyClassic_ApplyWeatherUi();
    StandbyClassic_NotifyWeatherListeners();
}

void StandbyClassic_PostWeatherUi() {
    if (!ScreenLvAsync(AsyncApplyWeatherUi)) {
        ESP_LOGW(TAG, "weather ui enqueue failed");
    }
}

// Weather comes from Open-Meteo (free, no key). Location comes from a geo-IP
// lookup, because the vendor's private weather/location endpoints are not public.
// The day's forecast (weather code + max temperature) is cached once per day.
static constexpr const char* kGeoIpUrls[] = {
    "https://ipwho.is/",
    "https://ipapi.co/json/",  // fallback; rate-limits shared IPs (HTTP 429)
};

static bool HttpGetText(const std::string& url, std::string& body_out, std::string& err_out) {
    body_out.clear();
    auto network = Board::GetInstance().GetNetwork();
    if (network == nullptr) {
        err_out = Lang::Strings::STANDBY_NO_NETWORK;
        return false;
    }
    auto http = network->CreateHttp(0);
    if (http == nullptr) {
        err_out = Lang::Strings::STANDBY_CONN_FAIL;
        return false;
    }
    http->SetTimeout(kHttpTimeoutMs);
    http->SetHeader("User-Agent", "esp32-eink-reader");
    http->SetHeader("Accept", "application/json");
    if (!http->Open("GET", url)) {
        err_out = Lang::Strings::STANDBY_REQUEST_FAIL;
        return false;
    }
    const int status = http->GetStatusCode();
    body_out = http->ReadAll();
    http->Close();
    if (status < 200 || status >= 300) {
        ESP_LOGW(TAG, "GET %s -> HTTP %d", url.c_str(), status);
        err_out = Lang::Strings::STANDBY_REQUEST_FAIL;
        return false;
    }
    return true;
}

static bool ParseLatLon(const std::string& body, double& lat, double& lon) {
    cJSON* root = cJSON_Parse(body.c_str());
    if (root == nullptr) return false;
    const cJSON* la = cJSON_GetObjectItemCaseSensitive(root, "latitude");
    const cJSON* lo = cJSON_GetObjectItemCaseSensitive(root, "longitude");
    const bool ok = cJSON_IsNumber(la) && cJSON_IsNumber(lo) &&
                    !(la->valuedouble == 0.0 && lo->valuedouble == 0.0);
    if (ok) {
        lat = la->valuedouble;
        lon = lo->valuedouble;
    }
    cJSON_Delete(root);
    return ok;
}

static bool LookupLocation(double& lat, double& lon, std::string& err_out) {
    std::string body;
    for (const char* url : kGeoIpUrls) {
        if (HttpGetText(url, body, err_out) && ParseLatLon(body, lat, lon)) {
            ESP_LOGI(TAG, "geo-ip ok via %s: %.2f,%.2f", url, lat, lon);
            return true;
        }
        ESP_LOGW(TAG, "geo-ip failed via %s", url);
    }
    err_out = Lang::Strings::STANDBY_WEATHER_FAIL;
    return false;
}

// WMO weather interpretation code (Open-Meteo) -> phenomenon code used by the icons.
static const char* WmoToPhenomCode(int wmo) {
    switch (wmo) {
        case 0: return "00";                       // Clear
        case 1: case 2: return "01";               // Mainly clear / partly cloudy
        case 3: return "02";                       // Overcast
        case 45: case 48: return "18";             // Fog / rime fog
        case 51: case 53: case 61: return "07";    // Drizzle, slight rain
        case 55: case 63: return "08";             // Dense drizzle, moderate rain
        case 65: return "09";                      // Heavy rain
        case 56: case 57: case 66: case 67: return "19";  // Freezing drizzle / rain
        case 71: return "14";                      // Slight snow
        case 73: return "15";                      // Moderate snow
        case 75: return "16";                      // Heavy snow
        case 77: case 85: case 86: return "13";    // Snow grains / snow showers
        case 80: case 81: return "03";             // Rain showers
        case 82: return "10";                      // Violent rain showers
        case 95: return "04";                      // Thunderstorm
        case 96: case 99: return "05";             // Thunderstorm with hail
        default: return nullptr;
    }
}

bool StandbyClassic_ParseWeatherJson(const std::string& body, WeatherSnap& out, std::string& err) {
    out = WeatherSnap{};
    cJSON* root = cJSON_Parse(body.c_str());
    if (root == nullptr) {
        err = Lang::Strings::STANDBY_PARSE_FAIL;
        return false;
    }
    const cJSON* daily = cJSON_GetObjectItemCaseSensitive(root, "daily");
    if (!cJSON_IsObject(daily)) {
        err = Lang::Strings::STANDBY_NO_DATA;
        cJSON_Delete(root);
        return false;
    }
    const cJSON* codes = cJSON_GetObjectItemCaseSensitive(daily, "weather_code");
    const cJSON* tmax = cJSON_GetObjectItemCaseSensitive(daily, "temperature_2m_max");
    const cJSON* code = cJSON_IsArray(codes) ? cJSON_GetArrayItem(codes, 0) : nullptr;
    const cJSON* temp = cJSON_IsArray(tmax) ? cJSON_GetArrayItem(tmax, 0) : nullptr;

    if (cJSON_IsNumber(temp)) {
        const double t = temp->valuedouble;
        out.temp = static_cast<int>(t < 0 ? t - 0.5 : t + 0.5);
        out.has_temp = true;
    }
    if (cJSON_IsNumber(code)) {
        if (const char* phen = WmoToPhenomCode(code->valueint)) {
            strlcpy(out.icon_code, phen, sizeof(out.icon_code));
            if (const WeatherPhenom* p = StandbyClassic_FindPhenomByCode(phen)) {
                strlcpy(out.text, p->en_day, sizeof(out.text));
            }
        } else {
            ESP_LOGW(TAG, "unknown WMO weather code %d", code->valueint);
        }
    }

    out.valid = (out.text[0] != '\0') || out.has_temp;
    cJSON_Delete(root);
    if (!out.valid) {
        err = Lang::Strings::STANDBY_NO_WEATHER;
        return false;
    }
    return true;
}

bool StandbyClassic_HttpGetWeather(std::string& body_out, std::string& err_out) {
    body_out.clear();
    double lat = 0;
    double lon = 0;
    if (!LookupLocation(lat, lon, err_out)) {
        return false;
    }
    char url[256];
    std::snprintf(url, sizeof(url),
                  "https://api.open-meteo.com/v1/forecast?latitude=%.3f&longitude=%.3f"
                  "&daily=weather_code,temperature_2m_max&forecast_days=1&timezone=auto",
                  lat, lon);
    return HttpGetText(url, body_out, err_out);
}

void StandbyClassic_EnsureWeatherCachedLocked() {
    char today[9];
    if (!StandbyClassic_FormatToday(today, sizeof(today))) {
        ESP_LOGW(TAG, "weather skip: time not ready");
        return;
    }
    if (StandbyClassic_WeatherRamIsToday()) {
        ESP_LOGI(TAG, "weather ram hit day=%s", today);
        return;
    }

    WeatherSnap snap;
    char nvs_day[9] = {};
    if (StandbyClassic_LoadWeatherFromNvs(snap, nvs_day, sizeof(nvs_day)) && std::strcmp(nvs_day, today) == 0) {
        StandbyClassic_WeatherRamStore(snap, today);
        ESP_LOGI(TAG, "weather nvs hit day=%s text=%s temp=%d", today, snap.text, snap.temp);
        return;
    }

    if (StandbyClassic_busy.exchange(true)) {
        ESP_LOGI(TAG, "weather http already in flight");
        return;
    }

    bool done = false;
    if (StandbyClassic_WeatherRamIsToday()) {
        done = true;
    } else if (StandbyClassic_LoadWeatherFromNvs(snap, nvs_day, sizeof(nvs_day)) &&
               std::strcmp(nvs_day, today) == 0) {
        StandbyClassic_WeatherRamStore(snap, today);
        ESP_LOGI(TAG, "weather nvs hit day=%s text=%s temp=%d", today, snap.text, snap.temp);
        done = true;
    } else if (!Board::GetInstance().IsNetworkReady()) {
        ESP_LOGI(TAG, "weather skip http (network down)");
        done = true;
    }

    if (!done) {
        std::string body;
        std::string err;
        if (!StandbyClassic_HttpGetWeather(body, err)) {
            ESP_LOGW(TAG, "weather http fail: %s", err.c_str());
        } else if (!StandbyClassic_ParseWeatherJson(body, snap, err)) {
            ESP_LOGW(TAG, "weather parse fail: %s", err.c_str());
        } else {
            StandbyClassic_SaveWeatherToNvs(snap, today);
            StandbyClassic_WeatherRamStore(snap, today);
        }
    }
    StandbyClassic_busy.store(false);
}

static void EnsureWeatherTask(void* /*arg*/) {
    StandbyClassic_EnsureWeatherCachedLocked();
    StandbyClassic_fetch_task = nullptr;
    StandbyClassic_PostWeatherUi();
    vTaskDelete(nullptr);
}

void StandbyClassic_ScheduleWeatherEnsure() {
    if (StandbyClassic_WeatherRamIsToday()) {
        return;
    }
    if (StandbyClassic_fetch_task != nullptr || StandbyClassic_busy.load()) {
        return;
    }
    if (xTaskCreatePinnedToCore(EnsureWeatherTask, "standby_wx", kWorkerStack, nullptr,
                                tskIDLE_PRIORITY + 2, &StandbyClassic_fetch_task, 0) != pdPASS) {
        StandbyClassic_fetch_task = nullptr;
        ESP_LOGW(TAG, "weather task create fail");
    }
}


void StandbyClassic_EnsureWeatherCached() {
    StandbyClassic_EnsureWeatherCachedLocked();
    StandbyClassic_PostWeatherUi();
}

bool StandbyClassic_CopyWeatherView(StandbyClassicWeatherView* out) {
    if (out == nullptr) {
        return false;
    }
    *out = StandbyClassicWeatherView{};
    const WeatherSnap snap = StandbyClassic_WeatherRamCopy();
    if (!snap.valid) {
        return false;
    }
    out->valid = true;
    out->has_temp = snap.has_temp;
    out->temp = snap.temp;
    strlcpy(out->text, StandbyClassic_LocalizedPhenomText(snap), sizeof(out->text));
    strlcpy(out->icon_code, snap.icon_code, sizeof(out->icon_code));
    strlcpy(out->lunar, snap.lunar, sizeof(out->lunar));
    return true;
}

void StandbyClassic_FormatLunarOrWeekday(char* out, size_t out_len, const char* lunar_zh) {
    if (out == nullptr || out_len == 0) {
        return;
    }
    out[0] = '\0';
    if (std::strcmp(Lang::CODE, "zh-CN") == 0) {
        if (lunar_zh != nullptr) {
            strlcpy(out, lunar_zh, out_len);
        }
        return;
    }
    time_t now = time(nullptr);
    struct tm tm_info = {};
    if (localtime_r(&now, &tm_info) == nullptr) {
        return;
    }
    strlcpy(out, StandbyClassic_WeekdayShortName(tm_info.tm_wday), out_len);
}

void StandbyClassic_AddWeatherUiListener(StandbyClassicWeatherUiListener cb) {
    if (cb == nullptr) {
        return;
    }
    for (int i = 0; i < kMaxWeatherListeners; ++i) {
        if (StandbyClassic_weather_listeners[i] == cb) {
            return;
        }
    }
    for (int i = 0; i < kMaxWeatherListeners; ++i) {
        if (StandbyClassic_weather_listeners[i] == nullptr) {
            StandbyClassic_weather_listeners[i] = cb;
            return;
        }
    }
    ESP_LOGW(TAG, "weather listener slots full");
}

void StandbyClassic_RemoveWeatherUiListener(StandbyClassicWeatherUiListener cb) {
    if (cb == nullptr) {
        return;
    }
    for (int i = 0; i < kMaxWeatherListeners; ++i) {
        if (StandbyClassic_weather_listeners[i] == cb) {
            StandbyClassic_weather_listeners[i] = nullptr;
        }
    }
}

void StandbyClassic_RequestWeatherEnsure() {
    StandbyClassic_ScheduleWeatherEnsure();
}


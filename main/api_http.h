#pragma once

#include "http.h"
#include "system_info.h"

#include <memory>
#include <string>

// Unified HTTP request headers: business API requests go through ApplyCommonHeaders / ApplyJsonHeaders first.
// Automatically adds Device-Id (device MAC).
namespace api {

inline const std::string& DeviceId() {
    static const std::string kId = SystemInfo::GetMacAddress();
    return kId;
}

// Common headers for all business requests (equivalent to curl --header 'Device-Id: ...').
inline void ApplyCommonHeaders(Http* http) {
    if (http == nullptr) {
        return;
    }
    http->SetHeader("Device-Id", DeviceId());
    http->SetHeader("Accept", "*/*");
    http->SetHeader("Connection", "close");
}

inline void ApplyCommonHeaders(const std::unique_ptr<Http>& http) {
    ApplyCommonHeaders(http.get());
}

// Extra Content-Type for JSON requests.
inline void ApplyJsonHeaders(Http* http) {
    ApplyCommonHeaders(http);
    if (http != nullptr) {
        http->SetHeader("Content-Type", "application/json");
    }
}

inline void ApplyJsonHeaders(const std::unique_ptr<Http>& http) {
    ApplyJsonHeaders(http.get());
}

}  // namespace api

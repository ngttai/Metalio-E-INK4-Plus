#pragma once

#ifdef __cplusplus
extern "C" {
#endif

extern const char cloudzao_log_upload_host[];
extern const char cloudzao_path_device_logs[];
extern const char cloudzao_app_store_url[]; // App store default API base URL
extern const char cloudzao_host[]; // Business API base URL
extern const char cloudzao_ota_url[]; // OTA check URL 
extern const char xiaozhi_ota_url[]; // Xiaozhi OTA check URL
extern const char yunxin_ota_url[]; // Yunxin OTA check URL
extern const char yunxin_binding_url[]; // Full URL for international Yunxin QR-code binding
extern const char yunxin_websocket_url[]; // Yunxin WebSocket base URL
extern const char yunxin_app_key[]; // Yunxin app identifier
extern const char yunxin_token[]; // Yunxin WebSocket Token
extern const char cloudzao_book_tools_url[]; // Book/font conversion tool page
extern const char cloudzao_path_sinicloud_token[]; // Simultaneous interpretation Token
extern const char cloudzao_path_asr_transcribe[]; // ASR transcription upload
extern const char cloudzao_path_asr_audio_records[]; // ASR result query
extern const char cloudzao_path_checklist_items_all[]; // All todos
extern const char cloudzao_path_checklist_item_prefix[]; // Todo item prefix
extern const char cloudzao_path_checklist_item_complete_suffix[]; // Todo item completion suffix
extern const char cloudzao_path_weather_latest[]; // Current weather
extern const char cloudzao_path_device_settings_tts[]; // TTS preferences
extern const char cloudzao_path_push_resources_next[]; // Next push message
extern const char cloudzao_path_push_resources[]; // Push queue deletion
extern const char cloudzao_path_library_sync[]; // Library sync
extern const char cloudzao_path_device_location_wifi[]; // WiFi location report
extern const char cloudzao_vision_upload_host[]; // Vision upload base URL
extern const char cloudzao_path_vision_upload[]; // Vision upload path

extern const char cloudzao_workbuddy_host[]; // WorkBuddy service config
extern const char cloudzao_path_workbuddy_authorization[]; // WorkBuddy device authorization
extern const char cloudzao_path_workbuddy_authorization_sessions[]; // WorkBuddy QR-code authorization session
extern const char cloudzao_path_workbuddy_text_turn[]; // WorkBuddy service config
extern const char cloudzao_path_workbuddy_asr_stream[]; // WorkBuddy service config
extern const char cloudzao_path_workbuddy_local_messages[]; // WorkBuddy service config
extern const char cloudzao_path_workbuddy_local_status[]; // WorkBuddy service config
extern const char cloudzao_path_workbuddy_local_reply[]; // WorkBuddy service config

#ifdef __cplusplus
}
#endif

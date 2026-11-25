#pragma once

#include <vector>

#include "cloud_screen/push/push_resources_library.h"

struct CloudDownloadWork;

/** @brief Drain download queue */
void DrainDlQueue();
/** @brief Stop download worker */
void StopDlWorker();
/** @brief Enqueue download task */
bool EnqueueDlWork(CloudDownloadWork* work);
/** @brief Ensure download progress page is built */
void EnsureDlProgressPageBuilt();
/** @brief Refresh download progress page */
void RefreshDlProgressPage(int file_percent);
/** @brief Show download progress page */
void ShowDlProgressPage();
/** @brief Hide download progress page */
void HideDlProgressPage();
/** @brief Abort current download job from UI */
void AbortDownloadJobFromUi();
/** @brief Show download progress inline in the row */
void ShowRowDownloadProgress(int percent);
/** @brief Continue batch download as soon as possible */
void ScheduleBatchContinueSoon(const char* why);
/** @brief Whether there is an active download task */
bool CloudDlTasksActive();
/** @brief Preview waiting-for-download hint */
void ShowPreviewWaitDlTip();
/** @brief Same as download: interrupt cover HTTP so dangling thumbnails aren't written back while deleting rows */
void AbortCloudSideHttpForDownload();
/** @brief Resume cloud-side HTTP after download finishes */
void ResumeCloudSideHttpAfterDl();
/** @brief Download progress callback */
void OnDownloadProgress(int percent, void* user);
/** @brief Cloud download worker entry */
void CloudDownloadWorker(void* arg);
enum class CloudSaveChoice {
    kAsk, // Wait for user choice on name conflict
    kReplace, // Explicitly overwrite the original file
    kKeepBoth, // Auto-generate a new file name
    kSkip, // Skip this round, keep the cloud task
};

/** @brief Start single resource download; on name conflict handle per user choice */
void StartResourceDownload(int index, CloudSaveChoice choice = CloudSaveChoice::kAsk);
/** @brief Async callback entry for download completion */
void AsyncDownloadDone(void* user_data);
/** @brief Continue batch save if not finished */
void ContinueBatchSaveIfNeeded();
/** @brief Find list index by taskId */
int FindItemIndexByTaskId(const char* key);
/** @brief Delete the list item at the given index */
void EraseItemAt(int idx);

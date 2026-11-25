#include "application.h"

#include <array>
#include <deque>
#include <new>
#include <esp_log.h>

namespace {
constexpr const char* TAG = "AppTasks";
using Domain = Application::TaskDomain;

struct Worker {
    const char* name; // FreeRTOS task name
    uint32_t stack_bytes; // Internal RAM stack size, covers NVS and driver calls
    size_t capacity; // Max pending queue length, excluding the task currently running
    std::mutex mutex; // Protects only the task handle and queue, not the business execution
    std::deque<std::function<void()>> jobs; // Owns the callback and its captured data
    TaskHandle_t task = nullptr; // Cleared under the lock before idle exit
};

std::array<Worker, 5>& Workers() {
    static std::array<Worker, 5> workers{{
        {"app_voice", 8192, 32},
        {"app_network", 8192, 4},
        {"app_storage", 4096, 16},
        {"app_audio", 8192, 16},
        {"app_cleanup", 4096, 24},
    }};
    return workers;
}

bool TakeJob(Worker& worker, std::function<void()>& job) {
    std::lock_guard<std::mutex> lock(worker.mutex);
    if (worker.jobs.empty()) return false;
    job = std::move(worker.jobs.front());
    worker.jobs.pop_front();
    return true;
}

void RunWorker(void* context) {
    auto& worker = *static_cast<Worker*>(context);
    for (;;) {
        {
            std::function<void()> job;
            if (TakeJob(worker, job)) {
                job();
                continue;
            }
        }
        if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(2000)) != 0) continue;
        const auto& workers = Workers();
        auto& app = Application::GetInstance();
        // Keep the control task while the hardware session is still in use, so teardown no longer depends on reallocating a task stack.
        if ((&worker == &workers[static_cast<size_t>(Domain::Voice)] && app.IsXiaozhiVoiceActive()) ||
            (&worker == &workers[static_cast<size_t>(Domain::Audio)] && app.GetAudioService().IsStarted())) {
            continue;
        }
        {
            std::lock_guard<std::mutex> lock(worker.mutex);
            if (!worker.jobs.empty()) continue;
            // Queue and handle are released together; later posts can only wake a valid task or create a new one.
            worker.task = nullptr;
        }
        break;
    }
    vTaskDelete(nullptr);
}
}

bool Application::Schedule(std::function<void()> callback, TaskDomain domain) try {
    const size_t index = static_cast<size_t>(domain);
    if (!callback || index >= Workers().size()) return false;
    auto& worker = Workers()[index];
    bool full = false;
    {
        std::lock_guard<std::mutex> lock(worker.mutex);
        full = worker.jobs.size() >= worker.capacity;
        if (!full) {
            worker.jobs.emplace_back();
            worker.jobs.back().swap(callback);
            if (worker.task == nullptr &&
                xTaskCreate(RunWorker, worker.name, worker.stack_bytes, &worker, 3, &worker.task) != pdPASS) {
                // Captured objects may release power or audio claims; destroy them outside the queue lock after moving out.
                worker.jobs.back().swap(callback);
                worker.jobs.pop_back();
                worker.task = nullptr;
            } else {
                xTaskNotifyGive(worker.task);
                return true;
            }
        }
    }
    // The log backend may also hold locks or access storage, so do not call it inside the message queue lock.
    ESP_LOGW(TAG, "%s %s", worker.name, full ? "queue full" : "task allocation failed");
    return false;
} catch (const std::bad_alloc&) {
    ESP_LOGE(TAG, "task message allocation failed");
    return false;
}

bool Application::IsVoiceTask() const {
    auto& worker = Workers()[static_cast<size_t>(Domain::Voice)];
    std::lock_guard<std::mutex> lock(worker.mutex);
    return worker.task != nullptr && worker.task == xTaskGetCurrentTaskHandle();
}

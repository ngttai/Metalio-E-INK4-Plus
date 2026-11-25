#pragma once

#include "chat_memory.h"

#include <atomic>
#include <cstdint>
#include <cstring>
#include <functional>
#include <mutex>
#include <utility>

// The receiver only updates the cache; snapshots and sentence ends are posted under the same lock to keep text and state changes in order.
class YunxinTextInbox {
public:
    struct Snapshot {
        ChatString text; // Copy of the text displayed this time
        uint32_t generation; // Owning session generation
        bool finish; // Whether this is a sentence end
        uint32_t sequence = 0; // Sentence-end acknowledgment sequence; 0 means a normal update
        std::function<void()> after; // Same-domain state change executed after the text is applied
        bool queued = false; // Used within the cache to prevent duplicate posting
    };

    /** @brief Update the receive cache; queue returns whether the message was accepted and must not wait for business execution */
    template<class Queue>
    void Push(const char* text, Queue&& queue) {
        if (text == nullptr || text[0] == '\0') { return; }
        std::lock_guard<std::mutex> lock(mutex_);
        if (latest_ == text) { return; }
        const size_t length = std::strlen(text);
        if (!latest_.empty() && length >= latest_.size() &&
            std::memcmp(text, latest_.data(), latest_.size()) == 0) {
            latest_.append(text + latest_.size(), length - latest_.size());
        } else {
            if (!latest_.empty()) {
                auto snapshot = Snapshot{std::move(latest_), generation_.load(), true, ++sequence_};
                RememberBoundary(snapshot);
                QueueBoundaries(queue);
                latest_.clear();
            }
            latest_.assign(text, length);
        }
        dirty_ = true;
    }

    /** @brief Retry undelivered sentence ends, then post the latest text; keep the cache when the queue is temporarily full */
    template<class Queue>
    void Update(Queue&& queue) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!QueueBoundaries(queue)) return;
        if (!dirty_) { return; }
        dirty_ = !queue(Snapshot{latest_, generation_.load(), false});
    }

    /** @brief Save a sentence end and its state change; Update retries after delivery failure */
    template<class Queue>
    void Finish(Queue&& queue, std::function<void()> after = {}) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto snapshot = Snapshot{std::move(latest_), generation_.load(), true, ++sequence_, std::move(after)};
        RememberBoundary(snapshot);
        QueueBoundaries(queue);
        latest_.clear();
        dirty_ = false;
    }

    /** @brief Invalidate the old session and take out residual text; old session state changes are no longer executed */
    ChatVector<Snapshot> Cancel() {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto generation = generation_.fetch_add(1) + 1;
        auto result = std::move(pending_boundaries_);
        for (auto& snapshot : result) {
            snapshot.generation = generation;
            snapshot.after = {};
        }
        if (!latest_.empty()) {
            try { result.push_back(Snapshot{std::move(latest_), generation, true}); }
            catch (const std::bad_alloc&) { /* Keep already cached sentence ends even when memory is low. */ }
        }
        latest_.clear();
        dirty_ = false;
        return result;
    }

    /** @brief Check whether a snapshot still belongs to the current session */
    bool IsCurrent(const Snapshot& snapshot) const {
        return snapshot.generation == generation_.load();
    }

    /** @brief Confirm the sentence end has been applied and return the cache */
    void Applied(const Snapshot& snapshot) {
        if (!snapshot.finish || snapshot.sequence == 0) { return; }
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto it = pending_boundaries_.begin(); it != pending_boundaries_.end(); ++it) {
            if (it->sequence == snapshot.sequence) { pending_boundaries_.erase(it); break; }
        }
    }

private:
    template<class Queue>
    bool QueueBoundaries(Queue& queue) {
        for (auto& boundary : pending_boundaries_) {
            if (!boundary.queued) {
                if (!queue(boundary)) return false;
                boundary.queued = true;
            }
        }
        return true;
    }
    void RememberBoundary(const Snapshot& snapshot) {
        // Same as the voice queue capacity; under sustained congestion keep newer sentence ends to avoid unbounded cache growth.
        if (pending_boundaries_.size() >= 32) pending_boundaries_.erase(pending_boundaries_.begin());
        pending_boundaries_.push_back(snapshot);
    }
    std::mutex mutex_; // Protects the receive cache and posting order
    ChatString latest_; // Latest full text of the current sentence
    bool dirty_ = false; // Current full text not yet delivered
    uint32_t sequence_ = 0; // Sentence-end acknowledgment sequence
    ChatVector<Snapshot> pending_boundaries_; // Bounded unacknowledged sentence ends and their state changes
    std::atomic<uint32_t> generation_{0}; // Session invalidation generation
};

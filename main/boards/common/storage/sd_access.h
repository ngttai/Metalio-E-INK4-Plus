#pragma once

// Uniformly guard VFS/FatFS access and the SD lifecycle, covering third-party decoders and standard file APIs.
namespace sd_access {
/** @brief Pause new ordinary access, letting existing handles and controlled standby tasks finish */
void Quiesce();
/** @brief Lift the standby access restriction without changing mount or media switch state */
void Resume();
/** @brief Query the standby access restriction */
bool IsQuiescing();
/** @brief Query whether there are no in-flight operations, transactions, or open files or directories */
bool IsIdle();
/** @brief Return the pending access count */
unsigned Pending();

/** @brief Update local filesystem availability without changing the standby access restriction */
void SetMounted(bool mounted);
/** @brief Get the media mount generation, used to invalidate cross-mount caches */
unsigned MountGeneration();

/**
 * @brief Serialize mount, unmount and media switching; wait for in-flight access, skip the change on timeout
 * @note Nesting allowed within the same task; upgrade refused while holding a Transaction to avoid waiting on itself.
 */
class Transition {
public:
    explicit Transition(unsigned timeout_ms = 1000);
    ~Transition();
    explicit operator bool() const { return acquired_; }
    Transition(const Transition&) = delete;
    Transition& operator=(const Transition&) = delete;
private:
    bool acquired_ = false; // This change permit is already held
};

/**
 * @brief Allow controlled standby tasks to finish image decoding after access is paused
 * @note Does not bypass mount state or media switch protection; existing handles can still finish.
 */
class Permit {
public:
    Permit();
    ~Permit();
    Permit(const Permit&) = delete;
    Permit& operator=(const Permit&) = delete;
private:
    bool acquired_ = false; // Temporary permit registered for the current task
};

/** @brief Reserve an asynchronous SD access permit that can be handed over across tasks. */
class DeferredTransaction {
public:
    /** @brief Reserve an async transaction, counted in the unmount wait; can be taken over by another task. */
    DeferredTransaction();
    ~DeferredTransaction();
    explicit operator bool() const { return admitted_; }
    DeferredTransaction(const DeferredTransaction&) = delete;
    DeferredTransaction& operator=(const DeferredTransaction&) = delete;
private:
    friend class Transaction;
    bool admitted_ = false; // Reservation not yet taken over by the executing task
};

/** @brief Guard the full lifecycle of a multi-file transaction, including rename and cleanup after files are closed. */
class Transaction {
public:
    Transaction();
    /** @brief Take over a reserved transaction, allowing admitted writes to finish during standby or unmount wait. */
    explicit Transaction(DeferredTransaction& deferred);
    ~Transaction();
    explicit operator bool() const { return admitted_; }
    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;
private:
    bool admitted_; // This transaction has passed the access permit check
};
}

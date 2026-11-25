#pragma once

/** @brief Apply layout preview immediately (may reload font) */
void ApplyReaderLayoutLive(bool reload_font);
/** @brief Cancel the layout debounce timer */
void CancelLayoutDebounce();
/** @brief On card close: commit pending +/- layout; StartChapterPageWorker self-checks Needs (deferred on the card) */
void FlushLayoutDebounce();
/** @brief Debounced scheduling of layout apply */
void ScheduleLayoutApply(bool reload_font);
/** @brief Whether the layout hint is busy */
bool IsLayoutHintBusy();
/** @brief Mark the layout hint busy */
void MarkLayoutHintBusy();
/** @brief Mark the layout hint done */
void MarkLayoutHintDone();
/** @brief Ensure the layout hint timer exists */
void EnsureLayoutHintTimer();
/** @brief Stop the layout hint timer */
void StopLayoutHintTimer();

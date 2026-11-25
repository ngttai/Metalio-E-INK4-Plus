#pragma once

#include "standby_classic_priv.h"

/** @brief Tapping a todo item opens the checklist */
void StandbyClassic_OnTodoItemClicked(lv_event_t* e);
/** @brief Asynchronously open the checklist page */
void StandbyClassic_OpenTaskScreenAsync(void* arg);
/** @brief Set the todo area hint text */
void StandbyClassic_SetTodoHint(const char* text);
/** @brief Rebuild the todo list */
void StandbyClassic_RebuildTodoList();
/** @brief Tap on the back-home button */
void StandbyClassic_OnHomeBtnClicked(lv_event_t* e);
/** @brief Format the todo scheduled time text */
void StandbyClassic_FormatTodoPlanMeta(char* out, size_t out_sz, const TodoItem& item);
/** @brief Fill todos from checklist_cache */
void StandbyClassic_ApplyTodosFromCache();

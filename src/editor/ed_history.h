/*
 * ed_history.h - Heap-allocated 64-step lossless raw .MIS Undo/Redo ring buffer.
 */
#ifndef SH_ED_HISTORY_H
#define SH_ED_HISTORY_H

#include "mission/mis_format.h"

#define ED_HISTORY_CAP 64

typedef struct EdHistory {
    uint8_t *slots; /* ED_HISTORY_CAP * MIS_FILE_SIZE (~4.78 MB heap) */
    int      count;
    int      cursor; /* index of current active snapshot (-1 if empty) */
} EdHistory;

int  ed_history_init(EdHistory *h);
void ed_history_shutdown(EdHistory *h);
void ed_history_clear(EdHistory *h, ShMisDoc *doc);
void ed_history_push(EdHistory *h, ShMisDoc *doc);
int  ed_history_can_undo(const EdHistory *h);
int  ed_history_can_redo(const EdHistory *h);
int  ed_history_undo(EdHistory *h, ShMisDoc *doc);
int  ed_history_redo(EdHistory *h, ShMisDoc *doc);

#endif /* SH_ED_HISTORY_H */

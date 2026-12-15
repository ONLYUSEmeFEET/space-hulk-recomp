/*
 * ed_history.c - Heap-allocated 64-step Undo/Redo ring buffer over raw 74,796B snapshots.
 */
#include "editor/ed_history.h"

#include <stdlib.h>
#include <string.h>

int ed_history_init(EdHistory *h) {
    memset(h, 0, sizeof(*h));
    h->slots = (uint8_t *)calloc((size_t)ED_HISTORY_CAP, (size_t)MIS_FILE_SIZE);
    if (!h->slots) return -1;
    h->count = 0;
    h->cursor = -1;
    return 0;
}

void ed_history_shutdown(EdHistory *h) {
    if (h->slots) {
        free(h->slots);
        h->slots = NULL;
    }
    h->count = 0;
    h->cursor = -1;
}

void ed_history_clear(EdHistory *h, ShMisDoc *doc) {
    h->count = 0;
    h->cursor = -1;
    if (doc && h->slots) {
        ed_history_push(h, doc);
    }
}

void ed_history_push(EdHistory *h, ShMisDoc *doc) {
    if (!h || !h->slots || !doc) return;
    mis_pack_raw(doc);

    /* Skip duplicate push if identical to current snapshot */
    if (h->cursor >= 0 && h->cursor < h->count) {
        const uint8_t *cur = h->slots + (size_t)h->cursor * MIS_FILE_SIZE;
        if (memcmp(cur, doc->raw, MIS_FILE_SIZE) == 0) return;
    }

    /* Discard any redo tail */
    if (h->cursor + 1 < h->count) {
        h->count = h->cursor + 1;
    }

    if (h->count >= ED_HISTORY_CAP) {
        /* Shift left by 1 slot */
        memmove(h->slots, h->slots + MIS_FILE_SIZE,
                (size_t)(ED_HISTORY_CAP - 1) * MIS_FILE_SIZE);
        h->count = ED_HISTORY_CAP - 1;
        h->cursor = h->count - 1;
    }

    memcpy(h->slots + (size_t)h->count * MIS_FILE_SIZE, doc->raw, MIS_FILE_SIZE);
    h->cursor = h->count;
    h->count++;
}

int ed_history_can_undo(const EdHistory *h) {
    return (h && h->slots && h->cursor > 0);
}

int ed_history_can_redo(const EdHistory *h) {
    return (h && h->slots && h->cursor >= 0 && h->cursor + 1 < h->count);
}

int ed_history_undo(EdHistory *h, ShMisDoc *doc) {
    if (!ed_history_can_undo(h) || !doc) return 0;
    h->cursor--;
    memcpy(doc->raw, h->slots + (size_t)h->cursor * MIS_FILE_SIZE, MIS_FILE_SIZE);
    mis_unpack_raw(doc);
    doc->modified = 1;
    return 1;
}

int ed_history_redo(EdHistory *h, ShMisDoc *doc) {
    if (!ed_history_can_redo(h) || !doc) return 0;
    h->cursor++;
    memcpy(doc->raw, h->slots + (size_t)h->cursor * MIS_FILE_SIZE, MIS_FILE_SIZE);
    mis_unpack_raw(doc);
    doc->modified = 1;
    return 1;
}

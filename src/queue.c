#include "queue.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_explainEnabled = 0;
static char g_lastExplain[EXPLAIN_MAX] = "";
static QueueMemoryStats g_memStats = {0, 0, 0};

/* Records a 1-line explanation of the pointer change and prints it if --explain is active. */
static void recordExplain(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vsnprintf(g_lastExplain, sizeof(g_lastExplain), fmt, args);
    va_end(args);

    if (g_explainEnabled) {
        printf("[EXPLAIN] %s\n", g_lastExplain);
    }
}

/* Pure ISO C11 case-insensitive ASCII string comparison (avoids non-standard strcasecmp). */
static int asciiStrCaseCmp(const char* a, const char* b) {
    if (a == NULL || b == NULL) {
        return (a == b) ? 0 : (a == NULL ? -1 : 1);
    }
    while (*a != '\0' && *b != '\0') {
        int ca = tolower((unsigned char)*a);
        int cb = tolower((unsigned char)*b);
        if (ca != cb) {
            return ca - cb;
        }
        a++;
        b++;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

/* Checks whether a string is NULL, empty, or whitespace-only. */
static int isBlank(const char* s) {
    if (s == NULL) {
        return 1;
    }
    while (*s != '\0') {
        if (!isspace((unsigned char)*s)) {
            return 0;
        }
        s++;
    }
    return 1;
}

/* Validates song metadata before allocating heap memory so errors leave state untouched. */
static QueueStatus validateSongInput(const SongNode* head,
                                     int songID,
                                     const char* title,
                                     const char* artist,
                                     int duration) {
    if (title == NULL || artist == NULL) {
        recordExplain("Aborted: title or artist pointer is NULL; no pointers modified.");
        return QUEUE_ERR_NULL_ARG;
    }
    if (songID <= 0 || isBlank(title) || isBlank(artist) || duration < 0) {
        recordExplain("Aborted: invalid song data (require ID > 0, non-empty text, duration >= 0).");
        return QUEUE_ERR_INVALID_INPUT;
    }
    if (findNodeByIDConst(head, songID) != NULL) {
        recordExplain("Rejected duplicate songID S%d; existing queue links left untouched.", songID);
        return QUEUE_ERR_DUPLICATE_ID;
    }
    return QUEUE_OK;
}

/* Allocates and initializes one SongNode with next = NULL and safe string termination. */
static SongNode* createNode(int songID, const char* title, const char* artist, int duration) {
    SongNode* node = (SongNode*)malloc(sizeof(SongNode));
    if (node == NULL) {
        return NULL;
    }
    node->songID = songID;
    snprintf(node->title, sizeof(node->title), "%s", title);
    snprintf(node->artist, sizeof(node->artist), "%s", artist);
    node->duration = duration;
    node->next = NULL;

    g_memStats.allocations++;
    g_memStats.liveNodes++;
    return node;
}

/* Releases one SongNode and updates the memory ledger. */
static void destroyNode(SongNode* node) {
    if (node == NULL) {
        return;
    }
    free(node);
    g_memStats.frees++;
    if (g_memStats.liveNodes > 0) {
        g_memStats.liveNodes--;
    }
}

/* Copies node payload (excluding next pointer) so callers can report what was deleted. */
static void copySongSnapshot(SongNode* out, const SongNode* src) {
    if (out == NULL || src == NULL) {
        return;
    }
    out->songID = src->songID;
    snprintf(out->title, sizeof(out->title), "%s", src->title);
    snprintf(out->artist, sizeof(out->artist), "%s", src->artist);
    out->duration = src->duration;
    out->next = NULL;
}

void queueSetExplain(int enabled) {
    g_explainEnabled = enabled ? 1 : 0;
}

int queueIsExplainEnabled(void) {
    return g_explainEnabled;
}

const char* queueGetLastExplain(void) {
    return g_lastExplain;
}

const char* queueStatusMessage(QueueStatus status) {
    switch (status) {
        case QUEUE_OK:               return "OK";
        case QUEUE_ERR_NULL_ARG:     return "NULL argument";
        case QUEUE_ERR_INVALID_INPUT:return "Invalid song input";
        case QUEUE_ERR_EMPTY:        return "Queue is empty";
        case QUEUE_ERR_NOT_FOUND:    return "Song not found";
        case QUEUE_ERR_DUPLICATE_ID: return "Duplicate songID";
        case QUEUE_ERR_ALLOC:        return "Memory allocation failed";
        default:                     return "Unknown error";
    }
}

void queueResetMemoryStats(void) {
    g_memStats.allocations = 0;
    g_memStats.frees = 0;
    g_memStats.liveNodes = 0;
}

QueueMemoryStats queueGetMemoryStats(void) {
    return g_memStats;
}

void formatDuration(int totalSeconds, char* buf, size_t bufSize) {
    if (buf == NULL || bufSize == 0) {
        return;
    }
    if (totalSeconds < 0) {
        totalSeconds = 0;
    }
    int mins = totalSeconds / 60;
    int secs = totalSeconds % 60;
    snprintf(buf, bufSize, "%02d:%02d", mins, secs);
}

int queueLength(const SongNode* head) {
    int count = 0;
    const SongNode* temp = head;
    while (temp != NULL) {
        count++;
        temp = temp->next;
    }
    return count;
}

SongNode* findNodeByID(SongNode* head, int songID) {
    SongNode* temp = head;
    while (temp != NULL) {
        if (temp->songID == songID) {
            return temp;
        }
        temp = temp->next;
    }
    return NULL;
}

const SongNode* findNodeByIDConst(const SongNode* head, int songID) {
    const SongNode* temp = head;
    while (temp != NULL) {
        if (temp->songID == songID) {
            return temp;
        }
        temp = temp->next;
    }
    return NULL;
}

void queueFormatChain(const SongNode* head, char* buf, size_t bufSize) {
    if (buf == NULL || bufSize == 0) {
        return;
    }
    size_t pos = 0;
    int written = snprintf(buf + pos, bufSize - pos, "HEAD -> ");
    if (written < 0 || (size_t)written >= bufSize - pos) {
        buf[bufSize - 1] = '\0';
        return;
    }
    pos += (size_t)written;

    const SongNode* temp = head;
    while (temp != NULL) {
        written = snprintf(buf + pos, bufSize - pos, "[S%d] -> ", temp->songID);
        if (written < 0 || (size_t)written >= bufSize - pos) {
            buf[bufSize - 1] = '\0';
            return;
        }
        pos += (size_t)written;
        temp = temp->next;
    }
    snprintf(buf + pos, bufSize - pos, "NULL");
}

/*
 * insertAtFront: pushes a song to the head so it plays next in O(1).
 * Pointer order matters: point newNode->next to *head BEFORE updating *head,
 * otherwise the reference to the entire existing queue is lost.
 */
QueueStatus insertAtFront(SongNode** head,
                          int songID,
                          const char* title,
                          const char* artist,
                          int duration) {
    if (head == NULL) {
        recordExplain("Aborted insertAtFront: head pointer-to-pointer is NULL.");
        return QUEUE_ERR_NULL_ARG;
    }
    QueueStatus status = validateSongInput(*head, songID, title, artist, duration);
    if (status != QUEUE_OK) {
        return status;
    }

    SongNode* newNode = createNode(songID, title, artist, duration);
    if (newNode == NULL) {
        recordExplain("Aborted insertAtFront: malloc failed for S%d.", songID);
        return QUEUE_ERR_ALLOC;
    }

    if (*head == NULL) {
        /* Empty queue: newNode->next stays NULL and *head points directly to newNode. */
        *head = newNode;
        recordExplain("Queue was empty; set head = [S%d] and [S%d]->next = NULL.", songID, songID);
    } else {
        int prevHeadId = (*head)->songID;
        newNode->next = *head;  /* Step 1: preserve existing chain before moving head. */
        *head = newNode;        /* Step 2: promote newNode to become the new head. */
        recordExplain("Linked [S%d]->next to old head [S%d], then moved head to [S%d].",
                      songID, prevHeadId, songID);
    }
    return QUEUE_OK;
}

/*
 * insertAtRear: appends a song to the end of the queue in O(n).
 * Because there is no tail pointer in a basic singly linked list, temp stops AT
 * the last node (temp->next == NULL), never past it, so we can attach newNode.
 */
QueueStatus insertAtRear(SongNode** head,
                         int songID,
                         const char* title,
                         const char* artist,
                         int duration) {
    if (head == NULL) {
        recordExplain("Aborted insertAtRear: head pointer-to-pointer is NULL.");
        return QUEUE_ERR_NULL_ARG;
    }
    QueueStatus status = validateSongInput(*head, songID, title, artist, duration);
    if (status != QUEUE_OK) {
        return status;
    }

    SongNode* newNode = createNode(songID, title, artist, duration);
    if (newNode == NULL) {
        recordExplain("Aborted insertAtRear: malloc failed for S%d.", songID);
        return QUEUE_ERR_ALLOC;
    }

    if (*head == NULL) {
        /* Empty queue behaves identically to insertAtFront: head becomes newNode. */
        *head = newNode;
        recordExplain("Queue was empty; set head = [S%d] and [S%d]->next = NULL.", songID, songID);
        return QUEUE_OK;
    }

    SongNode* temp = *head;
    /* Advance until temp is the current tail (the only node whose next is NULL). */
    while (temp->next != NULL) {
        temp = temp->next;
    }
    temp->next = newNode;  /* Attach new tail; newNode->next is already NULL. */
    recordExplain("Walked temp to tail [S%d], then linked [S%d]->next = [S%d] -> NULL.",
                  temp->songID, temp->songID, songID);
    return QUEUE_OK;
}

/*
 * insertAfter: inserts a song immediately after targetSongID in O(n).
 * Validation runs before malloc so a missing target or duplicate ID leaks nothing.
 * Wiring order matters: copy temp->next into newNode->next BEFORE overwriting temp->next.
 */
QueueStatus insertAfter(SongNode** head,
                        int targetSongID,
                        int songID,
                        const char* title,
                        const char* artist,
                        int duration) {
    if (head == NULL) {
        recordExplain("Aborted insertAfter: head pointer-to-pointer is NULL.");
        return QUEUE_ERR_NULL_ARG;
    }
    if (*head == NULL) {
        recordExplain("Queue is empty; cannot locate target [S%d] for insertAfter.", targetSongID);
        return QUEUE_ERR_EMPTY;
    }
    QueueStatus status = validateSongInput(*head, songID, title, artist, duration);
    if (status != QUEUE_OK) {
        return status;
    }

    SongNode* temp = findNodeByID(*head, targetSongID);
    if (temp == NULL) {
        recordExplain("Target [S%d] not found; no memory allocated and no links changed.", targetSongID);
        return QUEUE_ERR_NOT_FOUND;
    }

    SongNode* newNode = createNode(songID, title, artist, duration);
    if (newNode == NULL) {
        recordExplain("Aborted insertAfter: malloc failed for S%d.", songID);
        return QUEUE_ERR_ALLOC;
    }

    int afterId = (temp->next != NULL) ? temp->next->songID : -1;
    newNode->next = temp->next;  /* Step 1: hold onto suffix (or NULL if inserting after tail). */
    temp->next = newNode;        /* Step 2: splice newNode right after target. */

    if (afterId == -1) {
        recordExplain("Target [S%d] was tail; set [S%d]->next = [S%d] and [S%d]->next = NULL.",
                      targetSongID, targetSongID, songID, songID);
    } else {
        recordExplain("Spliced [S%d] between [S%d] and [S%d] (new->next = [S%d], then [S%d]->next = [S%d]).",
                      songID, targetSongID, afterId, afterId, targetSongID, songID);
    }
    return QUEUE_OK;
}

/*
 * deleteFromFront: pops the currently playing song from head in O(1).
 * Save temp = *head first so we can advance *head before calling free(temp).
 */
QueueStatus deleteFromFront(SongNode** head, SongNode* removedOut) {
    if (head == NULL) {
        recordExplain("Aborted deleteFromFront: head pointer-to-pointer is NULL.");
        return QUEUE_ERR_NULL_ARG;
    }
    if (*head == NULL) {
        recordExplain("Queue is empty (head == NULL); nothing to delete from front.");
        return QUEUE_ERR_EMPTY;
    }

    SongNode* temp = *head;
    int removedId = temp->songID;
    copySongSnapshot(removedOut, temp);

    *head = temp->next;  /* Move head forward (becomes NULL automatically if single-node). */
    destroyNode(temp);   /* Safe to free now that head no longer points to temp. */

    if (*head == NULL) {
        recordExplain("Removed only node [S%d], set head = NULL, and freed temp.", removedId);
    } else {
        recordExplain("Advanced head from [S%d] to [S%d], then freed old head [S%d].",
                      removedId, (*head)->songID, removedId);
    }
    return QUEUE_OK;
}

/*
 * deleteFromRear: removes the last song in O(n).
 * Handles all 3 boundary cases explicitly:
 *   1) Empty list (*head == NULL) -> safe no-op.
 *   2) Single node ((*head)->next == NULL) -> must reset *head = NULL so it doesn't dangle.
 *   3) 2+ nodes -> prev trails one step behind temp so we can cut prev->next = NULL.
 */
QueueStatus deleteFromRear(SongNode** head, SongNode* removedOut) {
    if (head == NULL) {
        recordExplain("Aborted deleteFromRear: head pointer-to-pointer is NULL.");
        return QUEUE_ERR_NULL_ARG;
    }
    if (*head == NULL) {
        recordExplain("Queue is empty (head == NULL); nothing to delete from rear.");
        return QUEUE_ERR_EMPTY;
    }

    /* Case 2: single-node queue has no predecessor node, so update *head directly. */
    if ((*head)->next == NULL) {
        int removedId = (*head)->songID;
        copySongSnapshot(removedOut, *head);
        destroyNode(*head);
        *head = NULL;  /* Prevent dangling head pointer after freeing the lone node. */
        recordExplain("Single-node case: freed [S%d] and reset head = NULL.", removedId);
        return QUEUE_OK;
    }

    /* Case 3: traverse with prev trailing temp until temp rests on the tail node. */
    SongNode* prev = NULL;
    SongNode* temp = *head;
    while (temp->next != NULL) {
        prev = temp;
        temp = temp->next;
    }

    int removedId = temp->songID;
    int newTailId = prev->songID;
    copySongSnapshot(removedOut, temp);

    prev->next = NULL;  /* Detach old tail BEFORE freeing it so new tail terminates safely. */
    destroyNode(temp);

    recordExplain("Walked prev to [S%d] and temp to tail [S%d]; set [S%d]->next = NULL, then freed [S%d].",
                  newTailId, removedId, newTailId, removedId);
    return QUEUE_OK;
}

/*
 * deleteSong: deletes the song matching songID from head, middle, or tail in O(n).
 * Head deletion updates *head; middle/tail deletion bypasses temp via prev->next = temp->next.
 * Note that for a tail node, temp->next is NULL, so the same bypass cleanly terminates the list.
 */
QueueStatus deleteSong(SongNode** head, int songID, SongNode* removedOut) {
    if (head == NULL) {
        recordExplain("Aborted deleteSong: head pointer-to-pointer is NULL.");
        return QUEUE_ERR_NULL_ARG;
    }
    if (*head == NULL) {
        recordExplain("Queue is empty (head == NULL); cannot delete [S%d].", songID);
        return QUEUE_ERR_EMPTY;
    }

    /* Case 1: target is at head — there is no prev node, so move *head directly. */
    if ((*head)->songID == songID) {
        SongNode* temp = *head;
        copySongSnapshot(removedOut, temp);
        *head = temp->next;
        destroyNode(temp);

        if (*head == NULL) {
            recordExplain("Target [S%d] was the only node; freed it and set head = NULL.", songID);
        } else {
            recordExplain("Target [S%d] was head; moved head to [S%d] and freed [S%d].",
                          songID, (*head)->songID, songID);
        }
        return QUEUE_OK;
    }

    /* Case 2: target may be in the middle or at the tail; keep prev behind temp. */
    SongNode* prev = *head;
    SongNode* temp = (*head)->next;
    while (temp != NULL && temp->songID != songID) {
        prev = temp;
        temp = temp->next;
    }

    if (temp == NULL) {
        recordExplain("Target [S%d] not found after scanning to NULL; no pointers changed.", songID);
        return QUEUE_ERR_NOT_FOUND;
    }

    int prevId = prev->songID;
    int nextId = (temp->next != NULL) ? temp->next->songID : -1;
    copySongSnapshot(removedOut, temp);

    prev->next = temp->next;  /* Bypass temp: links prev to successor (or NULL if temp was tail). */
    destroyNode(temp);

    if (nextId == -1) {
        recordExplain("Target [S%d] was tail; set prev [S%d]->next = NULL, then freed [S%d].",
                      songID, prevId, songID);
    } else {
        recordExplain("Bypassed middle node [S%d]: set prev [S%d]->next = [S%d], then freed [S%d].",
                      songID, prevId, nextId, songID);
    }
    return QUEUE_OK;
}

/*
 * searchSongByTitle: linear scan returning 1-based queue position, or -1 if missing.
 * Case-insensitive so viva demos like "apna bana le" still locate "Apna Bana Le".
 */
int searchSongByTitle(const SongNode* head, const char* title) {
    if (title == NULL || isBlank(title)) {
        recordExplain("Search aborted: query title is NULL or blank.");
        printf("Search: invalid (empty) title.\n");
        return -1;
    }
    if (head == NULL) {
        recordExplain("Search for \"%s\" stopped immediately because head == NULL.", title);
        printf("Search \"%s\": not found (queue is empty).\n", title);
        return -1;
    }

    const SongNode* temp = head;
    int position = 1;
    while (temp != NULL) {
        if (asciiStrCaseCmp(temp->title, title) == 0) {
            char durBuf[16];
            formatDuration(temp->duration, durBuf, sizeof(durBuf));
            recordExplain("Scanned %d node(s) from head; matched \"%s\" at position %d ([S%d]).",
                          position, temp->title, position, temp->songID);
            printf("Search \"%s\": FOUND at position %d -> [S%d] %s - %s (%s) @ %p\n",
                   title, position, temp->songID, temp->title, temp->artist, durBuf, (const void*)temp);
            return position;
        }
        temp = temp->next;
        position++;
    }

    recordExplain("Scanned all %d node(s) to NULL; \"%s\" is not in queue.", position - 1, title);
    printf("Search \"%s\": not found in queue.\n", title);
    return -1;
}

int totalDuration(const SongNode* head) {
    int sum = 0;
    const SongNode* temp = head;
    while (temp != NULL) {
        sum += temp->duration;
        temp = temp->next;
    }
    return sum;
}

void displayQueue(const SongNode* head) {
    char chainBuf[512];
    char totalBuf[16];
    int totalSec = totalDuration(head);
    int count = queueLength(head);

    formatDuration(totalSec, totalBuf, sizeof(totalBuf));
    queueFormatChain(head, chainBuf, sizeof(chainBuf));

    printf("  Chain : %s\n", chainBuf);
    if (head == NULL) {
        printf("  Nodes : (empty queue - head == NULL)\n");
        printf("  Total : 0 songs | 0s (00:00)\n");
        return;
    }

    const SongNode* temp = head;
    int pos = 1;
    while (temp != NULL) {
        char durBuf[16];
        char nextPtrBuf[32];
        formatDuration(temp->duration, durBuf, sizeof(durBuf));
        if (temp->next == NULL) {
            snprintf(nextPtrBuf, sizeof(nextPtrBuf), "NULL");
        } else {
            snprintf(nextPtrBuf, sizeof(nextPtrBuf), "%p", (const void*)temp->next);
        }
        printf("  [%d] [S%d] %-18s | %-18s | %s (%3ds) | addr=%p -> next=%s\n",
               pos,
               temp->songID,
               temp->title,
               temp->artist,
               durBuf,
               temp->duration,
               (const void*)temp,
               nextPtrBuf);
        temp = temp->next;
        pos++;
    }
    printf("  Total : %d song%s | %ds (%s)\n", count, count == 1 ? "" : "s", totalSec, totalBuf);
}

/*
 * freeQueue: walks the list and frees every node safely.
 * Always stash temp->next in `next` BEFORE calling free(temp) to avoid use-after-free.
 */
void freeQueue(SongNode** head) {
    if (head == NULL) {
        return;
    }
    SongNode* temp = *head;
    while (temp != NULL) {
        SongNode* next = temp->next;
        destroyNode(temp);
        temp = next;
    }
    *head = NULL;
}

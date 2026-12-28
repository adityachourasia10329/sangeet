#ifndef SANGEET_QUEUE_H
#define SANGEET_QUEUE_H

#include <stddef.h>

#define TITLE_MAX 100
#define ARTIST_MAX 100
#define EXPLAIN_MAX 256

/*
 * Core singly linked list node representing one song in the SANGEET play queue.
 * Matches the required Q11 struct definition exactly.
 */
typedef struct SongNode {
    int songID;
    char title[TITLE_MAX];
    char artist[ARTIST_MAX];
    int duration;            /* Duration in whole seconds */
    struct SongNode* next;   /* Pointer to the next song, or NULL at tail */
} SongNode;

/* Explicit status codes so callers never confuse "not found" with "duplicate". */
typedef enum QueueStatus {
    QUEUE_OK = 0,
    QUEUE_ERR_NULL_ARG = -1,
    QUEUE_ERR_INVALID_INPUT = -2,
    QUEUE_ERR_EMPTY = -3,
    QUEUE_ERR_NOT_FOUND = -4,
    QUEUE_ERR_DUPLICATE_ID = -5,
    QUEUE_ERR_ALLOC = -6
} QueueStatus;

/* Optional memory ledger to verify zero leaks in tests and demo exits. */
typedef struct QueueMemoryStats {
    size_t allocations;
    size_t frees;
    size_t liveNodes;
} QueueMemoryStats;

/* Explain mode & last-action summary (for --explain CLI and trace JSON). */
void queueSetExplain(int enabled);
int queueIsExplainEnabled(void);
const char* queueGetLastExplain(void);
const char* queueStatusMessage(QueueStatus status);

/* Memory stats helpers. */
void queueResetMemoryStats(void);
QueueMemoryStats queueGetMemoryStats(void);

/* Formatting & lookup helpers. */
void formatDuration(int totalSeconds, char* buf, size_t bufSize);
int queueLength(const SongNode* head);
SongNode* findNodeByID(SongNode* head, int songID);
const SongNode* findNodeByIDConst(const SongNode* head, int songID);
void queueFormatChain(const SongNode* head, char* buf, size_t bufSize);

/* Core Q11 singly linked list operations. */
QueueStatus insertAtFront(SongNode** head,
                          int songID,
                          const char* title,
                          const char* artist,
                          int duration);

QueueStatus insertAtRear(SongNode** head,
                         int songID,
                         const char* title,
                         const char* artist,
                         int duration);

QueueStatus insertAfter(SongNode** head,
                        int targetSongID,
                        int songID,
                        const char* title,
                        const char* artist,
                        int duration);

QueueStatus deleteFromFront(SongNode** head, SongNode* removedOut);
QueueStatus deleteFromRear(SongNode** head, SongNode* removedOut);
QueueStatus deleteSong(SongNode** head, int songID, SongNode* removedOut);

/* Returns 1-based position if found (case-insensitive exact title match), else -1. */
int searchSongByTitle(const SongNode* head, const char* title);

/* Returns sum of all song durations in seconds (0 for empty queue). */
int totalDuration(const SongNode* head);

/* Prints full queue state, node addresses, next pointers, chain, and total time. */
void displayQueue(const SongNode* head);

/* Frees every remaining node safely and sets *head = NULL. */
void freeQueue(SongNode** head);

#endif /* SANGEET_QUEUE_H */

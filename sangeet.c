/*
 * SANGEET - DSA Project Q11: Music Play Queue (Singly Linked List)
 * Standalone single-file C11 edition for lab submission & online compilers.
 *
 * Compile: gcc -Wall -Wextra -std=c11 -O2 sangeet.c -o sangeet
 * Run    : ./sangeet --explain
 * Test   : ./sangeet --self-test
 * Menu   : ./sangeet --interactive --explain
 */

#include <ctype.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================================================================
 * 1) Types & Declarations (mirrors src/queue.h)
 * ============================================================================ */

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

/* ============================================================================
 * 2) Singly Linked List Implementation (mirrors src/queue.c)
 * ============================================================================ */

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

/* ============================================================================
 * 3) Demo Runner, JSON Export, Batch, Interactive CLI & Tests (mirrors src/main.c)
 * ============================================================================ */

#define MAX_TRACE_STEPS 64
#define LOG_BUF_SIZE 2048

typedef struct NodeSnapshot {
    int songID;
    char title[TITLE_MAX];
    char artist[ARTIST_MAX];
    int duration;
    char durationFmt[16];
    char addr[32];
    char nextAddr[32];
    int nextSongID; /* -1 when next == NULL */
} NodeSnapshot;

typedef struct TraceStep {
    int step;
    char op[48];
    char label[192];
    char kind[24];          /* init | insert | delete | search | error | info */
    char explain[EXPLAIN_MAX];
    int highlightSongID;    /* -1 if none */
    int removedSongID;      /* -1 if none */
    int targetSongID;       /* -1 if none */
    int searchPosition;     /* 1-based, -1 if N/A or not found */
    char status[48];
    char chain[512];
    int count;
    int totalSeconds;
    char totalFmt[16];
    int nodeCount;
    NodeSnapshot nodes[32];
    char stdoutLog[LOG_BUF_SIZE];
} TraceStep;

/* Global fixed-size trace store for clean deterministic JSON export without extra mallocs. */
static TraceStep g_steps[MAX_TRACE_STEPS];
static int g_stepCount = 0;

/* Writes a C string as a valid JSON string literal (with surrounding double quotes). */
static void writeJsonString(FILE* fp, const char* s) {
    fputc('"', fp);
    if (s != NULL) {
        for (const unsigned char* p = (const unsigned char*)s; *p != '\0'; p++) {
            switch (*p) {
                case '"':  fputs("\\\"", fp); break;
                case '\\': fputs("\\\\", fp); break;
                case '\b': fputs("\\b", fp);  break;
                case '\f': fputs("\\f", fp);  break;
                case '\n': fputs("\\n", fp);  break;
                case '\r': fputs("\\r", fp);  break;
                case '\t': fputs("\\t", fp);  break;
                default:
                    if (*p < 0x20) {
                        fprintf(fp, "\\u%04x", (unsigned int)*p);
                    } else {
                        fputc((int)*p, fp);
                    }
                    break;
            }
        }
    }
    fputc('"', fp);
}

/* Builds a textual mirror of displayQueue() so JSON stdout matches terminal output verbatim. */
static void captureQueueText(const SongNode* head,
                             const char* headerLine,
                             const char* explainLine,
                             int showExplain,
                             char* out,
                             size_t outSize) {
    size_t pos = 0;
    int n = snprintf(out + pos, outSize - pos, "%s\n", headerLine);
    if (n > 0 && (size_t)n < outSize - pos) {
        pos += (size_t)n;
    }
    if (showExplain && explainLine != NULL && explainLine[0] != '\0') {
        n = snprintf(out + pos, outSize - pos, "[EXPLAIN] %s\n", explainLine);
        if (n > 0 && (size_t)n < outSize - pos) {
            pos += (size_t)n;
        }
    }

    char chainBuf[512];
    char totalBuf[16];
    int totalSec = totalDuration(head);
    int count = queueLength(head);
    formatDuration(totalSec, totalBuf, sizeof(totalBuf));
    queueFormatChain(head, chainBuf, sizeof(chainBuf));

    n = snprintf(out + pos, outSize - pos, "  Chain : %s\n", chainBuf);
    if (n > 0 && (size_t)n < outSize - pos) {
        pos += (size_t)n;
    }

    if (head == NULL) {
        n = snprintf(out + pos, outSize - pos,
                     "  Nodes : (empty queue - head == NULL)\n  Total : 0 songs | 0s (00:00)\n");
        if (n > 0 && (size_t)n < outSize - pos) {
            pos += (size_t)n;
        }
        return;
    }

    const SongNode* temp = head;
    int idx = 1;
    while (temp != NULL) {
        char durBuf[16];
        char nextPtrBuf[32];
        formatDuration(temp->duration, durBuf, sizeof(durBuf));
        if (temp->next == NULL) {
            snprintf(nextPtrBuf, sizeof(nextPtrBuf), "NULL");
        } else {
            snprintf(nextPtrBuf, sizeof(nextPtrBuf), "%p", (const void*)temp->next);
        }
        n = snprintf(out + pos, outSize - pos,
                     "  [%d] [S%d] %-18s | %-18s | %s (%3ds) | addr=%p -> next=%s\n",
                     idx, temp->songID, temp->title, temp->artist,
                     durBuf, temp->duration, (const void*)temp, nextPtrBuf);
        if (n > 0 && (size_t)n < outSize - pos) {
            pos += (size_t)n;
        }
        temp = temp->next;
        idx++;
    }
    snprintf(out + pos, outSize - pos,
             "  Total : %d song%s | %ds (%s)\n",
             count, count == 1 ? "" : "s", totalSec, totalBuf);
}

static void recordSnapshot(const SongNode* head,
                           const char* op,
                           const char* label,
                           const char* kind,
                           const char* explain,
                           int highlightSongID,
                           int removedSongID,
                           int targetSongID,
                           int searchPosition,
                           const char* statusStr,
                           int includeExplainInLog) {
    if (g_stepCount >= MAX_TRACE_STEPS) {
        return;
    }
    TraceStep* st = &g_steps[g_stepCount];
    memset(st, 0, sizeof(*st));

    st->step = g_stepCount;
    snprintf(st->op, sizeof(st->op), "%s", op);
    snprintf(st->label, sizeof(st->label), "%s", label);
    snprintf(st->kind, sizeof(st->kind), "%s", kind);
    snprintf(st->explain, sizeof(st->explain), "%s", explain ? explain : "");
    st->highlightSongID = highlightSongID;
    st->removedSongID = removedSongID;
    st->targetSongID = targetSongID;
    st->searchPosition = searchPosition;
    snprintf(st->status, sizeof(st->status), "%s", statusStr ? statusStr : "OK");

    queueFormatChain(head, st->chain, sizeof(st->chain));
    st->count = queueLength(head);
    st->totalSeconds = totalDuration(head);
    formatDuration(st->totalSeconds, st->totalFmt, sizeof(st->totalFmt));

    const SongNode* temp = head;
    int i = 0;
    while (temp != NULL && i < 32) {
        NodeSnapshot* ns = &st->nodes[i];
        ns->songID = temp->songID;
        snprintf(ns->title, sizeof(ns->title), "%s", temp->title);
        snprintf(ns->artist, sizeof(ns->artist), "%s", temp->artist);
        ns->duration = temp->duration;
        formatDuration(temp->duration, ns->durationFmt, sizeof(ns->durationFmt));
        snprintf(ns->addr, sizeof(ns->addr), "%p", (const void*)temp);
        if (temp->next == NULL) {
            snprintf(ns->nextAddr, sizeof(ns->nextAddr), "NULL");
            ns->nextSongID = -1;
        } else {
            snprintf(ns->nextAddr, sizeof(ns->nextAddr), "%p", (const void*)temp->next);
            ns->nextSongID = temp->next->songID;
        }
        temp = temp->next;
        i++;
    }
    st->nodeCount = i;

    char headerLine[256];
    snprintf(headerLine, sizeof(headerLine), "[Step %d] %s (%s)", st->step, label, st->status);
    captureQueueText(head, headerLine, st->explain, includeExplainInLog,
                     st->stdoutLog, sizeof(st->stdoutLog));
    g_stepCount++;
}

static int exportTraceJson(FILE* fp, int explainFlag, QueueMemoryStats mem) {
    if (fp == NULL) {
        return 0;
    }
    fputs("{\n", fp);
    fputs("  \"project\": \"SANGEET\",\n", fp);
    fputs("  \"problem\": \"DSA Project Q11 - Music Play Queue (Singly Linked List)\",\n", fp);
    fprintf(fp, "  \"explainMode\": %s,\n", explainFlag ? "true" : "false");
    fputs("  \"memory\": {\n", fp);
    fprintf(fp, "    \"allocations\": %zu,\n", mem.allocations);
    fprintf(fp, "    \"frees\": %zu,\n", mem.frees);
    fprintf(fp, "    \"liveNodes\": %zu\n", mem.liveNodes);
    fputs("  },\n", fp);
    fputs("  \"steps\": [\n", fp);

    for (int i = 0; i < g_stepCount; i++) {
        const TraceStep* st = &g_steps[i];
        fputs("    {\n", fp);
        fprintf(fp, "      \"step\": %d,\n", st->step);
        fputs("      \"op\": ", fp); writeJsonString(fp, st->op); fputs(",\n", fp);
        fputs("      \"label\": ", fp); writeJsonString(fp, st->label); fputs(",\n", fp);
        fputs("      \"kind\": ", fp); writeJsonString(fp, st->kind); fputs(",\n", fp);
        fputs("      \"explain\": ", fp); writeJsonString(fp, st->explain); fputs(",\n", fp);
        fprintf(fp, "      \"highlightSongID\": %d,\n", st->highlightSongID);
        fprintf(fp, "      \"removedSongID\": %d,\n", st->removedSongID);
        fprintf(fp, "      \"targetSongID\": %d,\n", st->targetSongID);
        fprintf(fp, "      \"searchPosition\": %d,\n", st->searchPosition);
        fputs("      \"status\": ", fp); writeJsonString(fp, st->status); fputs(",\n", fp);
        fputs("      \"chain\": ", fp); writeJsonString(fp, st->chain); fputs(",\n", fp);
        fprintf(fp, "      \"count\": %d,\n", st->count);
        fprintf(fp, "      \"totalSeconds\": %d,\n", st->totalSeconds);
        fputs("      \"totalFmt\": ", fp); writeJsonString(fp, st->totalFmt); fputs(",\n", fp);
        fputs("      \"nodes\": [\n", fp);
        for (int j = 0; j < st->nodeCount; j++) {
            const NodeSnapshot* ns = &st->nodes[j];
            fputs("        {\n", fp);
            fprintf(fp, "          \"songID\": %d,\n", ns->songID);
            fputs("          \"title\": ", fp); writeJsonString(fp, ns->title); fputs(",\n", fp);
            fputs("          \"artist\": ", fp); writeJsonString(fp, ns->artist); fputs(",\n", fp);
            fprintf(fp, "          \"duration\": %d,\n", ns->duration);
            fputs("          \"durationFmt\": ", fp); writeJsonString(fp, ns->durationFmt); fputs(",\n", fp);
            fputs("          \"addr\": ", fp); writeJsonString(fp, ns->addr); fputs(",\n", fp);
            fputs("          \"nextAddr\": ", fp); writeJsonString(fp, ns->nextAddr); fputs(",\n", fp);
            fprintf(fp, "          \"nextSongID\": %d\n", ns->nextSongID);
            fprintf(fp, "        }%s\n", (j + 1 < st->nodeCount) ? "," : "");
        }
        fputs("      ],\n", fp);
        fputs("      \"stdout\": ", fp); writeJsonString(fp, st->stdoutLog); fputs("\n", fp);
        fprintf(fp, "    }%s\n", (i + 1 < g_stepCount) ? "," : "");
    }

    fputs("  ]\n", fp);
    fputs("}\n", fp);
    return 1;
}

static int writeTraceJsonFile(const char* path, int explainFlag, QueueMemoryStats mem) {
    FILE* fp = fopen(path, "wb");
    if (fp == NULL) {
        fprintf(stderr, "Warning: could not open '%s' for writing JSON trace.\n", path);
        return 0;
    }
    int ok = exportTraceJson(fp, explainFlag, mem);
    fclose(fp);
    return ok;
}

/* Executes the exact deterministic Q11 sequence and captures snapshots after every step. */
static int runDemo(int explainFlag, int writeJson, const char* jsonPath) {
    SongNode* head = NULL;
    SongNode removed;
    QueueStatus st;

    g_stepCount = 0;
    queueResetMemoryStats();
    queueSetExplain(explainFlag);

    printf("================================================================\n");
    printf("  SANGEET - DSA Project Q11: Music Play Queue (Singly Linked List)\n");
    printf("  Mode: %s\n", explainFlag ? "TRACE + EXPLAIN" : "STANDARD TRACE");
    printf("================================================================\n\n");

    /* Step 0: Empty initial queue */
    printf("[Step 0] Initial empty queue\n");
    if (explainFlag) {
        printf("[EXPLAIN] Queue starts empty with head = NULL (no heap nodes allocated).\n");
    }
    displayQueue(head);
    printf("\n");
    recordSnapshot(head, "init", "Initial empty queue", "init",
                   "Queue starts empty with head = NULL (no heap nodes allocated).",
                   -1, -1, -1, -1, "OK", explainFlag);

    /* Step 1: Insert S1 at front */
    printf("[Step 1] Insert S1 (Kesariya) at front\n");
    st = insertAtFront(&head, 1, "Kesariya", "Arijit Singh", 268);
    displayQueue(head);
    printf("\n");
    recordSnapshot(head, "insertAtFront", "Insert S1 at front - Kesariya", "insert",
                   queueGetLastExplain(), 1, -1, -1, -1, queueStatusMessage(st), explainFlag);

    /* Step 2: Insert S2 at front */
    printf("[Step 2] Insert S2 (Tum Hi Ho) at front\n");
    st = insertAtFront(&head, 2, "Tum Hi Ho", "Arijit Singh", 262);
    displayQueue(head);
    printf("\n");
    recordSnapshot(head, "insertAtFront", "Insert S2 at front - Tum Hi Ho", "insert",
                   queueGetLastExplain(), 2, -1, -1, -1, queueStatusMessage(st), explainFlag);

    /* Step 3: Insert S3 at rear */
    printf("[Step 3] Insert S3 (Chaiyya Chaiyya) at rear\n");
    st = insertAtRear(&head, 3, "Chaiyya Chaiyya", "Sukhwinder Singh", 413);
    displayQueue(head);
    printf("\n");
    recordSnapshot(head, "insertAtRear", "Insert S3 at rear - Chaiyya Chaiyya", "insert",
                   queueGetLastExplain(), 3, -1, -1, -1, queueStatusMessage(st), explainFlag);

    /* Step 4: Insert S4 after S1 */
    printf("[Step 4] Insert S4 (Apna Bana Le) after S1\n");
    st = insertAfter(&head, 1, 4, "Apna Bana Le", "Arijit Singh", 261);
    displayQueue(head);
    printf("\n");
    recordSnapshot(head, "insertAfter", "Insert S4 after S1 - Apna Bana Le", "insert",
                   queueGetLastExplain(), 4, -1, 1, -1, queueStatusMessage(st), explainFlag);

    /* Step 5: Delete from front */
    printf("[Step 5] Delete from front (played current song)\n");
    memset(&removed, 0, sizeof(removed));
    st = deleteFromFront(&head, &removed);
    if (st == QUEUE_OK) {
        printf("  Removed: [S%d] %s - %s\n", removed.songID, removed.title, removed.artist);
    }
    displayQueue(head);
    printf("\n");
    recordSnapshot(head, "deleteFromFront", "Delete from front (played S2)", "delete",
                   queueGetLastExplain(), -1, st == QUEUE_OK ? removed.songID : -1, -1, -1,
                   queueStatusMessage(st), explainFlag);

    /* Step 6: Delete S3 */
    printf("[Step 6] Delete S3 by ID\n");
    memset(&removed, 0, sizeof(removed));
    st = deleteSong(&head, 3, &removed);
    if (st == QUEUE_OK) {
        printf("  Removed: [S%d] %s - %s\n", removed.songID, removed.title, removed.artist);
    }
    displayQueue(head);
    printf("\n");
    recordSnapshot(head, "deleteSong", "Delete S3 (tail node)", "delete",
                   queueGetLastExplain(), -1, st == QUEUE_OK ? removed.songID : -1, 3, -1,
                   queueStatusMessage(st), explainFlag);

    /* Step 7: Read-only search demo (1-based position) */
    printf("[Step 7] Search song by title: \"Apna Bana Le\"\n");
    int foundPos = searchSongByTitle(head, "Apna Bana Le");
    displayQueue(head);
    printf("\n");
    recordSnapshot(head, "searchSongByTitle", "Search \"Apna Bana Le\"", "search",
                   queueGetLastExplain(), foundPos > 0 ? 4 : -1, -1, -1, foundPos,
                   foundPos > 0 ? "FOUND" : "NOT FOUND", explainFlag);

    /* Clean shutdown and memory verification */
    freeQueue(&head);
    QueueMemoryStats mem = queueGetMemoryStats();
    printf("Memory Check: allocations=%zu, frees=%zu, liveNodes=%zu (%s)\n",
           mem.allocations, mem.frees, mem.liveNodes,
           (mem.liveNodes == 0 && mem.allocations == mem.frees) ? "LEAK-FREE" : "LEAK DETECTED");

    if (writeJson && jsonPath != NULL) {
        if (writeTraceJsonFile(jsonPath, explainFlag, mem)) {
            printf("JSON trace exported to: %s\n", jsonPath);
        }
    }

    return (mem.liveNodes == 0 && mem.allocations == mem.frees) ? 0 : 1;
}

/* Parses a quoted or unquoted token cleanly for --batch stdin bridge. */
static const char* readToken(const char* p, char* out, size_t outSize) {
    while (*p == ' ' || *p == '\t') {
        p++;
    }
    if (*p == '\0' || *p == '\n' || *p == '\r') {
        out[0] = '\0';
        return p;
    }
    size_t i = 0;
    if (*p == '"') {
        p++;
        while (*p != '\0' && *p != '"' && *p != '\n' && *p != '\r') {
            if (*p == '\\' && (p[1] == '"' || p[1] == '\\')) {
                p++;
            }
            if (i + 1 < outSize) {
                out[i++] = *p;
            }
            p++;
        }
        if (*p == '"') {
            p++;
        }
    } else {
        while (*p != '\0' && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r') {
            if (i + 1 < outSize) {
                out[i++] = *p;
            }
            p++;
        }
    }
    out[i] = '\0';
    return p;
}

/*
 * Batch JSON runner for the optional local Node bridge (server.mjs):
 * Reads simple commands from stdin (FRONT, REAR, AFTER, DEL_FRONT, DEL_REAR, DEL_ID, SEARCH, DISPLAY),
 * executes them using the real C linked-list implementation, and emits trace JSON to stdout.
 */
static int runBatchJson(int explainFlag) {
    SongNode* head = NULL;
    char line[512];
    g_stepCount = 0;
    queueResetMemoryStats();
    queueSetExplain(0); /* Keep stdout strictly valid JSON; explain text is stored in JSON fields. */

    recordSnapshot(head, "init", "Initial empty queue", "init",
                   "Queue starts empty with head = NULL.",
                   -1, -1, -1, -1, "OK", explainFlag);

    while (fgets(line, sizeof(line), stdin) != NULL) {
        char cmd[32], t1[128], t2[128], t3[128], t4[128], t5[128];
        const char* p = readToken(line, cmd, sizeof(cmd));
        if (cmd[0] == '\0' || cmd[0] == '#') {
            continue;
        }

        if (strcmp(cmd, "FRONT") == 0) {
            p = readToken(p, t1, sizeof(t1));
            p = readToken(p, t2, sizeof(t2));
            p = readToken(p, t3, sizeof(t3));
            readToken(p, t4, sizeof(t4));
            int id = atoi(t1), dur = atoi(t4);
            QueueStatus st = insertAtFront(&head, id, t2, t3, dur);
            char lbl[192];
            snprintf(lbl, sizeof(lbl), "Insert S%d at front - %s", id, t2);
            recordSnapshot(head, "insertAtFront", lbl, st == QUEUE_OK ? "insert" : "error",
                           queueGetLastExplain(), st == QUEUE_OK ? id : -1, -1, -1, -1,
                           queueStatusMessage(st), explainFlag);
        } else if (strcmp(cmd, "REAR") == 0) {
            p = readToken(p, t1, sizeof(t1));
            p = readToken(p, t2, sizeof(t2));
            p = readToken(p, t3, sizeof(t3));
            readToken(p, t4, sizeof(t4));
            int id = atoi(t1), dur = atoi(t4);
            QueueStatus st = insertAtRear(&head, id, t2, t3, dur);
            char lbl[192];
            snprintf(lbl, sizeof(lbl), "Insert S%d at rear - %s", id, t2);
            recordSnapshot(head, "insertAtRear", lbl, st == QUEUE_OK ? "insert" : "error",
                           queueGetLastExplain(), st == QUEUE_OK ? id : -1, -1, -1, -1,
                           queueStatusMessage(st), explainFlag);
        } else if (strcmp(cmd, "AFTER") == 0) {
            p = readToken(p, t1, sizeof(t1));
            p = readToken(p, t2, sizeof(t2));
            p = readToken(p, t3, sizeof(t3));
            p = readToken(p, t4, sizeof(t4));
            readToken(p, t5, sizeof(t5));
            int targetId = atoi(t1), id = atoi(t2), dur = atoi(t5);
            QueueStatus st = insertAfter(&head, targetId, id, t3, t4, dur);
            char lbl[192];
            snprintf(lbl, sizeof(lbl), "Insert S%d after S%d - %s", id, targetId, t3);
            recordSnapshot(head, "insertAfter", lbl, st == QUEUE_OK ? "insert" : "error",
                           queueGetLastExplain(), st == QUEUE_OK ? id : -1, -1, targetId, -1,
                           queueStatusMessage(st), explainFlag);
        } else if (strcmp(cmd, "DEL_FRONT") == 0) {
            SongNode rem;
            memset(&rem, 0, sizeof(rem));
            QueueStatus st = deleteFromFront(&head, &rem);
            char lbl[128];
            if (st == QUEUE_OK) {
                snprintf(lbl, sizeof(lbl), "Delete from front (played S%d)", rem.songID);
            } else {
                snprintf(lbl, sizeof(lbl), "Delete from front (%s)", queueStatusMessage(st));
            }
            recordSnapshot(head, "deleteFromFront", lbl, st == QUEUE_OK ? "delete" : "error",
                           queueGetLastExplain(), -1, st == QUEUE_OK ? rem.songID : -1, -1, -1,
                           queueStatusMessage(st), explainFlag);
        } else if (strcmp(cmd, "DEL_REAR") == 0) {
            SongNode rem;
            memset(&rem, 0, sizeof(rem));
            QueueStatus st = deleteFromRear(&head, &rem);
            char lbl[128];
            if (st == QUEUE_OK) {
                snprintf(lbl, sizeof(lbl), "Delete from rear (removed S%d)", rem.songID);
            } else {
                snprintf(lbl, sizeof(lbl), "Delete from rear (%s)", queueStatusMessage(st));
            }
            recordSnapshot(head, "deleteFromRear", lbl, st == QUEUE_OK ? "delete" : "error",
                           queueGetLastExplain(), -1, st == QUEUE_OK ? rem.songID : -1, -1, -1,
                           queueStatusMessage(st), explainFlag);
        } else if (strcmp(cmd, "DEL_ID") == 0) {
            readToken(p, t1, sizeof(t1));
            int id = atoi(t1);
            SongNode rem;
            memset(&rem, 0, sizeof(rem));
            QueueStatus st = deleteSong(&head, id, &rem);
            char lbl[128];
            snprintf(lbl, sizeof(lbl), "Delete S%d by ID", id);
            recordSnapshot(head, "deleteSong", lbl, st == QUEUE_OK ? "delete" : "error",
                           queueGetLastExplain(), -1, st == QUEUE_OK ? rem.songID : -1, id, -1,
                           queueStatusMessage(st), explainFlag);
        } else if (strcmp(cmd, "SEARCH") == 0) {
            readToken(p, t1, sizeof(t1));
            /* Quiet linear scan keeps --batch stdout strictly valid JSON (no printf interleaved). */
            int pos = -1;
            int foundId = -1;
            const SongNode* temp = head;
            int idx = 1;
            while (temp != NULL) {
                const char* a = temp->title;
                const char* b = t1;
                int eq = 1;
                while (*a != '\0' && *b != '\0') {
                    int ca = (*a >= 'A' && *a <= 'Z') ? *a + 32 : *a;
                    int cb = (*b >= 'A' && *b <= 'Z') ? *b + 32 : *b;
                    if (ca != cb) { eq = 0; break; }
                    a++; b++;
                }
                if (eq && *a == '\0' && *b == '\0') {
                    pos = idx;
                    foundId = temp->songID;
                    break;
                }
                temp = temp->next;
                idx++;
            }
            char exp[EXPLAIN_MAX];
            if (pos > 0) {
                snprintf(exp, sizeof(exp),
                         "Scanned %d node(s) from head; matched \"%s\" at position %d ([S%d]).",
                         pos, t1, pos, foundId);
            } else {
                snprintf(exp, sizeof(exp),
                         "Scanned all %d node(s) to NULL; \"%s\" is not in queue.",
                         queueLength(head), t1);
            }
            char lbl[192];
            snprintf(lbl, sizeof(lbl), "Search \"%s\"", t1);
            recordSnapshot(head, "searchSongByTitle", lbl, "search", exp,
                           foundId, -1, -1, pos, pos > 0 ? "FOUND" : "NOT FOUND", explainFlag);
        } else if (strcmp(cmd, "DISPLAY") == 0) {
            recordSnapshot(head, "displayQueue", "Display current queue", "info",
                           "Traversed from head to NULL without modifying any pointers.",
                           -1, -1, -1, -1, "OK", explainFlag);
        }
    }

    freeQueue(&head);
    QueueMemoryStats mem = queueGetMemoryStats();
    exportTraceJson(stdout, explainFlag, mem);
    return (mem.liveNodes == 0 && mem.allocations == mem.frees) ? 0 : 1;
}

static void readLine(const char* prompt, char* buf, size_t bufSize) {
    printf("%s", prompt);
    fflush(stdout);
    if (fgets(buf, (int)bufSize, stdin) == NULL) {
        buf[0] = '\0';
        return;
    }
    size_t len = strlen(buf);
    while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r')) {
        buf[--len] = '\0';
    }
}

static int runInteractive(int explainFlag) {
    SongNode* head = NULL;
    char buf[128];
    queueSetExplain(explainFlag);
    queueResetMemoryStats();

    printf("SANGEET Interactive CLI (Q11 Singly Linked List)\n");
    for (;;) {
        printf("\n1) Insert at Front   2) Insert at Rear    3) Insert After ID\n");
        printf("4) Delete from Front 5) Delete from Rear  6) Delete Song by ID\n");
        printf("7) Search by Title   8) Total Duration    9) Display Queue\n");
        printf("E) Toggle Explain [%s]   0) Exit\n", queueIsExplainEnabled() ? "ON" : "OFF");
        readLine("Choice: ", buf, sizeof(buf));
        if (buf[0] == '\0' || strcmp(buf, "0") == 0) {
            break;
        }
        if (strcmp(buf, "E") == 0 || strcmp(buf, "e") == 0) {
            queueSetExplain(!queueIsExplainEnabled());
            printf("Explain mode is now %s.\n", queueIsExplainEnabled() ? "ON" : "OFF");
            continue;
        }

        int choice = atoi(buf);
        int id, targetId, dur;
        char title[TITLE_MAX], artist[ARTIST_MAX], durBuf[16];
        SongNode rem;
        QueueStatus st;

        switch (choice) {
            case 1:
            case 2:
                readLine("Song ID (number): ", buf, sizeof(buf)); id = atoi(buf);
                readLine("Title: ", title, sizeof(title));
                readLine("Artist: ", artist, sizeof(artist));
                readLine("Duration (seconds): ", buf, sizeof(buf)); dur = atoi(buf);
                st = (choice == 1)
                    ? insertAtFront(&head, id, title, artist, dur)
                    : insertAtRear(&head, id, title, artist, dur);
                printf("Result: %s\n", queueStatusMessage(st));
                displayQueue(head);
                break;
            case 3:
                readLine("Target Song ID: ", buf, sizeof(buf)); targetId = atoi(buf);
                readLine("New Song ID: ", buf, sizeof(buf)); id = atoi(buf);
                readLine("Title: ", title, sizeof(title));
                readLine("Artist: ", artist, sizeof(artist));
                readLine("Duration (seconds): ", buf, sizeof(buf)); dur = atoi(buf);
                st = insertAfter(&head, targetId, id, title, artist, dur);
                printf("Result: %s\n", queueStatusMessage(st));
                displayQueue(head);
                break;
            case 4:
                st = deleteFromFront(&head, &rem);
                printf("Result: %s", queueStatusMessage(st));
                if (st == QUEUE_OK) printf(" (removed S%d: %s)", rem.songID, rem.title);
                printf("\n");
                displayQueue(head);
                break;
            case 5:
                st = deleteFromRear(&head, &rem);
                printf("Result: %s", queueStatusMessage(st));
                if (st == QUEUE_OK) printf(" (removed S%d: %s)", rem.songID, rem.title);
                printf("\n");
                displayQueue(head);
                break;
            case 6:
                readLine("Song ID to delete: ", buf, sizeof(buf)); id = atoi(buf);
                st = deleteSong(&head, id, &rem);
                printf("Result: %s", queueStatusMessage(st));
                if (st == QUEUE_OK) printf(" (removed S%d: %s)", rem.songID, rem.title);
                printf("\n");
                displayQueue(head);
                break;
            case 7:
                readLine("Title to search: ", title, sizeof(title));
                searchSongByTitle(head, title);
                break;
            case 8:
                dur = totalDuration(head);
                formatDuration(dur, durBuf, sizeof(durBuf));
                printf("Total Duration: %ds (%s)\n", dur, durBuf);
                break;
            case 9:
                displayQueue(head);
                break;
            default:
                printf("Unknown choice.\n");
                break;
        }
    }

    freeQueue(&head);
    QueueMemoryStats mem = queueGetMemoryStats();
    printf("Exiting cleanly. allocations=%zu frees=%zu liveNodes=%zu\n",
           mem.allocations, mem.frees, mem.liveNodes);
    return (mem.liveNodes == 0 && mem.allocations == mem.frees) ? 0 : 1;
}

static int assertCheck(int cond, const char* name, int* passed, int* failed) {
    if (cond) {
        (*passed)++;
        return 1;
    }
    fprintf(stderr, "FAIL: %s\n", name);
    (*failed)++;
    return 0;
}

/* Exhaustive boundary & leak test suite covering empty lists, single nodes, duplicates, head/mid/tail deletes. */
static int runSelfTest(void) {
    int passed = 0, failed = 0;
    SongNode* head = NULL;
    SongNode rem;
    char chain[256];
    char durBuf[16];

    queueSetExplain(0);
    queueResetMemoryStats();

    /* Empty queue safety */
    assertCheck(deleteFromFront(&head, &rem) == QUEUE_ERR_EMPTY, "deleteFromFront on empty", &passed, &failed);
    assertCheck(deleteFromRear(&head, &rem) == QUEUE_ERR_EMPTY, "deleteFromRear on empty", &passed, &failed);
    assertCheck(deleteSong(&head, 99, &rem) == QUEUE_ERR_EMPTY, "deleteSong on empty", &passed, &failed);
    assertCheck(insertAfter(&head, 1, 2, "X", "Y", 10) == QUEUE_ERR_EMPTY, "insertAfter on empty", &passed, &failed);
    assertCheck(searchSongByTitle(head, "Anything") == -1, "search on empty", &passed, &failed);
    assertCheck(totalDuration(head) == 0, "totalDuration on empty == 0", &passed, &failed);
    assertCheck(deleteFromFront(NULL, NULL) == QUEUE_ERR_NULL_ARG, "deleteFromFront NULL head ptr", &passed, &failed);
    assertCheck(insertAtFront(NULL, 1, "A", "B", 10) == QUEUE_ERR_NULL_ARG, "insertAtFront NULL head ptr", &passed, &failed);

    /* Single-node deletions (all 3 paths must leave head == NULL and liveNodes == 0) */
    assertCheck(insertAtFront(&head, 10, "Solo1", "Artist", 120) == QUEUE_OK, "single insertAtFront", &passed, &failed);
    assertCheck(deleteFromRear(&head, &rem) == QUEUE_OK && rem.songID == 10 && head == NULL,
                "single deleteFromRear resets head", &passed, &failed);

    assertCheck(insertAtRear(&head, 11, "Solo2", "Artist", 90) == QUEUE_OK, "single insertAtRear", &passed, &failed);
    assertCheck(deleteFromFront(&head, &rem) == QUEUE_OK && rem.songID == 11 && head == NULL,
                "single deleteFromFront resets head", &passed, &failed);

    assertCheck(insertAtFront(&head, 12, "Solo3", "Artist", 75) == QUEUE_OK, "single insertAtFront #2", &passed, &failed);
    assertCheck(deleteSong(&head, 12, &rem) == QUEUE_OK && rem.songID == 12 && head == NULL,
                "single deleteSong resets head", &passed, &failed);

    /* Input validation & duplicate rejection */
    assertCheck(insertAtFront(&head, 0, "Bad", "Artist", 60) == QUEUE_ERR_INVALID_INPUT, "reject ID <= 0", &passed, &failed);
    assertCheck(insertAtFront(&head, 1, "   ", "Artist", 60) == QUEUE_ERR_INVALID_INPUT, "reject blank title", &passed, &failed);
    assertCheck(insertAtFront(&head, 1, "Bad", "Artist", -5) == QUEUE_ERR_INVALID_INPUT, "reject negative duration", &passed, &failed);
    assertCheck(insertAtFront(&head, 1, NULL, "Artist", 60) == QUEUE_ERR_NULL_ARG, "reject NULL title", &passed, &failed);

    /* Exact Q11 sequence + duplicate/missing checks */
    assertCheck(insertAtFront(&head, 1, "Kesariya", "Arijit Singh", 268) == QUEUE_OK, "Q11 S1 front", &passed, &failed);
    assertCheck(insertAtFront(&head, 2, "Tum Hi Ho", "Arijit Singh", 262) == QUEUE_OK, "Q11 S2 front", &passed, &failed);
    assertCheck(insertAtRear(&head, 3, "Chaiyya Chaiyya", "Sukhwinder Singh", 413) == QUEUE_OK, "Q11 S3 rear", &passed, &failed);
    assertCheck(insertAfter(&head, 1, 4, "Apna Bana Le", "Arijit Singh", 261) == QUEUE_OK, "Q11 S4 after S1", &passed, &failed);

    queueFormatChain(head, chain, sizeof(chain));
    assertCheck(strcmp(chain, "HEAD -> [S2] -> [S1] -> [S4] -> [S3] -> NULL") == 0,
                "Q11 chain after insertAfter", &passed, &failed);
    assertCheck(totalDuration(head) == 1204, "Q11 duration sum == 1204", &passed, &failed);
    formatDuration(totalDuration(head), durBuf, sizeof(durBuf));
    assertCheck(strcmp(durBuf, "20:04") == 0, "formatDuration 1204 -> 20:04", &passed, &failed);

    assertCheck(insertAtFront(&head, 1, "Dup", "Dup", 10) == QUEUE_ERR_DUPLICATE_ID, "dup reject front", &passed, &failed);
    assertCheck(insertAtRear(&head, 2, "Dup", "Dup", 10) == QUEUE_ERR_DUPLICATE_ID, "dup reject rear", &passed, &failed);
    assertCheck(insertAfter(&head, 1, 4, "Dup", "Dup", 10) == QUEUE_ERR_DUPLICATE_ID, "dup reject after", &passed, &failed);
    assertCheck(insertAfter(&head, 999, 9, "NoTarget", "Artist", 10) == QUEUE_ERR_NOT_FOUND, "missing target insertAfter", &passed, &failed);
    assertCheck(searchSongByTitle(head, "apna bana le") == 3, "case-insensitive search pos 3", &passed, &failed);
    assertCheck(searchSongByTitle(head, "Missing Song") == -1, "search missing == -1", &passed, &failed);

    /* Delete middle, tail, head, missing */
    assertCheck(insertAfter(&head, 3, 5, "Raataan Lambiyan", "Jubin Nautiyal", 230) == QUEUE_OK, "insertAfter tail", &passed, &failed);
    assertCheck(deleteSong(&head, 999, &rem) == QUEUE_ERR_NOT_FOUND, "deleteSong missing", &passed, &failed);
    assertCheck(deleteSong(&head, 4, &rem) == QUEUE_OK && rem.songID == 4, "deleteSong middle", &passed, &failed);
    assertCheck(deleteSong(&head, 5, &rem) == QUEUE_OK && rem.songID == 5, "deleteSong tail", &passed, &failed);
    assertCheck(deleteSong(&head, 2, &rem) == QUEUE_OK && rem.songID == 2, "deleteSong head", &passed, &failed);
    assertCheck(deleteFromRear(&head, &rem) == QUEUE_OK && rem.songID == 3, "multi deleteFromRear", &passed, &failed);

    queueFormatChain(head, chain, sizeof(chain));
    assertCheck(strcmp(chain, "HEAD -> [S1] -> NULL") == 0, "remaining single node S1", &passed, &failed);

    freeQueue(&head);
    assertCheck(head == NULL, "freeQueue sets head == NULL", &passed, &failed);
    QueueMemoryStats mem = queueGetMemoryStats();
    assertCheck(mem.liveNodes == 0 && mem.allocations == mem.frees, "zero memory leaks", &passed, &failed);

    printf("Self-test summary: %d passed, %d failed | allocs=%zu frees=%zu live=%zu\n",
           passed, failed, mem.allocations, mem.frees, mem.liveNodes);
    return failed == 0 ? 0 : 1;
}

static void printUsage(const char* prog) {
    printf("Usage: %s [--explain | --no-explain] [--json <path> | --no-json] [--self-test] [--interactive] [--batch]\n", prog);
}

int main(int argc, char** argv) {
    int explainFlag = 1;
    int selfTest = 0;
    int interactive = 0;
    int batch = 0;
    int writeJson = 1;
    const char* jsonPath = "dist/trace.json";

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--explain") == 0) {
            explainFlag = 1;
        } else if (strcmp(argv[i], "--no-explain") == 0) {
            explainFlag = 0;
        } else if (strcmp(argv[i], "--self-test") == 0) {
            selfTest = 1;
        } else if (strcmp(argv[i], "--interactive") == 0) {
            interactive = 1;
        } else if (strcmp(argv[i], "--batch") == 0) {
            batch = 1;
        } else if (strcmp(argv[i], "--no-json") == 0) {
            writeJson = 0;
        } else if (strcmp(argv[i], "--json") == 0 && i + 1 < argc) {
            jsonPath = argv[++i];
            writeJson = 1;
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printUsage(argv[0]);
            return 0;
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            printUsage(argv[0]);
            return 1;
        }
    }

    if (selfTest) {
        return runSelfTest();
    }
    if (batch) {
        return runBatchJson(explainFlag);
    }
    if (interactive) {
        return runInteractive(explainFlag);
    }
    return runDemo(explainFlag, writeJson, jsonPath);
}

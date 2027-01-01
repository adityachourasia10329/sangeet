/*
 * ============================================================================
 *  DSA Project - Q11: Music Play Queue using a Doubly Linked List (SANGEET)
 * ============================================================================
 *  Each SongNode stores BOTH `prev` and `next` pointers, so the player can
 *  identify the currently playing song (`current`) and move backward (`prev`)
 *  or forward (`next`) in O(1) time.
 *
 *  Compile : gcc -Wall -Wextra -std=c11 dll_music_queue.c -o dll_music_queue
 *  Run     : ./dll_music_queue
 * ============================================================================
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ----------------------------------------------------------------------------
 * Part (a): Doubly linked SongNode structure
 * ---------------------------------------------------------------------------- */
typedef struct SongNode {
    int songID;
    char title[100];
    char artist[100];
    int duration;            /* playing time in seconds */
    int isFavorite;          /* 1 if marked FAV, 0 otherwise */
    struct SongNode* prev;   /* pointer to the previous song, or NULL at head */
    struct SongNode* next;   /* pointer to the next song, or NULL at tail */
} SongNode;

/* Tracks the queue boundaries and whichever song is currently playing. */
typedef struct PlayQueue {
    SongNode* head;          /* first song in queue */
    SongNode* tail;          /* last song in queue (enables O(1) rear ops) */
    SongNode* current;       /* song currently playing (used by Prev / Next) */
} PlayQueue;

/* ---- Small helper functions ---- */

static SongNode* createNode(int songID, const char* title,
                            const char* artist, int duration) {
    SongNode* newNode = (SongNode*)malloc(sizeof(SongNode));
    if (newNode == NULL) {
        printf("Memory allocation failed!\n");
        return NULL;
    }
    newNode->songID = songID;
    snprintf(newNode->title, sizeof(newNode->title), "%s", title);
    snprintf(newNode->artist, sizeof(newNode->artist), "%s", artist);
    newNode->duration = duration;
    newNode->isFavorite = 0;
    newNode->prev = NULL;
    newNode->next = NULL;
    return newNode;
}

static int idExists(const SongNode* head, int songID) {
    while (head != NULL) {
        if (head->songID == songID) {
            return 1;
        }
        head = head->next;
    }
    return 0;
}

static int equalsIgnoreCase(const char* a, const char* b) {
    while (*a != '\0' && *b != '\0') {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return (*a == '\0' && *b == '\0');
}

/* ----------------------------------------------------------------------------
 * Part (a): insertAtFront() and deleteFromFront()  [both O(1)]
 * ---------------------------------------------------------------------------- */

void insertAtFront(PlayQueue* q, int songID, const char* title,
                   const char* artist, int duration) {
    if (idExists(q->head, songID)) {
        printf("Cannot insert: songID S%d already exists.\n", songID);
        return;
    }

    SongNode* newNode = createNode(songID, title, artist, duration);
    if (newNode == NULL) return;

    if (q->head == NULL) {
        /* Empty queue: newNode is head, tail, and currently playing song. */
        q->head = newNode;
        q->tail = newNode;
        q->current = newNode;
        return;
    }

    newNode->next = q->head;  /* Step 1: point forward to old head */
    q->head->prev = newNode;  /* Step 2: link old head backward to newNode */
    q->head = newNode;        /* Step 3: promote newNode to head */
}

void deleteFromFront(PlayQueue* q) {
    if (q->head == NULL) {
        printf("Queue is empty. Nothing to delete from front.\n");
        return;
    }

    SongNode* temp = q->head;
    printf("Removed from front: [S%d] %s\n", temp->songID, temp->title);

    if (q->head == q->tail) {
        /* Single-node case: list becomes completely empty. */
        q->head = NULL;
        q->tail = NULL;
        q->current = NULL;
    } else {
        q->head = temp->next;
        q->head->prev = NULL;  /* new head has no previous node */
        if (q->current == temp) {
            q->current = q->head;  /* move player forward if playing song was removed */
        }
    }
    free(temp);
}

/* ----------------------------------------------------------------------------
 * Part (b): insertAtRear() and deleteFromRear()  [both O(1) with tail!]
 * ---------------------------------------------------------------------------- */

void insertAtRear(PlayQueue* q, int songID, const char* title,
                  const char* artist, int duration) {
    if (idExists(q->head, songID)) {
        printf("Cannot insert: songID S%d already exists.\n", songID);
        return;
    }

    SongNode* newNode = createNode(songID, title, artist, duration);
    if (newNode == NULL) return;

    if (q->tail == NULL) {
        q->head = newNode;
        q->tail = newNode;
        q->current = newNode;
        return;
    }

    newNode->prev = q->tail;  /* Step 1: link backward to old tail */
    q->tail->next = newNode;  /* Step 2: link old tail forward to newNode */
    q->tail = newNode;        /* Step 3: move tail to newNode */
}

void deleteFromRear(PlayQueue* q) {
    if (q->tail == NULL) {
        printf("Queue is empty. Nothing to delete from rear.\n");
        return;
    }

    SongNode* temp = q->tail;
    printf("Removed from rear: [S%d] %s\n", temp->songID, temp->title);

    if (q->head == q->tail) {
        /* Single-node case */
        q->head = NULL;
        q->tail = NULL;
        q->current = NULL;
    } else {
        q->tail = temp->prev;  /* O(1) step back using prev pointer! */
        q->tail->next = NULL;  /* new tail has no next node */
        if (q->current == temp) {
            q->current = q->tail;  /* keep current valid if playing song was removed */
        }
    }
    free(temp);
}

/* ----------------------------------------------------------------------------
 * Part (c): insertAfter() and deleteSong()  [both O(n) to find target ID]
 * ---------------------------------------------------------------------------- */

void insertAfter(PlayQueue* q, int targetSongID, int songID,
                 const char* title, const char* artist, int duration) {
    if (q->head == NULL) {
        printf("Queue is empty. Target S%d not found.\n", targetSongID);
        return;
    }
    if (idExists(q->head, songID)) {
        printf("Cannot insert: songID S%d already exists.\n", songID);
        return;
    }

    SongNode* temp = q->head;
    while (temp != NULL && temp->songID != targetSongID) {
        temp = temp->next;
    }
    if (temp == NULL) {
        printf("Target song S%d not found.\n", targetSongID);
        return;
    }

    SongNode* newNode = createNode(songID, title, artist, duration);
    if (newNode == NULL) return;

    /* Wire all 4 links safely: preserve suffix before overwriting temp->next. */
    newNode->prev = temp;
    newNode->next = temp->next;
    if (temp->next != NULL) {
        temp->next->prev = newNode;  /* middle splice: update successor's prev */
    } else {
        q->tail = newNode;           /* tail splice: newNode is the new tail */
    }
    temp->next = newNode;
}

void deleteSong(PlayQueue* q, int songID) {
    if (q->head == NULL) {
        printf("Queue is empty. Cannot delete S%d.\n", songID);
        return;
    }

    SongNode* temp = q->head;
    while (temp != NULL && temp->songID != songID) {
        temp = temp->next;
    }
    if (temp == NULL) {
        printf("Song S%d not found in queue.\n", songID);
        return;
    }

    printf("Deleted song: [S%d] %s\n", temp->songID, temp->title);

    /* Bypass temp cleanly in both directions */
    if (temp->prev != NULL) {
        temp->prev->next = temp->next;
    } else {
        q->head = temp->next;  /* deleting head */
    }

    if (temp->next != NULL) {
        temp->next->prev = temp->prev;
    } else {
        q->tail = temp->prev;  /* deleting tail */
    }

    /* Keep current pointing to a valid song if the active track was deleted */
    if (q->current == temp) {
        q->current = (temp->next != NULL) ? temp->next : temp->prev;
    }

    free(temp);
}

/* ----------------------------------------------------------------------------
 * Player Navigation: identify current song, check prev / next pointers  [O(1)]
 * ---------------------------------------------------------------------------- */

void showCurrentSong(const PlayQueue* q) {
    if (q->current == NULL) {
        printf("Now Playing: (none - queue is empty)\n");
        return;
    }
    printf("Now Playing: [S%d] %s - %s (%02d:%02d)",
           q->current->songID, q->current->title, q->current->artist,
           q->current->duration / 60, q->current->duration % 60);
    printf(" | prev=%s | next=%s\n",
           q->current->prev != NULL ? "EXISTS" : "NULL",
           q->current->next != NULL ? "EXISTS" : "NULL");
}

/* Moves to current->prev if available; otherwise reports start of queue. */
int playPrev(PlayQueue* q) {
    if (q->current == NULL) {
        printf("Prev: queue is empty (no current song).\n");
        return 0;
    }
    if (q->current->prev == NULL) {
        printf("Prev: already at first song [S%d] %s (prev == NULL).\n",
               q->current->songID, q->current->title);
        return 0;
    }
    int fromId = q->current->songID;
    q->current = q->current->prev;
    printf("Prev: [S%d] -> [S%d] %s - %s\n",
           fromId, q->current->songID, q->current->title, q->current->artist);
    return 1;
}

/* Moves to current->next if available; otherwise reports end of queue. */
int playNext(PlayQueue* q) {
    if (q->current == NULL) {
        printf("Next: queue is empty (no current song).\n");
        return 0;
    }
    if (q->current->next == NULL) {
        printf("Next: already at last song [S%d] %s (next == NULL).\n",
               q->current->songID, q->current->title);
        return 0;
    }
    int fromId = q->current->songID;
    q->current = q->current->next;
    printf("Next: [S%d] -> [S%d] %s - %s\n",
           fromId, q->current->songID, q->current->title, q->current->artist);
    return 1;
}

/* Sets current directly to a song ID (useful when clicking a track in a UI). */
int selectCurrentSong(PlayQueue* q, int songID) {
    SongNode* temp = q->head;
    while (temp != NULL) {
        if (temp->songID == songID) {
            q->current = temp;
            printf("Selected Now Playing: [S%d] %s\n", temp->songID, temp->title);
            return 1;
        }
        temp = temp->next;
    }
    printf("Cannot select: song S%d not found.\n", songID);
    return 0;
}

/* ----------------------------------------------------------------------------
 * Part (d): searchSong(), displayTotalDuration(), forward/reverse display
 * ---------------------------------------------------------------------------- */

int searchSong(const SongNode* head, const char* title) {
    int position = 1;
    const SongNode* temp = head;

    while (temp != NULL) {
        if (equalsIgnoreCase(temp->title, title)) {
            printf("Search \"%s\": FOUND at position %d -> [S%d] %s - %s\n",
                   title, position, temp->songID, temp->title, temp->artist);
            return position;
        }
        temp = temp->next;
        position++;
    }

    printf("Search \"%s\": NOT found in queue.\n", title);
    return -1;
}

int displayTotalDuration(const SongNode* head) {
    int totalSeconds = 0;
    const SongNode* temp = head;

    while (temp != NULL) {
        totalSeconds += temp->duration;
        temp = temp->next;
    }

    printf("Total playing time: %02d:%02d (%d seconds)\n",
           totalSeconds / 60, totalSeconds % 60, totalSeconds);
    return totalSeconds;
}

void displayQueue(const PlayQueue* q) {
    const SongNode* temp = q->head;

    printf("Queue : NULL <- ");
    while (temp != NULL) {
        if (temp == q->current) {
            printf("*[S%d]*", temp->songID);  /* '*' marks currently playing song */
        } else {
            printf("[S%d]", temp->songID);
        }
        printf(temp->next != NULL ? " <-> " : " -> ");
        temp = temp->next;
    }
    printf("NULL\n");

    if (q->head == NULL) {
        printf("  (empty queue)\n");
    } else {
        int pos = 1;
        temp = q->head;
        while (temp != NULL) {
            printf("  %d. [S%d] %-16s | %-16s | %02d:%02d (%ds)%s%s\n",
                   pos, temp->songID, temp->title, temp->artist,
                   temp->duration / 60, temp->duration % 60, temp->duration,
                   temp->isFavorite ? "  [FAV]" : "",
                   temp == q->current ? "  <-- PLAYING" : "");
            temp = temp->next;
            pos++;
        }
    }
    displayTotalDuration(q->head);
    showCurrentSong(q);
    printf("\n");
}

/* Toggles favourite flag on the song matching songID. */
int toggleFavorite(PlayQueue* q, int songID) {
    SongNode* temp = q->head;
    while (temp != NULL) {
        if (temp->songID == songID) {
            temp->isFavorite = !temp->isFavorite;
            printf("Favorite %s: [S%d] %s - %s\n",
                   temp->isFavorite ? "ON " : "OFF",
                   temp->songID, temp->title, temp->artist);
            return temp->isFavorite;
        }
        temp = temp->next;
    }
    printf("Cannot toggle favorite: song S%d not found.\n", songID);
    return -1;
}

/* Displays ONLY songs marked as favourite (Your Favourite Playlist). */
void displayFavorites(const PlayQueue* q) {
    const SongNode* temp = q->head;
    int count = 0;
    int totalSeconds = 0;

    printf("=== Your Favourite Playlist ===\n");
    while (temp != NULL) {
        if (temp->isFavorite) {
            count++;
            totalSeconds += temp->duration;
            printf("  %d. [S%d] %-16s | %-16s | %02d:%02d (%ds) [FAV]\n",
                   count, temp->songID, temp->title, temp->artist,
                   temp->duration / 60, temp->duration % 60, temp->duration);
        }
        temp = temp->next;
    }

    if (count == 0) {
        printf("  (no favourite songs yet)\n");
    } else {
        printf("  Favourites: %d song%s | Total: %02d:%02d (%ds)\n",
               count, count == 1 ? "" : "s",
               totalSeconds / 60, totalSeconds % 60, totalSeconds);
    }
    printf("\n");
}

void displayQueueReverse(const PlayQueue* q) {
    const SongNode* temp = q->tail;
    printf("Reverse: NULL <- ");
    while (temp != NULL) {
        printf("[S%d]", temp->songID);
        printf(temp->prev != NULL ? " <-> " : " -> ");
        temp = temp->prev;
    }
    printf("NULL\n\n");
}

void freeQueue(PlayQueue* q) {
    SongNode* temp = q->head;
    while (temp != NULL) {
        SongNode* next = temp->next;
        free(temp);
        temp = next;
    }
    q->head = NULL;
    q->tail = NULL;
    q->current = NULL;
}

/* ----------------------------------------------------------------------------
 * Main: Demonstrates Q11 operations + Prev/Next navigation + reverse traversal
 * ---------------------------------------------------------------------------- */
int main(void) {
    PlayQueue q = {NULL, NULL, NULL};

    printf("=== SANGEET: Music Play Queue (Doubly Linked List) ===\n\n");

    printf("Step 1: Insert S1 (Kesariya) at front\n");
    insertAtFront(&q, 1, "Kesariya", "Arijit Singh", 268);
    displayQueue(&q);

    printf("Step 2: Insert S2 (Tum Hi Ho) at front\n");
    insertAtFront(&q, 2, "Tum Hi Ho", "Arijit Singh", 262);
    displayQueue(&q);

    printf("Step 3: Insert S3 (Chaiyya Chaiyya) at rear\n");
    insertAtRear(&q, 3, "Chaiyya Chaiyya", "Sukhwinder Singh", 413);
    displayQueue(&q);

    printf("Step 4: Insert S4 (Apna Bana Le) after S1\n");
    insertAfter(&q, 1, 4, "Apna Bana Le", "Arijit Singh", 261);
    displayQueue(&q);

    printf("Favourite playlist demo:\n");
    toggleFavorite(&q, 1);     /* mark S1 as FAV */
    toggleFavorite(&q, 4);     /* mark S4 as FAV */
    displayFavorites(&q);      /* shows ONLY S1 and S4 */
    toggleFavorite(&q, 4);     /* remove S4 from FAV */
    displayFavorites(&q);      /* shows ONLY S1 */

    printf("Reverse link check (tail -> prev -> NULL):\n");
    displayQueueReverse(&q);

    printf("Prev / Next navigation demo (uses current->prev and current->next):\n");
    selectCurrentSong(&q, 1);  /* currently playing S1 */
    playPrev(&q);              /* S1 -> S2 (head) */
    playPrev(&q);              /* already at head (prev == NULL) */
    playNext(&q);              /* S2 -> S1 */
    playNext(&q);              /* S1 -> S4 */
    playNext(&q);              /* S4 -> S3 (tail) */
    playNext(&q);              /* already at tail (next == NULL) */
    printf("\n");

    printf("Step 5: Delete from front\n");
    deleteFromFront(&q);
    displayQueue(&q);

    printf("Step 6: Delete S3\n");
    deleteSong(&q, 3);
    displayQueue(&q);

    printf("Search demo:\n");
    searchSong(q.head, "Apna Bana Le");
    searchSong(q.head, "Unknown Track");
    printf("\n");

    printf("Boundary check (deleteFromRear until empty):\n");
    deleteFromRear(&q);   /* 2 nodes -> 1 node */
    deleteFromRear(&q);   /* single node -> head = tail = current = NULL */
    deleteFromRear(&q);   /* empty queue -> safe message */
    displayQueue(&q);

    freeQueue(&q);
    return 0;
}

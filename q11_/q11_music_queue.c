/*
 * ============================================================================
 *  DSA Project - Q11: Music Play Queue using a Singly Linked List (SANGEET)
 * ============================================================================
 *  Clean, standalone C11 code covering only the core Q11 requirements so it is
 *  easy to read, compile, run, and explain in a viva.
 *
 *  Compile : gcc -Wall -Wextra -std=c11 q11_music_queue.c -o q11
 *  Run     : ./q11
 * ============================================================================
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ----------------------------------------------------------------------------
 * Part (a): Structure definition for one song node
 * ---------------------------------------------------------------------------- */
typedef struct SongNode {
    int songID;
    char title[100];
    char artist[100];
    int duration;            /* playing time in seconds */
    struct SongNode* next;   /* pointer to the next song, or NULL at the end */
} SongNode;

/* ---- Small helper functions (keep the main operations clean) ---- */

/* Allocates and initializes a new node with next = NULL. */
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
    newNode->next = NULL;
    return newNode;
}

/* Returns 1 if songID already exists in the queue, else 0 (prevents duplicates). */
static int idExists(const SongNode* head, int songID) {
    while (head != NULL) {
        if (head->songID == songID) {
            return 1;
        }
        head = head->next;
    }
    return 0;
}

/* Case-insensitive string compare (pure ISO C11, works on all compilers). */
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

/*
 * Pushes a song to play next (becomes the new head).
 * Why SongNode** head? Because we must change the caller's head pointer itself.
 * Order matters: link newNode->next to old *head BEFORE moving *head.
 */
void insertAtFront(SongNode** head, int songID, const char* title,
                   const char* artist, int duration) {
    if (idExists(*head, songID)) {
        printf("Cannot insert: songID S%d already exists.\n", songID);
        return;
    }

    SongNode* newNode = createNode(songID, title, artist, duration);
    if (newNode == NULL) return;

    newNode->next = *head;  /* Step 1: keep old chain attached (NULL if empty) */
    *head = newNode;        /* Step 2: move head to the new node */
}

/* Removes the currently playing song from the front and frees its memory. */
void deleteFromFront(SongNode** head) {
    if (*head == NULL) {
        printf("Queue is empty. Nothing to delete from front.\n");
        return;
    }

    SongNode* temp = *head;  /* Step 1: remember old head so we can free it */
    *head = temp->next;      /* Step 2: move head to the 2nd node (or NULL) */
    printf("Removed from front: [S%d] %s\n", temp->songID, temp->title);
    free(temp);              /* Step 3: free old head AFTER head has moved */
}

/* ----------------------------------------------------------------------------
 * Part (b): insertAtRear() and deleteFromRear()  [both O(n)]
 * ---------------------------------------------------------------------------- */

/* Appends a song at the end of the queue. */
void insertAtRear(SongNode** head, int songID, const char* title,
                  const char* artist, int duration) {
    if (idExists(*head, songID)) {
        printf("Cannot insert: songID S%d already exists.\n", songID);
        return;
    }

    SongNode* newNode = createNode(songID, title, artist, duration);
    if (newNode == NULL) return;

    /* Empty list: new node becomes the first (and only) node. */
    if (*head == NULL) {
        *head = newNode;
        return;
    }

    /* Non-empty: stop AT the last node (temp->next == NULL), not past it. */
    SongNode* temp = *head;
    while (temp->next != NULL) {
        temp = temp->next;
    }
    temp->next = newNode;  /* attach new node at the end */
}

/*
 * Removes the last song from the queue.
 * Handles all 3 cases explicitly:
 *   1. Empty list  (*head == NULL)        -> safe message, return
 *   2. Single node ((*head)->next == NULL)-> free node and set *head = NULL
 *   3. 2+ nodes                           -> prev trails temp; cut prev->next = NULL
 */
void deleteFromRear(SongNode** head) {
    /* Case 1: Empty list */
    if (*head == NULL) {
        printf("Queue is empty. Nothing to delete from rear.\n");
        return;
    }

    /* Case 2: Single node (no previous node exists, so reset *head directly) */
    if ((*head)->next == NULL) {
        printf("Removed only node from rear: [S%d] %s\n",
               (*head)->songID, (*head)->title);
        free(*head);
        *head = NULL;  /* prevents dangling head pointer */
        return;
    }

    /* Case 3: Two or more nodes (prev stays one step behind temp) */
    SongNode* prev = NULL;
    SongNode* temp = *head;
    while (temp->next != NULL) {
        prev = temp;
        temp = temp->next;
    }

    printf("Removed from rear: [S%d] %s\n", temp->songID, temp->title);
    prev->next = NULL;  /* disconnect tail BEFORE freeing it */
    free(temp);
}

/* ----------------------------------------------------------------------------
 * Part (c): insertAfter() and deleteSong()  [both O(n)]
 * ---------------------------------------------------------------------------- */

/* Inserts a new song immediately after the node matching targetSongID. */
void insertAfter(SongNode** head, int targetSongID, int songID,
                 const char* title, const char* artist, int duration) {
    if (*head == NULL) {
        printf("Queue is empty. Target S%d not found.\n", targetSongID);
        return;
    }
    if (idExists(*head, songID)) {
        printf("Cannot insert: songID S%d already exists.\n", songID);
        return;
    }

    /* Find the target node first (before allocating memory, so errors leak nothing). */
    SongNode* temp = *head;
    while (temp != NULL && temp->songID != targetSongID) {
        temp = temp->next;
    }
    if (temp == NULL) {
        printf("Target song S%d not found.\n", targetSongID);
        return;
    }

    SongNode* newNode = createNode(songID, title, artist, duration);
    if (newNode == NULL) return;

    /* Order matters: preserve suffix first, then point target to newNode. */
    newNode->next = temp->next;  /* Step 1: hold the rest of the list */
    temp->next = newNode;        /* Step 2: splice newNode right after target */
}

/*
 * Removes the song matching songID from ANY position (head, middle, or tail).
 */
void deleteSong(SongNode** head, int songID) {
    if (*head == NULL) {
        printf("Queue is empty. Cannot delete S%d.\n", songID);
        return;
    }

    /* Case 1: Song to delete is at head (no prev node exists). */
    if ((*head)->songID == songID) {
        SongNode* temp = *head;
        *head = temp->next;
        printf("Deleted head song: [S%d] %s\n", temp->songID, temp->title);
        free(temp);
        return;
    }

    /* Case 2: Song is in the middle or at the tail (keep prev behind temp). */
    SongNode* prev = *head;
    SongNode* temp = (*head)->next;
    while (temp != NULL && temp->songID != songID) {
        prev = temp;
        temp = temp->next;
    }

    if (temp == NULL) {
        printf("Song S%d not found in queue.\n", songID);
        return;
    }

    printf("Deleted song: [S%d] %s\n", temp->songID, temp->title);
    prev->next = temp->next;  /* bypass temp (also sets NULL if temp was tail) */
    free(temp);
}

/* ----------------------------------------------------------------------------
 * Part (d): searchSong(), displayTotalDuration(), displayQueue()  [all O(n)]
 * ---------------------------------------------------------------------------- */

/* Searches for a song by title (case-insensitive) and prints its 1-based position. */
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

/* Sums durations of all songs in seconds and prints both seconds and mm:ss. */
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

/* Prints the linked list chain, every song's details, and the total duration. */
void displayQueue(const SongNode* head) {
    const SongNode* temp = head;

    printf("Queue : HEAD -> ");
    while (temp != NULL) {
        printf("[S%d] -> ", temp->songID);
        temp = temp->next;
    }
    printf("NULL\n");

    if (head == NULL) {
        printf("  (empty queue)\n");
    } else {
        int pos = 1;
        temp = head;
        while (temp != NULL) {
            printf("  %d. [S%d] %-16s | %-16s | %02d:%02d (%ds)\n",
                   pos, temp->songID, temp->title, temp->artist,
                   temp->duration / 60, temp->duration % 60, temp->duration);
            temp = temp->next;
            pos++;
        }
    }
    displayTotalDuration(head);
    printf("\n");
}

/* Frees every remaining node safely before exit (save next BEFORE free). */
void freeQueue(SongNode** head) {
    SongNode* temp = *head;
    while (temp != NULL) {
        SongNode* next = temp->next;
        free(temp);
        temp = next;
    }
    *head = NULL;
}

/* ----------------------------------------------------------------------------
 * Main: Executes the exact Q11 sequence and prints the list after every step
 * ---------------------------------------------------------------------------- */
int main(void) {
    SongNode* head = NULL;

    printf("=== Q11: Music Play Queue (Singly Linked List) ===\n\n");

    printf("Step 1: Insert S1 (Kesariya) at front\n");
    insertAtFront(&head, 1, "Kesariya", "Arijit Singh", 268);
    displayQueue(head);

    printf("Step 2: Insert S2 (Tum Hi Ho) at front\n");
    insertAtFront(&head, 2, "Tum Hi Ho", "Arijit Singh", 262);
    displayQueue(head);

    printf("Step 3: Insert S3 (Chaiyya Chaiyya) at rear\n");
    insertAtRear(&head, 3, "Chaiyya Chaiyya", "Sukhwinder Singh", 413);
    displayQueue(head);

    printf("Step 4: Insert S4 (Apna Bana Le) after S1\n");
    insertAfter(&head, 1, 4, "Apna Bana Le", "Arijit Singh", 261);
    displayQueue(head);

    printf("Step 5: Delete from front\n");
    deleteFromFront(&head);
    displayQueue(head);

    printf("Step 6: Delete S3\n");
    deleteSong(&head, 3);
    displayQueue(head);

    printf("Search demo:\n");
    searchSong(head, "Apna Bana Le");
    searchSong(head, "Unknown Track");
    printf("\n");

    printf("Boundary check (deleteFromRear until empty):\n");
    deleteFromRear(&head);   /* 2 nodes -> 1 node */
    deleteFromRear(&head);   /* single-node case -> head becomes NULL */
    deleteFromRear(&head);   /* empty-list case -> safe message */
    displayQueue(head);

    freeQueue(&head);
    return 0;
}

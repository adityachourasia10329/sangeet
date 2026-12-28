# SANGEET — Music Play Queue (DSA Project Q11, Pure C11)

Clean, explainable **pure C11** implementation modeling a music play queue (inspired by JioSaavn/Spotify) as a **singly linked list** (`struct SongNode`).

```text
HEAD -> [S2] -> [S1] -> [S4] -> [S3] -> NULL
```

## Project Layout

```text
sangeet/
├── sangeet.c              # Standalone single-file C11 edition (lab / online compilers)
├── src/
│   ├── queue.h            # SongNode struct, status enum, memory ledger, API declarations
│   ├── queue.c            # Core linked-list operations + --explain pointer summaries
│   └── main.c             # Q11 demo/trace runner, JSON exporter, --self-test, --interactive, --batch
├── dist/
│   ├── trace.json         # Step-by-step Q11 trace snapshot
│   └── sangeet(.exe)      # Compiled C binary (gitignored)
├── scripts/
│   └── push-to-git.ps1    # Helper for "push to git" workflow
└── Makefile               # Builds with gcc -Wall -Wextra -std=c11
```

## Core Data Structure & Operations

```c
typedef struct SongNode {
    int songID;
    char title[100];
    char artist[100];
    int duration;          /* seconds */
    struct SongNode* next;
} SongNode;
```

| Operation | Behavior | Time Complexity |
| :--- | :--- | :---: |
| `insertAtFront()` | Push song to play next (`newNode->next = *head; *head = newNode;`) | `O(1)` |
| `deleteFromFront()` | Remove song after playback (`*head = temp->next; free(temp);`) | `O(1)` |
| `insertAtRear()` | Walk to tail (`temp->next == NULL`) and append | `O(n)` |
| `deleteFromRear()` | Safely handles empty (`NULL`), single-node (`*head = NULL`), and multi-node (`prev->next = NULL`) | `O(n)` |
| `insertAfter(targetID, ...)` | Validates before `malloc()`, then splices `newNode->next = temp->next; temp->next = newNode;` | `O(n)` |
| `deleteSong(songID)` | Deletes from head, middle, or tail with proper `free()` | `O(n)` |
| `searchSongByTitle(title)` | Case-insensitive exact match returning 1-based position (`-1` if missing) | `O(n)` |
| `totalDuration()` | Sums durations in seconds; formatted as `mm:ss` via `formatDuration()` | `O(n)` |
| `displayQueue()` | Prints chain, nodes, runtime pointers, and totals | `O(n)` |
| `freeQueue()` | Saves `temp->next` before `free(temp)` and resets `*head = NULL` | `O(n)` |

## Deterministic Q11 Sequence

| Step | Operation | Resulting Queue | Total Time |
| :---: | :--- | :--- | :---: |
| 0 | Initial state | `HEAD -> NULL` | `00:00` (0s) |
| 1 | Insert `S1` (Kesariya, 268s) at front | `HEAD -> [S1] -> NULL` | `04:28` (268s) |
| 2 | Insert `S2` (Tum Hi Ho, 262s) at front | `HEAD -> [S2] -> [S1] -> NULL` | `08:50` (530s) |
| 3 | Insert `S3` (Chaiyya Chaiyya, 413s) at rear | `HEAD -> [S2] -> [S1] -> [S3] -> NULL` | `15:43` (943s) |
| 4 | Insert `S4` (Apna Bana Le, 261s) after `S1` | `HEAD -> [S2] -> [S1] -> [S4] -> [S3] -> NULL` | `20:04` (1204s) |
| 5 | Delete from front (`S2` played) | `HEAD -> [S1] -> [S4] -> [S3] -> NULL` | `15:42` (942s) |
| 6 | Delete `S3` by ID | `HEAD -> [S1] -> [S4] -> NULL` | `08:49` (529s) |
| 7 | Search `"Apna Bana Le"` | Position `2` (`[S4]`), queue unchanged | `08:49` (529s) |

## Build & Run

Using Make (Linux / macOS / MSYS2 / MinGW):

```bash
make              # Builds modular dist/sangeet with gcc -Wall -Wextra -std=c11 -O2
make standalone   # Builds single-file sangeet.c -> dist/sangeet_standalone
make run          # Runs Q11 demo and exports dist/trace.json
make explain      # Same run with 1-line [EXPLAIN] pointer re-link summaries
make test         # Runs exhaustive empty/single/duplicate/head-mid-tail/leak suite
make interactive  # Launches menu-driven CLI with explain mode enabled
```

Direct `gcc` (modular or standalone single-file):

```bash
# Modular
gcc -Wall -Wextra -std=c11 -O2 src/queue.c src/main.c -o dist/sangeet
./dist/sangeet --self-test
./dist/sangeet --explain --json dist/trace.json

# Standalone (single file)
gcc -Wall -Wextra -std=c11 -O2 sangeet.c -o sangeet
./sangeet --explain
```

## Viva Quick Notes

- **Why `SongNode** head` instead of `SongNode* head`?** Because `insertAtFront`, `deleteFromFront`, `deleteFromRear` (single-node), `deleteSong` (head), and `freeQueue` must update the caller's `head` pointer itself.
- **Why link `newNode->next` before overwriting `temp->next` / `*head`?** Doing it in reverse loses the pointer to the rest of the list (memory leak + broken queue).
- **Why is `prev` needed in `deleteFromRear` and `deleteSong`?** In a singly linked list there is no `prev` field inside `SongNode`, so you cannot step backward to update the predecessor's `next` pointer.
- **Why save `temp->next` before `free(temp)`?** Reading `temp->next` after freeing `temp` is use-after-free (undefined behavior).

## Git Workflow ("push to git")

```powershell
./scripts/push-to-git.ps1 -Message "describe your change"
```

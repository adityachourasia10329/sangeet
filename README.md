# SANGEET — Music Play Queue (DSA Project Q11)

Clean, explainable C11 prototype and single-page web visualizer modeling a music play queue (inspired by JioSaavn/Spotify) as a **singly linked list** (`struct SongNode`).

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
├── web/
│   ├── index.html         # Single-screen SANGEET dashboard (dark mode)
│   ├── styles.css         # Minimal utilitarian styling
│   └── app.js             # Trace playback, live search highlight, interactive queue controls
├── dist/
│   ├── trace.json         # Exported step-by-step trace snapshots
│   └── sangeet(.exe)      # Compiled C binary (gitignored)
├── scripts/
│   └── push-to-git.ps1    # Helper for "push to git" workflow
├── server.mjs             # Optional zero-dependency local server + C binary bridge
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
make              # Compiles dist/sangeet with gcc -Wall -Wextra -std=c11 -O2
make run          # Runs Q11 demo and exports dist/trace.json
make explain      # Same run with 1-line [EXPLAIN] pointer re-link summaries
make test         # Runs exhaustive empty/single/duplicate/head-mid-tail/leak suite
make serve        # Builds + generates trace.json + serves SANGEET at http://127.0.0.1:4110
```

Direct `gcc` fallback (without Make):

```bash
gcc -Wall -Wextra -std=c11 -O2 src/queue.c src/main.c -o dist/sangeet.exe
./dist/sangeet.exe --self-test
./dist/sangeet.exe --explain --json dist/trace.json
./dist/sangeet.exe --interactive --explain
```

Run the web visualizer directly (zero npm dependencies):

```bash
node server.mjs
# Open http://127.0.0.1:4110
```

> **Note:** On Windows PCs with Smart App Control / Application Control enabled, unsigned locally built executables (`dist/sangeet.exe`, `mingw32-make.exe`) may be blocked by the OS policy. The web visualizer automatically falls back to an exact pointer-rule interactive mirror and still loads any `dist/trace.json` produced elsewhere.

## Viva Quick Notes

- **Why `SongNode** head` instead of `SongNode* head`?** Because `insertAtFront`, `deleteFromFront`, `deleteFromRear` (single-node), `deleteSong` (head), and `freeQueue` must update the caller's `head` pointer itself.
- **Why link `newNode->next` before overwriting `temp->next` / `*head`?** Doing it in reverse loses the pointer to the rest of the list (memory leak + broken queue).
- **Why is `prev` needed in `deleteFromRear` and `deleteSong`?** In a singly linked list there is no `prev` field inside `SongNode`, so you cannot step backward to update the predecessor's `next` pointer.
- **Why save `temp->next` before `free(temp)`?** Reading `temp->next` after freeing `temp` is use-after-free (undefined behavior).

## Cloudflare Deployment

Configured for **Cloudflare Workers Static Assets** via [wrangler.json](wrangler.json), [worker.js](worker.js), and [scripts/build-site.mjs](scripts/build-site.mjs):

```bash
npm run build            # Builds ./public from ./web and ./dist/trace.json
npx wrangler login       # One-time auth
npx wrangler deploy      # Deploys to https://sangeet.<subdomain>.workers.dev
```

## Git Workflow ("push to git")

This project is initialized as a git repo named `sangeet` on branch `main`.
When you ask **"push to git"**, run:

```powershell
./scripts/push-to-git.ps1 -Message "describe your change"
```

If `origin` is not attached yet, create a GitHub repo named `sangeet`, then link it once:

```powershell
git remote add origin https://github.com/adityachourasia10329/sangeet.git
git push -u origin main
```

# Q11 Viva Guide — Music Play Queue (Singly Linked List)

Open [q11_music_queue.c](q11_music_queue.c) when explaining the code to your teachers. It contains **only** the core C code required by Q11 (no JSON/server/dashboard code).

## Compile & Run

```bash
gcc -Wall -Wextra -std=c11 q11_music_queue.c -o q11
./q11
```

---

## Mapping Q11 Requirements to Code

| Question Part | Function / Struct | Time Complexity | Key Line to Point Out |
| :--- | :--- | :---: | :--- |
| **a)** Node struct | `struct SongNode` | — | `songID`, `title[100]`, `artist[100]`, `duration`, `struct SongNode* next` |
| **a)** Push to play next | `insertAtFront(&head, ...)` | `O(1)` | `newNode->next = *head; *head = newNode;` |
| **a)** Remove played song | `deleteFromFront(&head)` | `O(1)` | `temp = *head; *head = temp->next; free(temp);` |
| **b)** Append to end | `insertAtRear(&head, ...)` | `O(n)` | `while (temp->next != NULL) temp = temp->next; temp->next = newNode;` |
| **b)** Remove last song | `deleteFromRear(&head)` | `O(n)` | Handles **empty**, **single node** (`*head = NULL`), and **2+ nodes** (`prev->next = NULL`) |
| **c)** Slot after a track | `insertAfter(&head, targetID, ...)` | `O(n)` | `newNode->next = temp->next; temp->next = newNode;` |
| **c)** Delete any song | `deleteSong(&head, songID)` | `O(n)` | Head updates `*head`; middle/tail uses `prev->next = temp->next;` |
| **d)** Search by title | `searchSong(head, title)` | `O(n)` | 1-based counter `position`, case-insensitive match |
| **d)** Total playing time | `displayTotalDuration(head)` | `O(n)` | Sums `duration`, prints `mm:ss` and seconds |
| **d)** Show list after each step | `displayQueue(head)` | `O(n)` | Prints `HEAD -> [S...] -> NULL`, rows, and total time |

---

## How Pointers Move (Easy Diagram)

### `insertAtFront`
```text
Before:  head -> [S1] -> NULL
Step 1:  [S2]->next = head        ([S2] -> [S1] -> NULL)
Step 2:  head = [S2]              (head -> [S2] -> [S1] -> NULL)
```

### `insertAfter(S1, S4)`
```text
Before:  head -> [S2] -> [S1] -> [S3] -> NULL
Find:    temp points to [S1]
Step 1:  [S4]->next = [S1]->next  ([S4] -> [S3])
Step 2:  [S1]->next = [S4]        (head -> [S2] -> [S1] -> [S4] -> [S3] -> NULL)
```

### `deleteFromRear` (3 Cases!)
1. **Empty (`*head == NULL`)** → print message and return (no crash).
2. **Single node (`(*head)->next == NULL`)** → `free(*head); *head = NULL;` (no dangling pointer).
3. **2+ nodes** → `prev` stays 1 step behind `temp` until `temp->next == NULL`, then `prev->next = NULL; free(temp);`.

### `deleteSong(S3)` (head / middle / tail)
- **Head:** move `*head = temp->next; free(temp);`
- **Middle or Tail:** `prev->next = temp->next; free(temp);` (when `temp` is tail, `temp->next` is `NULL`, so `prev->next` becomes `NULL` automatically!).

---

## Expected Q11 Output Sequence

| Step | Action | Queue | Total Time |
| :---: | :--- | :--- | :---: |
| 1 | Insert `S1` (Kesariya, 268s) at front | `HEAD -> [S1] -> NULL` | `04:28` (268s) |
| 2 | Insert `S2` (Tum Hi Ho, 262s) at front | `HEAD -> [S2] -> [S1] -> NULL` | `08:50` (530s) |
| 3 | Insert `S3` (Chaiyya Chaiyya, 413s) at rear | `HEAD -> [S2] -> [S1] -> [S3] -> NULL` | `15:43` (943s) |
| 4 | Insert `S4` (Apna Bana Le, 261s) after `S1` | `HEAD -> [S2] -> [S1] -> [S4] -> [S3] -> NULL` | `20:04` (1204s) |
| 5 | Delete from front (`S2`) | `HEAD -> [S1] -> [S4] -> [S3] -> NULL` | `15:42` (942s) |
| 6 | Delete `S3` | `HEAD -> [S1] -> [S4] -> NULL` | `08:49` (529s) |
| — | `searchSong(head, "Apna Bana Le")` | Position `2` (`[S4]`) | — |

---

## Quick Viva Questions & 1-Line Answers

1. **Why `SongNode** head` instead of `SongNode* head`?**  
   In C arguments are passed by value, so functions that change which node `head` points to (`insertAtFront`, `deleteFromFront`, `deleteFromRear` on 1 node, `deleteSong` on head, `freeQueue`) need the address of `head`.
2. **Why `newNode->next = temp->next` before `temp->next = newNode`?**  
   Overwriting `temp->next` first drops the pointer to the rest of the list and leaks those nodes.
3. **Why do we check `(*head)->next == NULL` in `deleteFromRear()`?**  
   With only 1 node, `while (temp->next != NULL)` never runs, so `prev` would stay `NULL` and `prev->next = NULL` would segfault.
4. **Why save `temp->next` before `free(temp)` in `freeQueue()`?**  
   Reading `temp->next` after freeing `temp` is use-after-free (undefined behavior).
5. **Why is `insertAtFront()` `O(1)` while `insertAtRear()` is `O(n)`?**  
   We already have `head`, so inserting at front needs no traversal; inserting at rear must walk to the last node because there is no `tail` pointer.

#include "queue.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

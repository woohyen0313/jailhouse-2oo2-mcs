#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_ROWS 40
#define PANIC_AT 19

typedef struct {
    int seq;
    int result;   /* 1=SAFE, 0=FAULT */
    int safe_cum;
    int fault_cum;
    int is_panic;  /* 1=패닉 시점 */
    int after_panic; /* 1=패닉 이후 */
} Row;

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Usage: %s <log_file>\n", argv[0]);
        return 1;
    }

    FILE *f = fopen(argv[1], "r");
    if (!f) { perror("fopen"); return 1; }

    Row rows[MAX_ROWS];
    int nrows = 0;
    char line[512];
    int panic_triggered = 0;

    while (fgets(line, sizeof(line), f)) {
        /* PANIC 시점 감지 */
        if (strstr(line, "LINUX PANIC SHOULD BE TRIGGERED")) {
            panic_triggered = 1;
        }

        /* SAFE/FAULT 라인 파싱 */
        char *p = strstr(line, "[B] SAFE seq=");
        int is_fault = 0;
        if (!p) {
            p = strstr(line, "[B] FAULT seq=");
            if (p) is_fault = 1;
        }
        if (!p) continue;

        p += is_fault ? 14 : 13;
        int seq = atoi(p);

        /* safe/fault 누적값 파싱 */
        int safe_cum = 0, fault_cum = 0;
        char *sp = strstr(line, "safe=");
        char *fp = strstr(line, "fault=");
        if (sp) safe_cum  = atoi(sp + 5);
        if (fp) fault_cum = atoi(fp + 6);

        if (nrows < MAX_ROWS) {
            rows[nrows].seq         = seq;
            rows[nrows].result      = is_fault ? 0 : 1;
            rows[nrows].safe_cum    = safe_cum;
            rows[nrows].fault_cum   = fault_cum;
            rows[nrows].is_panic    = (seq == PANIC_AT && panic_triggered) ? 1 : 0;
            rows[nrows].after_panic = (seq > PANIC_AT) ? 1 : 0;
            nrows++;
        }
    }
    fclose(f);

    if (nrows == 0) {
        printf("[ERROR] No data found!\n");
        return 1;
    }

    /* 헤더 */
    printf("\n");
    printf("=== Linux Panic Survival Test Results ===\n");
    printf("%-5s %-20s %-10s %-12s %-12s %-35s\n",
           "seq", "Linux status", "result",
           "SAFE(cum)", "FAULT(cum)", "note");
    printf("%-5s-%-20s-%-10s-%-12s-%-12s-%-35s\n",
           "-----", "--------------------", "----------",
           "------------", "------------",
           "-----------------------------------");

    for (int i = 0; i < nrows; i++) {
        Row *r = &rows[i];

        /* Linux 상태 */
        char linux_status[32];
        if (r->is_panic)
            snprintf(linux_status, sizeof(linux_status), "*** PANIC ***");
        else if (r->after_panic)
            snprintf(linux_status, sizeof(linux_status), "DEAD");
        else
            snprintf(linux_status, sizeof(linux_status), "alive");

        /* 결과 */
        const char *result = r->result ? "SAFE" : "FAULT";

        /* 비고 */
        char note[64] = "";
        if (r->is_panic)
            snprintf(note, sizeof(note), "<-- Linux kernel panic triggered");
        else if (r->seq == PANIC_AT + 1)
            snprintf(note, sizeof(note), "FreeRTOS continues independently");
        else if (r->after_panic && r->result)
            snprintf(note, sizeof(note), "operating without Linux");

        printf("%-5d %-20s %-10s %-12d %-12d %s\n",
               r->seq, linux_status, result,
               r->safe_cum, r->fault_cum, note);
    }

    /* 요약 */
    int total_safe  = 0, total_fault = 0;
    int after_safe  = 0, after_fault = 0;
    for (int i = 0; i < nrows; i++) {
        if (rows[i].result) total_safe++;
        else total_fault++;
        if (rows[i].after_panic) {
            if (rows[i].result) after_safe++;
            else after_fault++;
        }
    }

    printf("\n");
    printf("=== Summary ===\n");
    printf("Total votes    : %d\n", nrows);
    printf("Total SAFE     : %d\n", total_safe);
    printf("Total FAULT    : %d\n", total_fault);
    printf("After panic    : SAFE=%d FAULT=%d\n", after_safe, after_fault);
    printf("Result         : %s\n",
           total_fault == 0 ? "PASS - FreeRTOS survived Linux panic!" :
                              "FAIL - FreeRTOS affected by Linux panic");
    printf("\n");

    /* CSV 저장 */
    FILE *csv = fopen("/home/woohyen/jailhouse-labs/shared/panictest.csv", "w");
    if (csv) {
        fprintf(csv, "seq,linux_status,result,safe_cum,fault_cum\n");
        for (int i = 0; i < nrows; i++) {
            Row *r = &rows[i];
            const char *ls = r->is_panic ? "PANIC" :
                             r->after_panic ? "DEAD" : "alive";
            fprintf(csv, "%d,%s,%s,%d,%d\n",
                    r->seq, ls,
                    r->result ? "SAFE" : "FAULT",
                    r->safe_cum, r->fault_cum);
        }
        fclose(csv);
        printf("CSV saved: /home/woohyen/jailhouse-labs/shared/panictest.csv\n");
    }

    return 0;
}

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#define MAX_SAMPLES 200
#define MAX_CPU_SAMPLES 200
#define FREQ 62500000.0

typedef struct {
    char name[16];
    long long intervals[MAX_SAMPLES];
    int count;
    int safe;
    int fault;
    int cpu_pct[MAX_CPU_SAMPLES];
    int cpu_count;
} ExpResult;

ExpResult* find_or_create(ExpResult *exps, int *count, const char *name) {
    for (int i = 0; i < *count; i++)
        if (strcmp(exps[i].name, name) == 0)
            return &exps[i];
    if (*count >= 10) return NULL;
    ExpResult *r = &exps[*count];
    strncpy(r->name, name, 15);
    r->count     = 0;
    r->safe      = 0;
    r->fault     = 0;
    r->cpu_count = 0;
    (*count)++;
    return r;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Usage: %s <log_file>\n", argv[0]);
        return 1;
    }

    FILE *f = fopen(argv[1], "r");
    if (!f) { perror("fopen"); return 1; }

    ExpResult exps[10];
    int exp_count = 0;
    char line[512];

    while (fgets(line, sizeof(line), f)) {

        /* ── [B] EXP=XXX SAFE seq=N interval=N 파싱 ── */
        char *p = strstr(line, "[B] EXP=");
        if (p && strstr(line, " SAFE ") && strstr(line, "interval=")) {
            char exp_name[16] = {0};
            int i = 0;
            p += 8;
            while (*p && *p != ' ' && i < 15) exp_name[i++] = *p++;

            /* seq 파싱 */
            const char *sq = strstr(line, "seq=");
            int seq = sq ? atoi(sq + 4) : -1;

            /* interval 파싱 */
            const char *iv = strstr(line, "interval=");
            long long interval = iv ? atoll(iv + 9) : 0;

            /* seq=0 또는 interval=0 제외 */
            if (seq <= 0 || interval <= 0) continue;

            ExpResult *r = find_or_create(exps, &exp_count, exp_name);
            if (r && r->count < MAX_SAMPLES) {
                r->intervals[r->count++] = interval;
                r->safe++;
            }
        }

        /* ── [B] EXP=XXX DONE 파싱 ── */
        p = strstr(line, "[B] EXP=");
        if (p && strstr(line, "DONE")) {
            char exp_name[16] = {0};
            int i = 0;
            p += 8;
            while (*p && *p != ' ' && i < 15) exp_name[i++] = *p++;
            ExpResult *r = find_or_create(exps, &exp_count, exp_name);
            if (r) {
                char *fp = strstr(line, "fault=");
                if (fp) r->fault = atoi(fp + 6);
            }
        }

        /* ── [CPU_USAGE] EXP=XXX cpu_pct=N 파싱 ── */
        if (strstr(line, "[CPU_USAGE]")) {
            char exp_name[16] = {0};
            const char *ep = strstr(line, "EXP=");
            if (ep) {
                int i = 0;
                ep += 4;
                while (*ep && *ep != ' ' && i < 15) exp_name[i++] = *ep++;
                /* 소문자로 변환 */
                for (int j = 0; exp_name[j]; j++)
                    if (exp_name[j] >= 'A' && exp_name[j] <= 'Z')
                        exp_name[j] += 32;

                const char *cp = strstr(line, "cpu_pct=");
                if (cp) {
                    int pct = atoi(cp + 8);
                    /* 대문자 이름으로 찾기 */
                    char upper[16] = {0};
                    for (int j = 0; exp_name[j]; j++)
                        upper[j] = exp_name[j] >= 'a' && exp_name[j] <= 'z'
                                   ? exp_name[j] - 32 : exp_name[j];
                    ExpResult *r = find_or_create(exps, &exp_count, upper);
                    if (r && r->cpu_count < MAX_CPU_SAMPLES)
                        r->cpu_pct[r->cpu_count++] = pct;
                }
            }
        }
    }
    fclose(f);

    if (exp_count == 0) {
        printf("[ERROR] No data found!\n");
        return 1;
    }

    /* ── 결과 출력 ── */
    printf("\n=== 2oo2 Isolation Experiment Results ===\n");
    printf("%-6s %-8s %-12s %-10s %-10s %-12s %-6s %-6s %-12s %-8s %-8s\n",
           "EXP", "SAMPLES", "AVG(ms)", "MIN(ms)", "MAX(ms)",
           "JITTER(ms)", "SAFE", "FAULT",
           "CPU_AVG(%)", "CPU_MAX", "CPU_MIN");
    printf("--------------------------------------------------------------"
           "--------------------------------\n");

    const char *order[] = {"IDLE", "CPU", "MEM"};

    for (int o = 0; o < 3; o++) {
        ExpResult *r = NULL;
        for (int i = 0; i < exp_count; i++) {
            if (strcmp(exps[i].name, order[o]) == 0) {
                r = &exps[i];
                break;
            }
        }
        if (!r || r->count == 0) {
            printf("%-6s NO DATA\n", order[o]);
            continue;
        }

        /* 타이밍 통계 */
        long long sum = 0;
        long long mn  = LLONG_MAX;
        long long mx  = 0;
        int valid = 0;
        for (int i = 0; i < r->count; i++) {
            long long iv = r->intervals[i];
            if (iv <= 0) continue;
            sum += iv;
            if (iv < mn) mn = iv;
            if (iv > mx) mx = iv;
            valid++;
        }
        double avg_ms    = valid > 0 ? (double)sum / valid / FREQ * 1000.0 : 0;
        double min_ms    = (double)mn / FREQ * 1000.0;
        double max_ms    = (double)mx / FREQ * 1000.0;
        double jitter_ms = max_ms - min_ms;

        /* CPU 사용률 통계 */
        double cpu_avg = 0;
        int cpu_max = 0, cpu_min = 100;
        if (r->cpu_count > 0) {
            long long cpu_sum = 0;
            for (int i = 0; i < r->cpu_count; i++) {
                cpu_sum += r->cpu_pct[i];
                if (r->cpu_pct[i] > cpu_max) cpu_max = r->cpu_pct[i];
                if (r->cpu_pct[i] < cpu_min) cpu_min = r->cpu_pct[i];
            }
            cpu_avg = (double)cpu_sum / r->cpu_count;
        }

        printf("%-6s %-8d %-12.3f %-10.3f %-10.3f %-12.3f %-6d %-6d "
               "%-12.1f %-8d %-8d\n",
               r->name, valid, avg_ms, min_ms, max_ms, jitter_ms,
               r->safe, r->fault, cpu_avg, cpu_max, cpu_min);

        /* CSV 저장 */
        char csv_name[128];
        snprintf(csv_name, sizeof(csv_name),
                 "/home/woohyen/jailhouse-labs/shared/%s.csv", r->name);
        for (int i = 0; csv_name[i]; i++)
            if (csv_name[i] >= 'A' && csv_name[i] <= 'Z')
                csv_name[i] += 32;

        FILE *csv = fopen(csv_name, "w");
        if (csv) {
            fprintf(csv, "seq,interval_ticks,interval_ms\n");
            for (int i = 0; i < r->count; i++) {
                if (r->intervals[i] <= 0) continue;
                fprintf(csv, "%d,%lld,%.3f\n",
                        i+1, r->intervals[i],
                        (double)r->intervals[i] / FREQ * 1000.0);
            }
            fclose(csv);
            printf("  -> CSV: %s\n", csv_name);
        }
    }

    printf("\n[DONE] Analysis complete!\n");
    return 0;
}

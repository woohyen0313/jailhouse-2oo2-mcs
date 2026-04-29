#include <stdio.h>
#include <string.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
    if (argc < 2) { printf("Usage: %s <log>\n", argv[0]); return 1; }

    FILE *f = fopen(argv[1], "r");
    if (!f) { perror("fopen"); return 1; }

    char line[512];
    int safe_before = 0, safe_after = 0, fault = 0;
    int attack_started = 0, blocked = 0;
    int attack_seq = -1, last_safe_seq = -1;

    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, "[B] SAFE seq=")) {
            int seq = atoi(strstr(line, "seq=") + 4);
            last_safe_seq = seq;
            if (!attack_started) safe_before++;
            else safe_after++;
        }
        if (strstr(line, "[B] FAULT")) fault++;
        if (strstr(line, "LAUNCHING MEMORY ACCESS ATTACK")) {
            attack_started = 1;
            attack_seq = last_safe_seq + 1;
        }
        if (strstr(line, "Unhandled data write") ||
            strstr(line, "FATAL: unhandled trap")) {
            blocked = 1;
        }
    }
    fclose(f);

    const char *sep = "-----------------------------------------------------";
    printf("\n=== Spatial Isolation Test Results ===\n");
    printf("%s\n", sep);
    printf("%-22s : %s\n", "공격 대상 주소",   "0x7FA50000 (shmem_AB)");
    printf("%-22s : %s\n", "Jailhouse 차단",   blocked ? "YES (exception 0x24)" : "NO");
    printf("%-22s : %d\n", "공격 전 SAFE",     safe_before);
    printf("%-22s : seq=%d\n","공격 발생 시점", attack_seq);
    printf("%-22s : %d\n", "공격 후 SAFE",     safe_after);
    printf("%-22s : %d\n", "전체 SAFE",        safe_before + safe_after);
    printf("%-22s : %d\n", "전체 FAULT",       fault);
    printf("%s\n", sep);
    printf("%-22s : %s\n", "공간적 격리",
           (blocked && fault == 0) ? "PASS" : "FAIL");
    printf("%-22s : %s\n", "ATP 2oo2 생존",
           (fault == 0 && safe_after > 0) ? "PASS" : "FAIL");
    printf("%s\n\n", sep);
    return 0;
}

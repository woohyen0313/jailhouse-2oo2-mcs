#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>

void prefault_stack() {
    volatile char stack[65536];
    memset((void*)stack, 0, sizeof(stack));
}

void run_cpu_loop() {
    prefault_stack();
    sleep(3);

    register unsigned long long a = 0;
    register unsigned long long b = 1;
    register unsigned long long c = 2;
    register unsigned long long d = 3;

    while (1) {
        a += b; b += c; c += d; d += a;
        a += b; b += c; c += d; d += a;
        a += b; b += c; c += d; d += a;
        a += b; b += c; c += d; d += a;
    }
}

int main(void) {
    int ncpus = 13;
    printf("[CPU_STRESS] Starting %d processes\n", ncpus);

    for (int i = 0; i < ncpus; i++) {
        pid_t pid = fork();
        if (pid == 0) {
            run_cpu_loop();
            exit(0);
        }
    }

    printf("[CPU_STRESS] All processes started\n");
    pause();
    return 0;
}

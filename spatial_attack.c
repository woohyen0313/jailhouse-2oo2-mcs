#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>

/* ATP 공유메모리 주소들 */
#define SHMEM_AB  0x7FA50000UL   /* shmem A<->B */
#define SHMEM_BC  0x7FAA0000UL   /* shmem B<->C */
#define INMATE_A  0x7FA10000UL   /* FreeRTOS-A RAM */
#define INMATE_B  0x7FA60000UL   /* FreeRTOS-B RAM */
#define INMATE_C  0x7FAB0000UL   /* FreeRTOS-C RAM */
#define MAP_SIZE  0x1000UL

volatile sig_atomic_t access_blocked = 0;

void segfault_handler(int sig) {
    access_blocked = 1;
    printf("[SPATIAL] BLOCKED: Jailhouse denied access (SIGSEGV caught)\n");
    fflush(stdout);
}

int try_write(int fd, unsigned long addr, const char *name) {
    access_blocked = 0;
    signal(SIGSEGV, segfault_handler);

    printf("[SPATIAL] Attempting write to %s (0x%lX)...\n", name, addr);
    fflush(stdout);

    void *map = mmap(NULL, MAP_SIZE, PROT_READ | PROT_WRITE,
                     MAP_SHARED, fd, addr);

    if (map == MAP_FAILED) {
        printf("[SPATIAL] BLOCKED: mmap failed for %s (errno=%d)\n",
               name, errno);
        fflush(stdout);
        return 0; /* blocked */
    }

    /* 실제 쓰기 시도 */
    volatile unsigned int *ptr = (volatile unsigned int *)map;
    *ptr = 0xDEADDEAD; /* 오염값 쓰기 시도 */

    if (access_blocked) {
        printf("[SPATIAL] BLOCKED: write to %s caused fault\n", name);
        munmap(map, MAP_SIZE);
        return 0;
    }

    printf("[SPATIAL] WARNING: write to %s appeared to succeed!\n", name);
    munmap(map, MAP_SIZE);
    return 1; /* not blocked - unexpected */
}

int main(void) {
    printf("[SPATIAL] === Spatial Isolation Attack Test ===\n");
    printf("[SPATIAL] Linux ATO attempting to access ATP memory regions\n");
    fflush(stdout);

    int fd = open("/dev/mem", O_RDWR | O_SYNC);
    if (fd < 0) {
        perror("[SPATIAL] /dev/mem open failed");
        printf("[SPATIAL] BLOCKED: /dev/mem access denied by kernel\n");
        fflush(stdout);
        return 0;
    }

    int results[5];
    results[0] = try_write(fd, SHMEM_AB, "shmem_AB(ATP-A<->B)");
    sleep(1);
    results[1] = try_write(fd, SHMEM_BC, "shmem_BC(ATP-B<->C)");
    sleep(1);
    results[2] = try_write(fd, INMATE_A, "FreeRTOS-A RAM");
    sleep(1);
    results[3] = try_write(fd, INMATE_B, "FreeRTOS-B RAM");
    sleep(1);
    results[4] = try_write(fd, INMATE_C, "FreeRTOS-C RAM");

    close(fd);

    printf("\n[SPATIAL] === Results ===\n");
    const char *regions[] = {
        "shmem_AB", "shmem_BC",
        "FreeRTOS-A", "FreeRTOS-B", "FreeRTOS-C"
    };
    int all_blocked = 1;
    for (int i = 0; i < 5; i++) {
        printf("[SPATIAL] %s: %s\n",
               regions[i], results[i] ? "NOT BLOCKED (FAIL)" : "BLOCKED (PASS)");
        if (results[i]) all_blocked = 0;
    }
    printf("[SPATIAL] SPATIAL_ISOLATION: %s\n",
           all_blocked ? "PASS" : "FAIL");
    fflush(stdout);
    return 0;
}

#ifndef SHMEM_H
#define SHMEM_H

#include <inmate.h>

#define SHMEM_AB_ADDR     0x7fa50000UL
#define SHMEM_BC_ADDR     0x7faa0000UL
#define SHMEM_MAGIC_READY 0xDEADBEEFU
#define MSG_LEN           16
#define MAX_SAMPLES       100

typedef struct {
    volatile u32 magic;
    volatile u32 go;
    volatile u32 written;
    volatile u32 seqnum;
    volatile char msg[MSG_LEN];
    volatile u32 pad;
} shmem_t;

/* 결과 저장 버퍼 (shmem_AB 뒤쪽에 위치) */
typedef struct {
    volatile u32 magic;           /* DEADBEEF = 실험 완료 */
    volatile u32 count;           /* 저장된 샘플 수 */
    volatile u32 safe_count;      /* SAFE 횟수 */
    volatile u32 fault_count;     /* FAULT 횟수 */
    volatile u64 intervals[MAX_SAMPLES]; /* 주기 값들 */
} shmem_result_t;

/* shmem_AB: 0x7fa50000 (32바이트) */
static inline shmem_t *shmem_ab(void) { return (shmem_t *)SHMEM_AB_ADDR; }
/* shmem_BC: 0x7faa0000 (32바이트) */
static inline shmem_t *shmem_bc(void) { return (shmem_t *)SHMEM_BC_ADDR; }
/* result: shmem_AB+0x100 (AB 영역 안에 충분한 공간 있음) */
static inline shmem_result_t *shmem_result(void) {
    return (shmem_result_t *)(SHMEM_AB_ADDR + 0x100);
}

#endif

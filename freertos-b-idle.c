#include <inmate.h>
#include <gic.h>
#include <uart.h>
#include "FreeRTOS.h"
#include "task.h"
#include "shmem.h"

struct uart_chip uart_8250_ops       = { .name = "dummy" };
struct uart_chip uart_hscif_ops      = { .name = "dummy" };
struct uart_chip uart_imx_ops        = { .name = "dummy" };
struct uart_chip uart_imx_lpuart_ops = { .name = "dummy" };
struct uart_chip uart_mvebu_ops      = { .name = "dummy" };
struct uart_chip uart_scif_ops       = { .name = "dummy" };
struct uart_chip uart_scifa_ops      = { .name = "dummy" };
struct uart_chip uart_xuartps_ops    = { .name = "dummy" };
void arch_console_init(struct uart_chip *chip) {}
void arch_init_early(void) {}

static u64 ticks_per_beat;
void freertos_tick_setup(void) {
    ticks_per_beat = timer_get_frequency() / configTICK_RATE_HZ;
    timer_start(ticks_per_beat);
}
void freertos_tick_clear(void) { timer_start(ticks_per_beat); }
static void handle_IRQ(unsigned int irqn) {
    if (irqn != TIMER_IRQ) return;
    freertos_tick_clear();
    if (xTaskIncrementTick() != pdFALSE) vTaskSwitchContext();
}
void vApplicationIRQHandler(unsigned int irqn) { handle_IRQ(irqn); }
void vApplicationIdleHook(void) {}
void vApplicationMallocFailedHook(void) { printk("[B] MALLOC FAILED!\n"); }
static StaticTask_t xIdleTaskTCB;
static StackType_t  xIdleTaskStack[configMINIMAL_STACK_SIZE];
void vApplicationGetIdleTaskMemory(StaticTask_t **ppxIdleTaskTCBBuffer,
                                   StackType_t **ppxIdleTaskStackBuffer,
                                   configSTACK_DEPTH_TYPE *puxIdleTaskStackSize) {
    *ppxIdleTaskTCBBuffer   = &xIdleTaskTCB;
    *ppxIdleTaskStackBuffer = xIdleTaskStack;
    *puxIdleTaskStackSize   = configMINIMAL_STACK_SIZE;
}

#define MEASURE_COUNT 100
#define EXPERIMENT    "IDLE"

static void vNodeB_Task(void *pvParameters)
{
    shmem_t        *ab  = shmem_ab();
    shmem_t        *bc  = shmem_bc();
    shmem_result_t *res = shmem_result();
    u32 expected_seq = 0;
    u32 measured = 0;
    u64 prev_ts = 0;
    u64 freq = timer_get_frequency();

    /* result 초기화 */
    res->magic       = 0;
    res->count       = 0;
    res->safe_count  = 0;
    res->fault_count = 0;

    printk("[B] EXP=%s FREQ=%llu\n", EXPERIMENT, (unsigned long long)freq);

    while (ab->magic != SHMEM_MAGIC_READY) {}
    while (bc->magic != SHMEM_MAGIC_READY) {}
    printk("[B] Both ready! Sending go...\n");
    ab->go = 1;
    bc->go = 1;

    while (measured < MEASURE_COUNT) {
        while (ab->written != 1) {}
        while (bc->written != 1) {}

        u64 now;
        __asm__ volatile("mrs %0, CNTVCT_EL0" : "=r"(now));

        u32 seq_a = ab->seqnum;
        u32 seq_c = bc->seqnum;
        char msg_a[MSG_LEN], msg_c[MSG_LEN];
        int i;
        for (i = 0; i < MSG_LEN; i++) msg_a[i] = ab->msg[i];
        for (i = 0; i < MSG_LEN; i++) msg_c[i] = bc->msg[i];

        ab->written = 0;
        bc->written = 0;

        u64 interval = (prev_ts > 0) ? (now - prev_ts) : 0;
        prev_ts = now;

        int seq_ok = (seq_a == expected_seq && seq_c == expected_seq);
        int msg_ok = 1;
        for (i = 0; i < MSG_LEN; i++) {
            if (msg_a[i] != msg_c[i]) { msg_ok = 0; break; }
        }

        /* shmem_result에 저장 */
        if (measured < MAX_SAMPLES)
            res->intervals[measured] = interval;

        if (seq_ok && msg_ok) {
            res->safe_count++;
            printk("[B] EXP=%s SAFE seq=%u interval=%llu\n",
                   EXPERIMENT, seq_a, (unsigned long long)interval);
        } else if (!seq_ok) {
            res->fault_count++;
            printk("[B] EXP=%s SEQ_ERR expected=%u A=%u C=%u\n",
                   EXPERIMENT, expected_seq, seq_a, seq_c);
        } else {
            res->fault_count++;
            printk("[B] EXP=%s MSG_FAULT seq=%u\n", EXPERIMENT, seq_a);
        }

        expected_seq = (expected_seq + 1) % 256;
        measured++;
        res->count = measured;
    }

    /* 완료 신호 */
    res->magic = SHMEM_MAGIC_READY;
    printk("[B] EXP=%s DONE safe=%u fault=%u\n",
           EXPERIMENT, res->safe_count, res->fault_count);
    while(1) {}
}

void inmate_main(void)
{
    printk("[B] FreeRTOS Node B starting...\n");
    irq_init(handle_IRQ);
    irq_enable(TIMER_IRQ);
    __asm__ volatile(
        "mrs x0, CNTKCTL_EL1\n"
        "orr x0, x0, #0x3\n"
        "msr CNTKCTL_EL1, x0\n" ::: "x0"
    );
    xTaskCreate(vNodeB_Task, "NodeB", configMINIMAL_STACK_SIZE * 4, NULL, 1, NULL);
    vTaskStartScheduler();
    printk("[B] ERROR: scheduler exited!\n");
    halt();
}

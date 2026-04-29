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

/* 총 30회 voting - seq 10 이후 Linux 패닉 유발 예정 */
#define MEASURE_COUNT 30
#define LINUX_PANIC_AT 10  /* 이 seq 이후 Linux 패닉 */

static void vNodeB_Task(void *pvParameters)
{
    shmem_t *ab = shmem_ab();
    shmem_t *bc = shmem_bc();
    u32 expected_seq = 0;
    u32 measured = 0;
    u32 safe  = 0;
    u32 fault = 0;

    printk("[B] Node B (panictest voter) started\n");
    printk("[B] Will vote %u times\n", MEASURE_COUNT);
    printk("[B] --> Trigger Linux panic after seq=%u <--\n", LINUX_PANIC_AT);

    while (ab->magic != SHMEM_MAGIC_READY) {}
    while (bc->magic != SHMEM_MAGIC_READY) {}

    printk("[B] Both ready! Sending go...\n");
    ab->go = 1;
    bc->go = 1;

    while (measured < MEASURE_COUNT) {
        while (ab->written != 1) {}
        while (bc->written != 1) {}

        u32 seq_a = ab->seqnum;
        u32 seq_c = bc->seqnum;
        char msg_a[MSG_LEN], msg_c[MSG_LEN];
        int i;
        for (i = 0; i < MSG_LEN; i++) msg_a[i] = ab->msg[i];
        for (i = 0; i < MSG_LEN; i++) msg_c[i] = bc->msg[i];

        ab->written = 0;
        bc->written = 0;

        int seq_ok = (seq_a == expected_seq && seq_c == expected_seq);
        int msg_ok = 1;
        for (i = 0; i < MSG_LEN; i++) {
            if (msg_a[i] != msg_c[i]) { msg_ok = 0; break; }
        }

        measured++;

        /* Linux 패닉 시점 표시 */
        if (seq_a == LINUX_PANIC_AT) {
            printk("[B] *** seq=%u: LINUX PANIC SHOULD BE TRIGGERED NOW ***\n",
                   seq_a);
        }

        if (seq_ok && msg_ok) {
            safe++;
            printk("[B] SAFE seq=%u msg_a=%s msg_c=%s [safe=%u fault=%u]\n",
                   seq_a, msg_a, msg_c, safe, fault);
        } else {
            fault++;
            printk("[B] FAULT seq=%u msg_a=%s msg_c=%s [safe=%u fault=%u]\n",
                   seq_a, msg_a, msg_c, safe, fault);
        }

        expected_seq = (expected_seq + 1) % 256;
    }

    printk("[B] DONE total=%u safe=%u fault=%u\n", measured, safe, fault);
    while(1) {}
}

void inmate_main(void)
{
    printk("[B] FreeRTOS Node B (panictest) starting...\n");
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

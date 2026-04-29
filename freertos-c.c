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
void vApplicationMallocFailedHook(void) { printk("[C] MALLOC FAILED!\n"); }
static StaticTask_t xIdleTaskTCB;
static StackType_t  xIdleTaskStack[configMINIMAL_STACK_SIZE];
void vApplicationGetIdleTaskMemory(StaticTask_t **ppxIdleTaskTCBBuffer,
                                   StackType_t **ppxIdleTaskStackBuffer,
                                   configSTACK_DEPTH_TYPE *puxIdleTaskStackSize) {
    *ppxIdleTaskTCBBuffer   = &xIdleTaskTCB;
    *ppxIdleTaskStackBuffer = xIdleTaskStack;
    *puxIdleTaskStackSize   = configMINIMAL_STACK_SIZE;
}

static void make_msg(volatile char *dst, u32 num) {
    const char *prefix = "hello cell b -";
    int i = 0;
    while (prefix[i] && i < MSG_LEN - 1)
        dst[i] = prefix[i++];
    if (num == 10) {
        dst[i++] = '1';
        dst[i++] = '0';
    } else {
        dst[i++] = '0' + num;
    }
    dst[i] = '\0';
}

static void vNodeC_Task(void *pvParameters)
{
    shmem_t *bc = shmem_bc();  /* C는 shmem_BC만 접근 */
    u32 seqnum = 0;
    u32 msgnum = 1;
    u64 freq = timer_get_frequency();
    u64 last, now;

    bc->go      = 0;
    bc->written = 0;
    bc->seqnum  = 0;
    bc->magic   = 0;

    bc->magic = SHMEM_MAGIC_READY;
    printk("[C] Ready. Waiting for B go signal...\n");
    while (bc->go != 1) {}
    printk("[C] Go! Starting...\n");

    __asm__ volatile("mrs %0, CNTVCT_EL0" : "=r"(last));

    while (1) {
        __asm__ volatile("mrs %0, CNTVCT_EL0" : "=r"(now));
        if (now - last >= freq * 2 / 5) {
            last = now;

            while (bc->written == 1) {}

            bc->seqnum = seqnum;
            make_msg(bc->msg, msgnum);
            bc->written = 1;

            //printk("[C] send seq=%u msg=hello cell b -%u\n", seqnum, msgnum);

            seqnum = (seqnum + 1) % 256;
            msgnum = (msgnum % 10) + 1;
        }
    }
}

void inmate_main(void)
{
    printk("[C] FreeRTOS Node C starting...\n");
    irq_init(handle_IRQ);
    irq_enable(TIMER_IRQ);
    __asm__ volatile(
        "mrs x0, CNTKCTL_EL1\n"
        "orr x0, x0, #0x3\n"
        "msr CNTKCTL_EL1, x0\n" ::: "x0"
    );
    xTaskCreate(vNodeC_Task, "NodeC", configMINIMAL_STACK_SIZE * 4, NULL, 1, NULL);
    vTaskStartScheduler();
    printk("[C] ERROR: scheduler exited!\n");
    halt();
}

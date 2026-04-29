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
void vApplicationMallocFailedHook(void) { printk("[A] MALLOC FAILED!\n"); }
static StaticTask_t xIdleTaskTCB;
static StackType_t  xIdleTaskStack[configMINIMAL_STACK_SIZE];
void vApplicationGetIdleTaskMemory(StaticTask_t **ppxIdleTaskTCBBuffer,
                                   StackType_t **ppxIdleTaskStackBuffer,
                                   configSTACK_DEPTH_TYPE *puxIdleTaskStackSize) {
    *ppxIdleTaskTCBBuffer   = &xIdleTaskTCB;
    *ppxIdleTaskStackBuffer = xIdleTaskStack;
    *puxIdleTaskStackSize   = configMINIMAL_STACK_SIZE;
}

/* "hello cell b -N" 생성 (N: 1~10 순환) */
static void make_msg(volatile char *dst, u32 num) {
    const char *prefix = "hello cell b -";
    int i = 0;
    while (prefix[i] && i < MSG_LEN - 1)
        dst[i] = prefix[i++];
    /* num은 1~10 */
    if (num == 10) {
        dst[i++] = '1';
        dst[i++] = '0';
    } else {
        dst[i++] = '0' + num;
    }
    dst[i] = '\0';
}

static void vNodeA_Task(void *pvParameters)
{
    shmem_t *ab = shmem_ab();
    u32 seqnum  = 0;
    u32 msgnum  = 1;   /* 1~10 순환 */
    u64 freq = timer_get_frequency();
    u64 last, now;

    ab->go      = 0;
    ab->written = 0;
    ab->seqnum  = 0;
    ab->magic   = 0;

    ab->magic = SHMEM_MAGIC_READY;
    printk("[A] Ready. Waiting for B go signal...\n");
    while (ab->go != 1) {}
    printk("[A] Go! Starting...\n");

    __asm__ volatile("mrs %0, CNTVCT_EL0" : "=r"(last));

    while (1) {
        __asm__ volatile("mrs %0, CNTVCT_EL0" : "=r"(now));
        if (now - last >= freq * 2 / 5) {
            last = now;

            while (ab->written == 1) {}

            ab->seqnum = seqnum;
            make_msg(ab->msg, msgnum);
            ab->written = 1;

            //printk("[A] send seq=%u msg=hello cell b -%u\n", seqnum, msgnum);

            seqnum = (seqnum + 1) % 256;
            msgnum = (msgnum % 10) + 1;  /* 1~10 순환 */
        }
    }
}

void inmate_main(void)
{
    printk("[A] FreeRTOS Node A starting...\n");
    irq_init(handle_IRQ);
    irq_enable(TIMER_IRQ);
    __asm__ volatile(
        "mrs x0, CNTKCTL_EL1\n"
        "orr x0, x0, #0x3\n"
        "msr CNTKCTL_EL1, x0\n" ::: "x0"
    );
    xTaskCreate(vNodeA_Task, "NodeA", configMINIMAL_STACK_SIZE * 4, NULL, 1, NULL);
    vTaskStartScheduler();
    printk("[A] ERROR: scheduler exited!\n");
    halt();
}

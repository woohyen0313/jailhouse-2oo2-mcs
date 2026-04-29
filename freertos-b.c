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

static int simple_strcmp(volatile char *a, volatile char *b, int len) {
    int i;
    for (i = 0; i < len; i++) {
        if (a[i] != b[i]) return 1;
        if (a[i] == '\0') return 0;
    }
    return 0;
}

static void vNodeB_Task(void *pvParameters)
{
    shmem_t *ab = shmem_ab();
    shmem_t *bc = shmem_bc();
    u32 expected_seq = 0;  /* B가 기대하는 seqnum */

    printk("[B] Node B (voter) started\n");

    /* Step 1: A, C ready 대기 */
    printk("[B] Waiting for Node A ready...\n");
    while (ab->magic != SHMEM_MAGIC_READY) {}
    printk("[B] Waiting for Node C ready...\n");
    while (bc->magic != SHMEM_MAGIC_READY) {}

    /* Step 2: A, C에게 동시에 go 신호 */
    printk("[B] Both ready! Sending go signal...\n");
    ab->go = 1;
    bc->go = 1;
    printk("[B] Go sent! Voting start!\n");

    while (1) {
        /* Step 3: A written 대기 */
        while (ab->written != 1) {}
        /* Step 4: C written 대기 */
        while (bc->written != 1) {}

        /* Step 5: 데이터 읽기 */
        u32  seq_a = ab->seqnum;
        u32  seq_c = bc->seqnum;
        /* msg 복사 (volatile 접근) */
        char msg_a[MSG_LEN], msg_c[MSG_LEN];
        int i;
        for (i = 0; i < MSG_LEN; i++) msg_a[i] = ab->msg[i];
        for (i = 0; i < MSG_LEN; i++) msg_c[i] = bc->msg[i];

        /* Step 6: written 리셋 → A,C 다음 전송 허용 */
        ab->written = 0;
        bc->written = 0;

        /* Step 7: seqnum 연속성 검사 */
        int seq_ok = (seq_a == expected_seq && seq_c == expected_seq);

        /* Step 8: msg 일치 검사 */
        int msg_ok = 1;
        for (i = 0; i < MSG_LEN; i++) {
            if (msg_a[i] != msg_c[i]) { msg_ok = 0; break; }
        }

        /* Step 9: 결과 출력 */
        if (seq_ok && msg_ok) {
            printk("[B] SAFE seq=%u msg_a=%s msg_c=%s\n",
                   seq_a, msg_a, msg_c);
        } else if (!seq_ok) {
            printk("[B] SEQ ERR expected=%u A=%u C=%u\n",
                   expected_seq, seq_a, seq_c);
        } else {
            printk("[B] MSG FAULT seq=%u msg_a=%s msg_c=%s\n",
                   seq_a, msg_a, msg_c);
        }

        expected_seq = (expected_seq + 1) % 256;
    }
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

#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

#define configCPU_CLOCK_HZ                    ( ( unsigned long ) 62500000 )
#define configTICK_RATE_HZ                    ( 100 )
#define configUSE_PREEMPTION                  1
#define configUSE_IDLE_HOOK                   0
#define configUSE_TICK_HOOK                   0
#define configTICK_TYPE_WIDTH_IN_BITS         TICK_TYPE_WIDTH_64_BITS 
#define configMAX_PRIORITIES                  5
#define configIDLE_SHOULD_YIELD               1

/* [핵심] 메모리 64KB 증설! ARM64는 넉넉해야 합니다 */
#define configMINIMAL_STACK_SIZE              32
#define configTOTAL_HEAP_SIZE                 ( ( size_t ) ( 4 * 1024 ) )
#define configSUPPORT_DYNAMIC_ALLOCATION      1
#define configSUPPORT_STATIC_ALLOCATION       1
#define configAPPLICATION_ALLOCATED_HEAP      0

#define configUSE_MUTEXES                     1
#define configUSE_COUNTING_SEMAPHORES         1
#define configUSE_TIMERS                      0

#define INCLUDE_vTaskDelay                    1
#define INCLUDE_vTaskDelete                   1
#define INCLUDE_vTaskPrioritySet              1
#define INCLUDE_vTaskSuspend                  1
#define INCLUDE_xTaskGetSchedulerState        1

#define configUNIQUE_INTERRUPT_PRIORITIES     16
#define configMAX_API_CALL_INTERRUPT_PRIORITY 11
#define configINTERRUPT_CONTROLLER_BASE_ADDRESS 0x08000000
#define configINTERRUPT_CONTROLLER_CPU_INTERFACE_OFFSET 0x10000

#endif

/* Tick 인터럽트 설정 - Jailhouse timer 사용 */
void freertos_tick_setup(void);
void freertos_tick_clear(void);
#define configSETUP_TICK_INTERRUPT()    freertos_tick_setup()
#define configCLEAR_TICK_INTERRUPT()    freertos_tick_clear()
#define configSUPPORT_STATIC_ALLOCATION         1
#define configSUPPORT_DYNAMIC_ALLOCATION        1

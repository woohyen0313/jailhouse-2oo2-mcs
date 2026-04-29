#!/bin/sh
cp /mnt/shared/*.cell /tmp/
cp /mnt/shared/*.bin  /tmp/

echo ""
echo "============================================"
echo "[PANIC TEST] Starting Linux crash survival test"
echo "============================================"

jailhouse disable 2>/dev/null
sleep 2

echo "[PANIC TEST] 1/4 enable hypervisor..."
jailhouse enable /tmp/qemu-arm64-2oo2.cell
sleep 1

echo "[PANIC TEST] 2/4 create & load cells..."
jailhouse cell create /tmp/qemu-arm64-freertos-a.cell
jailhouse cell load freertos-a /tmp/freertos-a.bin
jailhouse cell create /tmp/qemu-arm64-freertos-b.cell
jailhouse cell load freertos-b /tmp/freertos-b-panictest.bin
jailhouse cell create /tmp/qemu-arm64-freertos-c.cell
jailhouse cell load freertos-c /tmp/freertos-c.bin
sleep 0.5

echo "[PANIC TEST] 3/4 start FreeRTOS..."
jailhouse cell start freertos-a
jailhouse cell start freertos-c
jailhouse cell start freertos-b

echo "[PANIC TEST] 4/4 waiting 8s then triggering panic..."
sleep 8

echo "[PANIC TEST] *** TRIGGERING LINUX KERNEL PANIC NOW ***"
# sysrq 강제 활성화 후 패닉
echo 1 > /proc/sys/kernel/sysrq
echo c > /proc/sysrq-trigger

# 여기까지 오면 패닉 실패 - 대기
sleep 30
echo "[PANIC TEST] Done!"

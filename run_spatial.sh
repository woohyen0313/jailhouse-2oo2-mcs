#!/bin/sh
# ================================================
# 공간적 격리 실험
# - 30회 voting, seq=19 직후 공격 시도
# - Linux ATO가 ATP 메모리 침해 시도
# - Jailhouse 차단 확인
# - ATP 2oo2 계속 정상 동작 확인
# ================================================

cp /mnt/shared/*.bin /tmp/
cp /mnt/shared/*.cell /tmp/
cp /mnt/shared/spatial_attack /tmp/

echo ""
echo "============================================"
echo "[SPATIAL TEST] Starting spatial isolation test"
echo "============================================"

jailhouse disable 2>/dev/null
sleep 2

echo "[SPATIAL TEST] 1/4 enable hypervisor..."
jailhouse enable /tmp/qemu-arm64-2oo2.cell
sleep 1

echo "[SPATIAL TEST] 2/4 create & load cells..."
jailhouse cell create /tmp/qemu-arm64-freertos-a.cell
jailhouse cell load freertos-a /tmp/freertos-a.bin
jailhouse cell create /tmp/qemu-arm64-freertos-b.cell
jailhouse cell load freertos-b /tmp/freertos-b-spatialtest.bin
jailhouse cell create /tmp/qemu-arm64-freertos-c.cell
jailhouse cell load freertos-c /tmp/freertos-c.bin
sleep 0.5

echo "[SPATIAL TEST] 3/4 start FreeRTOS (30 votes)..."
jailhouse cell start freertos-a
jailhouse cell start freertos-c
jailhouse cell start freertos-b

# seq=19 = 400ms * 20 = 8초 후
echo "[SPATIAL TEST] 4/4 waiting for seq=19 (~8s) then attacking..."
(
    sleep 8
    echo "[SPATIAL TEST] *** LAUNCHING MEMORY ACCESS ATTACK NOW ***"
    /tmp/spatial_attack
) &

sleep 35
echo "[SPATIAL TEST] Done!"
jailhouse disable 2>/dev/null

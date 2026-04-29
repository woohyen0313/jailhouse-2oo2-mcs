#!/bin/sh
# ================================================
# 2oo2 격리성 실험 자동화 스크립트
#
# 실험1 idle: 부하 없음 (기준값)
# 실험2 cpu:  Linux root cell CPU 100% 부하
#             cpu_stress: 각 CPU에 1:1 프로세스 고정
#             메모리 미리 할당 후 순수 레지스터 연산
# 실험3 mem:  Linux 메모리 버스 부하
#             stress-ng vm write64
# ================================================

cp /mnt/shared/*.cell /tmp/
cp /mnt/shared/*.bin  /tmp/
cp /mnt/shared/cpu_stress /tmp/cpu_stress
chmod +x /tmp/cpu_stress

measure_cpu() {
    EXP_NAME=$1
    while true; do
        LINE1=$(grep '^cpu ' /proc/stat)
        sleep 1
        LINE2=$(grep '^cpu ' /proc/stat)
        IDLE1=$(echo $LINE1 | awk '{print $5}')
        IDLE2=$(echo $LINE2 | awk '{print $5}')
        TOT1=$(echo $LINE1 | awk '{print $2+$3+$4+$5+$6+$7+$8}')
        TOT2=$(echo $LINE2 | awk '{print $2+$3+$4+$5+$6+$7+$8}')
        DIDLE=$(( IDLE2 - IDLE1 ))
        DTOT=$(( TOT2 - TOT1 ))
        DUSED=$(( DTOT - DIDLE ))
        if [ $DTOT -gt 0 ]; then
            PCT=$(( DUSED * 100 / DTOT ))
            echo "[CPU_USAGE] EXP=${EXP_NAME} cpu_pct=${PCT}"
        fi
        if [ -f /tmp/exp_done_${EXP_NAME} ]; then
            break
        fi
    done
}

run_experiment() {
    EXP_NAME=$1
    B_BIN=$2
    STRESS_TYPE=$3

    echo ""
    echo "============================================"
    echo "[EXP] Starting: $EXP_NAME"
    echo "============================================"

    jailhouse disable 2>/dev/null
    rm -f /tmp/exp_done_${EXP_NAME}
    sleep 2

    echo "[EXP] 1/5 enable hypervisor..."
    jailhouse enable /tmp/qemu-arm64-2oo2.cell
    sleep 1

    echo "[EXP] 2/5 create & load cells..."
    jailhouse cell create /tmp/qemu-arm64-freertos-a.cell
    jailhouse cell load freertos-a /tmp/freertos-a.bin
    jailhouse cell create /tmp/qemu-arm64-freertos-b.cell
    jailhouse cell load freertos-b /tmp/$B_BIN
    jailhouse cell create /tmp/qemu-arm64-freertos-c.cell
    jailhouse cell load freertos-c /tmp/freertos-c.bin
    sleep 0.5

    if [ "$STRESS_TYPE" = "cpu" ]; then
        echo "[EXP] 3/5 CPU stress: cpu_stress (prefault + register only)"
        /tmp/cpu_stress &
        STRESS_PID=$!
        # 프로세스 생성 + 메모리 prefault + 안정화 대기 (3초 내부 + 여유 2초)
        sleep 5
        echo "[EXP] CPU stress stabilized"
    elif [ "$STRESS_TYPE" = "mem" ]; then
        echo "[EXP] 3/5 MEM stress: write64 memory bandwidth"
        stress-ng --vm 2 --vm-bytes 50M \
            --vm-method write64 --timeout 110s &
        STRESS_PID=$!
        sleep 2
    else
        echo "[EXP] 3/5 no stress (idle)"
        STRESS_PID=""
    fi

    measure_cpu $EXP_NAME &
    MON_PID=$!

    echo "[EXP] 4/5 start FreeRTOS..."
    jailhouse cell start freertos-a
    jailhouse cell start freertos-c
    jailhouse cell start freertos-b

    echo "[EXP] 5/5 waiting 60s..."
    sleep 60

    touch /tmp/exp_done_${EXP_NAME}
    sleep 1
    kill $MON_PID 2>/dev/null

    if [ -n "$STRESS_PID" ]; then
        kill $STRESS_PID 2>/dev/null
        killall cpu_stress 2>/dev/null
        killall stress-ng 2>/dev/null
        sleep 1
    fi

    echo "[EXP] $EXP_NAME done"
    jailhouse disable 2>/dev/null
    sleep 3
}

# 실험 실행
run_experiment "idle" "freertos-b-idle.bin" ""
run_experiment "cpu"  "freertos-b-cpu.bin"  "cpu"
run_experiment "mem"  "freertos-b-mem.bin"  "mem"

echo ""
echo "============================================"
echo "[DONE] All experiments complete!"
echo "============================================"

# jailhouse-2oo2-mcs

Mixed Criticality System for Railway Signaling based on Jailhouse Hypervisor and FreeRTOS 2oo2 Architecture.

## Overview

This repository implements an ATP/ATO integrated architecture for railway on-board signaling systems using the Jailhouse static partitioning hypervisor. ATP (Automatic Train Protection) is implemented as a FreeRTOS-based 2oo2 safety architecture across 3 independent cells, while ATO (Automatic Train Operation) runs on the Linux root cell.

## System Architecture
Jailhouse Hypervisor (ARM64)
├── root cell (ATO)     : Linux 5.15.86, CPU 0,4~15
├── inmate A (ATP-CH.A) : FreeRTOS V11.1.0+, CPU 1
├── inmate B (ATP-voter): FreeRTOS V11.1.0+, CPU 2
└── inmate C (ATP-CH.C) : FreeRTOS V11.1.0+, CPU 3
## File Structure

### FreeRTOS ATP Source
| File | Description |
|------|-------------|
| freertos-a.c | ATP Channel A (data sender) |
| freertos-b.c | ATP Voter B (2oo2 voting) |
| freertos-c.c | ATP Channel C (data sender) |
| freertos-b-idle.c | Voter B - IDLE experiment |
| freertos-b-cpu.c | Voter B - CPU load experiment |
| freertos-b-mem.c | Voter B - MEM load experiment |
| freertos-b-panictest.c | Voter B - Linux panic survival test |
| freertos-b-spatialtest.c | Voter B - Spatial isolation test |
| shmem.h | Shared memory structure definition |
| FreeRTOSConfig.h | FreeRTOS configuration |
| Makefile | Build script |

### Experiment Tools
| File | Description |
|------|-------------|
| analyze.c | Isolation experiment result parser |
| parse_panictest.c | Panic test result parser |
| parse_spatial.c | Spatial isolation test parser |
| spatial_attack.c | Linux ATO memory intrusion tool |
| cpu_stress.c | Pure CPU load generator (register-only loop) |
| run_all.sh | Automated isolation experiment (IDLE/CPU/MEM) |
| run_panictest.sh | Automated Linux panic survival test |
| run_spatial.sh | Automated spatial isolation attack test |

## Experiment Environment

| Item | Version |
|------|---------|
| Host OS | Windows 11 + WSL2 (Ubuntu 24.04.4 LTS) |
| WSL2 Kernel | 6.6.87.2-microsoft-standard-WSL2 |
| QEMU | 8.2.2, ARM64 Cortex-A57, 16 CPU, 1GB RAM |
| Jailhouse | v0.12 (342-gd6e64f90) |
| Linux Kernel | 5.15.86 (Jailhouse patched) |
| FreeRTOS | V11.1.0+ (siemens/freertos-cell) |
| Cross Compiler | aarch64-linux-gnu-gcc 13.3.0 |
| Timer | ARM cp15 generic timer, 62.50 MHz |
| stress-ng | 0.12.06 |

## Experiment Results

### Isolation Test (n=99, voting period=400ms)
| Condition | CPU Usage | Avg(ms) | Jitter(ms) | FAULT |
|-----------|-----------|---------|------------|-------|
| IDLE | 0.1% | 400.006 | 0.648 | 0 |
| CPU Load | 100.0% | 400.768 | 8.960 | 0 |
| MEM Load | ~99.9% | 400.866 | 12.656 | 0 |

### Linux Panic Survival Test (n=30)
| Phase | Votes | SAFE | FAULT |
|-------|-------|------|-------|
| Linux normal (seq 0~18) | 19 | 19 | 0 |
| Linux panic (seq 19) | 1 | 1 | 0 |
| Linux dead (seq 20~29) | 10 | 10 | 0 |
| Total | 30 | 30 | 0 |

### Spatial Isolation Test (n=30)
| Phase | Votes | SAFE | FAULT |
|-------|-------|------|-------|
| Before attack (seq 0~19) | 20 | 20 | 0 |
| Attack at seq 19 | - | BLOCKED (exception 0x24) | - |
| After attack (seq 20~29) | 10 | 10 | 0 |
| Total | 30 | 30 | 0 |

## Dependencies

- [Jailhouse](https://github.com/siemens/jailhouse)
- [siemens/freertos-cell](https://github.com/siemens/freertos-cell)
- [FreeRTOS-Kernel V11.1.0+](https://github.com/FreeRTOS/FreeRTOS-Kernel)

## License

FreeRTOS components: MIT License (Amazon.com)  
Jailhouse inmate library: GPL-2.0 (Siemens)  
2oo2 ATP/ATO implementation: MIT License

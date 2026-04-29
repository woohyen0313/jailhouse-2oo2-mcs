JAILHOUSE_DIR := /home/woohyen/jailhouse-labs/freertos-inmate/jailhouse
FREERTOS_DIR  := /home/woohyen/jailhouse-labs/freertos-inmate/FreeRTOS-Kernel
FREERTOS_PORT := ARM_AARCH64_SRE
SHARED_DIR    := /home/woohyen/jailhouse-labs/shared

CC  := aarch64-linux-gnu-gcc
LD  := aarch64-linux-gnu-ld
OBJ := aarch64-linux-gnu-objcopy

CFLAGS := \
	-march=armv8-a -mlittle-endian \
	-ffreestanding -nostdlib \
	-fno-pic -fno-stack-protector \
	-Os -DGUEST \
	-DAARCH64_PORT_SPECIFIC_INITIALISATION=1 \
	-I$(JAILHOUSE_DIR)/include \
	-I$(JAILHOUSE_DIR)/include/arch/arm64 \
	-I$(JAILHOUSE_DIR)/inmates/lib/include \
	-I$(JAILHOUSE_DIR)/inmates/lib/arm64/include \
	-I$(JAILHOUSE_DIR)/inmates/lib/arm-common/include \
	-I$(FREERTOS_DIR)/include \
	-I$(FREERTOS_DIR)/portable/GCC/$(FREERTOS_PORT) \
	-I.

LDSCRIPT := $(JAILHOUSE_DIR)/inmates/lib/arm64/inmate.lds

JAILHOUSE_OBJS := \
	$(JAILHOUSE_DIR)/inmates/lib/arm64/header.o \
	$(JAILHOUSE_DIR)/inmates/lib/printk.o \
	$(JAILHOUSE_DIR)/inmates/lib/alloc.o \
	$(JAILHOUSE_DIR)/inmates/lib/string.o \
	$(JAILHOUSE_DIR)/inmates/lib/cmdline.o \
	$(JAILHOUSE_DIR)/inmates/lib/setup.o \
	$(JAILHOUSE_DIR)/inmates/lib/arm-common/gic.o \
	$(JAILHOUSE_DIR)/inmates/lib/arm-common/gic-v2.o \
	$(JAILHOUSE_DIR)/inmates/lib/arm-common/gic-v3.o \
	$(JAILHOUSE_DIR)/inmates/lib/arm-common/uart.o \
	$(JAILHOUSE_DIR)/inmates/lib/arm-common/uart-pl011.o \
	$(JAILHOUSE_DIR)/inmates/lib/arm-common/mem.o \
	$(JAILHOUSE_DIR)/inmates/lib/arm-common/timing.o

FREERTOS_SRCS := \
	$(FREERTOS_DIR)/tasks.c \
	$(FREERTOS_DIR)/list.c \
	$(FREERTOS_DIR)/queue.c \
	$(FREERTOS_DIR)/portable/GCC/$(FREERTOS_PORT)/port.c \
	$(FREERTOS_DIR)/portable/MemMang/heap_4.c

FREERTOS_OBJS := $(FREERTOS_SRCS:.c=.o)

PORT_ASM := /home/woohyen/jailhouse-labs/freertos-inmate/portASM_jailhouse.o

all: freertos-a.bin freertos-b.bin freertos-c.bin \
     freertos-a-idle.bin freertos-a-cpu.bin freertos-a-mem.bin \
     freertos-b-idle.bin freertos-b-cpu.bin freertos-b-mem.bin \
     freertos-b-panictest.bin \
     freertos-b-spatialtest.bin

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

freertos-a.elf: freertos-a.o $(FREERTOS_OBJS) $(PORT_ASM) $(JAILHOUSE_OBJS)
	$(LD) -T$(LDSCRIPT) -o $@ $^

freertos-b.elf: freertos-b.o $(FREERTOS_OBJS) $(PORT_ASM) $(JAILHOUSE_OBJS)
	$(LD) -T$(LDSCRIPT) -o $@ $^

freertos-c.elf: freertos-c.o $(FREERTOS_OBJS) $(PORT_ASM) $(JAILHOUSE_OBJS)
	$(LD) -T$(LDSCRIPT) -o $@ $^

freertos-a-idle.elf: freertos-a-idle.o $(FREERTOS_OBJS) $(PORT_ASM) $(JAILHOUSE_OBJS)
	$(LD) -T$(LDSCRIPT) -o $@ $^

freertos-a-cpu.elf: freertos-a-cpu.o $(FREERTOS_OBJS) $(PORT_ASM) $(JAILHOUSE_OBJS)
	$(LD) -T$(LDSCRIPT) -o $@ $^

freertos-a-mem.elf: freertos-a-mem.o $(FREERTOS_OBJS) $(PORT_ASM) $(JAILHOUSE_OBJS)
	$(LD) -T$(LDSCRIPT) -o $@ $^

freertos-b-idle.elf: freertos-b-idle.o $(FREERTOS_OBJS) $(PORT_ASM) $(JAILHOUSE_OBJS)
	$(LD) -T$(LDSCRIPT) -o $@ $^

freertos-b-cpu.elf: freertos-b-cpu.o $(FREERTOS_OBJS) $(PORT_ASM) $(JAILHOUSE_OBJS)
	$(LD) -T$(LDSCRIPT) -o $@ $^

freertos-b-spatialtest.elf: freertos-b-spatialtest.o $(FREERTOS_OBJS) $(PORT_ASM) $(JAILHOUSE_OBJS)
	$(LD) -T$(LDSCRIPT) -o $@ $^

freertos-b-panictest.elf: freertos-b-panictest.o $(FREERTOS_OBJS) $(PORT_ASM) $(JAILHOUSE_OBJS)
	$(LD) -T$(LDSCRIPT) -o $@ $^

freertos-b-mem.elf: freertos-b-mem.o $(FREERTOS_OBJS) $(PORT_ASM) $(JAILHOUSE_OBJS)
	$(LD) -T$(LDSCRIPT) -o $@ $^

%.bin: %.elf
	$(OBJ) -O binary $< $@
	cp $@ $(SHARED_DIR)/$@
	@echo "Done: $@"

clean:
	rm -f *.o *.elf *.bin

.PHONY: all clean

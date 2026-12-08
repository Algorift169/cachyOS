# CachyOS 32-bit Operating System Makefile

BUILD_DIR := build
ISO_DIR   := $(BUILD_DIR)/isodir
KERNEL    := $(BUILD_DIR)/cachyos.elf
ISO       := $(BUILD_DIR)/cachyos.iso
DISK_IMG  := $(BUILD_DIR)/disk.img
MKFS_CFS  := $(BUILD_DIR)/mkfs_cfs
OS_LOG    := os.log
QEMU_RAM  := 4G

# Toolchain detection (prefer x86_64-elf cross-compiler if available)
ifneq ($(shell which x86_64-elf-gcc 2>/dev/null),)
    CC      := x86_64-elf-gcc
    LD      := x86_64-elf-ld
    HOST_CC := gcc
    TARGET_CFLAGS := -mno-red-zone -mno-sse -mno-sse2 -mno-mmx
    TARGET_LDFLAGS :=
else
    CC      := gcc
    LD      := ld
    HOST_CC := gcc
    TARGET_CFLAGS := -m64 -mno-red-zone -mno-sse -mno-sse2 -mno-mmx
    TARGET_LDFLAGS := -m elf_x86_64
endif

AS   := nasm
QEMU := qemu-system-x86_64

ifneq ($(filter test test-persist,$(MAKECMDGOALS)),)
TEST_CFLAGS := -DCACHYOS_TEST_MODE=1
else
TEST_CFLAGS :=
endif

CFLAGS := $(TARGET_CFLAGS) $(TEST_CFLAGS) -std=c11 -ffreestanding -fno-stack-protector \
          -fno-pic -fno-pie -nostdlib -O2 -g \
          -Wall -Wextra -Wshadow -Wpointer-arith \
          -Werror=implicit-function-declaration -Werror=return-type \
          -Iinclude -I.

ASFLAGS := -f elf64 -g -F dwarf
LDFLAGS := $(TARGET_LDFLAGS) -T linker.ld -nostdlib

# Kernel sources
ASM_SRCS := \
    arch/x86/boot/entry.asm \
    arch/x86/cpu/gdt_flush.asm \
    arch/x86/cpu/context_switch.asm \
    arch/x86/interrupts/isr.asm \
    arch/x86/interrupts/syscall_entry.asm \
    arch/x86/mm/paging.asm

C_SRCS := \
    kernel/main.c \
    kernel/core/log.c \
    kernel/panic/panic.c \
    kernel/process/pcb.c \
    kernel/process/process.c \
    kernel/scheduler/ready_queue.c \
    kernel/scheduler/scheduler.c \
    kernel/scheduler/scheduler_stats.c \
    kernel/scheduler/algorithms/sjf.c \
    kernel/scheduler/algorithms/srtf.c \
    kernel/scheduler/algorithms/round_robin.c \
    kernel/scheduler/algorithms/priority.c \
    kernel/scheduler/visualizer/dashboard.c \
    kernel/scheduler/visualizer/process_table.c \
    kernel/scheduler/visualizer/gantt_chart.c \
    kernel/scheduler/visualizer/scheduler_stats.c \
    kernel/syscall/sys_exit.c \
    kernel/syscall/sys_write.c \
    kernel/syscall/sys_read.c \
    kernel/syscall/sys_open.c \
    kernel/syscall/sys_close.c \
    kernel/syscall/sys_seek.c \
    kernel/syscall/sys_stat.c \
    kernel/syscall/sys_getpid.c \
    kernel/syscall/sys_gettime.c \
    kernel/syscall/sys_mkdir.c \
    kernel/syscall/sys_unlink.c \
    kernel/syscall/syscall.c \
    arch/x86/cpu/gdt.c \
    arch/x86/interrupts/idt.c \
    arch/x86/interrupts/isr.c \
    arch/x86/interrupts/pic.c \
    drivers/video/vga.c \
    drivers/serial/serial.c \
    drivers/timer/pit.c \
    drivers/keyboard/keyboard.c \
    drivers/storage/blkdev.c \
    drivers/storage/ata_pio.c \
    fs/vfs/vfs.c \
    fs/ramfs/ramfs.c \
    fs/cfs/cfs.c \
    fs/procfs/procfs.c \
    fs/blackhole/blackhole.c \
    kernel/fs/rootfs_init.c \
    kernel/security/cudo.c \
    kernel/security/cudo_auth.c \
    kernel/auth/auth.c \
    kernel/auth/auth_storage.c \
    kernel/auth/auth_hash.c \
    kernel/auth/auth_validate.c \
    kernel/auth/login/login.c \
    kernel/user/uid.c \
    kernel/session/session.c \
    kernel/recovery/recovery.c \
    kernel/services/service_mgr.c \
    kernel/services/services_impl.c \
    kernel/console/console.c \
    cmd/parser/parser.c \
    cmd/commands/ls.c \
    cmd/commands/cd.c \
    cmd/commands/print.c \
    cmd/commands/tree.c \
    cmd/commands/proc.c \
    cmd/commands/ps.c \
    cmd/commands/services.c \
    cmd/commands/meminfo.c \
    cmd/commands/pg/pg.c \
    cmd/commands/pg/common.c \
    cmd/commands/pg/status.c \
    cmd/commands/pg/stats.c \
    cmd/commands/pg/map.c \
    cmd/commands/pg/walk.c \
    cmd/commands/pg/tables.c \
    cmd/commands/pg/faults.c \
    cmd/commands/pg/frames.c \
    cmd/commands/pg/check.c \
    cmd/commands/iostat.c \
    cmd/commands/devinfo.c \
    cmd/commands/top.c \
    cmd/commands/scd/parser.c \
    cmd/commands/scd/formatter.c \
    cmd/commands/scd/simulation.c \
    cmd/commands/scd/live.c \
    cmd/commands/scd/scd.c \
    cmd/commands/mkd.c \
    cmd/commands/mkf.c \
    cmd/commands/rm.c \
    cmd/commands/ced.c \
    cmd/commands/cudo.c \
    cmd/commands/user/user_cmd.c \
    cmd/signal.c \
    cmd/timeout.c \
    cmd/shell.c \
    mm/pmm/pmm.c \
    arch/x86/mm/paging_arch.c \
    mm/vmm/vmm.c \
    mm/vmm/inspect.c \
    mm/heap/heap.c \
    tests/memory/mm_test.c \
    tests/memory/paging_inspect_test.c \
    tests/memory/paging_walk_test.c \
    tests/memory/paging_flags_test.c \
    tests/memory/paging_fault_test.c \
    tests/memory/paging_check_test.c \
    tests/filesystem/fs_test.c \
    tests/filesystem/persist_test.c \
    tests/scheduler/sched_test.c \
    tests/shell/shell_test.c \
    tests/shell/scd_test.c \
    tests/services/service_test.c \
    lib/string/string.c \
    lib/format/format.c

ASM_OBJS := $(patsubst %.asm,$(BUILD_DIR)/obj/%.asm.o,$(ASM_SRCS))
C_OBJS   := $(patsubst %.c,$(BUILD_DIR)/obj/%.c.o,$(C_SRCS))
OBJS     := $(ASM_OBJS) $(C_OBJS)

.PHONY: all clean iso os vdisk launch run debug test format

all: $(KERNEL)

$(KERNEL): $(OBJS) linker.ld
	@mkdir -p $(dir $@)
	$(LD) $(LDFLAGS) -o $@ $(OBJS)
	@if command -v grub-file >/dev/null 2>&1; then \
		grub-file --is-x86-multiboot2 $@ || (echo "ERROR: Invalid Multiboot2 header!" && exit 1); \
	fi
	@echo "[BUILD] Kernel linked: $@"

$(BUILD_DIR)/obj/%.asm.o: %.asm
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) $< -o $@

$(BUILD_DIR)/obj/%.c.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

os: $(ISO)

iso: $(ISO)

vdisk: $(DISK_IMG)

$(ISO): $(KERNEL) boot/grub/grub.cfg
	@mkdir -p $(ISO_DIR)/boot/grub
	cp $(KERNEL) $(ISO_DIR)/boot/cachyos.elf
	cp boot/grub/grub.cfg $(ISO_DIR)/boot/grub/grub.cfg
	grub-mkrescue -o $@ $(ISO_DIR) >/dev/null 2>&1
	@echo "[BUILD] Bootable ISO created: $@"

$(MKFS_CFS): tools/mkfs_cfs.c include/fs/cfs.h
	@mkdir -p $(dir $@)
	$(HOST_CC) -std=c11 -O2 -Wall -Wextra -Iinclude $< -o $@

$(DISK_IMG): $(MKFS_CFS)
	@mkdir -p $(dir $@)
	$(MKFS_CFS) format $@ 4
	@printf "Hello from CachyOS CFS on-disk filesystem!\n" > $(BUILD_DIR)/hello.txt
	$(MKFS_CFS) add $@ $(BUILD_DIR)/hello.txt hello.txt
	$(MKFS_CFS) info $@

launch: $(ISO) $(DISK_IMG)
	$(QEMU) -cpu max -cdrom $(ISO) -hda $(DISK_IMG) -m $(QEMU_RAM) \
		-chardev stdio,id=ser0,logfile=$(OS_LOG),signal=off -serial chardev:ser0 \
		-no-reboot

run: launch

debug: $(ISO) $(DISK_IMG)
	$(QEMU) -cpu max -cdrom $(ISO) -hda $(DISK_IMG) -m $(QEMU_RAM) \
		-chardev stdio,id=ser0,logfile=$(OS_LOG),signal=off -serial chardev:ser0 \
		-s -S -no-reboot

test: $(ISO) $(DISK_IMG)
	@echo "[TEST] Booting CachyOS in QEMU (4 GiB RAM, headless verification)..."
	@rm -f $(OS_LOG)
	@timeout 10 $(QEMU) -cpu max -cdrom $(ISO) -hda $(DISK_IMG) -display none -m $(QEMU_RAM) \
		-serial file:$(OS_LOG) -no-reboot >/dev/null 2>&1 || true
	@cat $(OS_LOG)
	@grep -q "ALL TESTS PASSED" $(OS_LOG) || (echo "[FAIL] Boot verification failed!" && exit 1)

test-persist: $(ISO)
	@echo "[TEST-PERSIST] Formatting fresh disk.img and running Boot 1..."
	@rm -f $(DISK_IMG) $(OS_LOG)
	@$(MAKE) $(DISK_IMG)
	@timeout 10 $(QEMU) -cpu max -cdrom $(ISO) -hda $(DISK_IMG) -display none -m $(QEMU_RAM) \
		-serial file:$(OS_LOG) -no-reboot >/dev/null 2>&1 || true
	@grep -q "ALL TESTS PASSED" $(OS_LOG) || (cat $(OS_LOG) && echo "[FAIL] Boot 1 failed!" && exit 1)
	@echo "[TEST-PERSIST] Rebooting on SAME disk.img (Boot 2)..."
	@rm -f $(OS_LOG)
	@timeout 10 $(QEMU) -cpu max -cdrom $(ISO) -hda $(DISK_IMG) -display none -m $(QEMU_RAM) \
		-serial file:$(OS_LOG) -no-reboot >/dev/null 2>&1 || true
	@cat $(OS_LOG)
	@grep -q "Tests A-D (file, config, logs, recovery) survived reboot" $(OS_LOG) || (echo "[FAIL] Reboot persistence verification failed!" && exit 1)
	@grep -q "ALL TESTS PASSED" $(OS_LOG) || (echo "[FAIL] Boot 2 failed!" && exit 1)

format:
	@if command -v clang-format >/dev/null 2>&1; then \
		find arch drivers fs include kernel lib mm tools tests -name '*.c' -o -name '*.h' | xargs clang-format -i; \
	else \
		echo "clang-format not installed; skipping formatting."; \
	fi

clean:
	rm -rf $(BUILD_DIR) $(OS_LOG)

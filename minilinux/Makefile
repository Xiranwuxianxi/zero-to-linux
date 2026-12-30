# 用法：
#   make LESSON=9            编译到第 9 课为止的内核
#   make run LESSON=9        编译并在 QEMU 里启动（按 Ctrl-A 再按 X 退出）
#   make test LESSON=9       自动启动并检查输出
#   make clean
LESSON ?= 16
B := build/$(LESSON)

CFLAGS := -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -Werror \
          -ffreestanding -fno-stack-protector -fno-pic -fno-pie \
          -fno-asynchronous-unwind-tables -fcf-protection=none \
          -mgeneral-regs-only -mno-red-zone
KCFLAGS := $(CFLAGS) -mcmodel=kernel -Iinclude -DLESSON=$(LESSON)
UCFLAGS := $(CFLAGS) -Iuser

# 每一课新增的源文件。写成 课号:文件，LESSON 不到就不编译。
SRC := 6:boot.S 6:main.c 7:console.c 7:printk.c 7:string.c \
       8:trap_entry.S 8:trap.c 9:page_alloc.c 9:slab.c 10:vm.c \
       11:switch.S 11:sched.c 12:sync.c 13:syscall_entry.S 13:syscall.c \
       14:vfs.c 14:ramfs.c 15:fork.c 15:exec.c 15:pipe.c 16:drivers.c
ACTIVE := $(foreach s,$(SRC),$(shell [ $(firstword $(subst :, ,$(s))) -le $(LESSON) ] && echo $(lastword $(subst :, ,$(s)))))
OBJS := $(ACTIVE:%=$(B)/kernel/%.o)

PROGS := init sh hello echo cat ls mkdir uname sleep forktest poweroff
QEMU  := qemu-system-x86_64 -m 128 -nographic -no-reboot -kernel $(B)/kernel.elf \
         $(if $(shell [ $(LESSON) -ge 14 ] && echo y),-initrd $(B)/initramfs.cpio)

all: $(B)/kernel.elf $(if $(shell [ $(LESSON) -ge 14 ] && echo y),$(B)/initramfs.cpio)

$(B)/kernel.elf: $(OBJS) kernel.ld
	ld -nostdlib -static -z max-page-size=4096 -z noexecstack --no-warn-rwx-segments -T kernel.ld -o $@ $(OBJS)

$(B)/kernel/%.o: kernel/% $(wildcard include/*.h)
	@mkdir -p $(dir $@)
	gcc $(KCFLAGS) -c $< -o $@

# ---- 用户程序：不用任何现成的库，只靠系统调用 ----
$(B)/user/%: user/%.c user/ulib.c user/ulib.h
	@mkdir -p $(dir $@)
	gcc $(UCFLAGS) -static -nostdlib -Wl,-z,noexecstack -Wl,--build-id=none -o $@ $< user/ulib.c

user: $(PROGS:%=$(B)/user/%)

# initramfs：把一个文件夹打成 cpio 包，内核启动后解开它当作根目录
$(B)/initramfs.cpio: user $(wildcard rootfs/*)
	rm -rf $(B)/root && mkdir -p $(B)/root/bin $(B)/root/dev $(B)/root/proc $(B)/root/tmp
	cp $(PROGS:%=$(B)/user/%) $(B)/root/bin/
	mv $(B)/root/bin/init $(B)/root/init
	cp rootfs/* $(B)/root/
	cd $(B)/root && find . | sort | cpio -o -H newc --quiet > ../initramfs.cpio

run: all
	$(QEMU)

test: all
	python3 qemu_test.py $(LESSON) $(QEMU)

clean:
	rm -rf build

.PHONY: all run test clean user
.SECONDARY:

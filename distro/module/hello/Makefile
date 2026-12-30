# 内核模块要借用内核自己的编译系统：告诉它“去内核目录，编译这个文件夹里的模块”
obj-m := hello.o
KDIR ?= /build/out

all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules

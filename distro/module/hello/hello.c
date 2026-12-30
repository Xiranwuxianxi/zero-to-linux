// SPDX-License-Identifier: GPL-2.0
/* 第 20 课：第一个真正的内核模块。加载后出现 /dev/hello，
 * 读它得到一句话，往里写就能换掉这句话。 */
#include <linux/module.h>
#include <linux/miscdevice.h>
#include <linux/fs.h>
#include <linux/mutex.h>
#include <linux/uaccess.h>

#define MSG_MAX 128
static char msg[MSG_MAX] = "你好，来自内核模块\n";
static size_t msg_len;
static DEFINE_MUTEX(msg_lock);          /* 可能有几个进程同时读写 */

static ssize_t hello_read(struct file *f, char __user *buf, size_t n, loff_t *pos)
{
	ssize_t ret;

	mutex_lock(&msg_lock);
	ret = simple_read_from_buffer(buf, n, pos, msg, msg_len);
	mutex_unlock(&msg_lock);
	return ret;
}

static ssize_t hello_write(struct file *f, const char __user *buf, size_t n, loff_t *pos)
{
	char tmp[MSG_MAX];

	if (n > MSG_MAX)
		return -EINVAL;
	if (copy_from_user(tmp, buf, n))    /* 返回没抄成功的字节数，0 才是全部成功 */
		return -EFAULT;

	mutex_lock(&msg_lock);
	memcpy(msg, tmp, n);
	msg_len = n;
	mutex_unlock(&msg_lock);
	return n;
}

static const struct file_operations hello_fops = {
	.owner = THIS_MODULE,
	.read  = hello_read,
	.write = hello_write,
};

static struct miscdevice hello_dev = {
	.minor = MISC_DYNAMIC_MINOR,        /* 编号由内核分配 */
	.name  = "hello",                   /* 出现为 /dev/hello */
	.fops  = &hello_fops,
	.mode  = 0666,
};

static int __init hello_init(void)
{
	msg_len = strlen(msg);
	pr_info("hello: 模块已加载\n");
	return misc_register(&hello_dev);
}

static void __exit hello_exit(void)
{
	misc_deregister(&hello_dev);
	pr_info("hello: 模块已卸载\n");
}

module_init(hello_init);
module_exit(hello_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("课程示例：一个可读可写的字符设备");

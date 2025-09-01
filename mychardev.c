// mychardev.c - minimal, safe(ish) character driver with a simple in-memory buffer
#include <linux/module.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/uaccess.h>  // copy_to_user, copy_from_user
#include <linux/slab.h>     // kmalloc, kfree
#include <linux/mutex.h>

#define DRIVER_NAME   "mychardev"
#define DEVICE_NAME   "mychardev"

static dev_t devno;                  // major+minor
static struct class *mycls;          // /sys/class entry

// Module parameter: buffer size
static unsigned int buffer_size = 4096;
module_param(buffer_size, uint, 0644);
MODULE_PARM_DESC(buffer_size, "Size of the device buffer in bytes (default 4096)");

struct mydev {
    char *buffer;
    size_t size;         // total capacity
    size_t rpos;         // read position
    size_t wpos;         // write position
    struct mutex lock;   // concurrency guard
    struct cdev cdev;
} mydev;

static int my_open(struct inode *inode, struct file *filp)
{
    filp->private_data = &mydev;
    return 0;
}

static int my_release(struct inode *inode, struct file *filp)
{
    return 0;
}

// Simple linear buffer (no wrap); when fully read, positions reset to 0
static ssize_t my_read(struct file *filp, char __user *buf, size_t count, loff_t *ppos)
{
    struct mydev *d = filp->private_data;
    ssize_t ret;

    if (mutex_lock_interruptible(&d->lock))
        return -ERESTARTSYS;

    // available data
    if (d->wpos == d->rpos) { // empty
        ret = 0;              // EOF (non-blocking design)
        goto out;
    }

    if (count > d->wpos - d->rpos)
        count = d->wpos - d->rpos;

    if (copy_to_user(buf, d->buffer + d->rpos, count)) {
        ret = -EFAULT;
        goto out;
    }

    d->rpos += count;
    if (d->rpos == d->wpos) // all consumed -> compact
        d->rpos = d->wpos = 0;

    ret = count;

out:
    mutex_unlock(&d->lock);
    return ret;
}

static ssize_t my_write(struct file *filp, const char __user *buf, size_t count, loff_t *ppos)
{
    struct mydev *d = filp->private_data;
    ssize_t ret;

    if (mutex_lock_interruptible(&d->lock))
        return -ERESTARTSYS;

    // free space
    if (d->wpos == d->size) {
        // no more room (until user reads)
        ret = -ENOSPC;
        goto out;
    }

    if (count > d->size - d->wpos)
        count = d->size - d->wpos;

    if (count == 0) {
        ret = -ENOSPC;
        goto out;
    }

    if (copy_from_user(d->buffer + d->wpos, buf, count)) {
        ret = -EFAULT;
        goto out;
    }

    d->wpos += count;
    ret = count;

out:
    mutex_unlock(&d->lock);
    return ret;
}

static const struct file_operations my_fops = {
    .owner   = THIS_MODULE,
    .open    = my_open,
    .release = my_release,
    .read    = my_read,
    .write   = my_write,
    .llseek  = no_llseek,
};

static int __init my_init(void)
{
    int rc;

    // Allocate device number (major: dynamic, minor: 0, count: 1)
    rc = alloc_chrdev_region(&devno, 0, 1, DRIVER_NAME);
    if (rc) {
        pr_err(DRIVER_NAME ": alloc_chrdev_region failed: %d\n", rc);
        return rc;
    }

    // Allocate buffer
    mydev.size = buffer_size;
    mydev.buffer = kmalloc(mydev.size, GFP_KERNEL);
    if (!mydev.buffer) {
        rc = -ENOMEM;
        goto err_unreg;
    }
    mydev.rpos = mydev.wpos = 0;
    mutex_init(&mydev.lock);

    // Init and add cdev
    cdev_init(&mydev.cdev, &my_fops);
    mydev.cdev.owner = THIS_MODULE;

    rc = cdev_add(&mydev.cdev, devno, 1);
    if (rc) {
        pr_err(DRIVER_NAME ": cdev_add failed: %d\n", rc);
        goto err_free_buf;
    }

    // Create class and device node /dev/mychardev0
    mycls = class_create(DEVICE_NAME);
    if (IS_ERR(mycls)) {
        rc = PTR_ERR(mycls);
        pr_err(DRIVER_NAME ": class_create failed: %d\n", rc);
        goto err_cdev_del;
    }

    if (IS_ERR(device_create(mycls, NULL, devno, NULL, DEVICE_NAME "%d", 0))) {
        rc = -EINVAL;
        pr_err(DRIVER_NAME ": device_create failed\n");
        goto err_class;
    }

    pr_info(DRIVER_NAME ": loaded. Major=%d Minor=%d Buffer=%u bytes\n",
            MAJOR(devno), MINOR(devno), buffer_size);
    return 0;

err_class:
    class_destroy(mycls);
err_cdev_del:
    cdev_del(&mydev.cdev);
err_free_buf:
    kfree(mydev.buffer);
err_unreg:
    unregister_chrdev_region(devno, 1);
    return rc;
}

static void __exit my_exit(void)
{
    device_destroy(mycls, devno);
    class_destroy(mycls);
    cdev_del(&mydev.cdev);
    kfree(mydev.buffer);
    unregister_chrdev_region(devno, 1);
    pr_info(DRIVER_NAME ": unloaded\n");
}

MODULE_LICENSE("GPL");
MODULE_AUTHOR("You");
MODULE_DESCRIPTION("Minimal character device driver with a linear buffer");
MODULE_VERSION("1.0");

module_init(my_init);
module_exit(my_exit);


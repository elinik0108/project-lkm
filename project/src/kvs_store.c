#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/slab.h>
#include <linux/list.h>
#include <linux/rwlock_types.h>
#include <linux/ioctl.h>

#define DEVICE_NAME "kvs"

#define KEY_LEN   128
#define VALUE_LEN 128

struct kvs_data {
    char key[KEY_LEN];
    char value[VALUE_LEN];
};

struct kvs_entry {
    char key[KEY_LEN];
    char value[VALUE_LEN];
    struct list_head list;
};

#define KVS_MAGIC   'k'
#define KVS_PUT     _IOW(KVS_MAGIC, 1, struct kvs_data *)
#define KVS_GET     _IOWR(KVS_MAGIC, 2, struct kvs_data *)
#define KVS_REMOVE  _IOW(KVS_MAGIC, 3, struct kvs_data *)

static LIST_HEAD(kvs_list);

static DEFINE_RWLOCK(kvs_lock);

static dev_t kvs_dev;
static struct cdev kvs_cdev;
static struct class *kvs_class;

static int kvs_open(struct inode *inode, struct file *file);
static int kvs_release(struct inode *inode, struct file *file);
static long kvs_ioctl(struct file *file, unsigned int cmd, unsigned long arg);

static const struct file_operations kvs_fops = {
    .owner          = THIS_MODULE,
    .open           = kvs_open,
    .release        = kvs_release,
    .unlocked_ioctl = kvs_ioctl,
};

static int kvs_open(struct inode *inode, struct file *file)
{
    return 0;
}

static int kvs_release(struct inode *inode, struct file *file)
{
    return 0;
}

static void kvs_put_entry(struct kvs_data *data)
{
    struct kvs_entry *entry;

    write_lock(&kvs_lock);

    list_for_each_entry(entry, &kvs_list, list) {
        if (strncmp(entry->key, data->key, KEY_LEN) == 0) {
            strncpy(entry->value, data->value, VALUE_LEN);
            write_unlock(&kvs_lock);
            return;
        }
    }

    entry = kmalloc(sizeof(*entry), GFP_KERNEL);
    if (!entry) {
        write_unlock(&kvs_lock);
        printk(KERN_ERR "kvs: kmalloc failed in kvs_put_entry\n");
        return;
    }
    strncpy(entry->key, data->key, KEY_LEN);
    strncpy(entry->value, data->value, VALUE_LEN);
    INIT_LIST_HEAD(&entry->list);
    list_add_tail(&entry->list, &kvs_list);
    write_unlock(&kvs_lock);
}

static int kvs_get_entry(struct kvs_data *data)
{
    struct kvs_entry *entry;
    int found = 0;

    read_lock(&kvs_lock);
    list_for_each_entry(entry, &kvs_list, list) {
        if (strncmp(entry->key, data->key, KEY_LEN) == 0) {
            strncpy(data->value, entry->value, VALUE_LEN);
            found = 1;
            break;
        }
    }
    read_unlock(&kvs_lock);
    return found ? 0 : -ENOENT;
}

static int kvs_remove_entry(struct kvs_data *data)
{
    struct kvs_entry *entry, *tmp;
    int ret = -ENOENT;

    write_lock(&kvs_lock);
    list_for_each_entry_safe(entry, tmp, &kvs_list, list) {
        if (strncmp(entry->key, data->key, KEY_LEN) == 0) {
            list_del(&entry->list);
            kfree(entry);
            ret = 0;
            break;
        }
    }
    write_unlock(&kvs_lock);
    return ret;
}

static long kvs_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
    struct kvs_data data;
    int ret = 0;

    if (copy_from_user(&data, (void __user *)arg, sizeof(data)))
        return -EFAULT;

    switch (cmd) {
    case KVS_PUT:
        kvs_put_entry(&data);
        break;
    case KVS_GET:
        ret = kvs_get_entry(&data);
        if (ret == 0) {
            if (copy_to_user((void __user *)arg, &data, sizeof(data)))
                return -EFAULT;
        }
        break;
    case KVS_REMOVE:
        ret = kvs_remove_entry(&data);
        break;
    default:
        return -EINVAL;
    }
    return ret;
}

static int __init kvs_init(void)
{
    int ret;
    struct device *dev_ret;

    ret = alloc_chrdev_region(&kvs_dev, 0, 1, DEVICE_NAME);
    if (ret < 0) {
        printk(KERN_ERR "kvs: failed to allocate char device region\n");
        return ret;
    }
    cdev_init(&kvs_cdev, &kvs_fops);
    kvs_cdev.owner = THIS_MODULE;
    ret = cdev_add(&kvs_cdev, kvs_dev, 1);
    if (ret < 0) {
        printk(KERN_ERR "kvs: failed to add cdev\n");
        unregister_chrdev_region(kvs_dev, 1);
        return ret;
    }
    kvs_class = class_create(THIS_MODULE, DEVICE_NAME);
    if (IS_ERR(kvs_class)) {
        cdev_del(&kvs_cdev);
        unregister_chrdev_region(kvs_dev, 1);
        return PTR_ERR(kvs_class);
    }
    dev_ret = device_create(kvs_class, NULL, kvs_dev, NULL, DEVICE_NAME);
    if (IS_ERR(dev_ret)) {
        class_destroy(kvs_class);
        cdev_del(&kvs_cdev);
        unregister_chrdev_region(kvs_dev, 1);
        return PTR_ERR(dev_ret);
    }
    return 0;
}

static void __exit kvs_exit(void)
{
    struct kvs_entry *entry, *tmp;

    device_destroy(kvs_class, kvs_dev);
    class_destroy(kvs_class);
    cdev_del(&kvs_cdev);
    unregister_chrdev_region(kvs_dev, 1);

    write_lock(&kvs_lock);
    list_for_each_entry_safe(entry, tmp, &kvs_list, list) {
        list_del(&entry->list);
        kfree(entry);
    }
    write_unlock(&kvs_lock);

    printk(KERN_INFO "kvs: module unloaded\n");
}

module_init(kvs_init);
module_exit(kvs_exit);

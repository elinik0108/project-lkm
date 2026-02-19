#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>

#define DEVICE_PATH "/dev/kvs"
#define KEY_LEN   128
#define VALUE_LEN 128

struct kvs_data {
    char key[KEY_LEN];
    char value[VALUE_LEN];
};

#define KVS_MAGIC   'k'
#define KVS_PUT     _IOW(KVS_MAGIC, 1, struct kvs_data *)
#define KVS_GET     _IOWR(KVS_MAGIC, 2, struct kvs_data *)
#define KVS_REMOVE  _IOW(KVS_MAGIC, 3, struct kvs_data *)

int main(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <key> <value>\n", argv[0]);
        return EXIT_FAILURE;
    }
    int fd = open(DEVICE_PATH, O_RDWR);
    if (fd < 0) {
        perror("open");
        return EXIT_FAILURE;
    }
    struct kvs_data data;
    memset(&data, 0, sizeof(data));
    strncpy(data.key, argv[1], KEY_LEN - 1);
    strncpy(data.value, argv[2], VALUE_LEN - 1);
    if (ioctl(fd, KVS_PUT, &data) < 0) {
        perror("ioctl KVS_PUT");
        close(fd);
        return EXIT_FAILURE;
    }
    printf("Put success: '%s' → '%s'\n", data.key, data.value);
    close(fd);
    return EXIT_SUCCESS;
}

// gcc test_app.c -o test_app
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>

int main(void) {
    const char *path = "/dev/mychardev0";
    int fd = open(path, O_RDWR);
    if (fd < 0) {
        perror("open");
        return 1;
    }

    const char *msg = "hello from userspace\n";
    ssize_t n = write(fd, msg, strlen(msg));
    if (n < 0) {
        perror("write");
        return 1;
    }
    printf("wrote %zd bytes\n", n);

    char buf[128] = {0};
    lseek(fd, 0, SEEK_SET); // no effect (driver is no_llseek), just showing intent
    n = read(fd, buf, sizeof(buf));
    if (n < 0) {
        perror("read");
        return 1;
    }
    printf("read %zd bytes: %.*s", n, (int)n, buf);

    close(fd);
    return 0;
}


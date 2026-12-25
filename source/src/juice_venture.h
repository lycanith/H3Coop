// Put in front of every file of libjuice, so its own files stay unchanged. * Two things of Android's that Venture does differently
#ifndef H3COOP_JUICE_VENTURE_H
#define H3COOP_JUICE_VENTURE_H
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
static inline int h3coop_ioctl(int fd, unsigned long what, void* arg) {
    if (what == FIONBIO) {
        int f = fcntl(fd, F_GETFL, 0);
        if (f < 0) f = 0;
        return fcntl(fd, F_SETFL, *(int*)arg ? f | O_NONBLOCK : f & ~O_NONBLOCK);
    }
    return ioctl(fd, what, arg);
}
static inline ssize_t h3coop_sendto(int fd, const void* data, size_t n, int flags, const struct sockaddr* to, socklen_t len) {
    ssize_t r = sendto(fd, data, n, flags, to, len);
    if (r >= 0 || !to || to->sa_family != AF_INET || (errno != EFAULT && errno != EINVAL && errno != EAFNOSUPPORT)) return r;
    int was = errno;
    const struct sockaddr_in* a = (const struct sockaddr_in*)to;
    struct sockaddr_in6 b;
    memset(&b, 0, sizeof(b));
    b.sin6_family = AF_INET6;
    b.sin6_port = a->sin_port;
    b.sin6_addr.s6_addr[10] = b.sin6_addr.s6_addr[11] = 0xff;
    memcpy(b.sin6_addr.s6_addr + 12, &a->sin_addr, 4);
    r = sendto(fd, data, n, flags, (const struct sockaddr*)&b, sizeof(b));
    if (r < 0 && (errno == EFAULT || errno == EINVAL || errno == EAFNOSUPPORT)) errno = was;
    return r;
}
#define ioctl(fd, what, arg) h3coop_ioctl(fd, (unsigned long)(what), (void*)(arg))
#define sendto(fd, data, n, flags, to, len) h3coop_sendto(fd, data, n, flags, to, len)
#endif

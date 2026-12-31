/* force-included in the runtime of the Linux ARM64 build: what the runtime takes from macOS */
#ifndef NFS5_POSIX_LINUX_H
#define NFS5_POSIX_LINUX_H
#include <pthread.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#define st_birthtimespec st_ctim
#define st_atimespec     st_atim
#define st_mtimespec     st_mtim
#define pthread_setname_np(n) pthread_setname_np(pthread_self(), (n))
#endif

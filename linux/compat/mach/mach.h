/* only what heap.c host_footprint takes: the resident size */
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>
typedef struct { uint64_t phys_footprint; } task_vm_info_data_t;
typedef unsigned mach_msg_type_number_t; typedef void *task_info_t;
#define TASK_VM_INFO_COUNT 1
#define TASK_VM_INFO 0
#define KERN_SUCCESS 0
#define mach_task_self() 0
static inline int task_info(int t, int k, task_info_t out, mach_msg_type_number_t *n){
    (void)t; (void)k; (void)n; long a, rss = 0; FILE *f = fopen("/proc/self/statm", "r"); if (!f) return 1;
    int ok = fscanf(f, "%ld %ld", &a, &rss) == 2; fclose(f);
    ((task_vm_info_data_t *)out)->phys_footprint = (uint64_t)rss * (uint64_t)sysconf(_SC_PAGESIZE); return ok ? 0 : 1; }

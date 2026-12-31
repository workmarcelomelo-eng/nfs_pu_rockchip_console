#pragma once
#include <stddef.h>
#include <stdint.h>
void nfsu2_sha256(const void *data, size_t n, uint8_t out[32]);
#define CC_SHA256_DIGEST_LENGTH 32
#define CC_SHA256(b, n, d) nfsu2_sha256((b), (n), (d))
#define CC_LONG size_t

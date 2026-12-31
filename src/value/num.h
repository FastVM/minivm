
#pragma once

#if !defined(MX_HEADER_VALUE_NUM)
#define MX_HEADER_VALUE_NUM

#include "val.h"

#define MX_NUM_INT_BITS 64

typedef double mx_num_fn_t(double x);

double mx_num_fmod(double a, double b);

static inline double mx_num_fmod_pow2(double a, double b, double inverse) {
    double q = a * inverse;
    if (q > -0x1p52 && q < 0x1p52) {
        double r = a - (double)(int64_t)q * b;
        if (r > 0) {
            return r;
        } else if (r < 0) {
            return r + b;
        } else {
            return copysign(0.0, a);
        }
    } else {
        return mx_num_fmod(a, b);
    }
}

static inline int64_t mx_num_add(int64_t a, int64_t b) {
    return (int64_t)((uint64_t)a + (uint64_t)b);
}

static inline int64_t mx_num_sub(int64_t a, int64_t b) {
    return (int64_t)((uint64_t)a - (uint64_t)b);
}

static inline int64_t mx_num_mul(int64_t a, int64_t b) {
    return (int64_t)((uint64_t)a * (uint64_t)b);
}

static inline int64_t mx_num_neg(int64_t a) {
    return (int64_t)(0 - (uint64_t)a);
}

static inline int64_t mx_num_idiv(int64_t a, int64_t b) {
    if (b == -1) {
        return (int64_t)(0 - (uint64_t)a);
    } else {
        int64_t q = a / b;
        if ((a % b != 0) && ((a < 0) != (b < 0))) {
            return q - 1;
        } else {
            return q;
        }
    }
}

static inline int64_t mx_num_imod(int64_t a, int64_t b) {
    if (b == -1) {
        return 0;
    } else {
        int64_t r = a % b;
        if (r != 0 && (r < 0) != (b < 0)) {
            return r + b;
        } else {
            return r;
        }
    }
}

static inline int64_t mx_num_shl(int64_t a, int64_t b) {
    if (b <= -MX_NUM_INT_BITS) {
        return 0;
    } else if (b < 0) {
        return (int64_t)((uint64_t)a >> -b);
    } else if (b >= MX_NUM_INT_BITS) {
        return 0;
    } else {
        return (int64_t)((uint64_t)a << b);
    }
}

static inline int64_t mx_num_shr(int64_t a, int64_t b) {
    if (b <= -MX_NUM_INT_BITS) {
        return 0;
    } else if (b < 0) {
        return (int64_t)((uint64_t)a << -b);
    } else if (b >= MX_NUM_INT_BITS) {
        return 0;
    } else {
        return (int64_t)((uint64_t)a >> b);
    }
}

#endif

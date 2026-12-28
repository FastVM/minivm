
#include "kernels.h"

const mx_kernel_class_t mx_kernel_animal_class = { .speed = mx_kernel_animal_speed };
const mx_kernel_class_t mx_kernel_dog_class = { .speed = mx_kernel_dog_speed, .bark = mx_kernel_dog_bark };

const mx_kernel_ins_t mx_kernel_program[MX_KERNEL_PROGRAM_LEN] = {
    { .op = MX_KERNEL_OP_LOADK, .a = 1, .c = 1 },
    { .op = MX_KERNEL_OP_LOADK, .a = 3, .c = 0 },
    { .op = MX_KERNEL_OP_LOADK, .a = 6, .c = 0 },
    { .op = MX_KERNEL_OP_MOVE, .a = 4, .b = 1 },
    { .op = MX_KERNEL_OP_LOADK, .a = 7, .c = 0 },
    { .op = MX_KERNEL_OP_ADDI, .a = 5, .b = 4, .c = -1 },
    { .op = MX_KERNEL_OP_JZ, .a = 5, .c = 16 },
    { .op = MX_KERNEL_OP_ANDI, .a = 5, .b = 4, .c = 1 },
    { .op = MX_KERNEL_OP_JZ, .a = 5, .c = 13 },
    { .op = MX_KERNEL_OP_MULI, .a = 4, .b = 4, .c = 3 },
    { .op = MX_KERNEL_OP_ADDI, .a = 4, .b = 4, .c = 1 },
    { .op = MX_KERNEL_OP_ADDI, .a = 7, .b = 7, .c = 1 },
    { .op = MX_KERNEL_OP_JMP, .c = 5 },
    { .op = MX_KERNEL_OP_SHRI, .a = 4, .b = 4, .c = 1 },
    { .op = MX_KERNEL_OP_ADDI, .a = 7, .b = 7, .c = 1 },
    { .op = MX_KERNEL_OP_JMP, .c = 5 },
    { .op = MX_KERNEL_OP_ADD, .a = 3, .b = 3, .c = 7 },
    { .op = MX_KERNEL_OP_JGE, .a = 6, .b = 7, .c = 19 },
    { .op = MX_KERNEL_OP_MOVE, .a = 6, .b = 7 },
    { .op = MX_KERNEL_OP_ADDI, .a = 1, .b = 1, .c = 1 },
    { .op = MX_KERNEL_OP_JGE, .a = 2, .b = 1, .c = 3 },
    { .op = MX_KERNEL_OP_HALT },
};

const mx_kernel_t mx_kernels[MX_KERNEL_ID_COUNT] = {
    [MX_KERNEL_ID_ARRAY_ITER] = { .name = "array-iter", .fn = mx_kernel_array_iter },
    [MX_KERNEL_ID_BIGNUM] = { .name = "bignum", .fn = mx_kernel_bignum },
    [MX_KERNEL_ID_BITOPS] = { .name = "bitops", .fn = mx_kernel_bitops },
    [MX_KERNEL_ID_BRANCHY] = { .name = "branchy", .fn = mx_kernel_branchy },
    [MX_KERNEL_ID_BYTECODE] = { .name = "bytecode", .fn = mx_kernel_bytecode },
    [MX_KERNEL_ID_CALLS_MONO] = { .name = "calls-mono", .fn = mx_kernel_calls_mono },
    [MX_KERNEL_ID_DIJKSTRA] = { .name = "dijkstra", .fn = mx_kernel_dijkstra },
    [MX_KERNEL_ID_EDIT_DIST] = { .name = "edit-dist", .fn = mx_kernel_edit_dist },
    [MX_KERNEL_ID_EVENT_SIM] = { .name = "event-sim", .fn = mx_kernel_event_sim },
    [MX_KERNEL_ID_EXPR_EVAL] = { .name = "expr-eval", .fn = mx_kernel_expr_eval },
    [MX_KERNEL_ID_FANNKUCH] = { .name = "fannkuch", .fn = mx_kernel_fannkuch },
    [MX_KERNEL_ID_FFT] = { .name = "fft", .fn = mx_kernel_fft },
    [MX_KERNEL_ID_JSON_SCAN] = { .name = "json-scan", .fn = mx_kernel_json_scan },
    [MX_KERNEL_ID_KD_TREE] = { .name = "kd-tree", .fn = mx_kernel_kd_tree },
    [MX_KERNEL_ID_LIST_WALK] = { .name = "list-walk", .fn = mx_kernel_list_walk },
    [MX_KERNEL_ID_LOOP_MATH] = { .name = "loop-math", .fn = mx_kernel_loop_math },
    [MX_KERNEL_ID_LZ] = { .name = "lz", .fn = mx_kernel_lz },
    [MX_KERNEL_ID_MANDEL] = { .name = "mandel", .fn = mx_kernel_mandel },
    [MX_KERNEL_ID_MATMUL] = { .name = "matmul", .fn = mx_kernel_matmul },
    [MX_KERNEL_ID_META_VEC] = { .name = "meta-vec", .fn = mx_kernel_meta_vec },
    [MX_KERNEL_ID_NBODY] = { .name = "nbody", .fn = mx_kernel_nbody },
    [MX_KERNEL_ID_OOP_METHOD] = { .name = "oop-method", .fn = mx_kernel_oop_method },
    [MX_KERNEL_ID_RADIX_SORT] = { .name = "radix-sort", .fn = mx_kernel_radix_sort },
    [MX_KERNEL_ID_RAYTRACE] = { .name = "raytrace", .fn = mx_kernel_raytrace },
    [MX_KERNEL_ID_REC_MUTUAL] = { .name = "rec-mutual", .fn = mx_kernel_rec_mutual },
    [MX_KERNEL_ID_RECORDS] = { .name = "records", .fn = mx_kernel_records },
    [MX_KERNEL_ID_SHA256] = { .name = "sha256", .fn = mx_kernel_sha256 },
    [MX_KERNEL_ID_SOBEL] = { .name = "sobel", .fn = mx_kernel_sobel },
    [MX_KERNEL_ID_SORT_SMALL] = { .name = "sort-small", .fn = mx_kernel_sort_small },
    [MX_KERNEL_ID_SPECTRALNORM] = { .name = "spectralnorm", .fn = mx_kernel_spectralnorm },
    [MX_KERNEL_ID_SUDOKU] = { .name = "sudoku", .fn = mx_kernel_sudoku },
    [MX_KERNEL_ID_TABLE_HASH] = { .name = "table-hash", .fn = mx_kernel_table_hash },
    [MX_KERNEL_ID_TABLE_RW] = { .name = "table-rw", .fn = mx_kernel_table_rw },
    [MX_KERNEL_ID_TREES] = { .name = "trees", .fn = mx_kernel_trees },
    [MX_KERNEL_ID_UPVALUES] = { .name = "upvalues", .fn = mx_kernel_upvalues },
    [MX_KERNEL_ID_WORD_COUNT] = { .name = "word-count", .fn = mx_kernel_word_count },
};

int64_t mx_kernel_opaque(int64_t n) {
    volatile int64_t hidden = n;
    return hidden;
}

void *mx_kernel_alloc(size_t bytes) {
    void *ret = malloc(bytes);
    if (ret == NULL) {
        abort();
    } else {
        return ret;
    }
}

void mx_kernel_array_iter(void) {
    int64_t n = mx_kernel_opaque(1000);
    int64_t *nums = mx_kernel_alloc(sizeof(int64_t) * (size_t)(n + 1));
    mx_kernel_mixed_t *mixed = mx_kernel_alloc(sizeof(mx_kernel_mixed_t) * (size_t)(n + 1));
    for (int64_t i = 1; i <= n; i++) {
        nums[i] = i * 3;
        if (i % 2 == 0) {
            mixed[i] = (mx_kernel_mixed_t) { .num = i };
        } else {
            char text[32];
            mixed[i] = (mx_kernel_mixed_t) { .len = (size_t)snprintf(text, sizeof(text), "s%" PRId64, i), .is_str = true };
        }
    }
    int64_t total = 0;
    int64_t rounds = mx_kernel_opaque(24000);
    for (int64_t r = 0; r < rounds; r++) {
        for (int64_t i = 1; i <= n; i++) {
            total += nums[i] - i;
        }
        for (int64_t i = 1; i <= n; i++) {
            if (mixed[i].is_str) {
                total += (int64_t)mixed[i].len;
            } else {
                total += mixed[i].num;
            }
        }
        for (int64_t i = n; i > 0; i -= 7) {
            total += nums[i] % 2;
        }
    }
    printf("%" PRId64 "\n", total);
    free(nums);
    free(mixed);
}

void mx_kernel_bitops(void) {
    int64_t n = mx_kernel_opaque(2000000);
    uint64_t *sieve = mx_kernel_alloc(sizeof(uint64_t) * (size_t)(n / 64 + 1));
    memset(sieve, 0, sizeof(uint64_t) * (size_t)(n / 64 + 1));
    int64_t primes = 0;
    for (int64_t i = 2; i <= n; i++) {
        if ((sieve[i >> 6] & (UINT64_C(1) << (i & 63))) == 0) {
            primes += 1;
            for (int64_t j = i * i; j <= n; j += i) {
                sieve[j >> 6] |= UINT64_C(1) << (j & 63);
            }
        }
    }
    uint64_t x = UINT64_C(88172645463325252);
    uint64_t mix = 0;
    int64_t rounds = mx_kernel_opaque(60000000);
    for (int64_t i = 0; i < rounds; i++) {
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        mix += x & 0xff;
    }
    printf("%" PRId64 "\t%" PRIu64 "\n", primes, mix);
    free(sieve);
}

void mx_kernel_branchy(void) {
    int64_t n = mx_kernel_opaque(80000000);
    int64_t a = 0;
    int64_t b = 0;
    int64_t c = 0;
    int64_t d = 0;
    int64_t x = 12345;
    for (int64_t i = 0; i < n; i++) {
        x = (x * 16807) % 2147483647;
        int64_t m = x % 16;
        if (m < 3) {
            a += 1;
        } else if (m < 7) {
            b += 1;
        } else if (m < 12) {
            c += 1;
        } else {
            d += 1;
        }
    }
    printf("%" PRId64 "\t%" PRId64 "\t%" PRId64 "\t%" PRId64 "\n", a, b, c, d);
}

int64_t mx_kernel_step(int64_t a, int64_t b) {
    return a + b * 2 - 1;
}

void mx_kernel_calls_mono(void) {
    int64_t n = mx_kernel_opaque(300000000);
    int64_t acc = 0;
    for (int64_t i = 0; i < n; i++) {
        acc = mx_kernel_step(acc, i % 7);
    }
    printf("%" PRId64 "\n", acc);
}

void mx_kernel_fannkuch(void) {
    int64_t n = mx_kernel_opaque(10);
    int64_t p[16];
    int64_t q[16];
    int64_t s[16];
    int64_t sign = 1;
    int64_t maxflips = 0;
    int64_t sum = 0;
    for (int64_t i = 1; i <= n; i++) {
        p[i] = i;
        q[i] = i;
        s[i] = i;
    }
    bool is_done = false;
    while (!is_done) {
        int64_t q1 = p[1];
        if (q1 != 1) {
            for (int64_t i = 2; i <= n; i++) {
                q[i] = p[i];
            }
            int64_t flips = 1;
            int64_t qq = q[q1];
            while (qq != 1) {
                q[q1] = q1;
                if (q1 >= 4) {
                    int64_t i = 2;
                    int64_t j = q1 - 1;
                    while (i < j) {
                        int64_t t = q[i];
                        q[i] = q[j];
                        q[j] = t;
                        i += 1;
                        j -= 1;
                    }
                }
                q1 = qq;
                flips += 1;
                qq = q[q1];
            }
            sum += sign * flips;
            if (flips > maxflips) {
                maxflips = flips;
            }
        }
        if (sign == 1) {
            int64_t t = p[1];
            p[1] = p[2];
            p[2] = t;
            sign = -1;
        } else {
            int64_t t = p[2];
            p[2] = p[3];
            p[3] = t;
            sign = 1;
            for (int64_t i = 3; i <= n; i++) {
                if (s[i] != 1) {
                    s[i] -= 1;
                    break;
                } else if (i == n) {
                    is_done = true;
                    break;
                } else {
                    s[i] = i;
                    int64_t first = p[1];
                    for (int64_t j = 1; j <= i; j++) {
                        p[j] = p[j + 1];
                    }
                    p[i + 1] = first;
                }
            }
        }
    }
    printf("%" PRId64 "\t%" PRId64 "\n", sum, maxflips);
}

mx_kernel_list_t *mx_kernel_list_build(int64_t seed, int64_t len) {
    mx_kernel_list_t *head = NULL;
    for (int64_t j = 0; j < len; j++) {
        mx_kernel_list_t *node = mx_kernel_alloc(sizeof(mx_kernel_list_t));
        *node = (mx_kernel_list_t) { .item = seed + j, .next = head };
        head = node;
    }
    return head;
}

int64_t mx_kernel_list_sum(const mx_kernel_list_t *node) {
    int64_t s = 0;
    while (node != NULL) {
        s += node->item;
        node = node->next;
    }
    return s;
}

void mx_kernel_list_free(mx_kernel_list_t *node) {
    while (node != NULL) {
        mx_kernel_list_t *next = node->next;
        free(node);
        node = next;
    }
}

void mx_kernel_list_walk(void) {
    mx_kernel_list_t *window[8] = {};
    int64_t checksum = 0;
    int64_t rounds = mx_kernel_opaque(30000);
    int64_t len = mx_kernel_opaque(1000);
    for (int64_t i = 0; i < rounds; i++) {
        mx_kernel_list_free(window[i % 8]);
        window[i % 8] = mx_kernel_list_build(i, len);
        checksum += mx_kernel_list_sum(window[i % 8]);
    }
    for (size_t i = 0; i < 8; i++) {
        mx_kernel_list_free(window[i]);
    }
    printf("%" PRId64 "\n", checksum);
}

void mx_kernel_loop_math(void) {
    int64_t n = mx_kernel_opaque(300000000);
    double x = 1.5;
    double sum = 0.0;
    for (int64_t i = 0; i < n; i++) {
        x = x * 1.0000001 + 0.5;
        if (x > 100.0) {
            x = x / 3.0 - 1.0;
        }
        if (x < 10.0) {
            sum = sum + x;
        } else {
            sum = sum - x * 0.25;
        }
    }
    printf("%.6f\n", sum);
}

void mx_kernel_mandel(void) {
    int64_t size = mx_kernel_opaque(2400);
    int64_t sum = 0;
    for (int64_t y = 0; y < size; y++) {
        double ci = (double)(2 * y) / (double)size - 1.0;
        for (int64_t x = 0; x < size; x++) {
            double cr = (double)(2 * x) / (double)size - 1.5;
            double zr = 0.0;
            double zi = 0.0;
            int64_t n = 0;
            while (n < 49) {
                double zr2 = zr * zr;
                double zi2 = zi * zi;
                if (zr2 + zi2 > 4.0) {
                    break;
                }
                zi = 2.0 * zr * zi + ci;
                zr = zr2 - zi2 + cr;
                n += 1;
            }
            if (n == 49) {
                sum += 1;
            }
        }
    }
    printf("%" PRId64 "\n", sum);
}

mx_kernel_vec_t mx_kernel_vec_add(mx_kernel_vec_t a, mx_kernel_vec_t b) {
    return (mx_kernel_vec_t) { .x = a.x + b.x, .y = a.y + b.y };
}

mx_kernel_vec_t mx_kernel_vec_sub(mx_kernel_vec_t a, mx_kernel_vec_t b) {
    return (mx_kernel_vec_t) { .x = a.x - b.x, .y = a.y - b.y };
}

mx_kernel_vec_t mx_kernel_vec_mul(mx_kernel_vec_t a, double k) {
    return (mx_kernel_vec_t) { .x = a.x * k, .y = a.y * k };
}

void mx_kernel_meta_vec(void) {
    int64_t n = mx_kernel_opaque(3000000);
    mx_kernel_vec_t pos = { .x = 0.0, .y = 10.0 };
    mx_kernel_vec_t vel = { .x = 1.0, .y = 0.0 };
    mx_kernel_vec_t gravity = { .x = 0.0, .y = -9.8 };
    double sum = 0.0;
    for (int64_t i = 0; i < n; i++) {
        vel = mx_kernel_vec_add(vel, mx_kernel_vec_mul(gravity, 0.01));
        pos = mx_kernel_vec_add(pos, mx_kernel_vec_mul(vel, 0.01));
        if (pos.y < 0.0) {
            pos = mx_kernel_vec_sub(pos, mx_kernel_vec_mul(vel, 0.02));
            vel = mx_kernel_vec_mul(vel, -0.5);
        }
        sum += pos.x;
    }
    printf("%.6f %.6f %.6f\n", sum, pos.x, pos.y);
}

int64_t mx_kernel_animal_walk(mx_kernel_animal_t *a, int64_t n) {
    a->steps += n * a->legs;
    return a->steps;
}

int64_t mx_kernel_animal_speed(const mx_kernel_animal_t *a) {
    return a->legs * 2;
}

int64_t mx_kernel_dog_speed(const mx_kernel_animal_t *a) {
    return mx_kernel_animal_speed(a) + 3;
}

int64_t mx_kernel_dog_bark(mx_kernel_animal_t *a) {
    a->barks += 1;
    return a->barks;
}

void mx_kernel_oop_method(void) {
    mx_kernel_animal_t *zoo[64];
    for (size_t i = 1; i <= 64; i++) {
        mx_kernel_animal_t *a = mx_kernel_alloc(sizeof(mx_kernel_animal_t));
        if (i % 3 == 0) {
            *a = (mx_kernel_animal_t) { .cls = &mx_kernel_animal_class, .legs = 2 };
        } else {
            *a = (mx_kernel_animal_t) { .cls = &mx_kernel_dog_class, .legs = 4 };
        }
        zoo[i - 1] = a;
    }
    int64_t total = 0;
    int64_t rounds = mx_kernel_opaque(8000000);
    for (int64_t round = 1; round <= rounds; round++) {
        mx_kernel_animal_t *a = zoo[round % 64];
        total += mx_kernel_animal_walk(a, round % 5) % 7 + a->cls->speed(a);
        if (a->cls->bark != NULL) {
            total += a->cls->bark(a) % 3;
        }
    }
    printf("%" PRId64 "\n", total);
    for (size_t i = 0; i < 64; i++) {
        free(zoo[i]);
    }
}

int64_t mx_kernel_is_even(int64_t n) {
    if (n == 0) {
        return 1;
    } else {
        return mx_kernel_is_odd(n - 1);
    }
}

int64_t mx_kernel_is_odd(int64_t n) {
    if (n == 0) {
        return 0;
    } else {
        return mx_kernel_is_even(n - 1);
    }
}

void mx_kernel_rec_mutual(void) {
    int64_t n = mx_kernel_opaque(90000);
    int64_t count = 0;
    for (int64_t i = 0; i < n; i++) {
        count += mx_kernel_is_even(i % 1000 + 1000);
    }
    printf("%" PRId64 "\n", count);
}

void mx_kernel_records(void) {
    int64_t n = mx_kernel_opaque(400000);
    mx_kernel_point_t **points = mx_kernel_alloc(sizeof(mx_kernel_point_t *) * (size_t)n);
    mx_kernel_pair_t **pairs = mx_kernel_alloc(sizeof(mx_kernel_pair_t *) * (size_t)n);
    for (int64_t i = 0; i < n; i++) {
        points[i] = mx_kernel_alloc(sizeof(mx_kernel_point_t));
        *points[i] = (mx_kernel_point_t) { .x = i + 1, .y = i + 2, .z = i + 3 };
    }
    for (int64_t i = 0; i < n; i++) {
        pairs[i] = mx_kernel_alloc(sizeof(mx_kernel_pair_t));
        *pairs[i] = (mx_kernel_pair_t) { .name = i + 1, .next = points[i] };
    }
    int64_t s = 0;
    int64_t rounds = mx_kernel_opaque(20);
    for (int64_t r = 0; r < rounds; r++) {
        for (int64_t i = 0; i < n; i++) {
            const mx_kernel_point_t *p = points[i];
            s += p->x + p->y - p->z + pairs[i]->next->x;
        }
    }
    printf("%" PRId64 "\n", s);
    for (int64_t i = 0; i < n; i++) {
        free(points[i]);
        free(pairs[i]);
    }
    free(points);
    free(pairs);
}

int mx_kernel_cmp_up(const void *a, const void *b) {
    int64_t x = *(const int64_t *)a;
    int64_t y = *(const int64_t *)b;
    return (int)(x > y) - (int)(x < y);
}

int mx_kernel_cmp_down(const void *a, const void *b) {
    return mx_kernel_cmp_up(b, a);
}

void mx_kernel_sort_small(void) {
    int64_t items[16];
    int64_t total = 0;
    int64_t rounds = mx_kernel_opaque(400000);
    for (int64_t round = 1; round <= rounds; round++) {
        int64_t n = round % 10 + 2;
        for (int64_t i = 1; i <= n; i++) {
            items[i - 1] = (i * 7919 + round) % 97;
        }
        if (round % 2 == 0) {
            qsort(items, (size_t)n, sizeof(int64_t), mx_kernel_cmp_down);
        } else {
            qsort(items, (size_t)n, sizeof(int64_t), mx_kernel_cmp_up);
        }
        total += items[0] * 3 + items[n - 1];
    }
    printf("%" PRId64 "\n", total);
}

double mx_kernel_spectral_a(int64_t i, int64_t j) {
    int64_t ij = i + j - 1;
    return 1.0 / ((double)(ij * (ij - 1)) * 0.5 + (double)i);
}

void mx_kernel_spectral_av(const double *x, double *y, int64_t n) {
    for (int64_t i = 1; i <= n; i++) {
        double a = 0.0;
        for (int64_t j = 1; j <= n; j++) {
            a += x[j] * mx_kernel_spectral_a(i, j);
        }
        y[i] = a;
    }
}

void mx_kernel_spectral_atv(const double *x, double *y, int64_t n) {
    for (int64_t i = 1; i <= n; i++) {
        double a = 0.0;
        for (int64_t j = 1; j <= n; j++) {
            a += x[j] * mx_kernel_spectral_a(j, i);
        }
        y[i] = a;
    }
}

void mx_kernel_spectralnorm(void) {
    int64_t n = mx_kernel_opaque(2000);
    size_t bytes = sizeof(double) * (size_t)(n + 1);
    double *u = mx_kernel_alloc(bytes);
    double *v = mx_kernel_alloc(bytes);
    double *t = mx_kernel_alloc(bytes);
    for (int64_t i = 1; i <= n; i++) {
        u[i] = 1.0;
    }
    for (int64_t r = 0; r < 10; r++) {
        mx_kernel_spectral_av(u, t, n);
        mx_kernel_spectral_atv(t, v, n);
        mx_kernel_spectral_av(v, t, n);
        mx_kernel_spectral_atv(t, u, n);
    }
    double vbv = 0.0;
    double vv = 0.0;
    for (int64_t i = 1; i <= n; i++) {
        vbv += u[i] * v[i];
        vv += v[i] * v[i];
    }
    printf("%0.9f\n", sqrt(vbv / vv));
    free(u);
    free(v);
    free(t);
}

void mx_kernel_table_hash(void) {
    int64_t n = mx_kernel_opaque(250000000);
    mx_kernel_fields_t *t = mx_kernel_alloc(sizeof(mx_kernel_fields_t));
    *t = (mx_kernel_fields_t) {};
    for (int64_t i = 0; i < n; i++) {
        int64_t m = i % 5;
        if (m == 0) {
            t->alpha += 1;
        } else if (m == 1) {
            t->beta += 2;
        } else if (m == 2) {
            t->gamma += 3;
        } else if (m == 3) {
            t->delta += 4;
        } else {
            t->epsilon += 5;
        }
    }
    printf("%" PRId64 "\n", t->alpha + t->beta + t->gamma + t->delta + t->epsilon);
    free(t);
}

void mx_kernel_table_rw(void) {
    int64_t n = mx_kernel_opaque(100000);
    int64_t *t = mx_kernel_alloc(sizeof(int64_t) * (size_t)(n + 1));
    for (int64_t i = 1; i <= n; i++) {
        t[i] = i;
    }
    int64_t checksum = 0;
    int64_t passes = mx_kernel_opaque(2500);
    for (int64_t pass = 1; pass <= passes; pass++) {
        for (int64_t i = 1; i <= n; i++) {
            t[i] += i % 3;
        }
        checksum += t[pass * 997 % n + 1];
    }
    int64_t total = 0;
    for (int64_t i = 1; i <= n; i++) {
        total += t[i];
    }
    printf("%" PRId64 "\t%" PRId64 "\n", total, checksum);
    free(t);
}

mx_kernel_tree_t *mx_kernel_tree_build(int64_t item, int64_t depth) {
    mx_kernel_tree_t *tree = mx_kernel_alloc(sizeof(mx_kernel_tree_t));
    if (depth > 0) {
        *tree = (mx_kernel_tree_t) { .item = item, .left = mx_kernel_tree_build(item * 2 - 1, depth - 1), .right = mx_kernel_tree_build(item * 2, depth - 1) };
    } else {
        *tree = (mx_kernel_tree_t) { .item = item };
    }
    return tree;
}

int64_t mx_kernel_tree_check(const mx_kernel_tree_t *tree) {
    if (tree->left != NULL) {
        return tree->item + mx_kernel_tree_check(tree->left) - mx_kernel_tree_check(tree->right);
    } else {
        return tree->item;
    }
}

void mx_kernel_tree_free(mx_kernel_tree_t *tree) {
    if (tree->left != NULL) {
        mx_kernel_tree_free(tree->left);
        mx_kernel_tree_free(tree->right);
    }
    free(tree);
}

int64_t mx_kernel_tree_once(int64_t item, int64_t depth) {
    mx_kernel_tree_t *tree = mx_kernel_tree_build(item, depth);
    int64_t got = mx_kernel_tree_check(tree);
    mx_kernel_tree_free(tree);
    return got;
}

void mx_kernel_trees(void) {
    int64_t mindepth = 4;
    int64_t maxdepth = mx_kernel_opaque(16);
    printf("stretch\t%" PRId64 "\n", mx_kernel_tree_once(0, maxdepth + 1));
    mx_kernel_tree_t *longlived = mx_kernel_tree_build(0, maxdepth);
    for (int64_t depth = mindepth; depth <= maxdepth; depth += 2) {
        int64_t iterations = INT64_C(1) << (maxdepth - depth + mindepth);
        int64_t sum = 0;
        for (int64_t i = 0; i < iterations; i++) {
            sum += mx_kernel_tree_once(1, depth) + mx_kernel_tree_once(-1, depth);
        }
        printf("%" PRId64 "\t%" PRId64 "\n", depth, sum);
    }
    printf("longlived\t%" PRId64 "\n", mx_kernel_tree_check(longlived));
    mx_kernel_tree_free(longlived);
}

int64_t mx_kernel_counter_inc(mx_kernel_counter_t *c, int64_t by) {
    c->n += by;
    return c->n;
}

void mx_kernel_upvalues(void) {
    mx_kernel_counter_t *incs[16];
    for (int64_t i = 1; i <= 16; i++) {
        incs[i - 1] = mx_kernel_alloc(sizeof(mx_kernel_counter_t));
        *incs[i - 1] = (mx_kernel_counter_t) { .inc = mx_kernel_counter_inc, .n = i };
    }
    int64_t shared = 0;
    int64_t total = 0;
    int64_t rounds = mx_kernel_opaque(24000000);
    for (int64_t i = 1; i <= rounds; i++) {
        int64_t slot = i % 16 + 1;
        mx_kernel_counter_t *c = incs[slot - 1];
        total += c->inc(c, i % 3);
        shared += slot;
        if (i % 1024 == 0) {
            total += c->n;
        }
    }
    printf("%" PRId64 "\t%" PRId64 "\n", total, shared);
    for (size_t i = 0; i < 16; i++) {
        free(incs[i]);
    }
}

int64_t mx_kernel_rng_next(mx_kernel_rng_t *rng) {
    rng->x = rng->x * 16807 % 2147483647;
    return rng->x;
}

int64_t mx_kernel_rng_below(mx_kernel_rng_t *rng, int64_t n) {
    return mx_kernel_rng_next(rng) % n;
}

double mx_kernel_rng_unit(mx_kernel_rng_t *rng) {
    return (double)mx_kernel_rng_next(rng) / 2147483647.0;
}

mx_kernel_limbs_t mx_kernel_limbs_mul(mx_kernel_limbs_t a, mx_kernel_limbs_t b) {
    size_t len = a.len + b.len;
    uint32_t *restrict r = mx_kernel_alloc(sizeof(uint32_t) * len);
    memset(r, 0, sizeof(uint32_t) * len);
    for (size_t i = 0; i < a.len; i++) {
        uint64_t limb = a.ptr[i];
        uint64_t carry = 0;
        for (size_t j = 0; j < b.len; j++) {
            uint64_t acc = limb * b.ptr[j] + r[i + j] + carry;
            carry = acc / MX_KERNEL_LIMB_BASE;
            r[i + j] = (uint32_t)(acc % MX_KERNEL_LIMB_BASE);
        }
        r[i + b.len] = (uint32_t)carry;
    }
    if (r[len - 1] == 0) {
        len -= 1;
    }
    return (mx_kernel_limbs_t) { .ptr = r, .len = len };
}

void mx_kernel_bignum(void) {
    mx_kernel_limbs_t n = (mx_kernel_limbs_t) { .ptr = mx_kernel_alloc(sizeof(uint32_t)), .len = 1 };
    n.ptr[0] = (uint32_t)mx_kernel_opaque(3);
    int64_t rounds = mx_kernel_opaque(19);
    for (int64_t i = 0; i < rounds; i++) {
        mx_kernel_limbs_t next = mx_kernel_limbs_mul(n, n);
        free(n.ptr);
        n = next;
    }
    int64_t digits = 0;
    for (size_t i = 0; i < n.len; i++) {
        for (uint32_t limb = n.ptr[i]; limb > 0; limb /= 10) {
            digits += limb % 10;
        }
    }
    printf("%zu\t%" PRId64 "\t%" PRIu32 "\t%" PRIu32 "\n", n.len, digits, n.ptr[n.len - 1], n.ptr[0]);
    free(n.ptr);
}

int64_t mx_kernel_program_run(const mx_kernel_ins_t *code, int64_t *r) {
    const mx_kernel_ins_t *pc = code;
    int64_t count = 0;
    while (true) {
        mx_kernel_ins_t ins = *pc;
        pc += 1;
        count += 1;
        switch (ins.op) {
            case MX_KERNEL_OP_ADDI: {
                r[ins.a] = r[ins.b] + ins.c;
                break;
            }
            case MX_KERNEL_OP_JZ: {
                if (r[ins.a] == 0) {
                    pc = code + ins.c;
                }
                break;
            }
            case MX_KERNEL_OP_ANDI: {
                r[ins.a] = r[ins.b] & ins.c;
                break;
            }
            case MX_KERNEL_OP_JMP: {
                pc = code + ins.c;
                break;
            }
            case MX_KERNEL_OP_SHRI: {
                r[ins.a] = (int64_t)((uint64_t)r[ins.b] >> ins.c);
                break;
            }
            case MX_KERNEL_OP_MULI: {
                r[ins.a] = r[ins.b] * ins.c;
                break;
            }
            case MX_KERNEL_OP_ADD: {
                r[ins.a] = r[ins.b] + r[ins.c];
                break;
            }
            case MX_KERNEL_OP_MOVE: {
                r[ins.a] = r[ins.b];
                break;
            }
            case MX_KERNEL_OP_LOADK: {
                r[ins.a] = ins.c;
                break;
            }
            case MX_KERNEL_OP_JGE: {
                if (r[ins.a] >= r[ins.b]) {
                    pc = code + ins.c;
                }
                break;
            }
            default: {
                return count;
            }
        }
    }
}

void mx_kernel_bytecode(void) {
    int64_t regs[MX_KERNEL_REGS] = { [2] = mx_kernel_opaque(200000) };
    int64_t count = mx_kernel_program_run(mx_kernel_program, regs);
    printf("%" PRId64 "\t%" PRId64 "\t%" PRId64 "\n", count, regs[3], regs[6]);
}

void mx_kernel_heap_push(uint64_t *heap, size_t size, uint64_t item) {
    size_t at = size;
    while (at > 1 && heap[at / 2] > item) {
        heap[at] = heap[at / 2];
        at /= 2;
    }
    heap[at] = item;
}

void mx_kernel_heap_sink(uint64_t *heap, size_t size, uint64_t item) {
    size_t at = 1;
    while (at * 2 <= size) {
        size_t child = at * 2;
        if (child < size && heap[child + 1] < heap[child]) {
            child += 1;
        }
        if (item <= heap[child]) {
            break;
        }
        heap[at] = heap[child];
        at = child;
    }
    heap[at] = item;
}

void mx_kernel_graph_walk(const mx_kernel_graph_t *graph, uint32_t *dist, uint64_t *heap, uint32_t source) {
    for (uint32_t i = 0; i < graph->len; i++) {
        dist[i] = UINT32_MAX;
    }
    dist[source] = 0;
    heap[1] = source;
    size_t size = 1;
    while (size > 0) {
        uint64_t item = heap[1];
        size -= 1;
        if (size > 0) {
            mx_kernel_heap_sink(heap, size, heap[size + 1]);
        }
        uint32_t node = (uint32_t)item;
        uint32_t d = (uint32_t)(item >> 32);
        if (d == dist[node]) {
            for (uint32_t e = graph->first[node]; e < graph->first[node + 1]; e++) {
                mx_kernel_edge_t edge = graph->edges[e];
                uint32_t far = d + edge.cost;
                if (far < dist[edge.to]) {
                    dist[edge.to] = far;
                    size += 1;
                    mx_kernel_heap_push(heap, size, (uint64_t)far << 32 | edge.to);
                }
            }
        }
    }
}

void mx_kernel_dijkstra(void) {
    mx_kernel_rng_t rng = (mx_kernel_rng_t) { .x = 12345 };
    uint32_t n = (uint32_t)mx_kernel_opaque(40000);
    size_t cap = (size_t)n * 7;
    mx_kernel_graph_t graph = (mx_kernel_graph_t) { .first = mx_kernel_alloc(sizeof(uint32_t) * ((size_t)n + 1)), .edges = mx_kernel_alloc(sizeof(mx_kernel_edge_t) * cap), .len = n };
    uint32_t m = 0;
    for (uint32_t i = 0; i < n; i++) {
        graph.first[i] = m;
        graph.edges[m] = (mx_kernel_edge_t) { .to = (i + 1) % n, .cost = 1 + (uint32_t)mx_kernel_rng_below(&rng, 1000) };
        m += 1;
        int64_t extra = 1 + mx_kernel_rng_below(&rng, 6);
        for (int64_t j = 0; j < extra; j++) {
            uint32_t to = (uint32_t)mx_kernel_rng_below(&rng, n);
            uint32_t cost = 1 + (uint32_t)mx_kernel_rng_below(&rng, 1000);
            graph.edges[m] = (mx_kernel_edge_t) { .to = to, .cost = cost };
            m += 1;
        }
    }
    graph.first[n] = m;
    uint32_t *dist = mx_kernel_alloc(sizeof(uint32_t) * n);
    uint64_t *heap = mx_kernel_alloc(sizeof(uint64_t) * (cap + 2));
    int64_t total = 0;
    uint32_t furthest = 0;
    int64_t rounds = mx_kernel_opaque(60);
    for (int64_t round = 0; round < rounds; round++) {
        mx_kernel_graph_walk(&graph, dist, heap, (uint32_t)mx_kernel_rng_below(&rng, n));
        for (uint32_t i = 0; i < n; i++) {
            total += dist[i];
            if (dist[i] > furthest) {
                furthest = dist[i];
            }
        }
    }
    printf("%" PRIu32 "\t%" PRId64 "\t%" PRIu32 "\n", m, total, furthest);
    free(graph.first);
    free(graph.edges);
    free(dist);
    free(heap);
}

int32_t mx_kernel_seq_distance(mx_kernel_seq_t a, mx_kernel_seq_t b, int32_t *row) {
    for (size_t j = 0; j < b.len; j++) {
        row[j] = (int32_t)j + 1;
    }
    for (size_t i = 0; i < a.len; i++) {
        uint8_t ca = a.ptr[i];
        int32_t diag = (int32_t)i;
        int32_t left = (int32_t)i + 1;
        for (size_t j = 0; j < b.len; j++) {
            int32_t up = row[j];
            int32_t cost = diag;
            if (ca != b.ptr[j]) {
                if (up < cost) {
                    cost = up;
                }
                if (left < cost) {
                    cost = left;
                }
                cost += 1;
            }
            row[j] = cost;
            diag = up;
            left = cost;
        }
    }
    return row[b.len - 1];
}

void mx_kernel_edit_dist(void) {
    mx_kernel_rng_t rng = (mx_kernel_rng_t) { .x = 12345 };
    mx_kernel_seq_t seqs[MX_KERNEL_SEQS];
    int64_t shortest = mx_kernel_opaque(1400);
    for (size_t i = 0; i < MX_KERNEL_SEQS; i++) {
        size_t len = (size_t)(shortest + mx_kernel_rng_below(&rng, 200));
        seqs[i] = (mx_kernel_seq_t) { .ptr = mx_kernel_alloc(len), .len = len };
        for (size_t j = 0; j < len; j++) {
            seqs[i].ptr[j] = (uint8_t)"ACGT"[mx_kernel_rng_below(&rng, 4)];
        }
    }
    int32_t *row = mx_kernel_alloc(sizeof(int32_t) * (size_t)(shortest + 200));
    int64_t total = 0;
    int32_t least = INT32_MAX;
    for (size_t i = 0; i < MX_KERNEL_SEQS; i++) {
        for (size_t j = i + 1; j < MX_KERNEL_SEQS; j++) {
            int32_t d = mx_kernel_seq_distance(seqs[i], seqs[j], row);
            total += d;
            if (d < least) {
                least = d;
            }
        }
    }
    printf("%" PRId64 "\t%" PRId32 "\n", total, least);
    for (size_t i = 0; i < MX_KERNEL_SEQS; i++) {
        free(seqs[i].ptr);
    }
    free(row);
}

void mx_kernel_fft_run(double *restrict re, double *restrict im, size_t n, const double *cos_of, const double *sin_of) {
    size_t j = 0;
    for (size_t i = 0; i < n - 1; i++) {
        if (i < j) {
            double tr = re[i];
            re[i] = re[j];
            re[j] = tr;
            double ti = im[i];
            im[i] = im[j];
            im[j] = ti;
        }
        size_t bit = n >> 1;
        while ((j & bit) != 0) {
            j ^= bit;
            bit >>= 1;
        }
        j |= bit;
    }
    for (size_t half = 1; half < n; half *= 2) {
        size_t step = n / (half * 2);
        for (size_t start = 0; start < n; start += half * 2) {
            for (size_t i = 0; i < half; i++) {
                size_t a = start + i;
                size_t b = a + half;
                double wr = cos_of[i * step];
                double wi = sin_of[i * step];
                double tr = re[b] * wr - im[b] * wi;
                double ti = re[b] * wi + im[b] * wr;
                double ar = re[a];
                double ai = im[a];
                re[a] = ar + tr;
                im[a] = ai + ti;
                re[b] = ar - tr;
                im[b] = ai - ti;
            }
        }
    }
}

void mx_kernel_fft(void) {
    size_t n = (size_t)mx_kernel_opaque(32768);
    double *cos_of = mx_kernel_alloc(sizeof(double) * (n / 2));
    double *sin_of = mx_kernel_alloc(sizeof(double) * (n / 2));
    double *nis_of = mx_kernel_alloc(sizeof(double) * (n / 2));
    for (size_t i = 0; i < n / 2; i++) {
        double angle = 2.0 * M_PI * (double)i / (double)n;
        cos_of[i] = cos(angle);
        sin_of[i] = -sin(angle);
        nis_of[i] = sin(angle);
    }
    mx_kernel_rng_t rng = (mx_kernel_rng_t) { .x = 12345 };
    double *re = mx_kernel_alloc(sizeof(double) * n);
    double *im = mx_kernel_alloc(sizeof(double) * n);
    for (size_t i = 0; i < n; i++) {
        re[i] = mx_kernel_rng_unit(&rng) - 0.5;
        im[i] = 0.0;
    }
    double total = 0.0;
    size_t rounds = (size_t)mx_kernel_opaque(150);
    for (size_t round = 1; round <= rounds; round++) {
        mx_kernel_fft_run(re, im, n, cos_of, sin_of);
        total = total + re[round] * re[round] + im[round] * im[round];
        double scale = 1.0 / (double)n;
        for (size_t i = 0; i < n; i++) {
            re[i] *= scale;
            im[i] *= scale;
        }
        mx_kernel_fft_run(re, im, n, cos_of, nis_of);
        total += re[round - 1];
    }
    printf("%.6f %.6f\n", total, re[n - 1]);
    free(cos_of);
    free(sin_of);
    free(nis_of);
    free(re);
    free(im);
}

bool mx_kernel_is_digit(char c) {
    return c >= '0' && c <= '9';
}

bool mx_kernel_is_lower(char c) {
    return c >= 'a' && c <= 'z';
}

mx_kernel_json_t mx_kernel_json_run(const char *text, size_t len, uint32_t hash) {
    mx_kernel_json_t got = (mx_kernel_json_t) { .hash = hash };
    int64_t depth = 0;
    const char *at = text;
    const char *end = text + len;
    while (at < end) {
        char c = *at;
        at += 1;
        switch (c) {
            case '"': {
                got.strings += 1;
                while (*at != '"') {
                    if (*at == '\\') {
                        at += 1;
                    }
                    got.hash = got.hash * 31 + (uint8_t)*at;
                    at += 1;
                }
                at += 1;
                break;
            }
            case ',':
            case ':': {
                got.marks += 1;
                break;
            }
            case '{':
            case '[': {
                depth += 1;
                if (depth > got.deepest) {
                    got.deepest = depth;
                }
                break;
            }
            case '}':
            case ']': {
                depth -= 1;
                break;
            }
            default: {
                if (c == '-' || mx_kernel_is_digit(c)) {
                    int64_t value = 0;
                    if (c != '-') {
                        value = c - '0';
                    }
                    while (mx_kernel_is_digit(*at)) {
                        value = value * 10 + (*at - '0');
                        at += 1;
                    }
                    if (*at == '.') {
                        at += 1;
                        while (mx_kernel_is_digit(*at)) {
                            value = value * 10 + (*at - '0');
                            got.places += 1;
                            at += 1;
                        }
                    }
                    if (c == '-') {
                        value = -value;
                    }
                    got.sum += value;
                } else if (mx_kernel_is_lower(c)) {
                    if (c == 't') {
                        got.trues += 1;
                    }
                    while (mx_kernel_is_lower(*at)) {
                        at += 1;
                    }
                }
                break;
            }
        }
    }
    return got;
}

void mx_kernel_json_scan(void) {
    mx_kernel_rng_t rng = (mx_kernel_rng_t) { .x = 12345 };
    int64_t rows = mx_kernel_opaque(10000);
    char *text = mx_kernel_alloc((size_t)rows * MX_KERNEL_JSON_ROW_MAX + 3);
    size_t len = 1;
    text[0] = '[';
    for (int64_t i = 1; i <= rows; i++) {
        const char *flag = "false";
        if (mx_kernel_rng_below(&rng, 2) == 1) {
            flag = "true";
        }
        const char *sep = ",\n";
        if (i == rows) {
            sep = "]\n";
        }
        uint32_t user = (uint32_t)mx_kernel_rng_below(&rng, 1000000);
        uint32_t tag1 = (uint32_t)mx_kernel_rng_below(&rng, 65536);
        uint32_t tag2 = (uint32_t)mx_kernel_rng_below(&rng, 65536);
        int64_t whole = mx_kernel_rng_below(&rng, 1000);
        int64_t part = mx_kernel_rng_below(&rng, 100);
        int64_t delta = mx_kernel_rng_below(&rng, 1000);
        len += (size_t)snprintf(text + len, MX_KERNEL_JSON_ROW_MAX, "{\"id\": %" PRId64 ", \"name\": \"user \\\"%" PRIx32 "\\\"\", \"tags\": [\"%" PRIx32 "\", \"%" PRIx32 "\"], \"score\": %" PRId64 ".%02" PRId64 ", \"delta\": -%" PRId64 ", \"ok\": %s, \"ref\": null}%s", i, user, tag1, tag2, whole, part, delta, flag, sep);
    }
    uint32_t hash = 0;
    int64_t total = 0;
    int64_t rounds = mx_kernel_opaque(150);
    for (int64_t round = 0; round < rounds; round++) {
        mx_kernel_json_t got = mx_kernel_json_run(text, len, hash);
        hash = got.hash;
        total += got.deepest + got.marks + got.strings + got.trues + got.sum + got.places;
    }
    printf("%zu\t%" PRIu32 "\t%" PRId64 "\n", len, hash, total);
    free(text);
}

size_t mx_kernel_lz_literals(uint8_t *out, size_t o, const uint8_t *src, size_t from, size_t to) {
    while (from < to) {
        size_t count = to - from;
        if (count > 128) {
            count = 128;
        }
        out[o] = (uint8_t)(count - 1);
        memcpy(out + o + 1, src + from, count);
        o += count + 1;
        from += count;
    }
    return o;
}

uint32_t mx_kernel_lz_load(const uint8_t *src) {
    uint32_t v;
    memcpy(&v, src, sizeof(v));
    return v;
}

size_t mx_kernel_lz_compress(const uint8_t *src, size_t n, uint8_t *out, uint32_t *head) {
    memset(head, 0, sizeof(uint32_t) * MX_KERNEL_LZ_SLOTS);
    size_t o = 0;
    size_t at = 0;
    size_t lit = 0;
    while (at + 4 <= n) {
        uint32_t v = mx_kernel_lz_load(src + at);
        uint32_t slot = v * 16807 >> 15 & 0xffff;
        size_t from = head[slot];
        head[slot] = (uint32_t)at + 1;
        if (from > 0 && at + 1 - from < 65536 && mx_kernel_lz_load(src + from - 1) == v) {
            size_t back = at + 1 - from;
            size_t len = 4;
            while (len < 131 && at + len < n && src[at + len - back] == src[at + len]) {
                len += 1;
            }
            o = mx_kernel_lz_literals(out, o, src, lit, at);
            out[o] = (uint8_t)(len + 124);
            out[o + 1] = (uint8_t)back;
            out[o + 2] = (uint8_t)(back >> 8);
            o += 3;
            at += len;
            lit = at;
        } else {
            at += 1;
        }
    }
    return mx_kernel_lz_literals(out, o, src, lit, n);
}

size_t mx_kernel_lz_expand(const uint8_t *src, size_t n, uint8_t *out) {
    size_t o = 0;
    size_t at = 0;
    while (at < n) {
        size_t c = src[at];
        if (c < 128) {
            memcpy(out + o, src + at + 1, c + 1);
            o += c + 1;
            at += c + 2;
        } else {
            size_t back = (size_t)src[at + 1] | (size_t)src[at + 2] << 8;
            size_t end = o + c - 124;
            while (o < end) {
                out[o] = out[o - back];
                o += 1;
            }
            at += 3;
        }
    }
    return o;
}

void mx_kernel_lz(void) {
    mx_kernel_rng_t rng = (mx_kernel_rng_t) { .x = 12345 };
    mx_kernel_word_t words[MX_KERNEL_LZ_WORDS];
    for (size_t i = 0; i < MX_KERNEL_LZ_WORDS; i++) {
        uint8_t len = (uint8_t)(2 + mx_kernel_rng_below(&rng, 8));
        for (uint8_t j = 0; j < len; j++) {
            words[i].text[j] = (uint8_t)(97 + mx_kernel_rng_below(&rng, 26));
        }
        words[i].text[len] = 32;
        words[i].len = len + 1;
    }
    size_t least = (size_t)mx_kernel_opaque(1000000);
    size_t cap = least + MX_KERNEL_LZ_WORD_MAX;
    uint8_t *text = mx_kernel_alloc(cap);
    size_t n = 0;
    while (n < least) {
        int64_t pick = mx_kernel_rng_below(&rng, MX_KERNEL_LZ_WORDS);
        pick = pick * mx_kernel_rng_below(&rng, MX_KERNEL_LZ_WORDS) / MX_KERNEL_LZ_WORDS;
        memcpy(text + n, words[pick].text, words[pick].len);
        n += words[pick].len;
    }
    uint8_t *packed = mx_kernel_alloc(cap + cap / 128 + 16);
    uint8_t *back = mx_kernel_alloc(cap);
    uint32_t *head = mx_kernel_alloc(sizeof(uint32_t) * MX_KERNEL_LZ_SLOTS);
    size_t size = 0;
    uint32_t sum = 0;
    size_t rounds = (size_t)mx_kernel_opaque(40);
    for (size_t round = 1; round <= rounds; round++) {
        text[round * 7919 - 1] = (uint8_t)(65 + round);
        size_t len = mx_kernel_lz_compress(text, n, packed, head);
        size += len;
        size_t got = mx_kernel_lz_expand(packed, len, back);
        for (size_t i = 0; i < got; i++) {
            sum = sum * 31 + back[i];
        }
    }
    printf("%zu\t%zu\t%" PRIu32 "\n", n, size, sum);
    free(text);
    free(packed);
    free(back);
    free(head);
}

double *mx_kernel_matrix(mx_kernel_rng_t *rng, size_t n) {
    double *m = mx_kernel_alloc(sizeof(double) * n * n);
    for (size_t i = 0; i < n * n; i++) {
        m[i] = mx_kernel_rng_unit(rng);
    }
    return m;
}

void mx_kernel_matmul_run(const double *restrict a, const double *restrict b, double *restrict c, size_t n) {
    memset(c, 0, sizeof(double) * n * n);
    for (size_t i = 0; i < n; i++) {
        for (size_t k = 0; k < n; k++) {
            double aik = a[i * n + k];
            for (size_t j = 0; j < n; j++) {
                c[i * n + j] += aik * b[k * n + j];
            }
        }
    }
}

void mx_kernel_matmul(void) {
    mx_kernel_rng_t rng = (mx_kernel_rng_t) { .x = 12345 };
    size_t n = (size_t)mx_kernel_opaque(720);
    double *a = mx_kernel_matrix(&rng, n);
    double *b = mx_kernel_matrix(&rng, n);
    double *c = mx_kernel_alloc(sizeof(double) * n * n);
    mx_kernel_matmul_run(a, b, c, n);
    double trace = 0.0;
    double sum = 0.0;
    for (size_t i = 0; i < n; i++) {
        trace += c[i * n + i];
        for (size_t j = 0; j < n; j++) {
            sum += c[i * n + j];
        }
    }
    printf("%.3f %.3f\n", trace, sum);
    free(a);
    free(b);
    free(c);
}

void mx_kernel_bodies_advance(mx_kernel_body_t *bodies, size_t n, double dt) {
    for (size_t i = 0; i < n; i++) {
        mx_kernel_body_t a = bodies[i];
        for (size_t j = i + 1; j < n; j++) {
            mx_kernel_body_t *b = &bodies[j];
            double dx = a.x - b->x;
            double dy = a.y - b->y;
            double dz = a.z - b->z;
            double d2 = dx * dx + dy * dy + dz * dz + 0.01;
            double mag = dt / (d2 * sqrt(d2));
            double bm = b->mass * mag;
            a.vx -= dx * bm;
            a.vy -= dy * bm;
            a.vz -= dz * bm;
            double am = a.mass * mag;
            b->vx += dx * am;
            b->vy += dy * am;
            b->vz += dz * am;
        }
        a.x += dt * a.vx;
        a.y += dt * a.vy;
        a.z += dt * a.vz;
        bodies[i] = a;
    }
}

double mx_kernel_bodies_energy(const mx_kernel_body_t *bodies, size_t n) {
    double e = 0.0;
    for (size_t i = 0; i < n; i++) {
        const mx_kernel_body_t *a = &bodies[i];
        e += 0.5 * a->mass * (a->vx * a->vx + a->vy * a->vy + a->vz * a->vz);
        for (size_t j = i + 1; j < n; j++) {
            const mx_kernel_body_t *b = &bodies[j];
            double dx = a->x - b->x;
            double dy = a->y - b->y;
            double dz = a->z - b->z;
            e -= a->mass * b->mass / sqrt(dx * dx + dy * dy + dz * dz + 0.01);
        }
    }
    return e;
}

void mx_kernel_nbody(void) {
    mx_kernel_rng_t rng = (mx_kernel_rng_t) { .x = 12345 };
    size_t n = (size_t)mx_kernel_opaque(5);
    mx_kernel_body_t *bodies = mx_kernel_alloc(sizeof(mx_kernel_body_t) * n);
    for (size_t i = 0; i < n; i++) {
        mx_kernel_body_t *b = &bodies[i];
        b->x = mx_kernel_rng_unit(&rng) * 10.0 - 5.0;
        b->y = mx_kernel_rng_unit(&rng) * 10.0 - 5.0;
        b->z = mx_kernel_rng_unit(&rng) * 10.0 - 5.0;
        b->vx = mx_kernel_rng_unit(&rng) - 0.5;
        b->vy = mx_kernel_rng_unit(&rng) - 0.5;
        b->vz = mx_kernel_rng_unit(&rng) - 0.5;
        b->mass = mx_kernel_rng_unit(&rng) + 0.1;
    }
    printf("%.6f\n", mx_kernel_bodies_energy(bodies, n));
    int64_t steps = mx_kernel_opaque(4000000);
    for (int64_t i = 0; i < steps; i++) {
        mx_kernel_bodies_advance(bodies, n, 0.001);
    }
    printf("%.6f\n", mx_kernel_bodies_energy(bodies, n));
    free(bodies);
}

void mx_kernel_radix_run(uint32_t *keys, uint32_t *spare, size_t n) {
    for (uint32_t shift = 0; shift < 32; shift += 8) {
        uint32_t count[MX_KERNEL_RADIX] = {};
        for (size_t i = 0; i < n; i++) {
            count[keys[i] >> shift & 0xff] += 1;
        }
        uint32_t at = 0;
        for (size_t b = 0; b < MX_KERNEL_RADIX; b++) {
            uint32_t size = count[b];
            count[b] = at;
            at += size;
        }
        for (size_t i = 0; i < n; i++) {
            uint32_t key = keys[i];
            uint32_t b = key >> shift & 0xff;
            spare[count[b]] = key;
            count[b] += 1;
        }
        uint32_t *sorted = spare;
        spare = keys;
        keys = sorted;
    }
}

void mx_kernel_radix_sort(void) {
    mx_kernel_rng_t rng = (mx_kernel_rng_t) { .x = 12345 };
    size_t n = (size_t)mx_kernel_opaque(1000000);
    uint32_t *keys = mx_kernel_alloc(sizeof(uint32_t) * n);
    uint32_t *spare = mx_kernel_alloc(sizeof(uint32_t) * n);
    uint32_t sum = 0;
    int64_t drops = 0;
    int64_t rounds = mx_kernel_opaque(20);
    for (int64_t round = 0; round < rounds; round++) {
        for (size_t i = 0; i < n; i++) {
            keys[i] = (uint32_t)mx_kernel_rng_next(&rng);
        }
        mx_kernel_radix_run(keys, spare, n);
        uint32_t last = 0;
        for (size_t i = 0; i < n; i++) {
            if (keys[i] < last) {
                drops += 1;
            }
            sum = sum * 31 + keys[i];
            last = keys[i];
        }
    }
    printf("%" PRIu32 "\t%" PRId64 "\n", sum, drops);
    free(keys);
    free(spare);
}

bool mx_kernel_is_prime(int64_t n) {
    for (int64_t d = 2; d < n; d++) {
        if (n % d == 0) {
            return false;
        }
    }
    return true;
}

mx_kernel_sha_t mx_kernel_sha_new(void) {
    mx_kernel_sha_t sha;
    size_t len = 0;
    for (int64_t p = 2; len < MX_KERNEL_SHA_ROUNDS; p++) {
        if (mx_kernel_is_prime(p)) {
            sha.k[len] = (uint32_t)(fmod(pow((double)p, 1.0 / 3.0), 1.0) * 4294967296.0);
            if (len < MX_KERNEL_SHA_STATE) {
                sha.init[len] = (uint32_t)(fmod(sqrt((double)p), 1.0) * 4294967296.0);
            }
            len += 1;
        }
    }
    return sha;
}

uint32_t mx_kernel_rotr(uint32_t x, uint32_t n) {
    return x >> n | x << (32 - n);
}

void mx_kernel_sha_blocks(const mx_kernel_sha_t *sha, uint32_t *state, const uint8_t *msg, size_t nblocks) {
    uint32_t w[MX_KERNEL_SHA_ROUNDS];
    for (size_t block = 0; block < nblocks; block++) {
        for (size_t i = 0; i < 16; i++) {
            const uint8_t *in = msg + block * MX_KERNEL_SHA_BLOCK + i * 4;
            w[i] = (uint32_t)in[0] << 24 | (uint32_t)in[1] << 16 | (uint32_t)in[2] << 8 | (uint32_t)in[3];
        }
        for (size_t i = 16; i < MX_KERNEL_SHA_ROUNDS; i++) {
            uint32_t s0 = mx_kernel_rotr(w[i - 15], 7) ^ mx_kernel_rotr(w[i - 15], 18) ^ w[i - 15] >> 3;
            uint32_t s1 = mx_kernel_rotr(w[i - 2], 17) ^ mx_kernel_rotr(w[i - 2], 19) ^ w[i - 2] >> 10;
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = state[0];
        uint32_t b = state[1];
        uint32_t c = state[2];
        uint32_t d = state[3];
        uint32_t e = state[4];
        uint32_t f = state[5];
        uint32_t g = state[6];
        uint32_t h = state[7];
        for (size_t i = 0; i < MX_KERNEL_SHA_ROUNDS; i++) {
            uint32_t s1 = mx_kernel_rotr(e, 6) ^ mx_kernel_rotr(e, 11) ^ mx_kernel_rotr(e, 25);
            uint32_t t1 = h + s1 + ((e & f) ^ (~e & g)) + sha->k[i] + w[i];
            uint32_t s0 = mx_kernel_rotr(a, 2) ^ mx_kernel_rotr(a, 13) ^ mx_kernel_rotr(a, 22);
            uint32_t t2 = s0 + ((a & b) ^ (a & c) ^ (b & c));
            h = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }
        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
        state[4] += e;
        state[5] += f;
        state[6] += g;
        state[7] += h;
    }
}

void mx_kernel_sha_digest(const mx_kernel_sha_t *sha, const uint8_t *msg, size_t len, char *digest) {
    uint32_t state[MX_KERNEL_SHA_STATE];
    memcpy(state, sha->init, sizeof(state));
    size_t nblocks = len / MX_KERNEL_SHA_BLOCK;
    size_t rest = len % MX_KERNEL_SHA_BLOCK;
    mx_kernel_sha_blocks(sha, state, msg, nblocks);
    uint8_t tail[MX_KERNEL_SHA_BLOCK * 2] = {};
    memcpy(tail, msg + nblocks * MX_KERNEL_SHA_BLOCK, rest);
    tail[rest] = 0x80;
    size_t ntail = (rest + 9 + MX_KERNEL_SHA_BLOCK - 1) / MX_KERNEL_SHA_BLOCK;
    for (size_t i = 0; i < 8; i++) {
        tail[ntail * MX_KERNEL_SHA_BLOCK - 1 - i] = (uint8_t)((uint64_t)len * 8 >> (i * 8));
    }
    mx_kernel_sha_blocks(sha, state, tail, ntail);
    for (size_t i = 0; i < MX_KERNEL_SHA_STATE; i++) {
        snprintf(digest + i * 8, 9, "%08" PRIx32, state[i]);
    }
}

void mx_kernel_sha256(void) {
    mx_kernel_sha_t sha = mx_kernel_sha_new();
    mx_kernel_rng_t rng = (mx_kernel_rng_t) { .x = 12345 };
    char digest[MX_KERNEL_SHA_DIGEST + 1];
    mx_kernel_sha_digest(&sha, (const uint8_t *)"abc", 3, digest);
    printf("%s\n", digest);
    size_t len = (size_t)mx_kernel_opaque(1000000);
    uint8_t *msg = mx_kernel_alloc(MX_KERNEL_SHA_DIGEST + len);
    for (size_t i = 0; i < len; i++) {
        msg[MX_KERNEL_SHA_DIGEST + i] = (uint8_t)mx_kernel_rng_next(&rng);
    }
    memset(digest, '0', MX_KERNEL_SHA_DIGEST);
    int64_t rounds = mx_kernel_opaque(60);
    for (int64_t round = 0; round < rounds; round++) {
        memcpy(msg, digest, MX_KERNEL_SHA_DIGEST);
        mx_kernel_sha_digest(&sha, msg, MX_KERNEL_SHA_DIGEST + len, digest);
    }
    printf("%s\n", digest);
    free(msg);
}

int64_t mx_kernel_sobel_run(const uint8_t *restrict src, uint8_t *restrict dst, size_t w, size_t h, int32_t limit) {
    int32_t edges = 0;
    for (size_t y = 1; y < h - 1; y++) {
        const uint8_t *above = src + (y - 1) * w;
        const uint8_t *row = src + y * w;
        const uint8_t *below = src + (y + 1) * w;
        uint8_t *out = dst + y * w;
        for (size_t x = 1; x < w - 1; x++) {
            int32_t gx = above[x + 1] + 2 * row[x + 1] + below[x + 1] - above[x - 1] - 2 * row[x - 1] - below[x - 1];
            int32_t gy = below[x - 1] + 2 * below[x] + below[x + 1] - above[x - 1] - 2 * above[x] - above[x + 1];
            int32_t mag = abs(gx) + abs(gy);
            if (mag > 255) {
                mag = 255;
            }
            if (mag > limit) {
                edges += 1;
            }
            out[x] = (uint8_t)mag;
        }
    }
    return edges;
}

void mx_kernel_sobel(void) {
    mx_kernel_rng_t rng = (mx_kernel_rng_t) { .x = 12345 };
    size_t w = (size_t)mx_kernel_opaque(1024);
    size_t h = (size_t)mx_kernel_opaque(1024);
    uint8_t *src = mx_kernel_alloc(w * h);
    uint8_t *dst = mx_kernel_alloc(w * h);
    for (size_t i = 0; i < w * h; i++) {
        src[i] = (uint8_t)((int64_t)((i % w) ^ (i / w)) / 4 + mx_kernel_rng_below(&rng, 32));
        dst[i] = 0;
    }
    int64_t edges = 0;
    size_t rounds = (size_t)mx_kernel_opaque(80);
    for (size_t round = 1; round <= rounds; round++) {
        edges += mx_kernel_sobel_run(src, dst, w, h, (int32_t)round * 3);
        src[round * 7919 - 1] = dst[round * 7907 - 1];
    }
    int64_t sum = 0;
    for (size_t i = 0; i < w * h; i++) {
        sum += dst[i];
    }
    printf("%" PRId64 "\t%" PRId64 "\n", edges, sum);
    free(src);
    free(dst);
}

mx_kernel_vec3_t mx_kernel_vec3_add(mx_kernel_vec3_t a, mx_kernel_vec3_t b) {
    return (mx_kernel_vec3_t) { .x = a.x + b.x, .y = a.y + b.y, .z = a.z + b.z };
}

mx_kernel_vec3_t mx_kernel_vec3_sub(mx_kernel_vec3_t a, mx_kernel_vec3_t b) {
    return (mx_kernel_vec3_t) { .x = a.x - b.x, .y = a.y - b.y, .z = a.z - b.z };
}

mx_kernel_vec3_t mx_kernel_vec3_scale(mx_kernel_vec3_t a, double k) {
    return (mx_kernel_vec3_t) { .x = a.x * k, .y = a.y * k, .z = a.z * k };
}

double mx_kernel_vec3_dot(mx_kernel_vec3_t a, mx_kernel_vec3_t b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

mx_kernel_vec3_t mx_kernel_vec3_unit(mx_kernel_vec3_t a) {
    return mx_kernel_vec3_scale(a, 1.0 / sqrt(mx_kernel_vec3_dot(a, a)));
}

double mx_kernel_sphere_hit(const mx_kernel_sphere_t *sphere, mx_kernel_vec3_t from, mx_kernel_vec3_t dir) {
    mx_kernel_vec3_t to = mx_kernel_vec3_sub(sphere->center, from);
    double along = mx_kernel_vec3_dot(to, dir);
    double gap = sphere->radius * sphere->radius - (mx_kernel_vec3_dot(to, to) - along * along);
    if (gap < 0.0) {
        return HUGE_VAL;
    } else {
        double half = sqrt(gap);
        if (along - half > 0.001) {
            return along - half;
        } else if (along + half > 0.001) {
            return along + half;
        } else {
            return HUGE_VAL;
        }
    }
}

mx_kernel_hit_t mx_kernel_scene_nearest(const mx_kernel_scene_t *scene, mx_kernel_vec3_t from, mx_kernel_vec3_t dir) {
    mx_kernel_hit_t best = (mx_kernel_hit_t) { .t = HUGE_VAL };
    for (size_t i = 0; i < scene->len; i++) {
        double t = mx_kernel_sphere_hit(&scene->spheres[i], from, dir);
        if (t < best.t) {
            best = (mx_kernel_hit_t) { .sphere = &scene->spheres[i], .t = t };
        }
    }
    return best;
}

mx_kernel_vec3_t mx_kernel_scene_trace(const mx_kernel_scene_t *scene, mx_kernel_vec3_t from, mx_kernel_vec3_t dir, int64_t depth) {
    mx_kernel_hit_t hit = mx_kernel_scene_nearest(scene, from, dir);
    if (hit.sphere == NULL) {
        double k = 0.5 * (dir.y + 1.0);
        return (mx_kernel_vec3_t) { .x = 1.0 - 0.5 * k, .y = 1.0 - 0.3 * k, .z = 1.0 };
    } else {
        mx_kernel_vec3_t at = mx_kernel_vec3_add(from, mx_kernel_vec3_scale(dir, hit.t));
        mx_kernel_vec3_t normal = mx_kernel_vec3_unit(mx_kernel_vec3_sub(at, hit.sphere->center));
        double light = mx_kernel_vec3_dot(normal, scene->sun);
        if (light < 0.1 || mx_kernel_scene_nearest(scene, at, scene->sun).sphere != NULL) {
            light = 0.1;
        }
        mx_kernel_vec3_t color = mx_kernel_vec3_scale(hit.sphere->color, light);
        double shine = hit.sphere->shine;
        if (depth > 0 && shine > 0.0) {
            mx_kernel_vec3_t out = mx_kernel_vec3_sub(dir, mx_kernel_vec3_scale(normal, 2.0 * mx_kernel_vec3_dot(dir, normal)));
            mx_kernel_vec3_t seen = mx_kernel_scene_trace(scene, at, out, depth - 1);
            color = mx_kernel_vec3_add(mx_kernel_vec3_scale(color, 1.0 - shine), mx_kernel_vec3_scale(seen, shine));
        }
        return color;
    }
}

void mx_kernel_raytrace(void) {
    mx_kernel_rng_t rng = (mx_kernel_rng_t) { .x = 12345 };
    mx_kernel_sphere_t spheres[MX_KERNEL_SPHERES];
    for (int64_t i = 0; i < MX_KERNEL_SPHERES; i++) {
        mx_kernel_sphere_t *s = &spheres[i];
        s->center = (mx_kernel_vec3_t) { .x = (double)(i % 3 - 1) * 2.5, .y = (double)(i / 3 - 1) * 2.0, .z = 6.0 + (double)i * 0.7 };
        s->radius = 0.8 + mx_kernel_rng_unit(&rng) * 0.6;
        s->color.x = mx_kernel_rng_unit(&rng);
        s->color.y = mx_kernel_rng_unit(&rng);
        s->color.z = mx_kernel_rng_unit(&rng);
        s->shine = (double)(i % 3) * 0.35;
    }
    mx_kernel_scene_t scene = (mx_kernel_scene_t) { .spheres = spheres, .len = MX_KERNEL_SPHERES, .sun = mx_kernel_vec3_unit((mx_kernel_vec3_t) { .x = 1.0, .y = 2.0, .z = -1.5 }) };
    int64_t width = mx_kernel_opaque(640);
    int64_t height = mx_kernel_opaque(480);
    mx_kernel_vec3_t eye = (mx_kernel_vec3_t) { .z = -4.0 };
    mx_kernel_vec3_t total = (mx_kernel_vec3_t) {};
    for (int64_t row = 0; row < height; row++) {
        for (int64_t col = 0; col < width; col++) {
            mx_kernel_vec3_t dir = mx_kernel_vec3_unit((mx_kernel_vec3_t) { .x = ((double)col - (double)width / 2.0) / (double)height, .y = ((double)height / 2.0 - (double)row) / (double)height, .z = 1.0 });
            total = mx_kernel_vec3_add(total, mx_kernel_scene_trace(&scene, eye, dir, 4));
        }
    }
    printf("%.4f %.4f %.4f\n", total.x, total.y, total.z);
}

bool mx_kernel_is_alpha(char c) {
    return mx_kernel_is_lower(c) || (c >= 'A' && c <= 'Z');
}

int mx_kernel_term_cmp(const void *a, const void *b) {
    const mx_kernel_term_t *x = a;
    const mx_kernel_term_t *y = b;
    if (x->count != y->count) {
        return (int)(x->count < y->count) - (int)(x->count > y->count);
    } else {
        return strcmp(x->text, y->text);
    }
}

size_t mx_kernel_terms_count(const char *text, size_t len, mx_kernel_term_t *terms, uint32_t *slots) {
    memset(slots, 0, sizeof(uint32_t) * MX_KERNEL_TERM_SLOTS);
    size_t n = 0;
    size_t at = 0;
    while (at < len) {
        if (!mx_kernel_is_alpha(text[at])) {
            at += 1;
        } else {
            mx_kernel_term_t term = (mx_kernel_term_t) { .count = 1 };
            uint32_t hash = 0;
            while (at < len && mx_kernel_is_alpha(text[at])) {
                char c = (char)(text[at] | 0x20);
                term.text[term.len] = c;
                term.len += 1;
                hash = hash * 31 + (uint8_t)c;
                at += 1;
            }
            size_t slot = hash % MX_KERNEL_TERM_SLOTS;
            while (slots[slot] != 0 && strcmp(terms[slots[slot] - 1].text, term.text) != 0) {
                slot = (slot + 1) % MX_KERNEL_TERM_SLOTS;
            }
            if (slots[slot] != 0) {
                terms[slots[slot] - 1].count += 1;
            } else {
                terms[n] = term;
                n += 1;
                slots[slot] = (uint32_t)n;
            }
        }
    }
    qsort(terms, n, sizeof(mx_kernel_term_t), mx_kernel_term_cmp);
    return n;
}

void mx_kernel_word_count(void) {
    static const char *const marks[8] = { " ", " ", " ", " ", ", ", ". ", "\n", " - " };
    mx_kernel_rng_t rng = (mx_kernel_rng_t) { .x = 12345 };
    mx_kernel_term_t *vocab = mx_kernel_alloc(sizeof(mx_kernel_term_t) * MX_KERNEL_TERMS);
    for (size_t i = 0; i < MX_KERNEL_TERMS; i++) {
        vocab[i] = (mx_kernel_term_t) { .len = (uint32_t)(2 + mx_kernel_rng_below(&rng, 8)) };
        for (uint32_t j = 0; j < vocab[i].len; j++) {
            vocab[i].text[j] = (char)(97 + mx_kernel_rng_below(&rng, 26));
        }
    }
    size_t words = (size_t)mx_kernel_opaque(200000);
    char *text = mx_kernel_alloc(words * (MX_KERNEL_TERM_MAX + 3) + 1);
    size_t len = 0;
    for (size_t i = 0; i < words; i++) {
        int64_t pick = mx_kernel_rng_below(&rng, MX_KERNEL_TERMS);
        pick = pick * mx_kernel_rng_below(&rng, MX_KERNEL_TERMS) / MX_KERNEL_TERMS;
        memcpy(text + len, vocab[pick].text, vocab[pick].len);
        if (mx_kernel_rng_below(&rng, 8) == 0) {
            text[len] = (char)(text[len] - 'a' + 'A');
        }
        len += vocab[pick].len;
        const char *mark = marks[mx_kernel_rng_below(&rng, 8)];
        size_t mark_len = strlen(mark);
        memcpy(text + len, mark, mark_len);
        len += mark_len;
    }
    mx_kernel_term_t *terms = mx_kernel_alloc(sizeof(mx_kernel_term_t) * MX_KERNEL_TERMS);
    uint32_t *slots = mx_kernel_alloc(sizeof(uint32_t) * MX_KERNEL_TERM_SLOTS);
    size_t n = 0;
    uint32_t sum = 0;
    int64_t rounds = mx_kernel_opaque(8);
    for (int64_t round = 0; round < rounds; round++) {
        n = mx_kernel_terms_count(text, len, terms, slots);
        for (size_t i = 0; i < n; i++) {
            sum = sum * 31 + terms[i].count * terms[i].len;
        }
    }
    printf("%zu\t%zu\t%s\t%" PRIu32 "\t%s\t%" PRIu32 "\n", len, n, terms[0].text, terms[0].count, terms[n - 1].text, sum);
    free(vocab);
    free(text);
    free(terms);
    free(slots);
}

size_t mx_kernel_expr_text(mx_kernel_rng_t *rng, char *out, size_t at, int64_t depth) {
    int64_t pick = mx_kernel_rng_below(rng, 10);
    if (depth == 0 || pick < 2) {
        if (mx_kernel_rng_below(rng, 2) == 0) {
            out[at] = (char)('a' + mx_kernel_rng_below(rng, 4));
            return at + 1;
        } else {
            return at + (size_t)snprintf(out + at, 4, "%" PRId64, mx_kernel_rng_below(rng, 100));
        }
    } else if (pick == 2) {
        out[at] = '-';
        return mx_kernel_expr_text(rng, out, at + 1, depth - 1);
    } else if (pick < 5) {
        out[at] = '(';
        at = mx_kernel_expr_text(rng, out, at + 1, depth - 1);
        out[at] = ')';
        return at + 1;
    } else {
        char op = "+-*"[mx_kernel_rng_below(rng, 3)];
        out[at] = '(';
        at = mx_kernel_expr_text(rng, out, at + 1, depth - 1);
        out[at] = ' ';
        out[at + 1] = op;
        out[at + 2] = ' ';
        at = mx_kernel_expr_text(rng, out, at + 3, depth - 1);
        out[at] = ')';
        return at + 1;
    }
}

mx_kernel_expr_t *mx_kernel_expr_new(mx_kernel_expr_t node) {
    mx_kernel_expr_t *ret = mx_kernel_alloc(sizeof(mx_kernel_expr_t));
    *ret = node;
    return ret;
}

void mx_kernel_expr_free(mx_kernel_expr_t *node) {
    if (node != NULL) {
        mx_kernel_expr_free(node->left);
        mx_kernel_expr_free(node->right);
        free(node);
    }
}

char mx_kernel_expr_peek(const char **at) {
    while (**at == ' ') {
        *at += 1;
    }
    return **at;
}

mx_kernel_expr_t *mx_kernel_expr_factor(const char **at) {
    char c = mx_kernel_expr_peek(at);
    if (c == '(') {
        *at += 1;
        mx_kernel_expr_t *node = mx_kernel_expr_sum(at);
        mx_kernel_expr_peek(at);
        *at += 1;
        return node;
    } else if (c == '-') {
        *at += 1;
        return mx_kernel_expr_new((mx_kernel_expr_t) { .kind = MX_KERNEL_EXPR_NEG, .left = mx_kernel_expr_factor(at) });
    } else if (mx_kernel_is_lower(c)) {
        *at += 1;
        return mx_kernel_expr_new((mx_kernel_expr_t) { .kind = MX_KERNEL_EXPR_VAR, .value = c - 'a' });
    } else {
        int64_t value = 0;
        while (mx_kernel_is_digit(**at)) {
            value = value * 10 + (**at - '0');
            *at += 1;
        }
        return mx_kernel_expr_new((mx_kernel_expr_t) { .kind = MX_KERNEL_EXPR_NUM, .value = value });
    }
}

mx_kernel_expr_t *mx_kernel_expr_product(const char **at) {
    mx_kernel_expr_t *left = mx_kernel_expr_factor(at);
    while (mx_kernel_expr_peek(at) == '*') {
        *at += 1;
        left = mx_kernel_expr_new((mx_kernel_expr_t) { .kind = MX_KERNEL_EXPR_MUL, .left = left, .right = mx_kernel_expr_factor(at) });
    }
    return left;
}

mx_kernel_expr_t *mx_kernel_expr_sum(const char **at) {
    mx_kernel_expr_t *left = mx_kernel_expr_product(at);
    char c = mx_kernel_expr_peek(at);
    while (c == '+' || c == '-') {
        *at += 1;
        mx_kernel_expr_kind_t kind = MX_KERNEL_EXPR_ADD;
        if (c == '-') {
            kind = MX_KERNEL_EXPR_SUB;
        }
        left = mx_kernel_expr_new((mx_kernel_expr_t) { .kind = kind, .left = left, .right = mx_kernel_expr_product(at) });
        c = mx_kernel_expr_peek(at);
    }
    return left;
}

uint64_t mx_kernel_expr_value(const mx_kernel_expr_t *node, const int64_t *env) {
    switch (node->kind) {
        case MX_KERNEL_EXPR_NUM: {
            return (uint64_t)node->value;
        }
        case MX_KERNEL_EXPR_VAR: {
            return (uint64_t)env[node->value];
        }
        case MX_KERNEL_EXPR_ADD: {
            return mx_kernel_expr_value(node->left, env) + mx_kernel_expr_value(node->right, env);
        }
        case MX_KERNEL_EXPR_SUB: {
            return mx_kernel_expr_value(node->left, env) - mx_kernel_expr_value(node->right, env);
        }
        case MX_KERNEL_EXPR_MUL: {
            return mx_kernel_expr_value(node->left, env) * mx_kernel_expr_value(node->right, env);
        }
        default: {
            return 0 - mx_kernel_expr_value(node->left, env);
        }
    }
}

mx_kernel_expr_t *mx_kernel_expr_fold(mx_kernel_expr_t *node) {
    if (node->left != NULL) {
        node->left = mx_kernel_expr_fold(node->left);
        if (node->right != NULL) {
            node->right = mx_kernel_expr_fold(node->right);
        }
        if (node->left->kind == MX_KERNEL_EXPR_NUM && (node->right == NULL || node->right->kind == MX_KERNEL_EXPR_NUM)) {
            int64_t value = (int64_t)mx_kernel_expr_value(node, NULL);
            mx_kernel_expr_free(node);
            node = mx_kernel_expr_new((mx_kernel_expr_t) { .kind = MX_KERNEL_EXPR_NUM, .value = value });
        }
    }
    return node;
}

int64_t mx_kernel_expr_size(const mx_kernel_expr_t *node) {
    if (node == NULL) {
        return 0;
    } else {
        return 1 + mx_kernel_expr_size(node->left) + mx_kernel_expr_size(node->right);
    }
}

void mx_kernel_expr_eval(void) {
    mx_kernel_rng_t rng = (mx_kernel_rng_t) { .x = 12345 };
    int64_t count = mx_kernel_opaque(3000);
    char *text = mx_kernel_alloc((size_t)count * MX_KERNEL_EXPR_MAX);
    size_t length = 0;
    for (int64_t i = 0; i < count; i++) {
        char *out = text + (size_t)i * MX_KERNEL_EXPR_MAX;
        size_t len = mx_kernel_expr_text(&rng, out, 0, 8);
        out[len] = '\0';
        length += len;
    }
    int64_t nodes = 0;
    uint32_t sum = 0;
    int64_t rounds = mx_kernel_opaque(200);
    for (int64_t i = 1; i <= count; i++) {
        const char *at = text + (size_t)(i - 1) * MX_KERNEL_EXPR_MAX;
        mx_kernel_expr_t *tree = mx_kernel_expr_fold(mx_kernel_expr_sum(&at));
        nodes += mx_kernel_expr_size(tree);
        for (int64_t round = 1; round <= rounds; round++) {
            int64_t env[4] = { round, i, round - i, 7 };
            sum = sum * 31 + (uint32_t)mx_kernel_expr_value(tree, env);
        }
        mx_kernel_expr_free(tree);
    }
    printf("%zu\t%" PRId64 "\t%" PRIu32 "\n", length, nodes, sum);
    free(text);
}

void mx_kernel_rng_shuffle(mx_kernel_rng_t *rng, int32_t *list, int64_t len) {
    for (int64_t i = len; i > 1; i--) {
        int64_t j = mx_kernel_rng_below(rng, i);
        int32_t t = list[i - 1];
        list[i - 1] = list[j];
        list[j] = t;
    }
}

void mx_kernel_board_flip(mx_kernel_board_t *board, int32_t at, int32_t bit) {
    int32_t row = at / 9;
    int32_t col = at % 9;
    board->rows[row] ^= bit;
    board->cols[col] ^= bit;
    board->boxes[row / 3 * 3 + col / 3] ^= bit;
}

mx_kernel_board_t mx_kernel_board_new(mx_kernel_rng_t *rng, int64_t clues) {
    int32_t digits[9];
    int32_t order[81];
    mx_kernel_board_t board = (mx_kernel_board_t) {};
    for (int32_t i = 0; i < 9; i++) {
        digits[i] = i + 1;
        board.rows[i] = 511;
        board.cols[i] = 511;
        board.boxes[i] = 511;
    }
    mx_kernel_rng_shuffle(rng, digits, 9);
    for (int32_t i = 0; i < 81; i++) {
        int32_t row = i / 9;
        order[i] = i;
        board.cells[i] = digits[(row * 3 + row / 3 + i % 9) % 9];
    }
    mx_kernel_rng_shuffle(rng, order, 81);
    for (int64_t i = clues; i < 81; i++) {
        board.cells[order[i]] = 0;
    }
    for (int32_t i = 0; i < 81; i++) {
        if (board.cells[i] != 0) {
            mx_kernel_board_flip(&board, i, 1 << (board.cells[i] - 1));
        }
    }
    return board;
}

bool mx_kernel_board_solve(mx_kernel_board_t *board, const uint8_t *count_of, int64_t limit) {
    int32_t best = 10;
    int32_t at = -1;
    int32_t free_bits = 0;
    board->visits += 1;
    for (int32_t i = 0; i < 81; i++) {
        if (board->cells[i] == 0) {
            int32_t row = i / 9;
            int32_t col = i % 9;
            int32_t mask = board->rows[row] & board->cols[col] & board->boxes[row / 3 * 3 + col / 3];
            int32_t count = count_of[mask];
            if (count < best) {
                best = count;
                at = i;
                free_bits = mask;
                if (count <= 1) {
                    break;
                }
            }
        }
    }
    if (at < 0) {
        board->found += 1;
        return board->found >= limit;
    } else {
        while (free_bits != 0) {
            int32_t bit = free_bits & -free_bits;
            free_bits ^= bit;
            board->cells[at] = count_of[bit - 1] + 1;
            mx_kernel_board_flip(board, at, bit);
            bool is_done = mx_kernel_board_solve(board, count_of, limit);
            mx_kernel_board_flip(board, at, bit);
            board->cells[at] = 0;
            if (is_done) {
                return true;
            }
        }
        return false;
    }
}

void mx_kernel_sudoku(void) {
    mx_kernel_rng_t rng = (mx_kernel_rng_t) { .x = 12345 };
    uint8_t count_of[512];
    count_of[0] = 0;
    for (size_t mask = 1; mask < 512; mask++) {
        count_of[mask] = (uint8_t)(count_of[mask >> 1] + (mask & 1));
    }
    int64_t visits = 0;
    int64_t found = 0;
    int64_t boards = mx_kernel_opaque(400);
    for (int64_t i = 1; i <= boards; i++) {
        mx_kernel_board_t board = mx_kernel_board_new(&rng, 24 + i % 8);
        mx_kernel_board_solve(&board, count_of, 40);
        visits += board.visits;
        found += board.found;
    }
    printf("%" PRId64 "\t%" PRId64 "\n", visits, found);
}

void mx_kernel_spots_select(mx_kernel_spot_t *spots, int64_t lo, int64_t hi, int64_t nth, size_t axis) {
    while (lo < hi) {
        double pivot = spots[(lo + hi) / 2].at[axis];
        int64_t i = lo;
        int64_t j = hi;
        while (i <= j) {
            while (spots[i].at[axis] < pivot) {
                i += 1;
            }
            while (spots[j].at[axis] > pivot) {
                j -= 1;
            }
            if (i <= j) {
                mx_kernel_spot_t t = spots[i];
                spots[i] = spots[j];
                spots[j] = t;
                i += 1;
                j -= 1;
            }
        }
        if (nth <= j) {
            hi = j;
        } else if (nth >= i) {
            lo = i;
        } else {
            break;
        }
    }
}

mx_kernel_kd_t *mx_kernel_kd_build(mx_kernel_spot_t *spots, int64_t lo, int64_t hi, size_t depth) {
    if (lo > hi) {
        return NULL;
    } else {
        size_t axis = depth % 3;
        int64_t mid = (lo + hi) / 2;
        mx_kernel_spots_select(spots, lo, hi, mid, axis);
        mx_kernel_kd_t *node = mx_kernel_alloc(sizeof(mx_kernel_kd_t));
        *node = (mx_kernel_kd_t) { .spot = &spots[mid], .axis = axis, .left = mx_kernel_kd_build(spots, lo, mid - 1, depth + 1), .right = mx_kernel_kd_build(spots, mid + 1, hi, depth + 1) };
        return node;
    }
}

void mx_kernel_kd_free(mx_kernel_kd_t *node) {
    if (node != NULL) {
        mx_kernel_kd_free(node->left);
        mx_kernel_kd_free(node->right);
        free(node);
    }
}

void mx_kernel_kd_search(const mx_kernel_kd_t *node, const mx_kernel_spot_t *target, mx_kernel_near_t *best) {
    const mx_kernel_spot_t *spot = node->spot;
    double dx = spot->at[0] - target->at[0];
    double dy = spot->at[1] - target->at[1];
    double dz = spot->at[2] - target->at[2];
    double distance = dx * dx + dy * dy + dz * dz;
    best->visits += 1;
    if (distance < best->distance) {
        best->distance = distance;
        best->spot = spot;
    }
    double gap = target->at[node->axis] - spot->at[node->axis];
    const mx_kernel_kd_t *near = node->left;
    const mx_kernel_kd_t *far = node->right;
    if (gap > 0.0) {
        near = node->right;
        far = node->left;
    }
    if (near != NULL) {
        mx_kernel_kd_search(near, target, best);
    }
    if (far != NULL && gap * gap < best->distance) {
        mx_kernel_kd_search(far, target, best);
    }
}

mx_kernel_spot_t mx_kernel_rng_spot(mx_kernel_rng_t *rng) {
    mx_kernel_spot_t spot;
    for (size_t i = 0; i < 3; i++) {
        spot.at[i] = mx_kernel_rng_unit(rng);
    }
    return spot;
}

void mx_kernel_kd_tree(void) {
    mx_kernel_rng_t rng = (mx_kernel_rng_t) { .x = 12345 };
    int64_t n = mx_kernel_opaque(50000);
    mx_kernel_spot_t *spots = mx_kernel_alloc(sizeof(mx_kernel_spot_t) * (size_t)n);
    for (int64_t i = 0; i < n; i++) {
        spots[i] = mx_kernel_rng_spot(&rng);
    }
    mx_kernel_kd_t *root = mx_kernel_kd_build(spots, 0, n - 1, 0);
    double total = 0.0;
    double sum = 0.0;
    int64_t visits = 0;
    int64_t queries = mx_kernel_opaque(100000);
    for (int64_t i = 0; i < queries; i++) {
        mx_kernel_near_t best = (mx_kernel_near_t) { .distance = HUGE_VAL };
        mx_kernel_spot_t target = mx_kernel_rng_spot(&rng);
        mx_kernel_kd_search(root, &target, &best);
        total += sqrt(best.distance);
        visits += best.visits;
        sum += best.spot->at[0];
    }
    printf("%.6f %" PRId64 " %.6f\n", total, visits, sum);
    mx_kernel_kd_free(root);
    free(spots);
}

bool mx_kernel_event_before(const mx_kernel_event_t *a, const mx_kernel_event_t *b) {
    if (a->time != b->time) {
        return a->time < b->time;
    } else {
        return a->serial < b->serial;
    }
}

void mx_kernel_agenda_push(mx_kernel_agenda_t *agenda, mx_kernel_event_t event) {
    agenda->serial += 1;
    event.serial = agenda->serial;
    agenda->size += 1;
    size_t at = agenda->size;
    while (at > 1 && mx_kernel_event_before(&event, &agenda->heap[at / 2])) {
        agenda->heap[at] = agenda->heap[at / 2];
        at /= 2;
    }
    agenda->heap[at] = event;
}

mx_kernel_event_t mx_kernel_agenda_pop(mx_kernel_agenda_t *agenda) {
    mx_kernel_event_t top = agenda->heap[1];
    mx_kernel_event_t last = agenda->heap[agenda->size];
    agenda->size -= 1;
    size_t at = 1;
    while (at * 2 <= agenda->size) {
        size_t child = at * 2;
        if (child < agenda->size && mx_kernel_event_before(&agenda->heap[child + 1], &agenda->heap[child])) {
            child += 1;
        }
        if (!mx_kernel_event_before(&agenda->heap[child], &last)) {
            break;
        }
        agenda->heap[at] = agenda->heap[child];
        at = child;
    }
    agenda->heap[at] = last;
    return top;
}

void mx_kernel_station_start(mx_kernel_station_t *station, mx_kernel_agenda_t *agenda, int64_t now, mx_kernel_customer_t *customer) {
    station->idle -= 1;
    int64_t time = now + 1 + mx_kernel_rng_below(&agenda->rng, station->mean * 2);
    mx_kernel_agenda_push(agenda, (mx_kernel_event_t) { .time = time, .station = station, .customer = customer });
}

void mx_kernel_station_arrive(mx_kernel_station_t *station, mx_kernel_agenda_t *agenda, int64_t now, mx_kernel_customer_t *customer) {
    customer->since = now;
    if (station->idle > 0) {
        mx_kernel_station_start(station, agenda, now, customer);
    } else {
        if (station->last != NULL) {
            station->last->next = customer;
        } else {
            station->first = customer;
        }
        station->last = customer;
        station->waiting += 1;
        if (station->waiting > station->longest) {
            station->longest = station->waiting;
        }
    }
}

void mx_kernel_station_finish(mx_kernel_station_t *station, mx_kernel_agenda_t *agenda, int64_t now) {
    station->idle += 1;
    station->served += 1;
    mx_kernel_customer_t *customer = station->first;
    if (customer != NULL) {
        station->first = customer->next;
        if (station->first == NULL) {
            station->last = NULL;
        }
        customer->next = NULL;
        station->waiting -= 1;
        customer->waited += now - customer->since;
        mx_kernel_station_start(station, agenda, now, customer);
    }
}

void mx_kernel_event_sim(void) {
    mx_kernel_agenda_t agenda = (mx_kernel_agenda_t) { .rng = { .x = 12345 } };
    mx_kernel_station_t stations[MX_KERNEL_STATIONS];
    for (int64_t i = 1; i <= MX_KERNEL_STATIONS; i++) {
        stations[i - 1] = (mx_kernel_station_t) { .idle = 1 + i % 3, .mean = 20 + 13 * i };
    }
    int64_t arrivals = 0;
    int64_t left = 0;
    int64_t waited = 0;
    int64_t slowest = 0;
    int64_t now = 0;
    int64_t limit = mx_kernel_opaque(150000);
    mx_kernel_agenda_push(&agenda, (mx_kernel_event_t) {});
    while (agenda.size > 0) {
        mx_kernel_event_t event = mx_kernel_agenda_pop(&agenda);
        now = event.time;
        if (event.customer == NULL) {
            arrivals += 1;
            mx_kernel_station_t *station = &stations[mx_kernel_rng_below(&agenda.rng, MX_KERNEL_STATIONS)];
            mx_kernel_customer_t *customer = mx_kernel_alloc(sizeof(mx_kernel_customer_t));
            *customer = (mx_kernel_customer_t) { .born = now, .since = now, .hops = 1 + mx_kernel_rng_below(&agenda.rng, 5) };
            mx_kernel_station_arrive(station, &agenda, now, customer);
            if (arrivals < limit) {
                mx_kernel_agenda_push(&agenda, (mx_kernel_event_t) { .time = now + 1 + mx_kernel_rng_below(&agenda.rng, 70) });
            }
        } else {
            mx_kernel_customer_t *customer = event.customer;
            mx_kernel_station_finish(event.station, &agenda, now);
            customer->hops -= 1;
            if (customer->hops > 0) {
                mx_kernel_station_arrive(&stations[mx_kernel_rng_below(&agenda.rng, MX_KERNEL_STATIONS)], &agenda, now, customer);
            } else {
                left += 1;
                waited += customer->waited;
                if (now - customer->born > slowest) {
                    slowest = now - customer->born;
                }
                free(customer);
            }
        }
    }
    int64_t longest = 0;
    int64_t served = 0;
    for (size_t i = 0; i < MX_KERNEL_STATIONS; i++) {
        longest += stations[i].longest;
        served += stations[i].served;
    }
    printf("%" PRId64 "\t%" PRId64 "\t%" PRId64 "\t%" PRId64 "\t%" PRId64 "\t%" PRId64 "\t%" PRId64 "\n", now, arrivals, left, waited, slowest, longest, served);
}

bool mx_kernel_is_for(const mx_kernel_t *kernel, const char *path) {
    const char *base = strrchr(path, '/');
    if (base == NULL) {
        base = path;
    } else {
        base += 1;
    }
    size_t len = strlen(kernel->name);
    return strncmp(base, kernel->name, len) == 0 && strcmp(base + len, ".lua") == 0;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s FILE.lua\nruns the C version of a benchmark in test/bench\n", argv[0]);
        return MX_KERNEL_EXIT_UNKNOWN;
    } else if (argv[1][0] == '-') {
        return MX_KERNEL_EXIT_OK;
    } else {
        for (mx_kernel_id_t id = 0; id < MX_KERNEL_ID_COUNT; id++) {
            if (mx_kernel_is_for(&mx_kernels[id], argv[1])) {
                mx_kernels[id].fn();
                return MX_KERNEL_EXIT_OK;
            }
        }
        fprintf(stderr, "%s: no C version of %s\n", argv[0], argv[1]);
        return MX_KERNEL_EXIT_UNKNOWN;
    }
}

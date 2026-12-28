
#pragma once

#if !defined(MX_HEADER_TEST_BENCH_C_KERNELS)
#define MX_HEADER_TEST_BENCH_C_KERNELS

#include "../../../src/value/val.h"

typedef uint8_t mx_kernel_exit_t;
enum {
    MX_KERNEL_EXIT_OK,
    MX_KERNEL_EXIT_UNKNOWN,
};

typedef uint8_t mx_kernel_id_t;
enum {
    MX_KERNEL_ID_ARRAY_ITER,
    MX_KERNEL_ID_BIGNUM,
    MX_KERNEL_ID_BITOPS,
    MX_KERNEL_ID_BRANCHY,
    MX_KERNEL_ID_BYTECODE,
    MX_KERNEL_ID_CALLS_MONO,
    MX_KERNEL_ID_DIJKSTRA,
    MX_KERNEL_ID_EDIT_DIST,
    MX_KERNEL_ID_EVENT_SIM,
    MX_KERNEL_ID_EXPR_EVAL,
    MX_KERNEL_ID_FANNKUCH,
    MX_KERNEL_ID_FFT,
    MX_KERNEL_ID_JSON_SCAN,
    MX_KERNEL_ID_KD_TREE,
    MX_KERNEL_ID_LIST_WALK,
    MX_KERNEL_ID_LOOP_MATH,
    MX_KERNEL_ID_LZ,
    MX_KERNEL_ID_MANDEL,
    MX_KERNEL_ID_MATMUL,
    MX_KERNEL_ID_META_VEC,
    MX_KERNEL_ID_NBODY,
    MX_KERNEL_ID_OOP_METHOD,
    MX_KERNEL_ID_RADIX_SORT,
    MX_KERNEL_ID_RAYTRACE,
    MX_KERNEL_ID_REC_MUTUAL,
    MX_KERNEL_ID_RECORDS,
    MX_KERNEL_ID_SHA256,
    MX_KERNEL_ID_SOBEL,
    MX_KERNEL_ID_SORT_SMALL,
    MX_KERNEL_ID_SPECTRALNORM,
    MX_KERNEL_ID_SUDOKU,
    MX_KERNEL_ID_TABLE_HASH,
    MX_KERNEL_ID_TABLE_RW,
    MX_KERNEL_ID_TREES,
    MX_KERNEL_ID_UPVALUES,
    MX_KERNEL_ID_WORD_COUNT,
    MX_KERNEL_ID_COUNT,
};

typedef uint8_t mx_kernel_expr_kind_t;
enum {
    MX_KERNEL_EXPR_NUM,
    MX_KERNEL_EXPR_VAR,
    MX_KERNEL_EXPR_ADD,
    MX_KERNEL_EXPR_SUB,
    MX_KERNEL_EXPR_MUL,
    MX_KERNEL_EXPR_NEG,
};

typedef uint8_t mx_kernel_op_t;
enum {
    MX_KERNEL_OP_ADDI,
    MX_KERNEL_OP_JZ,
    MX_KERNEL_OP_ANDI,
    MX_KERNEL_OP_JMP,
    MX_KERNEL_OP_SHRI,
    MX_KERNEL_OP_MULI,
    MX_KERNEL_OP_ADD,
    MX_KERNEL_OP_MOVE,
    MX_KERNEL_OP_LOADK,
    MX_KERNEL_OP_JGE,
    MX_KERNEL_OP_HALT,
};

enum {
    MX_KERNEL_LIMB_BASE = 1000000000,
    MX_KERNEL_PROGRAM_LEN = 22,
    MX_KERNEL_REGS = 8,
    MX_KERNEL_LZ_SLOTS = 65536,
    MX_KERNEL_LZ_WORDS = 512,
    MX_KERNEL_LZ_WORD_MAX = 10,
    MX_KERNEL_JSON_ROW_MAX = 192,
    MX_KERNEL_SHA_ROUNDS = 64,
    MX_KERNEL_SHA_STATE = 8,
    MX_KERNEL_SHA_BLOCK = 64,
    MX_KERNEL_SHA_DIGEST = 64,
    MX_KERNEL_RADIX = 256,
    MX_KERNEL_SEQS = 16,
    MX_KERNEL_SPHERES = 9,
    MX_KERNEL_TERMS = 4000,
    MX_KERNEL_TERM_MAX = 9,
    MX_KERNEL_TERM_SLOTS = 16384,
    MX_KERNEL_EXPR_MAX = 4096,
    MX_KERNEL_STATIONS = 8,
    MX_KERNEL_AGENDA_MAX = 64,
};

typedef void mx_kernel_fn_t(void);

typedef struct mx_kernel_t mx_kernel_t;
typedef struct mx_kernel_mixed_t mx_kernel_mixed_t;
typedef struct mx_kernel_list_t mx_kernel_list_t;
typedef struct mx_kernel_vec_t mx_kernel_vec_t;
typedef struct mx_kernel_animal_t mx_kernel_animal_t;
typedef struct mx_kernel_class_t mx_kernel_class_t;
typedef struct mx_kernel_point_t mx_kernel_point_t;
typedef struct mx_kernel_pair_t mx_kernel_pair_t;
typedef struct mx_kernel_fields_t mx_kernel_fields_t;
typedef struct mx_kernel_tree_t mx_kernel_tree_t;
typedef struct mx_kernel_counter_t mx_kernel_counter_t;
typedef struct mx_kernel_rng_t mx_kernel_rng_t;
typedef struct mx_kernel_limbs_t mx_kernel_limbs_t;
typedef struct mx_kernel_ins_t mx_kernel_ins_t;
typedef struct mx_kernel_edge_t mx_kernel_edge_t;
typedef struct mx_kernel_graph_t mx_kernel_graph_t;
typedef struct mx_kernel_seq_t mx_kernel_seq_t;
typedef struct mx_kernel_json_t mx_kernel_json_t;
typedef struct mx_kernel_word_t mx_kernel_word_t;
typedef struct mx_kernel_body_t mx_kernel_body_t;
typedef struct mx_kernel_sha_t mx_kernel_sha_t;
typedef struct mx_kernel_vec3_t mx_kernel_vec3_t;
typedef struct mx_kernel_sphere_t mx_kernel_sphere_t;
typedef struct mx_kernel_scene_t mx_kernel_scene_t;
typedef struct mx_kernel_hit_t mx_kernel_hit_t;
typedef struct mx_kernel_term_t mx_kernel_term_t;
typedef struct mx_kernel_expr_t mx_kernel_expr_t;
typedef struct mx_kernel_board_t mx_kernel_board_t;
typedef struct mx_kernel_spot_t mx_kernel_spot_t;
typedef struct mx_kernel_kd_t mx_kernel_kd_t;
typedef struct mx_kernel_near_t mx_kernel_near_t;
typedef struct mx_kernel_customer_t mx_kernel_customer_t;
typedef struct mx_kernel_station_t mx_kernel_station_t;
typedef struct mx_kernel_event_t mx_kernel_event_t;
typedef struct mx_kernel_agenda_t mx_kernel_agenda_t;

typedef int64_t mx_kernel_speed_t(const mx_kernel_animal_t *a);
typedef int64_t mx_kernel_bark_t(mx_kernel_animal_t *a);
typedef int64_t mx_kernel_inc_t(mx_kernel_counter_t *c, int64_t by);

struct mx_kernel_t {
    const char *name;
    mx_kernel_fn_t *fn;
};

struct mx_kernel_mixed_t {
    int64_t num;
    size_t len;
    bool is_str: 1;
};

struct mx_kernel_list_t {
    int64_t item;
    mx_kernel_list_t *next;
};

struct mx_kernel_vec_t {
    double x;
    double y;
};

struct mx_kernel_class_t {
    mx_kernel_speed_t *speed;
    mx_kernel_bark_t *bark;
};

struct mx_kernel_animal_t {
    const mx_kernel_class_t *cls;
    int64_t legs;
    int64_t steps;
    int64_t barks;
};

struct mx_kernel_point_t {
    int64_t x;
    int64_t y;
    int64_t z;
};

struct mx_kernel_pair_t {
    int64_t name;
    mx_kernel_point_t *next;
};

struct mx_kernel_fields_t {
    int64_t alpha;
    int64_t beta;
    int64_t gamma;
    int64_t delta;
    int64_t epsilon;
};

struct mx_kernel_tree_t {
    int64_t item;
    mx_kernel_tree_t *left;
    mx_kernel_tree_t *right;
};

struct mx_kernel_counter_t {
    mx_kernel_inc_t *inc;
    int64_t n;
};

struct mx_kernel_rng_t {
    int64_t x;
};

struct mx_kernel_limbs_t {
    uint32_t *ptr;
    size_t len;
};

struct mx_kernel_ins_t {
    mx_kernel_op_t op;
    uint8_t a;
    uint8_t b;
    int32_t c;
};

struct mx_kernel_edge_t {
    uint32_t to;
    uint32_t cost;
};

struct mx_kernel_graph_t {
    uint32_t *first;
    mx_kernel_edge_t *edges;
    uint32_t len;
};

struct mx_kernel_seq_t {
    uint8_t *ptr;
    size_t len;
};

struct mx_kernel_json_t {
    uint32_t hash;
    int64_t deepest;
    int64_t marks;
    int64_t strings;
    int64_t trues;
    int64_t sum;
    int64_t places;
};

struct mx_kernel_word_t {
    uint8_t len;
    uint8_t text[MX_KERNEL_LZ_WORD_MAX];
};

struct mx_kernel_body_t {
    double x;
    double y;
    double z;
    double vx;
    double vy;
    double vz;
    double mass;
};

struct mx_kernel_sha_t {
    uint32_t k[MX_KERNEL_SHA_ROUNDS];
    uint32_t init[MX_KERNEL_SHA_STATE];
};

struct mx_kernel_vec3_t {
    double x;
    double y;
    double z;
};

struct mx_kernel_sphere_t {
    mx_kernel_vec3_t center;
    mx_kernel_vec3_t color;
    double radius;
    double shine;
};

struct mx_kernel_scene_t {
    const mx_kernel_sphere_t *spheres;
    size_t len;
    mx_kernel_vec3_t sun;
};

struct mx_kernel_hit_t {
    const mx_kernel_sphere_t *sphere;
    double t;
};

struct mx_kernel_term_t {
    uint32_t count;
    uint32_t len;
    char text[MX_KERNEL_TERM_MAX + 1];
};

struct mx_kernel_expr_t {
    mx_kernel_expr_kind_t kind;
    int64_t value;
    mx_kernel_expr_t *left;
    mx_kernel_expr_t *right;
};

struct mx_kernel_board_t {
    int32_t cells[81];
    int32_t rows[9];
    int32_t cols[9];
    int32_t boxes[9];
    int64_t visits;
    int64_t found;
};

struct mx_kernel_spot_t {
    double at[3];
};

struct mx_kernel_kd_t {
    const mx_kernel_spot_t *spot;
    size_t axis;
    mx_kernel_kd_t *left;
    mx_kernel_kd_t *right;
};

struct mx_kernel_near_t {
    double distance;
    int64_t visits;
    const mx_kernel_spot_t *spot;
};

struct mx_kernel_customer_t {
    int64_t born;
    int64_t since;
    int64_t waited;
    int64_t hops;
    mx_kernel_customer_t *next;
};

struct mx_kernel_station_t {
    int64_t idle;
    int64_t mean;
    int64_t waiting;
    int64_t longest;
    int64_t served;
    mx_kernel_customer_t *first;
    mx_kernel_customer_t *last;
};

struct mx_kernel_event_t {
    int64_t time;
    int64_t serial;
    mx_kernel_station_t *station;
    mx_kernel_customer_t *customer;
};

struct mx_kernel_agenda_t {
    mx_kernel_rng_t rng;
    size_t size;
    int64_t serial;
    mx_kernel_event_t heap[MX_KERNEL_AGENDA_MAX];
};

extern const mx_kernel_class_t mx_kernel_animal_class;
extern const mx_kernel_class_t mx_kernel_dog_class;
extern const mx_kernel_ins_t mx_kernel_program[MX_KERNEL_PROGRAM_LEN];
extern const mx_kernel_t mx_kernels[MX_KERNEL_ID_COUNT];

int64_t mx_kernel_opaque(int64_t n);
void *mx_kernel_alloc(size_t bytes);
void mx_kernel_array_iter(void);
void mx_kernel_bitops(void);
void mx_kernel_branchy(void);
int64_t mx_kernel_step(int64_t a, int64_t b);
void mx_kernel_calls_mono(void);
void mx_kernel_fannkuch(void);
mx_kernel_list_t *mx_kernel_list_build(int64_t seed, int64_t len);
int64_t mx_kernel_list_sum(const mx_kernel_list_t *node);
void mx_kernel_list_free(mx_kernel_list_t *node);
void mx_kernel_list_walk(void);
void mx_kernel_loop_math(void);
void mx_kernel_mandel(void);
mx_kernel_vec_t mx_kernel_vec_add(mx_kernel_vec_t a, mx_kernel_vec_t b);
mx_kernel_vec_t mx_kernel_vec_sub(mx_kernel_vec_t a, mx_kernel_vec_t b);
mx_kernel_vec_t mx_kernel_vec_mul(mx_kernel_vec_t a, double k);
void mx_kernel_meta_vec(void);
int64_t mx_kernel_animal_walk(mx_kernel_animal_t *a, int64_t n);
int64_t mx_kernel_animal_speed(const mx_kernel_animal_t *a);
int64_t mx_kernel_dog_speed(const mx_kernel_animal_t *a);
int64_t mx_kernel_dog_bark(mx_kernel_animal_t *a);
void mx_kernel_oop_method(void);
int64_t mx_kernel_is_even(int64_t n);
int64_t mx_kernel_is_odd(int64_t n);
void mx_kernel_rec_mutual(void);
void mx_kernel_records(void);
int mx_kernel_cmp_up(const void *a, const void *b);
int mx_kernel_cmp_down(const void *a, const void *b);
void mx_kernel_sort_small(void);
double mx_kernel_spectral_a(int64_t i, int64_t j);
void mx_kernel_spectral_av(const double *x, double *y, int64_t n);
void mx_kernel_spectral_atv(const double *x, double *y, int64_t n);
void mx_kernel_spectralnorm(void);
void mx_kernel_table_hash(void);
void mx_kernel_table_rw(void);
mx_kernel_tree_t *mx_kernel_tree_build(int64_t item, int64_t depth);
int64_t mx_kernel_tree_check(const mx_kernel_tree_t *tree);
void mx_kernel_tree_free(mx_kernel_tree_t *tree);
int64_t mx_kernel_tree_once(int64_t item, int64_t depth);
void mx_kernel_trees(void);
int64_t mx_kernel_counter_inc(mx_kernel_counter_t *c, int64_t by);
void mx_kernel_upvalues(void);
int64_t mx_kernel_rng_next(mx_kernel_rng_t *rng);
int64_t mx_kernel_rng_below(mx_kernel_rng_t *rng, int64_t n);
double mx_kernel_rng_unit(mx_kernel_rng_t *rng);
mx_kernel_limbs_t mx_kernel_limbs_mul(mx_kernel_limbs_t a, mx_kernel_limbs_t b);
void mx_kernel_bignum(void);
int64_t mx_kernel_program_run(const mx_kernel_ins_t *code, int64_t *r);
void mx_kernel_bytecode(void);
void mx_kernel_heap_push(uint64_t *heap, size_t size, uint64_t item);
void mx_kernel_heap_sink(uint64_t *heap, size_t size, uint64_t item);
void mx_kernel_graph_walk(const mx_kernel_graph_t *graph, uint32_t *dist, uint64_t *heap, uint32_t source);
void mx_kernel_dijkstra(void);
int32_t mx_kernel_seq_distance(mx_kernel_seq_t a, mx_kernel_seq_t b, int32_t *row);
void mx_kernel_edit_dist(void);
void mx_kernel_fft_run(double *restrict re, double *restrict im, size_t n, const double *cos_of, const double *sin_of);
void mx_kernel_fft(void);
bool mx_kernel_is_digit(char c);
bool mx_kernel_is_lower(char c);
mx_kernel_json_t mx_kernel_json_run(const char *text, size_t len, uint32_t hash);
void mx_kernel_json_scan(void);
size_t mx_kernel_lz_literals(uint8_t *out, size_t o, const uint8_t *src, size_t from, size_t to);
uint32_t mx_kernel_lz_load(const uint8_t *src);
size_t mx_kernel_lz_compress(const uint8_t *src, size_t n, uint8_t *out, uint32_t *head);
size_t mx_kernel_lz_expand(const uint8_t *src, size_t n, uint8_t *out);
void mx_kernel_lz(void);
double *mx_kernel_matrix(mx_kernel_rng_t *rng, size_t n);
void mx_kernel_matmul_run(const double *restrict a, const double *restrict b, double *restrict c, size_t n);
void mx_kernel_matmul(void);
void mx_kernel_bodies_advance(mx_kernel_body_t *bodies, size_t n, double dt);
double mx_kernel_bodies_energy(const mx_kernel_body_t *bodies, size_t n);
void mx_kernel_nbody(void);
void mx_kernel_radix_run(uint32_t *keys, uint32_t *spare, size_t n);
void mx_kernel_radix_sort(void);
bool mx_kernel_is_prime(int64_t n);
mx_kernel_sha_t mx_kernel_sha_new(void);
uint32_t mx_kernel_rotr(uint32_t x, uint32_t n);
void mx_kernel_sha_blocks(const mx_kernel_sha_t *sha, uint32_t *state, const uint8_t *msg, size_t nblocks);
void mx_kernel_sha_digest(const mx_kernel_sha_t *sha, const uint8_t *msg, size_t len, char *digest);
void mx_kernel_sha256(void);
int64_t mx_kernel_sobel_run(const uint8_t *restrict src, uint8_t *restrict dst, size_t w, size_t h, int32_t limit);
void mx_kernel_sobel(void);
mx_kernel_vec3_t mx_kernel_vec3_add(mx_kernel_vec3_t a, mx_kernel_vec3_t b);
mx_kernel_vec3_t mx_kernel_vec3_sub(mx_kernel_vec3_t a, mx_kernel_vec3_t b);
mx_kernel_vec3_t mx_kernel_vec3_scale(mx_kernel_vec3_t a, double k);
double mx_kernel_vec3_dot(mx_kernel_vec3_t a, mx_kernel_vec3_t b);
mx_kernel_vec3_t mx_kernel_vec3_unit(mx_kernel_vec3_t a);
double mx_kernel_sphere_hit(const mx_kernel_sphere_t *sphere, mx_kernel_vec3_t from, mx_kernel_vec3_t dir);
mx_kernel_hit_t mx_kernel_scene_nearest(const mx_kernel_scene_t *scene, mx_kernel_vec3_t from, mx_kernel_vec3_t dir);
mx_kernel_vec3_t mx_kernel_scene_trace(const mx_kernel_scene_t *scene, mx_kernel_vec3_t from, mx_kernel_vec3_t dir, int64_t depth);
void mx_kernel_raytrace(void);
bool mx_kernel_is_alpha(char c);
int mx_kernel_term_cmp(const void *a, const void *b);
size_t mx_kernel_terms_count(const char *text, size_t len, mx_kernel_term_t *terms, uint32_t *slots);
void mx_kernel_word_count(void);
size_t mx_kernel_expr_text(mx_kernel_rng_t *rng, char *out, size_t at, int64_t depth);
mx_kernel_expr_t *mx_kernel_expr_new(mx_kernel_expr_t node);
void mx_kernel_expr_free(mx_kernel_expr_t *node);
char mx_kernel_expr_peek(const char **at);
mx_kernel_expr_t *mx_kernel_expr_factor(const char **at);
mx_kernel_expr_t *mx_kernel_expr_product(const char **at);
mx_kernel_expr_t *mx_kernel_expr_sum(const char **at);
uint64_t mx_kernel_expr_value(const mx_kernel_expr_t *node, const int64_t *env);
mx_kernel_expr_t *mx_kernel_expr_fold(mx_kernel_expr_t *node);
int64_t mx_kernel_expr_size(const mx_kernel_expr_t *node);
void mx_kernel_expr_eval(void);
void mx_kernel_rng_shuffle(mx_kernel_rng_t *rng, int32_t *list, int64_t len);
void mx_kernel_board_flip(mx_kernel_board_t *board, int32_t at, int32_t bit);
mx_kernel_board_t mx_kernel_board_new(mx_kernel_rng_t *rng, int64_t clues);
bool mx_kernel_board_solve(mx_kernel_board_t *board, const uint8_t *count_of, int64_t limit);
void mx_kernel_sudoku(void);
void mx_kernel_spots_select(mx_kernel_spot_t *spots, int64_t lo, int64_t hi, int64_t nth, size_t axis);
mx_kernel_kd_t *mx_kernel_kd_build(mx_kernel_spot_t *spots, int64_t lo, int64_t hi, size_t depth);
void mx_kernel_kd_free(mx_kernel_kd_t *node);
void mx_kernel_kd_search(const mx_kernel_kd_t *node, const mx_kernel_spot_t *target, mx_kernel_near_t *best);
mx_kernel_spot_t mx_kernel_rng_spot(mx_kernel_rng_t *rng);
void mx_kernel_kd_tree(void);
bool mx_kernel_event_before(const mx_kernel_event_t *a, const mx_kernel_event_t *b);
void mx_kernel_agenda_push(mx_kernel_agenda_t *agenda, mx_kernel_event_t event);
mx_kernel_event_t mx_kernel_agenda_pop(mx_kernel_agenda_t *agenda);
void mx_kernel_station_start(mx_kernel_station_t *station, mx_kernel_agenda_t *agenda, int64_t now, mx_kernel_customer_t *customer);
void mx_kernel_station_arrive(mx_kernel_station_t *station, mx_kernel_agenda_t *agenda, int64_t now, mx_kernel_customer_t *customer);
void mx_kernel_station_finish(mx_kernel_station_t *station, mx_kernel_agenda_t *agenda, int64_t now);
void mx_kernel_event_sim(void);
bool mx_kernel_is_for(const mx_kernel_t *kernel, const char *path);

#endif

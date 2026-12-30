#include <assert.h>
#include <ctype.h>
#include <stdalign.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>

// ---------------------------------------------------------------------------------------------------
//      SECT ERRORS
// ---------------------------------------------------------------------------------------------------

#define JIK_ERR_PREFIX              "Jik runtime error: "

#ifdef JIK_UNSAFE_NO_BOUNDS_CHECKS
#define JIK_VEC_BOUNDS_CHECK(v, idx, dbg_info) ((void)0)
#else
#define JIK_VEC_BOUNDS_CHECK(v, idx, dbg_info)                                                   \
    do {                                                                                      \
        if ((idx) >= (v)->size) {                                                              \
            jik_die("vector index out of bounds\n  --> %s", (dbg_info));                       \
        }                                                                                     \
    } while (0)
#endif


_Noreturn void
jik_die(char *msg, ...)
{
    va_list args;
    va_start(args, msg);
    fprintf(stderr, "%s", JIK_ERR_PREFIX);
    vfprintf(stderr, msg, args);
    fprintf(stderr, "\n");
    va_end(args);
    exit(EXIT_FAILURE);
}

void
jik_die_if(bool cond, char *msg, ...)
{
    if (cond) {
        va_list args;
        va_start(args, msg);
        fprintf(stderr, "%s", JIK_ERR_PREFIX);
        vfprintf(stderr, msg, args);
        fprintf(stderr, "\n");
        va_end(args);
        exit(EXIT_FAILURE);
    }
}

// ---------------------------------------------------------------------------------------------------
//      SECT ASSERT
// ---------------------------------------------------------------------------------------------------

void
jik_assert(bool cond, const char *filepath, int32_t line)
{
    if (cond) {
        return;
    }
    if (filepath == NULL) {
        filepath = "<unknown>";
    }
    fprintf(stderr, "jik: assertion failed at %s:%" PRId32 "\n", filepath, line);
    fflush(stderr);
    abort();
}


// ---------------------------------------------------------------------------------------------------
//      SECT MEMORY ALLOCATION
// ---------------------------------------------------------------------------------------------------

static inline size_t
jik_size_add(size_t a, size_t b)
{
    if (b > SIZE_MAX - a) {
        jik_die("allocation size overflow");
    }
    return a + b;
}

static inline size_t
jik_size_mul(size_t a, size_t b)
{
    if (a != 0 && b > SIZE_MAX / a) {
        jik_die("allocation size overflow");
    }
    return a * b;
}

void *
jik_malloc(size_t n)
{
    void *ptr = malloc(n);
    jik_die_if(ptr == NULL, "jik_malloc");
    return ptr;
}

void *
jik_calloc(size_t n, size_t size)
{
    void *ptr = calloc(n, size);
    jik_die_if(ptr == NULL, "jik_calloc");
    return ptr;
}

void *
jik_realloc(void *ptr, size_t n)
{
    if (n == 0) {
        free(ptr);
        return NULL;
    }
    void *p = realloc(ptr, n);
    jik_die_if(p == NULL, "jik_realloc");
    return p;
}

// ---------------------------------------------------------------------------------------------------
//      REGION ALLOCATOR
// ---------------------------------------------------------------------------------------------------

// -------------------------------------------------------------
// Configuration
// -------------------------------------------------------------

#ifndef JIK_REGION_DEFAULT_BLOCK_SIZE
#define JIK_REGION_DEFAULT_BLOCK_SIZE (64 * 1024) // 64KB default block size
#endif

// -------------------------------------------------------------
// Internal block structure
// -------------------------------------------------------------

typedef struct JikRegionBlock {
    struct JikRegionBlock *next;
    size_t                capacity; // total bytes in data[]
    size_t                used;     // bytes already allocated
    unsigned char         data[];   // flexible array of raw bytes
} JikRegionBlock;

// -------------------------------------------------------------
// JikRegion handle
// -------------------------------------------------------------

typedef struct JikRegion {
    JikRegionBlock *blocks;     // head of block list (for freeing)
    JikRegionBlock *current;    // current block for bump allocation
    size_t         block_size; // default block size for new blocks
    size_t         total_mem;  // total capacity of all allocated blocks
} JikRegion;

#ifdef JIK_REGION_STATS
typedef struct JikRegionStats {
    size_t regions_created;
    size_t regions_destroyed;
    size_t regions_alive;
    size_t regions_peak_alive;

    size_t blocks_created;
    size_t blocks_destroyed;
    size_t blocks_alive;

    size_t block_bytes_allocated;
    size_t block_bytes_freed;
    size_t block_bytes_alive;
    size_t block_bytes_peak_alive;
} JikRegionStats;

static JikRegionStats jik_region_global_stats = {0};
#endif

#ifdef JIK_REGION_TREE
#define JIK_REGION_TREE_MAX_RECORDS 10000

typedef struct JikRegionTreeEntry {
    const char *label;
    size_t      depth;
} JikRegionTreeEntry;

static JikRegionTreeEntry *jik_region_tree_entries   = NULL;
static size_t              jik_region_tree_count     = 0;
static size_t              jik_region_tree_capacity  = 0;
static size_t              jik_region_tree_depth     = 0;
static bool                jik_region_tree_truncated = false;
#endif

// -------------------------------------------------------------
// Helpers
// -------------------------------------------------------------

static inline size_t
jik_region_align_up(size_t n, size_t align)
{
    return jik_size_add(n, align - 1) & ~(align - 1);
}

#ifdef JIK_REGION_STATS
static inline void
jik_region_stats_record_region_created(void)
{
    jik_region_global_stats.regions_created++;
    jik_region_global_stats.regions_alive++;
    if (jik_region_global_stats.regions_alive > jik_region_global_stats.regions_peak_alive) {
        jik_region_global_stats.regions_peak_alive = jik_region_global_stats.regions_alive;
    }
}

static inline void
jik_region_stats_record_region_destroyed(void)
{
    jik_region_global_stats.regions_destroyed++;
    if (jik_region_global_stats.regions_alive > 0) {
        jik_region_global_stats.regions_alive--;
    }
}

static inline void
jik_region_stats_record_block_created(size_t capacity)
{
    jik_region_global_stats.blocks_created++;
    jik_region_global_stats.blocks_alive++;
    jik_region_global_stats.block_bytes_allocated += capacity;
    jik_region_global_stats.block_bytes_alive += capacity;
    if (jik_region_global_stats.block_bytes_alive >
        jik_region_global_stats.block_bytes_peak_alive) {
        jik_region_global_stats.block_bytes_peak_alive =
            jik_region_global_stats.block_bytes_alive;
    }
}

static inline void
jik_region_stats_record_block_destroyed(size_t capacity)
{
    jik_region_global_stats.blocks_destroyed++;
    if (jik_region_global_stats.blocks_alive > 0) {
        jik_region_global_stats.blocks_alive--;
    }
    jik_region_global_stats.block_bytes_freed += capacity;
    if (jik_region_global_stats.block_bytes_alive >= capacity) {
        jik_region_global_stats.block_bytes_alive -= capacity;
    }
    else {
        jik_region_global_stats.block_bytes_alive = 0;
    }
}
#endif

#ifdef JIK_REGION_TREE
void
jik_region_tree_enter(const char *label)
{
    if (jik_region_tree_count >= JIK_REGION_TREE_MAX_RECORDS) {
        jik_region_tree_truncated = true;
        jik_region_tree_depth++;
        return;
    }

    if (jik_region_tree_count == jik_region_tree_capacity) {
        size_t new_capacity =
            jik_region_tree_capacity == 0 ? 16 : jik_size_mul(jik_region_tree_capacity, 2);
        jik_region_tree_entries =
            jik_realloc(jik_region_tree_entries, jik_size_mul(new_capacity, sizeof(JikRegionTreeEntry)));
        jik_region_tree_capacity = new_capacity;
    }

    JikRegionTreeEntry *entry = &jik_region_tree_entries[jik_region_tree_count++];
    entry->label = label;
    entry->depth = jik_region_tree_depth++;
}

void
jik_region_tree_leave(void)
{
    if (jik_region_tree_depth > 0) {
        jik_region_tree_depth--;
    }
}

void
jik_region_print_tree(void)
{
    fprintf(stderr, "\njik: region lifetime tree\n");
    if (jik_region_tree_count == 0) {
        fprintf(stderr, "  no regions created\n");
        return;
    }

    for (size_t i = 0; i < jik_region_tree_count; i++) {
        JikRegionTreeEntry *entry = &jik_region_tree_entries[i];
        for (size_t j = 0; j < entry->depth; j++) {
            fputs("  ", stderr);
        }
        fprintf(stderr, "R%zu %s\n", i + 1, entry->label);
    }

    if (jik_region_tree_truncated) {
        fprintf(stderr, "  tree truncated after %d regions\n", JIK_REGION_TREE_MAX_RECORDS);
    }
}

void
jik_region_register_tree_printer(void)
{
    if (atexit(jik_region_print_tree) != 0) {
        fprintf(stderr, "jik: warning: failed to register region tree printer\n");
    }
}
#endif

static JikRegionBlock *
jik_region_new_block(size_t capacity)
{
    size_t         total = jik_size_add(sizeof(JikRegionBlock), capacity);
    JikRegionBlock *blk   = (JikRegionBlock *)jik_malloc(total);
    blk->next            = NULL;
    blk->capacity        = capacity;
    blk->used            = 0;
#ifdef JIK_REGION_STATS
    jik_region_stats_record_block_created(capacity);
#endif
    return blk;
}

// -------------------------------------------------------------
// Public API
// -------------------------------------------------------------

void
jik_region_print_global_stats(void)
{
#ifdef JIK_REGION_STATS
    fprintf(stderr,
            "\njik: region stats\n"
            "  regions: created=%zu destroyed=%zu alive=%zu peak_alive=%zu\n"
            "  blocks: created=%zu destroyed=%zu alive=%zu\n"
            "  block_bytes: allocated=%zu freed=%zu alive=%zu peak_alive=%zu\n",
            jik_region_global_stats.regions_created,
            jik_region_global_stats.regions_destroyed,
            jik_region_global_stats.regions_alive,
            jik_region_global_stats.regions_peak_alive,
            jik_region_global_stats.blocks_created,
            jik_region_global_stats.blocks_destroyed,
            jik_region_global_stats.blocks_alive,
            jik_region_global_stats.block_bytes_allocated,
            jik_region_global_stats.block_bytes_freed,
            jik_region_global_stats.block_bytes_alive,
            jik_region_global_stats.block_bytes_peak_alive);
#endif
}

void
jik_region_register_global_stats_printer(void)
{
#ifdef JIK_REGION_STATS
    if (atexit(jik_region_print_global_stats) != 0) {
        fprintf(stderr, "jik: warning: failed to register region stats printer\n");
    }
#endif
}

// Allocate a new jik region on the heap.
// If block_size == 0, JIK_REGION_DEFAULT_BLOCK_SIZE is used.
JikRegion *
jik_region_new(size_t block_size)
{
    JikRegion *a   = jik_malloc(sizeof(JikRegion));
    a->blocks     = NULL;
    a->current    = NULL;
    a->block_size = (block_size == 0) ? JIK_REGION_DEFAULT_BLOCK_SIZE : block_size;
    a->total_mem  = 0;
#ifdef JIK_REGION_STATS
    jik_region_stats_record_region_created();
#endif
    return a;
}

// Destroy a heap-allocated jik region and all of its blocks.
static inline void
jik_region_free(JikRegion *r)
{
    JikRegionBlock *blk = r->blocks;
    while (blk) {
        JikRegionBlock *next = blk->next;
#ifdef JIK_REGION_STATS
        jik_region_stats_record_block_destroyed(blk->capacity);
#endif
        free(blk);
        blk = next;
    }

    r->blocks    = NULL;
    r->current   = NULL;
    r->total_mem = 0;
#ifdef JIK_REGION_STATS
    jik_region_stats_record_region_destroyed();
#endif
    free(r);
}

// Core allocator: allocate `size` bytes from jik_region.
// Returns memory suitable for current Jik runtime objects on the default
// supported targets. Full max_align_t portability for all host ABIs and
// FFI-defined C types is not yet guaranteed.
static inline void *
jik_region_alloc(JikRegion *r, size_t size)
{
    if (size == 0) {
        return NULL;
    }

    size_t align = alignof(max_align_t);
    size         = jik_region_align_up(size, align);

    JikRegionBlock *blk = r->current;

    // Need a new block?
    if (!blk || size > blk->capacity - blk->used) {
        size_t cap = r->block_size;
        // For very large allocations, make a dedicated big block.
        if (size > cap) {
            cap = size;
        }

        size_t total_mem = jik_size_add(r->total_mem, cap);
        JikRegionBlock *new_blk = jik_region_new_block(cap);
        r->total_mem = total_mem;
        // Push onto list head
        new_blk->next = r->blocks;
        r->blocks     = new_blk;
        r->current    = new_blk;
        blk           = new_blk;
    }

    void *ptr = blk->data + blk->used;
    blk->used += size;
    return ptr;
}

// Allocate and zero-initialize `count * size` bytes from jik_region.
static inline void *
jik_region_calloc(JikRegion *r, size_t count, size_t size)
{
    size_t total = jik_size_mul(count, size);
    void  *ptr   = jik_region_alloc(r, total);
    if (ptr) {
        memset(ptr, 0, total);
    }
    return ptr;
}

// Convenience "realloc" for jik_regions.
// NOTE:
//   - This NEVER frees `old_ptr`; the old memory remains as garbage in the jik_region.
//   - Caller must pass the old_size; jik_regions do not track per-allocation sizes.
//   - Semantics are:
//       * if new_size <= old_size: returns old_ptr (no move).
//       * else: allocate new block, copy old_size bytes, return new pointer.
static inline void *
jik_region_realloc(JikRegion *r, void *old_ptr, size_t old_size, size_t new_size)
{
    if (new_size == 0) {
        // In jik_region semantics, "free" doesn't exist; the old allocation remains dead data.
        return NULL;
    }

    if (!old_ptr) {
        // Behave like malloc
        return jik_region_alloc(r, new_size);
    }

    if (new_size <= old_size) {
        // Shrinking: keep old ptr, do nothing (optional behavior).
        return old_ptr;
    }

    // Growing: allocate new space, copy old_size bytes, leave old in place.
    void *new_ptr = jik_region_alloc(r, new_size);
    memcpy(new_ptr, old_ptr, old_size);
    return new_ptr;
}

// ---------------------------------------------------------------------------------------------------
//      STRING
// ---------------------------------------------------------------------------------------------------

#define JIK_STRING_TYPE_NAME JikString

typedef struct JIK_STRING_TYPE_NAME {
    char     *data;
    size_t    size;
    size_t    capacity;
    JikRegion *jik_region;
} JIK_STRING_TYPE_NAME;

JikString *
jik_string_new(char *from, JikRegion *a)
{
    size_t     n = strlen(from);
    size_t     bytes = jik_size_add(n, 1);
    size_t     total = jik_size_add(sizeof(JikString), bytes);
    JikString *s = jik_region_alloc(a, total);
    s->data      = (char *)(s + 1);
    memcpy(s->data, from, bytes);
    s->size     = n;
    s->capacity = n;
    s->jik_region    = a;
    return s;
}

int
jik_string_cmp(JikString *s1, JikString *s2)
{
    return strcmp(s1->data, s2->data);
}

uint8_t
jik_string_get(JikString *s, size_t idx, char *dbg_info)
{
    if (idx >= s->size) {
        jik_die("string index out of bounds\n  --> %s", dbg_info);
    }
    return (uint8_t)s->data[idx];
}

static inline void
jik_slice_check_bounds(int32_t start,
                       bool    start_omitted,
                       int32_t stop,
                       bool    stop_omitted,
                       size_t  size,
                       char   *kind,
                       char   *dbg_info,
                       size_t *out_start,
                       size_t *out_stop)
{
    jik_die_if((!start_omitted && start < 0) || (!stop_omitted && stop < 0),
               "invalid %s slice bounds\n  --> %s",
               kind,
               dbg_info);

    size_t lower = start_omitted ? 0 : (size_t)start;
    size_t upper = stop_omitted ? size : (size_t)stop;
    jik_die_if(lower > upper || upper > size,
               "invalid %s slice bounds\n  --> %s",
               kind,
               dbg_info);
    *out_start = lower;
    *out_stop  = upper;
}

static inline JikString *
jik_string_slice(JikString *s,
                 int32_t    start,
                 bool       start_omitted,
                 int32_t    stop,
                 bool       stop_omitted,
                 char      *dbg_info)
{
    size_t lower;
    size_t upper;
    jik_slice_check_bounds(
        start, start_omitted, stop, stop_omitted, s->size, "string", dbg_info, &lower, &upper);

    size_t     n   = upper - lower;
    JikString *out = jik_region_alloc(s->jik_region, sizeof(JikString));
    out->data      = jik_region_alloc(s->jik_region, jik_size_add(n, 1));
    memcpy(out->data, s->data + lower, n);
    out->data[n]  = '\0';
    out->size     = n;
    out->capacity = n;
    out->jik_region   = s->jik_region;
    return out;
}


// ---------------------------------------------------------------------------------------------------
//      BUILTIN ERRORS
// ---------------------------------------------------------------------------------------------------

#define JIK_MAX_ERR_MSG 256

typedef struct JikError {
    bool       failed;
    int        code;
    char msg[JIK_MAX_ERR_MSG];
} JikError;

bool
jik_error_failed(JikError *e)
{
    return e->failed;
}

void
jik_error_set(JikError *e, int code, char *msg)
{
    e->failed = true;
    e->code = code;
    size_t n = strlen(msg);
    if (n >= JIK_MAX_ERR_MSG) {
        n = JIK_MAX_ERR_MSG - 1;
    }
    memcpy(e->msg, msg, n);
    e->msg[n] = '\0';
}

void
jik_error_clear(JikError *e)
{
    e->failed = false;
    e->code = 0;
    e->msg[0] = '\0';
}

JikString *
jik_error_msg(JikError *e, JikRegion *r)
{
    return jik_string_new(e->msg, r);
}

int32_t
jik_error_code(JikError *e)
{
    return (int32_t)e->code;
}

void
jik_panic_on_error(JikError *e, char *msg)
{
    jik_die_if(jik_error_failed(e), "%s\n%s", msg, e->msg);
}


// ---------------------------------------------------------------------------------------------------
//      BUILTIN DEBUG UTIL
// ---------------------------------------------------------------------------------------------------

typedef struct JikSite {
    char *filepath;
    char *codeline;
    int lineno;
} JikSite;

JikSite
jik_site_new(char *filepath, char *codeline, int lineno)
{
    JikSite s = {0};
    s.filepath = filepath;
    s.codeline = codeline;
    s.lineno   = lineno;
    return s;
}

JikString *
jik_site_file(JikSite s, JikRegion *r)
{
    return jik_string_new(s.filepath, r);
}

int
jik_site_line(JikSite s)
{
    return s.lineno;
}

JikString *
jik_site_code(JikSite s, JikRegion *r)
{
    return jik_string_new(s.codeline, r);
}


// ---------------------------------------------------------------------------------------------------
//      STRING PRINTING UTILS
// ---------------------------------------------------------------------------------------------------

typedef struct JikCharBuffer {
    char  *data;
    size_t size;
    size_t capacity;
} JikCharBuffer;

JikCharBuffer *
jik_char_buffer_new(const char *from, JikRegion *a)
{
    JikCharBuffer *b = jik_region_alloc(a, sizeof(JikCharBuffer));
    b->size          = strlen(from);
    b->capacity      = b->size;
    size_t bytes     = jik_size_add(b->size, 1);
    b->data          = jik_region_alloc(a, bytes);
    memcpy(b->data, from, bytes);
    b->data[b->size] = '\0';
    return b;
}

void
jik_char_buffer_append(JikCharBuffer *b, const char *str, JikRegion *a)
{
    size_t n       = strlen(str);
    size_t req_cap = jik_size_add(jik_size_add(b->size, n), 1);
    if (req_cap > b->capacity) {
        size_t old_cap = b->capacity;
        while (req_cap > b->capacity) {
            b->capacity = jik_size_add(jik_size_mul(2, b->capacity), 1);
        }
        b->data = jik_region_realloc(a, b->data, old_cap, b->capacity);
    }
    memcpy(b->data + b->size, str, n);
    b->size += n;
    b->data[b->size] = '\0';
}

void
jik_char_buffer_append_char(JikCharBuffer *b, char ch, JikRegion *a)
{
    size_t req_cap = jik_size_add(b->size, 2);
    if (req_cap > b->capacity) {
        size_t old_cap = b->capacity;
        while (req_cap > b->capacity) {
            b->capacity = jik_size_add(jik_size_mul(2, b->capacity), 1);
        }
        b->data = jik_region_realloc(a, b->data, old_cap, b->capacity);
    }
    b->data[b->size++] = ch;
    b->data[b->size] = '\0';
}

JikString *
jik_int_tostr(int value, JikRegion *a)
{
    char buf[32];
    int  len = snprintf(buf, sizeof(buf), "%d", value);
    jik_die_if(len < 0, "str repr error");
    return jik_string_new(buf, a);
}

JikString *
jik_double_tostr(double value, JikRegion *a)
{
    char buf[64];
    int  len = snprintf(buf, sizeof(buf), "%.17g", value);
    jik_die_if(len < 0, "dbl repr error");
    return jik_string_new(buf, a);
}

JikString *
jik_bool_tostr(bool value, JikRegion *a)
{
    char *src = value ? "true" : "false";
    return jik_string_new(src, a);
}

JikString *
jik_string_tostr(JikString *value, JikRegion *a)
{
    return value;
}

JikString *
jik_char_tostr(uint8_t value, JikRegion *a)
{
    if (value == '\0') {
        jik_die("cannot convert NUL to String. Use bytes::ByteBuf for binary data");
    }
    char buf[2] = {(char)value, '\0'};
    return jik_string_new(buf, a);
}

void
jik_print(JikString **strings, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        printf("%s", strings[i]->data);
    }
}

void
jik_println(JikString **strings, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        printf("%s", strings[i]->data);
    }
    printf("\n");
}

JikString *
jik_concat(JikString **strings, size_t n, JikRegion *a)
{
    size_t total = 0;
    for (size_t i = 0; i < n; i++) {
        total = jik_size_add(total, strings[i]->size);
    }

    JikString *res = jik_region_alloc(a, sizeof(JikString));
    res->data      = jik_region_alloc(a, jik_size_add(total, 1));
    res->size      = total;
    res->capacity  = total;
    res->jik_region    = a;

    size_t off = 0;
    for (size_t i = 0; i < n; i++) {
        memcpy(res->data + off, strings[i]->data, strings[i]->size);
        off += strings[i]->size;
    }
    res->data[total] = '\0';
    return res;
}


// ---------------------------------------------------------------------------------------------------
//      SECT STRUCT CREATOR
// ---------------------------------------------------------------------------------------------------

#define JIK_DECLARE_STRUCT_NEW(struct_name)                                                        \
    struct struct_name *struct_name##_new(JikRegion *a, struct struct_name *init)

#define JIK_DECLARE_STRUCT_TOSTR(struct_name)                                                      \
    JikString *struct_name##_tostr(struct struct_name *s, JikRegion *a)

#define JIK_DEFINE_STRUCT_NEW(struct_name)                                                    \
    struct struct_name *struct_name##_new(JikRegion *a, struct struct_name *init)  \
    {                                                                                              \
        struct struct_name *p =                                                                    \
            (struct struct_name *)jik_region_alloc(a, sizeof(struct struct_name));                  \
        memcpy(p, init, sizeof(struct struct_name));                                               \
        p->jik_region = a;                                                                              \
        return p;                                                                                  \
    }

// for variants
#define JIK_DEFINE_VARIANT_ACCESS(struct_name, tag_name)                                           \
    static inline struct struct_name *struct_name##_access(                                        \
        struct struct_name *s, enum tag_name t, char *err_msg)                                     \
    {                                                                                              \
        jik_die_if(s->tag != t, "%s", err_msg);                                                    \
        return s;                                                                                  \
    }

// ---------------------------------------------------------------------------------------------------
//      SECT VECTOR
// ---------------------------------------------------------------------------------------------------

#define JIK_DECLARE_VEC(vec_name, vec_elem_type)                                                   \
    struct vec_name;                                                                               \
    struct vec_name *vec_name##_new(JikRegion *a, size_t n);                       \
    struct vec_name *vec_name##_new_from(                                                          \
        JikRegion *a, size_t n, vec_elem_type init_vals[]);                        \
    void          vec_name##_clear(struct vec_name *v);                                            \
    vec_elem_type vec_name##_get(struct vec_name *v, size_t idx, char *dbg_info);                  \
    void vec_name##_set(struct vec_name *v, size_t idx, vec_elem_type item, char *dbg_info);       \
    void vec_name##_push(struct vec_name *v, vec_elem_type item, char *dbg_info); \
    void vec_name##_extend(                                                                        \
        struct vec_name *v, struct vec_name *b, char *dbg_info);                  \
    vec_elem_type vec_name##_pop(struct vec_name *v, char *dbg_info);                              \
    vec_elem_type vec_name##_pop_at(struct vec_name *v, int32_t idx, char *dbg_info);              \
    struct vec_name *vec_name##_slice(struct vec_name *v,                                          \
                                      int32_t start,                                                \
                                      bool start_omitted,                                           \
                                      int32_t stop,                                                 \
                                      bool stop_omitted,                                            \
                                      char *dbg_info);                                              \
    JikString    *vec_name##_tostr(struct vec_name *v, JikRegion *a);                               \
    size_t        vec_name##_size(struct vec_name *v, char *dbg_info);

#define JIK_DEFINE_VEC(vec_name, vec_elem_type)                                                    \
    struct vec_name {                                                                              \
        vec_elem_type *data;                                                                       \
        size_t         size;                                                                       \
        size_t         capacity;                                                                   \
        JikRegion      *jik_region;                                                                      \
    };                                                                                             \
                                                                                                   \
    struct vec_name *vec_name##_new(JikRegion *a, size_t n)                        \
    {                                                                                              \
        struct vec_name *v = jik_region_alloc(a, sizeof(struct vec_name));                          \
        v->data            = jik_region_alloc(a, jik_size_mul(n, sizeof(vec_elem_type)));          \
        v->size            = n;                                                                    \
        v->capacity        = n;                                                                    \
        v->jik_region           = a;                                                                    \
        return v;                                                                                  \
    }                                                                                              \
                                                                                                   \
    struct vec_name *vec_name##_new_from(                                                          \
        JikRegion *a, size_t n, vec_elem_type init_vals[])                         \
    {                                                                                              \
        struct vec_name *v = jik_region_alloc(a, sizeof(struct vec_name));                          \
        v->data            = jik_region_alloc(a, jik_size_mul(n, sizeof(vec_elem_type)));          \
        v->size            = n;                                                                    \
        v->capacity        = n;                                                                    \
        for (size_t i = 0; i < n; i++) {                                                           \
            v->data[i] = init_vals[i];                                                             \
        }                                                                                          \
        v->jik_region = a;                                                                              \
        return v;                                                                                  \
    }                                                                                              \
                                                                                                   \
    void vec_name##_clear(struct vec_name *v) { v->size = 0; }                                     \
                                                                                                   \
    vec_elem_type vec_name##_get(struct vec_name *v, size_t idx, char *dbg_info)                   \
    {                                                                                              \
        JIK_VEC_BOUNDS_CHECK(v, idx, dbg_info);                                                    \
        return v->data[idx];                                                                       \
    }                                                                                              \
                                                                                                   \
    void vec_name##_set(struct vec_name *v, size_t idx, vec_elem_type item, char *dbg_info)        \
    {                                                                                              \
        JIK_VEC_BOUNDS_CHECK(v, idx, dbg_info);                                                    \
        v->data[idx] = item;                                                                       \
    }                                                                                              \
                                                                                                   \
    void vec_name##_push(struct vec_name *v, vec_elem_type item, char *dbg_info)  \
    {                                                                                              \
        if (v->size == v->capacity) {                                                              \
            size_t new_cap = jik_size_add(jik_size_mul(2, v->capacity), 1);                         \
            v->data        = jik_region_realloc(v->jik_region,                                           \
                                        v->data,                                            \
                                        jik_size_mul(v->capacity, sizeof(vec_elem_type)),    \
                                        jik_size_mul(new_cap, sizeof(vec_elem_type)));       \
            v->capacity    = new_cap;                                                              \
        }                                                                                          \
        v->data[v->size] = item;                                                                   \
        v->size++;                                                                                 \
    }                                                                                              \
                                                                                                   \
    void vec_name##_extend(                                                                        \
        struct vec_name *v, struct vec_name *b, char *dbg_info)                   \
    {                                                                                              \
        if (b->size == 0) {                                                                        \
            return;                                                                                \
        }                                                                                          \
        size_t new_size = jik_size_add(v->size, b->size);                                          \
        if (new_size > v->capacity) {                                                              \
            size_t new_cap = v->capacity;                                                          \
            while (new_cap < new_size) {                                                           \
                new_cap = jik_size_add(jik_size_mul(2, new_cap), 1);                               \
            }                                                                                      \
            v->data     = jik_region_realloc(v->jik_region,                                              \
                                        v->data,                                               \
                                        jik_size_mul(v->capacity, sizeof(vec_elem_type)),       \
                                        jik_size_mul(new_cap, sizeof(vec_elem_type)));          \
            v->capacity = new_cap;                                                                 \
        }                                                                                          \
        for (size_t i = 0; i < b->size; i++)                                                       \
            v->data[v->size + i] = b->data[i];                                                     \
        v->size = new_size;                                                                        \
    }                                                                                              \
                                                                                                   \
    vec_elem_type vec_name##_pop(struct vec_name *v, char *dbg_info)                               \
    {                                                                                              \
        jik_die_if(v->size == 0, "cannot pop from empty vector\n  --> %s", dbg_info);              \
        v->size--;                                                                                 \
        return v->data[v->size];                                                                   \
    }                                                                                              \
                                                                                                   \
    vec_elem_type vec_name##_pop_at(struct vec_name *v, int32_t idx, char *dbg_info)                \
    {                                                                                              \
        if (idx < 0 || (size_t)idx >= v->size) {                                                    \
            jik_die("vector index out of bounds\n  --> %s", dbg_info);                              \
        }                                                                                          \
        size_t position = (size_t)idx;                                                             \
        vec_elem_type item = v->data[position];                                                    \
        size_t remaining = v->size - position - 1;                                                 \
        if (remaining > 0) {                                                                       \
            memmove(&v->data[position], &v->data[position + 1], remaining * sizeof(vec_elem_type)); \
        }                                                                                          \
        v->size--;                                                                                 \
        return item;                                                                               \
    }                                                                                              \
                                                                                                   \
    struct vec_name *vec_name##_slice(struct vec_name *v,                                          \
                                      int32_t start,                                                \
                                      bool start_omitted,                                           \
                                      int32_t stop,                                                 \
                                      bool stop_omitted,                                            \
                                      char *dbg_info)                                              \
    {                                                                                              \
        size_t lower;                                                                              \
        size_t upper;                                                                              \
        jik_slice_check_bounds(start,                                                              \
                               start_omitted,                                                      \
                               stop,                                                               \
                               stop_omitted,                                                       \
                               v->size,                                                            \
                               "vector",                                                           \
                               dbg_info,                                                           \
                               &lower,                                                             \
                               &upper);                                                            \
        size_t n = upper - lower;                                                                  \
        struct vec_name *out = vec_name##_new(v->jik_region, n);                                      \
        for (size_t i = 0; i < n; i++) {                                                          \
            out->data[i] = v->data[lower + i];                                                    \
        }                                                                                          \
        return out;                                                                                \
    }                                                                                              \
                                                                                                   \
    size_t vec_name##_size(struct vec_name *v, char *dbg_info) { return v->size; }

// TODO: in the long term, we should get rid if this - its a GNU statement expression and not standard C
#define JIK_MAKE_VEC(region, vec_name, init_size, initializer)                                 \
    ({                                                                                             \
        struct vec_name *jik_v = vec_name##_new((region), (init_size));                             \
        for (size_t jik_i = 0; jik_i < jik_v->size; jik_i++) {                                     \
            jik_v->data[jik_i] = initializer;                                                      \
        }                                                                                          \
        jik_v;                                                                                     \
    })

// ---------------------------------------------------------------------------------------------------
//      SECT DICT
// ---------------------------------------------------------------------------------------------------

#define JIK_FNV_OFFSET_BASIS   2166136261u
#define JIK_FNV_PRIME          16777619u
#define JIK_HTAB_INIT_CAPACITY 16
#define JIK_HTAB_LOAD_FACT     0.75

#define JIK_DECLARE_OPTION(option_name, option_elem_type)                                           \
    struct option_name;                                                                             \
    struct option_name *option_name##_some(option_elem_type val, JikRegion *a);                     \
    struct option_name *option_name##_none(JikRegion *a);                                           \
    bool option_name##_is_some(struct option_name *opt);                                            \
    bool option_name##_is_none(struct option_name *opt);                                            \
    option_elem_type option_name##_unwrap(struct option_name *opt, char *dbg_info);                 \
    JikString *option_name##_tostr(struct option_name *opt, JikRegion *a);

#define JIK_DEFINE_OPTION(option_name, option_elem_type)                                             \
    struct option_name {                                                                            \
        bool             is_some;                                                                   \
        option_elem_type val;                                                                       \
        JikRegion       *jik_region;                                                                    \
    };                                                                                              \
                                                                                                    \
    struct option_name *option_name##_some(option_elem_type val, JikRegion *a)                      \
    {                                                                                               \
        struct option_name *opt = jik_region_alloc(a, sizeof(struct option_name));                  \
        opt->is_some            = true;                                                             \
        opt->val                = val;                                                              \
        opt->jik_region             = a;                                                                \
        return opt;                                                                                 \
    }                                                                                               \
                                                                                                    \
    struct option_name *option_name##_none(JikRegion *a)                                            \
    {                                                                                               \
        struct option_name *opt = jik_region_alloc(a, sizeof(struct option_name));                  \
        opt->is_some            = false;                                                            \
        opt->jik_region             = a;                                                                \
        return opt;                                                                                 \
    }                                                                                               \
                                                                                                    \
    bool option_name##_is_some(struct option_name *opt) { return opt && opt->is_some; }            \
    bool option_name##_is_none(struct option_name *opt) { return !option_name##_is_some(opt); }    \
                                                                                                    \
    option_elem_type option_name##_unwrap(struct option_name *opt, char *dbg_info)                  \
    {                                                                                               \
        jik_die_if(!option_name##_is_some(opt), "illegal unwrap of None\n  --> %s", dbg_info);      \
        return opt->val;                                                                            \
    }

#define JIK_DECLARE_DICT(dict_name, dict_elem_type, dict_option_type)                               \
    struct dict_name;                                                                              \
    struct dict_name##_item;                                                                       \
    uint32_t                 dict_name##_hash_key(char *key);                                      \
    struct dict_name##_item *dict_name##_find_entry(                                               \
        struct dict_name##_item *items, size_t capacity, char *key);                               \
    void              dict_name##_resize(struct dict_name *ht, size_t capacity);  \
    struct dict_name *dict_name##_new(JikRegion *a);                               \
    struct dict_name *dict_name##_new_from(                                                        \
        JikRegion *a, struct dict_name##_item *init, size_t n, char *dbg_info);    \
    void                     dict_name##_clear(struct dict_name *ht);                              \
    void                     dict_name##_set(                              \
                         struct dict_name *ht,                                 \
                         JikString        *key,                                \
                         dict_elem_type    val,                                \
                         char             *dbg_info);                                      \
    struct dict_option_type *dict_name##_get(                                                      \
        struct dict_name *ht, JikString *key, char *dbg_info);                                     \
    bool           dict_name##_has(struct dict_name *ht, JikString *key);                          \
    JikString     *dict_name##_tostr(struct dict_name *ht, JikRegion *a);                           \
    size_t         dict_name##_size(struct dict_name *ht, char *dbg_info);

#define JIK_DEFINE_DICT(dict_name, dict_elem_type, dict_option_type)                               \
    struct dict_name##_item {                                                                      \
        bool           ok;                                                                         \
        JikString     *key;                                                                        \
        dict_elem_type val;                                                                        \
    };                                                                                             \
                                                                                                   \
    struct dict_name {                                                                             \
        size_t                   capacity;                                                         \
        size_t                   size;                                                             \
        struct dict_name##_item *items;                                                            \
        JikRegion                *jik_region;                                                            \
    };                                                                                             \
                                                                                                   \
    uint32_t dict_name##_hash_key(char *key)                                                       \
    {                                                                                              \
        uint32_t hash = JIK_FNV_OFFSET_BASIS;                                                      \
        for (const char *p = key; *p; p++) {                                                       \
            hash ^= (uint8_t)(unsigned char)(*p);                                                  \
            hash *= JIK_FNV_PRIME;                                                                 \
        }                                                                                          \
        return hash;                                                                               \
    }                                                                                              \
                                                                                                   \
    struct dict_name##_item *dict_name##_find_entry(                                               \
        struct dict_name##_item *items, size_t capacity, char *key)                                \
    {                                                                                              \
        size_t                   idx = (size_t)(dict_name##_hash_key(key) % capacity);             \
        struct dict_name##_item *item;                                                             \
        for (;;) {                                                                                 \
            item = &items[idx];                                                                    \
            if (item->key == NULL || strcmp(item->key->data, key) == 0)                            \
                return item;                                                                       \
            idx = (idx + 1) % capacity;                                                            \
        }                                                                                          \
    }                                                                                              \
                                                                                                   \
    void dict_name##_resize(struct dict_name *ht, size_t capacity)                \
    {                                                                                              \
        struct dict_name##_item *new_items =                                                       \
            jik_region_calloc(ht->jik_region, capacity, sizeof(struct dict_name##_item));                \
        struct dict_name##_item *item;                                                             \
        for (size_t i = 0; i < ht->capacity; i++) {                                                \
            item = &(ht->items[i]);                                                                \
            if (item->key == NULL)                                                                 \
                continue;                                                                          \
            struct dict_name##_item *dest =                                                        \
                dict_name##_find_entry(new_items, capacity, item->key->data);                      \
            dest->ok  = item->ok;                                                                  \
            dest->key = item->key;                                                                 \
            dest->val = item->val;                                                                 \
        }                                                                                          \
        ht->items    = new_items;                                                                  \
        ht->capacity = capacity;                                                                   \
        return;                                                                                    \
    }                                                                                              \
                                                                                                   \
    struct dict_name *dict_name##_new(JikRegion *a)                                \
    {                                                                                              \
        struct dict_name *ht = jik_region_alloc(a, sizeof(struct dict_name));                       \
        ht->capacity         = JIK_HTAB_INIT_CAPACITY;                                             \
        ht->size             = 0;                                                                  \
        ht->items = jik_region_calloc(a, JIK_HTAB_INIT_CAPACITY, sizeof(struct dict_name##_item));  \
        ht->jik_region = a;                                                                             \
        return ht;                                                                                 \
    }                                                                                              \
                                                                                                   \
    struct dict_name *dict_name##_new_from(                                                        \
        JikRegion *a, struct dict_name##_item *init, size_t n, char *dbg_info)     \
    {                                                                                              \
        struct dict_name *ht = dict_name##_new(a);                                            \
        for (size_t i = 0; i < n; i++) {                                                           \
            dict_name##_set(ht, init[i].key, init[i].val, dbg_info);                          \
        }                                                                                          \
        return ht;                                                                                 \
    }                                                                                              \
                                                                                                   \
    void dict_name##_clear(struct dict_name *ht)                                                   \
    {                                                                                              \
        ht->size = 0;                                                                              \
        for (size_t i = 0; i < ht->capacity; i++) {                                                \
            ht->items[i].key = NULL;                                                               \
            ht->items[i].ok = false;                                                               \
        }                                                                                          \
    }                                                                                              \
                                                                                                   \
    void dict_name##_set(                                                                          \
        struct dict_name *ht, JikString *key, dict_elem_type val, char *dbg_info) \
    {                                                                                              \
        struct dict_name##_item *item =                                                            \
            dict_name##_find_entry(ht->items, ht->capacity, key->data);                            \
        if (item->key != NULL) {                                                                   \
            item->ok  = true;                                                                     \
            item->val = val;                                                                      \
            return;                                                                               \
        }                                                                                         \
        if (jik_size_add(ht->size, 1) > ht->capacity * JIK_HTAB_LOAD_FACT) {                        \
            size_t new_cap = jik_size_mul(ht->capacity, 2);                                       \
            dict_name##_resize(ht, new_cap);                                                  \
            item = dict_name##_find_entry(ht->items, ht->capacity, key->data);                     \
        }                                                                                          \
        ht->size++;                                                                                \
        item->ok  = true;                                                                          \
        item->key = jik_string_new(key->data, ht->jik_region);                                          \
        item->val = val;                                                                           \
        return;                                                                                    \
    }                                                                                              \
                                                                                                   \
    struct dict_option_type *dict_name##_get(struct dict_name *ht, JikString *key, char *dbg_info) \
    {                                                                                              \
        struct dict_name##_item *item =                                                            \
            dict_name##_find_entry(ht->items, ht->capacity, key->data);                            \
        if (item && item->ok) {                                                                    \
            return dict_option_type##_some(item->val, ht->jik_region);                                 \
        }                                                                                          \
        return dict_option_type##_none(ht->jik_region);                                                \
    }                                                                                              \
                                                                                                   \
    bool dict_name##_has(struct dict_name *ht, JikString *key)                                     \
    {                                                                                              \
        struct dict_name##_item *item =                                                            \
            dict_name##_find_entry(ht->items, ht->capacity, key->data);                              \
        return item && item->ok;                                                                   \
    }                                                                                              \
                                                                                                   \
    size_t dict_name##_size(struct dict_name *ht, char *dbg_info) { return ht->size; }


// ---------------------------------------------------------------------------------------------------
//      SECT HELPERS
// ---------------------------------------------------------------------------------------------------

#define JIK_MAKE_ARG_VEC(argc, argv, region)                                                       \
    struct jik_vec_JikString *jik_args = jik_vec_JikString_new(region, argc);                       \
    for (size_t jik_i = 0; jik_i < argc; jik_i++) {                                                \
        jik_vec_JikString_set(                                                                     \
            jik_args, jik_i, jik_string_new(argv[jik_i], region), NULL);                           \
    }

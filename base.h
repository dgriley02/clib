#ifndef CLIB_BASE
#define CLIB_BASE
#include <stdint.h>
typedef int8_t  i8;
typedef int16_t i16;
typedef int32_t i32;
typedef int64_t i64;

typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

typedef int8_t  b8;
typedef int16_t b16;
typedef int32_t b32;
typedef int64_t b64;

typedef float f32;
typedef double f64;

typedef u64 u512 __attribute__((vector_size(64), aligned(64), may_alias));

#define true  1
#define false 0

#define KiloBytes(n) (1024 * n##ull)
#define MegaBytes(n) (1024*1024 * n##ull)
#define GigaBytes(n) (1024*1024*1024 * n##ull)

#define Max(a, b) ((a) > (b) ? (a) : (b))
#define Min(a, b) ((a) < (b) ? (a) : (b))
#define Clamp(x, a, b) (Min(Max(x, a), b))

#define FlagExists(_enum, i) (((_enum) & (i)) == (i))
#define FlagSet(_enum, i) ((_enum) |= (i))
#define FlagClear(_enum, i) ((_enum) &= ~(i))
#define FlagToggle(_enum, i) ((_enum) ^= (i))

#define ARR_CONST_LENGTH(A) (sizeof(A) / sizeof(*A))

#define ALIGN_UP(p, alignment) (((p) + (alignment) - 1) & ~((alignment) - 1))

// indirection for nested macros with pasting
#define CAT_(a, b) a##b
#define CAT(a, b) CAT_(a, b)

#define overload __attribute__((overloadable))

struct Arena;

// -------------  Errors --------------------

void LogError(const char* fmt, ...);

// ------------- String ------------

typedef struct 
{
    u64 size; // in bytes
    const char* ptr;
} String;

typedef struct {
    union {
        struct {
            u64 used;
            char* buffer;
        };
        String value;
    };
    u64 capacity;
} StrBuilder;

#define S(s) (FromCStr(s))

String FromCStr(const char * c_str);

char* StrToCStr(struct Arena* a, String s);
String StrSlice(String s, u32 start, u32 end);

b32 StrFind(String s, char c, u64* index);
u32 StrSplit(struct Arena* arena, String s, char c, String** split);

String StrCopy(struct Arena* arena, String from);
void StrBuildStr(struct Arena* arena, StrBuilder* builder, String s);
void StrBuildCStr(struct Arena* arena, StrBuilder* builder, const char* c_str);
void StrBuildChar(struct Arena* arena, StrBuilder* builder, char c);
#define StrBuildF(arena, build, format, ...) (StrBuildFormat(arena, build, format, ## __VA_ARGS__))
void StrBuildFormat(struct Arena* arena, StrBuilder* builder, const char* format, ...);
u64 StrBuildMark(StrBuilder* builder);
void StrBuildResetTo(StrBuilder* builder, u64 to);
void StrBuildReset(StrBuilder* builder);

// -------------- Data Structures ------------

// BitSet (SIMD)

struct BitSet {
    u64 n_bits;
    u64* blocks;
};

#define BitSet(b, i) ((b).blocks[(i) / 64] |= (1ull << ((i) & 63ull)))
#define BitUnset(b, i) ((b).blocks[(i) / 64] &= ~(1ull << ((i) & 63ull)))
#define BitToggle(b, i) ((b).blocks[(i) / 64] ^= (1ull << ((i) & 63ull)))
#define BitIsSet(b, i) (((b).blocks[(i) / 64] & (1ull << ((i) & 63ull))) != 0)

struct BitSet ArenaPushBitSet(struct Arena* arena, u64 n);
struct BitSet BitSetCopy(struct Arena* arena, struct BitSet other);
void BitSetFill(struct BitSet b);
void BitSetPrint(struct BitSet b);
u64 BitSetGetIndices(struct Arena* arena, struct BitSet b, u64** out_indices);

#define BitSetAnd(a, b, d) (g_bitset_simd.and_((d).blocks, (a).blocks, (b).blocks, (d).n_bits))
#define BitSetOr(a, b, d)  (g_bitset_simd.or_((d).blocks, (a).blocks, (b).blocks, (d).n_bits))
#define BitSetXor(a, b, d) (g_bitset_simd.xor_((d).blocks, (a).blocks, (b).blocks, (d).n_bits))
#define BitSetAndNot(a, b, d) (g_bitset_simd.andnot_((d).blocks, (a).blocks, (b).blocks, (d).n_bits))
#define BitSetCount(x) (g_bitset_simd.popcount((x).blocks, (x).n_bits))

// BitMatrix TODO

struct BitMatrix {
    u64 n;
    struct BitSet* rows; // one bitset per row for popcount optimizations
};

// List

#define List(T) CAT(List_, T)
#define ListDef(T) \
    typedef struct List(T) { \
        u64 count, capacity; \
        T *data; \
    } List(T)

ListDef(i32); ListDef(i64); ListDef(u32); ListDef(u64); ListDef(String);

#define LIST_DEFAULT_SIZE 64

#define ListAdd(arena, list, value) \
    do { \
        if (!(list).data) { \
            if ((list).capacity == 0) (list).capacity = LIST_DEFAULT_SIZE; \
            (list).data = ArenaPushArray(arena, typeof(*(list).data), (list).capacity); \
        } \
        if ((list).count == (list).capacity) { \
            (list).capacity *= 2; \
            void* new_data = ArenaPushArray(arena, typeof(value), (list).capacity); \
            MemCopy(new_data, (list).data, (list).count * sizeof(value)); \
            (list).data = new_data; \
        } \
        (list).data[(list).count++] = (value); \
    } while(0)

#define ListGet(list, index) \
    ((list).count > 0 ? (list).data + (index) : 0)

#define ListRemove( list, index) \
    do { \
        if ((list).count > 0) \
            ((list).data[index] = (list).data[--(list).count]) \
    } while(0)

#define ListClear(list) \
    (list).count = 0

// Hashmap

// TODO:
overload u64 Hash(u64 x) { return x*31; }
overload u64 Hash(String str) { return 0;}

overload u64 Eq(u64 a, u64 b) { return a == b; }
overload b32 Eq(String a, String b) { 
    if (a.size != b.size) return false;
    for (u64 i = 0; i < a.size; ++i) if (a.ptr[i] != b.ptr[i]) return false;
    return true;
}

struct MapEntry { u64 hash; u64 index; };
struct MapIndex { b32 exists; u64 index; };
#define Map(K, V) CAT(CAT(Map_, K), CAT(_, V))
#define MapDef(K, V) \
    typedef struct Map(K, V) { \
        u64 count, capacity; \
        struct MapEntry* table; \
        struct { K key; V value; }* kvps; \
    } Map(K, V)

#define HM_EMPTY ~0ll
#define Fix(h_) ((h_) == HM_EMPTY ? 1ll : (h_))

#define MapPut(arena, map, k_, v_) \
    do { \
        if (!(map).table) { \
            if (!(map).capacity) (map).capacity = 1024; \
            (map).count = 0; \
            (map).table = ArenaPushArray(arena, struct MapEntry, (map).capacity); \
            MemFF((map).table, sizeof(struct MapEntry) * (map).capacity); \
            (map).kvps = _ArenaPush(arena, sizeof(*(map).kvps) * (map).capacity, __alignof__(*(map).kvps), false); \
        } \
        u64 hash__ = Hash(k_); hash__ = Fix(hash__); \
        u64 i__ = hash__ & ((map).capacity - 1); \
        for (u64 j__ = 0; j__ < (map).capacity; ++j__) { \
            if ((map).table[i__].hash == HM_EMPTY) { \
                if ((map).count >= (map).capacity * 3 / 4) { LogError("Hashmap full!"); break; } \
                (map).kvps[(map).count].key = (k_); \
                (map).kvps[(map).count].value = (v_); \
                (map).table[i__].hash = hash__; \
                (map).table[i__].index = (map).count; \
                (map).count++; \
                break; \
            } else if((map).table[i__].hash == hash__ && Eq((k_), (map).kvps[((map).table[i__].index)].key)) { \
                (map).kvps[(map).table[i__].index].value = (v_); \
                break; \
            } \
            i__ = (i__ + 1) & ((map).capacity - 1); \
        } \
    } while(0)

#define MapGet(map, k_) ((map).kvps[MapGetIndex(map, k_)].value)

#define MapGetIndex(map, k_) ({ \
        u64 r__ = ~0ll; \
        if ((map).table != 0) { \
            u64 hash__ = Hash(k_); hash__ = Fix(hash__); \
            u64 i__ = hash__ & ((map).capacity - 1); \
            for (u64 j__ = 0; j__ < (map).capacity; ++j__) { \
                struct MapEntry* e__ = (map).table + i__; \
                if (e__->hash == HM_EMPTY) break; \
                if(Eq((k_), (map).kvps[e__->index].key)) { \
                    r__ = (e__->index); \
                    break; \
                } \
                i__ = (i__ + 1) & ((map).capacity - 1); \
            } \
        } \
        (struct MapIndex){ .exists = r__ == ~0ll, .index = r__ };})

#define MapGetOrPut(map, k_, v_) ({ \
        u64 r__ = ~0ll; \
        if (!(map).table) { \
        if (!(map).capacity) (map).capacity = 1024; \
        (map).count = 0; \
        (map).table = ArenaPushArray(arena, struct MapEntry, (map).capacity); \
        MemFF((map).table, sizeof(struct MapEntry) * (map).capacity); \
        (map).kvps = _ArenaPush(arena, sizeof(*(map).kvps) * (map).capacity, __alignof__(*(map).kvps), false); \
        } \
        u64 hash__ = Hash(k_); hash__ = Fix(hash__); \
        u64 i__ = hash__ & ((map).capacity - 1); \
        for (u64 j__ = 0; j__ < (map).capacity; ++j__) { \
        struct MapEntry* e__ = (map).table + i__; \
        if (e__->hash == HM_EMPTY) { \
        if ((map).count >= (map).capacity * 3 / 4) { LogError("Hashmap full!"); __builtin_trap();  break; } \
        e__->hash = hash__; \
        e__->index = (map).count; \
        (map).kvps[(map).count].key = (k_); \
        (map).kvps[(map).count].value = (v_); \
        (map).count++; \
        r__ = e__->index; \
            break; \
        } \
            if(Eq((k_), (map).kvps[e__->index].key)) { \
                r__ = e__->index; \
                break; \
            } \
            i__ = (i__ + 1) & ((map).capacity - 1); \
        } \
    r__ == ~0ll ? 0 : &(map).kvps[r__].value; })

// impl

#ifdef CLIB_BASE_IMPL
#undef CLIB_BASE_IMPL
#include <string.h>
#include <stdarg.h>
#include <stdio.h>
#include <platform.h>

#define LogErrorsToStderr \
void LogError(const char* fmt, ...) { \
    va_list args; \
    va_start(args, fmt); \
    vfprintf(stderr, fmt, args); \
    va_end(args); \
    fputc('\n', stderr); \
    fflush(stderr); \
}

// ----------- Strings ------------

String FromCStr(const char * c_str) {
    String s;
    s.ptr = c_str;
    s.size = strlen(c_str);
    return s;
}

char* StrToCStr(struct Arena* a, String s) {
    char* out = ArenaPushArray(a, char, s.size + 1);
    MemCopy(out, (char*)s.ptr, s.size);
    out[s.size] = '\0';
    return out;
}

String StrSlice(String s, u32 start, u32 end) {
    String out;
    out.size = end - start;
    out.ptr = s.ptr + start;
    return out;
}

b32 StrFind(String s, char c, u64* index) {
    for (u64 i = 0; i < s.size; ++i) if (s.ptr[i] == c) { *index = i; return true; }
    return false;
}

#define STR_BUILDER_DEFAULT_CAPACITY (128ull)

static void __StrBuilderEnsureLargeEnough(struct Arena* arena, StrBuilder* builder, u64 required) {
    if (builder->capacity <= 0) {
        builder->capacity = STR_BUILDER_DEFAULT_CAPACITY;
    }
    if (!builder->buffer) {
        builder->buffer = ArenaPushArray(arena, char, builder->capacity);
    }
    u64 end = builder->used + required + 1; // leave space for null terminator if we want to export c_str
    if (end > builder->capacity) { 
        u64 new_cap = Max(builder->capacity * 2, end);
        char* old = builder->buffer;
        builder->buffer = ArenaPushArray(arena, char, new_cap); 
        memcpy(builder->buffer, old, builder->used);
        builder->capacity = new_cap;
    }
}

u32 StrSplit(struct Arena* arena, String s, char c, String** out_splits) {
    u32 n_splits = 0;
    u64 prev_index = 0;
    String* splits = NULL;
    for (u64 i = 0; i < s.size; ++i) {
        if (s.ptr[i] == c) { 
            u64 n_slice = i - prev_index;
            if (n_slice > 0) {
                String* split = ArenaPush(arena, String);
                if (!splits) splits = split;
                split->size = i - prev_index;
                split->ptr = s.ptr + prev_index;
                n_splits++;
            }
            prev_index = i + 1;
        }
    }
    if (prev_index < s.size) {
        String* split = ArenaPush(arena, String);
        if (!splits) splits = split;
        split->size = s.size - prev_index;
        split->ptr = s.ptr + prev_index;
        n_splits++;
    }

    *out_splits = splits;
    return n_splits;
}

String StrCopy(struct Arena* arena, String from) {
    char* p = ArenaPushArray(arena, char, from.size);
    MemCopy(p, (void*)from.ptr, from.size);
    return (String) {
        .ptr = p,
        .size = from.size
    };
}

void StrBuildStr(struct Arena* arena, StrBuilder* builder, String s) {
    __StrBuilderEnsureLargeEnough(arena, builder, s.size + 1);
    memcpy(builder->buffer + builder->used, s.ptr, s.size);
    builder->used += s.size;
    builder->buffer[builder->used] = '\0'; // in case we need it
}

void StrBuildCStr(struct Arena* arena, StrBuilder* builder, const char* c_str) {
    StrBuildStr(arena, builder, FromCStr(c_str));
}

void StrBuildChar(struct Arena* arena, StrBuilder* builder, char c) {
    __StrBuilderEnsureLargeEnough(arena, builder, 2);
    *(builder->buffer + builder->used) = c;
    builder->used++;
    builder->buffer[builder->used] = '\0'; // in case we need it
}

#define StrBuildF(arena, build, format, ...) (StrBuildFormat(arena, build, format, ## __VA_ARGS__))

void StrBuildFormat(struct Arena* arena, StrBuilder* builder, const char* format, ...) {
    va_list ap;
    va_start(ap, format);
    va_list ap2;
    va_copy(ap2, ap);
    int required = vsnprintf(NULL, 0, format, ap2);
    va_end(ap2);

    if (required >= 0) {
        __StrBuilderEnsureLargeEnough(arena, builder, (u64)required + 1);
        vsnprintf(builder->buffer + builder->used, builder->capacity - builder->used, format, ap);
        builder->used += (u64)required;
        builder->buffer[builder->used] = '\0'; // in case we need it
    }
    va_end(ap);
}

u64 StrBuildMark(StrBuilder* builder) { return builder->used; }
void StrBuildResetTo(StrBuilder* builder, u64 to) { builder->used = to; }
void StrBuildReset(StrBuilder* builder) { builder->used = 0; }

// Data structures

// BitSet (SIMD)

#define BitSetBlockCount(bits) ((bits + 511ull) / 512ull)

struct {
    void (*and_)    (u64* d, u64* a, u64* b, u64 nbits);
    void (*or_)     (u64* d, u64* a, u64* b, u64 nbits);
    void (*xor_)    (u64* d, u64* a, u64* b, u64 nbits);
    void (*andnot_) (u64* d, u64* a, u64* b, u64 nbits); // clear
    u64  (*popcount)(u64* x, u64 nbits);
    u64  (*first)   (u64* x, u64 nbits);
} g_bitset_simd;


#define BitSetBinOp(sfx, target, name, expr) \
    target static void bitset_##name##_##sfx(u64* d, u64* a_, u64* b_, u64 nbits) { \
        u64 nblocks = BitSetBlockCount(nbits); \
        for (u64 i = 0; i < nblocks; ++i) { u512 a = ((u512*)a_)[i], b = ((u512*)b_)[i]; ((u512*)d)[i] = (expr); } \
    }

#define BitSetDefine(sfx, target) \
    BitSetBinOp(sfx, target, and, a & b) \
    BitSetBinOp(sfx, target, or , a | b) \
    BitSetBinOp(sfx, target, xor, a ^ b) \
    BitSetBinOp(sfx, target, andnot, a & ~b) \
    target static u64 bitset_popcount_##sfx(u64* x, u64 nbits) { \
        u512 acc = {0}; \
        u64 nblocks = BitSetBlockCount(nbits); \
        for (u64 i = 0; i < nblocks; ++i) { acc += __builtin_elementwise_popcount(((u512*)x)[i]); } \
        return __builtin_reduce_add(acc); \
    } \

BitSetDefine(avx512, __attribute__((target("avx512f,avx512bw,avx512vl,avx512cd,avx512vpopcntdq"))))
BitSetDefine(avx2,   __attribute__((target("avx2,popcnt"))))
BitSetDefine(base,   )

#define SET_SIMD(sfx) \
    do { \
        g_bitset_simd.and_ = bitset_and_##sfx; \
        g_bitset_simd.or_  = bitset_or_##sfx; \
        g_bitset_simd.xor_  = bitset_xor_##sfx; \
        g_bitset_simd.andnot_  = bitset_andnot_##sfx; \
        g_bitset_simd.popcount  = bitset_popcount_##sfx; \
    } while(0)


struct BitSet ArenaPushBitSet(struct Arena* arena, u64 n_bits) {
    // init simd
    if (!g_bitset_simd.and_) {
        __builtin_cpu_init();
        if (__builtin_cpu_supports("avx512f") && __builtin_cpu_supports("avx512vpopcntdq"))
            SET_SIMD(avx512);
        else if (__builtin_cpu_supports("avx2") && __builtin_cpu_supports("popcnt"))
            SET_SIMD(avx2);
        else 
            SET_SIMD(base);
    }
    u64 n_blocks = BitSetBlockCount(n_bits); \
    return (struct BitSet) {
        .n_bits = n_bits,
        .blocks = (u64*)_ArenaPush(arena, sizeof(u512) * n_blocks, alignof(u512), true)
    };
}

struct BitSet BitSetCopy(struct Arena* arena, struct BitSet other) {
    struct BitSet res = {
        .n_bits = other.n_bits,
        .blocks = (u64*)_ArenaPush(arena, sizeof(u512) * BitSetBlockCount(other.n_bits), alignof(u512), false)
    };
    MemCopy(res.blocks, other.blocks, sizeof(u512) * BitSetBlockCount(res.n_bits));
    return res;
}

void BitSetFill(struct BitSet b) {
    u64 total = BitSetBlockCount(b.n_bits) * 8;   // words
    u64 full  = b.n_bits >> 6;
    u64 tail  = b.n_bits & 63;
    u64 w = 0;
    for (; w < full; w++) b.blocks[w] = ~0ull;
    if (tail) b.blocks[w++] = (1ull << tail) - 1;
    for (; w < total; w++) b.blocks[w] = 0;       // keep padding zero
}

// Bit 0 on the left, space between 64-bit words.
void BitSetPrint(struct BitSet b) {
    printf("BitSet(%llu bits): ", (unsigned long long)b.n_bits);
    for (u64 i = 0; i < b.n_bits; ++i) {
        putchar(((b.blocks[i >> 6] >> (i & 63)) & 1) ? '1' : '0');
        if ((i & 63) == 63 && i + 1 < b.n_bits) putchar(' ');
    }
    putchar('\n');
}

u64 BitSetGetIndices(struct Arena* arena, struct BitSet b, u64** out_indices) {
    u64 mark_scratch = ArenaMark(ArenaScratch());
    b = BitSetCopy(ArenaScratch(), b);

    u64* indices = ArenaPush(arena, u64);
    u64 n_indices = 0;
    for (u64 i = 0; i < (b.n_bits + 63) / 64; ++i) {
        u64* block = b.blocks + i;
        while (*block) {
            u64 index = __builtin_ctzll(*block);
            *block &= ~(1ull << index);
            *ArenaPush(arena, u64) = index;
            n_indices++;
        }
    }

    ArenaResetTo(ArenaScratch(), mark_scratch);
    *out_indices = indices;
    return n_indices;
}

u64 BitSetFirst(struct BitSet b) {
    u64* x = b.blocks;
    u64 nwords = (b.n_bits + 63) / 64;
    for (u64 i = 0; i < nwords; ++i) if (x[i]) return i * 64 + __builtin_ctzll(x[i]);
    return b.n_bits;
}


#endif // CLIB_BASE_IMPLEMENTATION
#endif // CLIB_BASE

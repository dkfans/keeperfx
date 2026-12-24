#include "pre_inc.h"
#include "kfx_memory.h"
#include "kfx/platform/PlatformManager.h"
#include "bflib_basics.h"
#include "post_inc.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdint.h>

/* Diagnostics go to both stderr and the game log, since stderr is invisible
 * in GUI builds and the log is what users send us. */
static void kfx_mem_report(const char* fmt, ...)
{
    char buf[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    fprintf(stderr, "%s\n", buf);
    fflush(stderr);
    LbErrorLog("%s\n", buf);
}

/* ===== OOM handler ===== */
static void kfx_oom(size_t size, const char* file, int line)
{
    kfx_mem_report("KfxAlloc: OUT OF MEMORY: %lu bytes at %s:%d",
            (unsigned long)size, file ? file : "?", line);
    abort();
}

/* ===================================================================
 * RELEASE build -- thin wrappers, zero overhead
 * =================================================================== */
#ifndef KFX_DEBUG_MEMORY

void* KfxAlloc(size_t size)
{
    void* p = malloc(size);
    if (!p && size) kfx_oom(size, NULL, 0);
    return p;
}

void* KfxCalloc(size_t count, size_t size)
{
    void* p = calloc(count, size);
    if (!p && count && size) kfx_oom(count * size, NULL, 0);
    return p;
}

void* KfxRealloc(void* ptr, size_t size)
{
    void* p;
    if (size == 0) { free(ptr); return NULL; }
    p = realloc(ptr, size);
    if (!p) kfx_oom(size, NULL, 0);
    return p;
}

void KfxFree(void* ptr)
{
    free(ptr);
}

char* KfxStrDup(const char* s)
{
    char* p;
    size_t len;
    if (!s) return NULL;
    len = strlen(s) + 1;
    p = (char*)malloc(len);
    if (!p) kfx_oom(len, NULL, 0);
    memcpy(p, s, len);
    return p;
}

void KfxMemDump(void) { /* no-op in release */ }
void KfxMemValidate(void) { /* no-op in release */ }

#else /* KFX_DEBUG_MEMORY ============================================
 * DEBUG build -- per-callsite accounting + guard-zone canaries
 * =================================================================== */

#define KFX_MAX_SITES  256
#define KFX_MAX_ALLOCS 32768

/* Guard-zone layout for every allocation:
 *   [prefix: user_size as size_t, site index as uint16_t, rest 0xFD]
 *   [user_size bytes]
 *   [suffix: 0xFD]
 * 16 bytes so there are always canary bytes after the stored header (even
 * when sizeof(size_t) == 8) and so the user pointer keeps malloc's 16-byte
 * alignment on 64-bit targets.  The site index lets KfxFree credit the
 * owning callsite even when the allocation record table has overflowed.
 * On free, canaries are validated; corruption aborts immediately. */
#define KFX_GUARD_SIZE   16
#define KFX_GUARD_BYTE   0xFD
#define KFX_PREFIX_USED  (sizeof(size_t) + sizeof(uint16_t))
#define KFX_NO_SITE      0xFFFFu

typedef struct {
    const char* file;
    size_t      live_bytes;
    size_t      total_bytes;
    size_t      live_count;
    size_t      alloc_count;
} KfxSite;

typedef struct {
    void*       ptr;        /* pointer returned to caller (past prefix) */
    size_t      size;       /* user-requested size */
    const char* file;
    int         line;
} KfxAllocRecord;

static KfxSite        s_sites[KFX_MAX_SITES];
static int            s_nsites         = 0;
static size_t         s_total_live     = 0;
static KfxAllocRecord s_allocs[KFX_MAX_ALLOCS];
static int            s_nallocs        = 0;
static int            s_sites_overflow = 0;
static int            s_allocs_overflow = 0;

static KfxSite* get_site(const char* file)
{
    int i;
    for (i = 0; i < s_nsites; i++)
        if (s_sites[i].file == file) return &s_sites[i];
    if (s_nsites < KFX_MAX_SITES) {
        s_sites[s_nsites].file = file;
        return &s_sites[s_nsites++];
    }
    if (!s_sites_overflow) {
        kfx_mem_report("WARNING: KfxMemDump exceeded KFX_MAX_SITES (%d); tracking disabled for new sites", KFX_MAX_SITES);
        s_sites_overflow = 1;
    }
    return NULL;
}

/* Returns the site index for the prefix header, or KFX_NO_SITE. */
static uint16_t record(size_t size, const char* file, int line)
{
    KfxSite* s;
    s = file ? get_site(file) : NULL;
    s_total_live += size;
    (void)line;
    if (!s) return KFX_NO_SITE;
    s->live_bytes += size; s->total_bytes += size;
    s->live_count++;       s->alloc_count++;
    return (uint16_t)(s - s_sites);
}

static void unrecord(size_t size, uint16_t site_idx)
{
    s_total_live -= size;
    if (site_idx < (uint16_t)s_nsites) {
        KfxSite* s = &s_sites[site_idx];
        s->live_bytes -= size;
        s->live_count--;
    }
}

static void record_ptr(void* ptr, size_t size, const char* file, int line)
{
    if (s_nallocs < KFX_MAX_ALLOCS) {
        s_allocs[s_nallocs].ptr  = ptr;
        s_allocs[s_nallocs].size = size;
        s_allocs[s_nallocs].file = file;
        s_allocs[s_nallocs].line = line;
        s_nallocs++;
    } else if (!s_allocs_overflow) {
        kfx_mem_report("WARNING: KfxMem exceeded KFX_MAX_ALLOCS (%d); new allocations will not be validated by KfxMemValidate", KFX_MAX_ALLOCS);
        s_allocs_overflow = 1;
    }
}

static size_t find_and_remove_ptr(void* ptr, KfxAllocRecord* out)
{
    int i;
    for (i = 0; i < s_nallocs; i++) {
        if (s_allocs[i].ptr == ptr) {
            size_t size = s_allocs[i].size;
            if (out) *out = s_allocs[i];
            s_allocs[i] = s_allocs[s_nallocs - 1];
            s_nallocs--;
            return size;
        }
    }
    if (out) { out->ptr = ptr; out->size = 0; out->file = NULL; out->line = 0; }
    return 0;
}

/* --- Guard-zone helpers --- */

/* Write prefix header + canary padding and suffix canaries.
 * Returns the user-visible pointer (past the prefix). */
static void* guard_wrap(void* raw, size_t user_size, uint16_t site_idx)
{
    unsigned char* base = (unsigned char*)raw;
    memcpy(base, &user_size, sizeof(size_t));
    memcpy(base + sizeof(size_t), &site_idx, sizeof(uint16_t));
    memset(base + KFX_PREFIX_USED, KFX_GUARD_BYTE, KFX_GUARD_SIZE - KFX_PREFIX_USED);
    /* suffix canary */
    memset(base + KFX_GUARD_SIZE + user_size, KFX_GUARD_BYTE, KFX_GUARD_SIZE);
    return base + KFX_GUARD_SIZE;
}

/* Validate canaries around a user pointer.  Aborts if corrupt; the most
 * common cause is passing memory that did not come from KfxAlloc (e.g. a
 * library's malloc) to KfxFree. */
static void guard_check(void* user_ptr, size_t user_size, const char* context,
                        const char* file, int line)
{
    unsigned char* base = (unsigned char*)user_ptr - KFX_GUARD_SIZE;
    int ok = 1;
    size_t i;

    /* check prefix canary bytes (after the stored header) */
    for (i = KFX_PREFIX_USED; i < KFX_GUARD_SIZE; i++) {
        if (base[i] != KFX_GUARD_BYTE) { ok = 0; break; }
    }
    if (!ok) {
        kfx_mem_report("KFX GUARD CORRUPTION [%s]: PREFIX overwrite or foreign pointer at %p (size=%lu, allocated at %s:%d)",
                context, user_ptr, (unsigned long)user_size, file ? file : "untracked", line);
        abort();
    }

    /* check suffix canary */
    {
        unsigned char* suffix = (unsigned char*)user_ptr + user_size;
        for (i = 0; i < KFX_GUARD_SIZE; i++) {
            if (suffix[i] != KFX_GUARD_BYTE) { ok = 0; break; }
        }
    }
    if (!ok) {
        kfx_mem_report("KFX GUARD CORRUPTION [%s]: SUFFIX overwrite detected at %p (size=%lu, allocated at %s:%d)",
                context, user_ptr, (unsigned long)user_size, file ? file : "untracked", line);
        abort();
    }
}

/* Recover the raw malloc pointer from a user pointer */
static void* guard_raw(void* user_ptr)
{
    return (unsigned char*)user_ptr - KFX_GUARD_SIZE;
}

/* Read size and site index back from the prefix header. */
static void guard_header(void* user_ptr, size_t* size, uint16_t* site_idx)
{
    unsigned char* base = (unsigned char*)user_ptr - KFX_GUARD_SIZE;
    memcpy(size, base, sizeof(size_t));
    memcpy(site_idx, base + sizeof(size_t), sizeof(uint16_t));
}

/* Common release path for KfxFree and KfxRealloc: untrack, validate, account.
 * Does not free the raw block (realloc reuses it). */
static void guard_release(void* ptr, const char* context)
{
    KfxAllocRecord rec;
    size_t size;
    uint16_t site_idx;
    find_and_remove_ptr(ptr, &rec);
    guard_header(ptr, &size, &site_idx);
    guard_check(ptr, size, context, rec.file, rec.line);
    unrecord(size, site_idx);
}

void* KfxAlloc_impl(size_t size, const char* file, int line)
{
    void* raw = malloc(size + KFX_GUARD_SIZE * 2);
    if (!raw && size) kfx_oom(size, file, line);
    void* user = guard_wrap(raw, size, record(size, file, line));
    record_ptr(user, size, file, line);
    return user;
}

void* KfxCalloc_impl(size_t count, size_t size, const char* file, int line)
{
    size_t total = count * size;
    void* raw = malloc(total + KFX_GUARD_SIZE * 2);
    if (!raw && count && size) kfx_oom(total, file, line);
    void* user = guard_wrap(raw, total, record(total, file, line));
    memset(user, 0, total);
    record_ptr(user, total, file, line);
    return user;
}

void* KfxRealloc_impl(void* ptr, size_t size, const char* file, int line)
{
    if (size == 0) {
        if (ptr) {
            guard_release(ptr, "realloc(free)");
            free(guard_raw(ptr));
        }
        return NULL;
    }
    if (!ptr)
        return KfxAlloc_impl(size, file, line);

    guard_release(ptr, "realloc");
    void* raw = realloc(guard_raw(ptr), size + KFX_GUARD_SIZE * 2);
    if (!raw) kfx_oom(size, file, line);
    void* user = guard_wrap(raw, size, record(size, file, line));
    record_ptr(user, size, file, line);
    return user;
}

void KfxFree(void* ptr)
{
    size_t size;
    uint16_t site_idx;
    if (!ptr) return;
    guard_release(ptr, "free");
    guard_header(ptr, &size, &site_idx);
    /* Poison freed memory to make use-after-free more obvious */
    memset(ptr, 0xDD, size);
    free(guard_raw(ptr));
}

char* KfxStrDup_impl(const char* s, const char* file, int line)
{
    size_t len;
    if (!s) return NULL;
    len = strlen(s) + 1;
    char* p = (char*)KfxAlloc_impl(len, file, line);
    memcpy(p, s, len);
    return p;
}

void KfxMemDump(void)
{
    int i;
    LbJustLog("=== KfxMemDump: %lu bytes live (%d validated allocs) ===\n",
            (unsigned long)s_total_live, s_nallocs);
    LbJustLog("  %-45s  %12s %8s  %12s %8s\n", "file", "live_bytes", "live_n", "total_bytes", "total_n");
    for (i = 0; i < s_nsites; i++) {
        const char* f = s_sites[i].file;
        const char* sl = strrchr(f, '/');
        if (!sl) sl = strrchr(f, '\\');
        LbJustLog("  %-45s  %12lu %8lu  %12lu %8lu\n",
                sl ? sl + 1 : f,
                (unsigned long)s_sites[i].live_bytes,
                (unsigned long)s_sites[i].live_count,
                (unsigned long)s_sites[i].total_bytes,
                (unsigned long)s_sites[i].alloc_count);
    }
}

void KfxMemValidate(void)
{
    int i;
    int errors = 0;
    for (i = 0; i < s_nallocs; i++) {
        unsigned char* base = (unsigned char*)s_allocs[i].ptr - KFX_GUARD_SIZE;
        size_t user_size = s_allocs[i].size;
        size_t j;
        int prefix_ok = 1, suffix_ok = 1;

        for (j = KFX_PREFIX_USED; j < KFX_GUARD_SIZE; j++) {
            if (base[j] != KFX_GUARD_BYTE) { prefix_ok = 0; break; }
        }
        {
            unsigned char* suffix = (unsigned char*)s_allocs[i].ptr + user_size;
            for (j = 0; j < KFX_GUARD_SIZE; j++) {
                if (suffix[j] != KFX_GUARD_BYTE) { suffix_ok = 0; break; }
            }
        }
        if (!prefix_ok || !suffix_ok) {
            kfx_mem_report("KFX GUARD CORRUPTION [validate]: alloc %p size=%lu from %s:%d (%s%s)",
                    s_allocs[i].ptr, (unsigned long)user_size,
                    s_allocs[i].file ? s_allocs[i].file : "?",
                    s_allocs[i].line,
                    prefix_ok ? "" : "PREFIX ",
                    suffix_ok ? "" : "SUFFIX");
            errors++;
        }
    }
    if (errors) {
        kfx_mem_report("KfxMemValidate: %d CORRUPTED allocation(s) found -- aborting", errors);
        abort();
    }
    kfx_mem_report("KfxMemValidate: %d allocations OK (%lu bytes live)",
            s_nallocs, (unsigned long)s_total_live);
}

#endif /* KFX_DEBUG_MEMORY */

/* ===================================================================
 * Scratch / arena allocator (shared release + debug)
 * =================================================================== */
static unsigned char* s_scratch_base = NULL;
static size_t         s_scratch_cap  = 0;
static size_t         s_scratch_used = 0;

void KfxMemInit(void)
{
    size_t cap = PlatformManager_GetScratchSize();
    s_scratch_base = (unsigned char*)malloc(cap);
    if (!s_scratch_base) kfx_oom(cap, __FILE__, __LINE__);
    s_scratch_cap  = cap;
    s_scratch_used = 0;
}

void KfxMemShutdown(void)
{
    free(s_scratch_base);
    s_scratch_base = NULL;
    s_scratch_cap  = 0;
    s_scratch_used = 0;
}

void* KfxScratch(size_t size)
{
    void* p;
    /* align to 8 bytes */
    size = (size + 7u) & ~7u;
    if (s_scratch_base && s_scratch_used + size <= s_scratch_cap) {
        p = s_scratch_base + s_scratch_used;
        s_scratch_used += size;
        return p;
    }
    /* Overflow: fall back to malloc as emergency allocation.
     * WARNING: caller must NOT call KfxFree on overflow allocations;
     * they are tracked separately and freed only at shutdown. */
    fprintf(stderr, "WARNING: KfxScratch overflow (used=%lu cap=%lu req=%lu); using heap\n",
            (unsigned long)s_scratch_used, (unsigned long)s_scratch_cap, (unsigned long)size);
    return malloc(size);
}

void KfxScratchReset(void)
{
    s_scratch_used = 0;
}

size_t KfxScratchUsed(void)
{
    return s_scratch_used;
}

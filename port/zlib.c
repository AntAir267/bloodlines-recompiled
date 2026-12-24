/* zlib1.dll's inflate on the host's own zlib. Bloodlines keeps its textures compressed (.ttz):
   MaterialSystem inflates every one as a level loads (inflateInit_, inflate, inflateEnd), and the engine
   uses uncompress. Translated, that was most of the loading time [verified: 18 of 24 stack samples in
   inflate_fast, run 20261221-163209-855]. Same library and stream format, so the same bytes come out.
   Hooked at zlib1.dll's exports (builds/mkconfig.py HOOKS). A stream's state field (+0x1c, the program
   never looks into it) holds our slot number. */
#include <pthread.h>
#include <string.h>
#include <zlib.h>
#include "runtime.h"
#include "funcs.h"

/* zlib 1.2.1's z_stream in program memory: next_in, avail_in, total_in, next_out, avail_out, total_out,
   msg, state, ... data_type +0x2c, adler +0x30 */
#define MAX 64
static struct { int used; z_stream z; } slots[MAX];
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static z_stream *stream_of(uint32_t strm)
{
    uint32_t k = strm ? R32(strm + 0x1c) - 1 : MAX;
    return k < MAX && slots[k].used ? &slots[k].z : NULL;
}

static int inflate_init(CPU *c)                 /* (strm, version, size) */
{
    uint32_t strm = ARG(0);
    int k = 0, r = Z_MEM_ERROR;
    pthread_mutex_lock(&lock);
    while (k < MAX && slots[k].used) k++;
    if (k < MAX) {
        memset(&slots[k], 0, sizeof slots[k]);
        r = inflateInit(&slots[k].z);
        slots[k].used = r == Z_OK;
    }
    pthread_mutex_unlock(&lock);
    if (r == Z_OK) W32(strm + 0x1c, (uint32_t)k + 1);
    else LOG(LOG_ALWAYS, "zlib: inflateInit failed (%d)", r);
    W32(strm + 0x08, 0);
    W32(strm + 0x14, 0);
    W32(strm + 0x18, 0);
    W32(strm + 0x30, 1);
    api_return(c, (uint32_t)r, 0);
    return 1;
}

static int inflate_run(CPU *c)                  /* (strm, flush) */
{
    uint32_t strm = ARG(0);
    int flush = (int)ARG(1), r = Z_STREAM_ERROR;
    z_stream *z = stream_of(strm);
    if (z) {
        uint32_t in = R32(strm), out = R32(strm + 0x0c);
        z->next_in = (Bytef *)gptr(in);
        z->avail_in = R32(strm + 0x04);
        z->next_out = (Bytef *)gptr(out);
        z->avail_out = R32(strm + 0x10);
        uint32_t had_in = z->avail_in, had_out = z->avail_out;
        r = inflate(z, flush);
        W32(strm, in + (had_in - z->avail_in));
        W32(strm + 0x04, z->avail_in);
        W32(strm + 0x08, (uint32_t)z->total_in);
        W32(strm + 0x0c, out + (had_out - z->avail_out));
        W32(strm + 0x10, z->avail_out);
        W32(strm + 0x14, (uint32_t)z->total_out);
        W32(strm + 0x2c, (uint32_t)z->data_type);
        W32(strm + 0x30, (uint32_t)z->adler);
        if (r < 0 && r != Z_BUF_ERROR) LOG(LOG_ALWAYS, "zlib: inflate %d (%s)", r, z->msg ? z->msg : "");
    }
    api_return(c, (uint32_t)r, 0);
    return 1;
}

static int inflate_end(CPU *c)                  /* (strm) */
{
    uint32_t strm = ARG(0);
    z_stream *z = stream_of(strm);
    int r = Z_STREAM_ERROR;
    if (z) {
        r = inflateEnd(z);
        slots[R32(strm + 0x1c) - 1].used = 0;
        W32(strm + 0x1c, 0);
    }
    api_return(c, (uint32_t)r, 0);
    return 1;
}

static int uncompress_all(CPU *c)               /* (dest, destLen *, source, sourceLen) */
{
    uLongf n = R32(ARG(1));
    int r = uncompress((Bytef *)gptr(ARG(0)), &n, (const Bytef *)gptr(ARG(2)), ARG(3));
    if (r == Z_OK) W32(ARG(1), (uint32_t)n);
    api_return(c, (uint32_t)r, 0);
    return 1;
}

void zlib_install(void)
{
    hook_z_inflate_init = inflate_init;
    hook_z_inflate = inflate_run;
    hook_z_inflate_end = inflate_end;
    hook_z_uncompress = uncompress_all;
}

/* The MP3 decoder vaudio_miles asks Miles for (the "ASI codec" provider, mssmp3.asi, left out with
   mss32.dll), on FFmpeg: speech, music and radio are all MP3 files. The entry layout {type, name,
   where to store, subtype} is read from vaudio_miles at 0x100017b0; its fetch callback (0x10001a20)
   takes (user, buffer, bytes, offset), stdcall, and is asked with offset -1, "go on"
   [verified: disassembly for the shape; -1 is Miles' convention, guess]. Output: 16-bit PCM at the
   file's own rate and channels, which the attributes report (the first frame is decoded at the open). */
#include "runtime.h"
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <libavcodec/avcodec.h>

enum { ATTR_RATE = 1, ATTR_WIDTH, ATTR_CHANNELS, ATTR_IN_RATE, ATTR_IN_CHANNELS, ATTR_IN_WIDTH, ATTR_BLOCK };

#define IN_BLOCK 4096
typedef struct {
    int used, eof;
    uint32_t user, fetch, buf;              /* the program's callback, and a buffer it can write to */
    AVCodecContext *dec;
    AVCodecParserContext *parser;
    AVPacket *pkt;
    AVFrame *frame;
    uint8_t in[IN_BLOCK + AV_INPUT_BUFFER_PADDING_SIZE];
    int in_at, in_len;
    int rate, channels;
    uint8_t *pcm;                           /* decoded, not handed over yet */
    int pcm_at, pcm_len, pcm_cap;
} Mp3;
static Mp3 streams[128];
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static Mp3 *stream(uint32_t h) { return h >= 1 && h <= 128 && streams[h - 1].used ? &streams[h - 1] : NULL; }

static void take_frame(Mp3 *m)
{
    AVFrame *f = m->frame;
    int ch = f->ch_layout.nb_channels, out = ch > 2 ? 2 : ch;
    if (!m->rate) m->rate = f->sample_rate, m->channels = out;
    int size = f->nb_samples * m->channels * 2;
    if (m->pcm_at == m->pcm_len) m->pcm_at = m->pcm_len = 0;
    if (m->pcm_len + size > m->pcm_cap) {
        m->pcm_cap = m->pcm_len + size + 65536;
        m->pcm = realloc(m->pcm, (size_t)m->pcm_cap);
    }
    int16_t *o = (int16_t *)(m->pcm + m->pcm_len);
    for (int i = 0; i < f->nb_samples; i++)
        for (int c = 0; c < m->channels; c++) {
            int p = c < ch ? c : 0;
            int v = f->format == AV_SAMPLE_FMT_S16P ? ((int16_t *)f->extended_data[p])[i]
                  : f->format == AV_SAMPLE_FMT_FLTP ? (int)lrintf(((float *)f->extended_data[p])[i] * 32767.0f) : 0;
            *o++ = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
        }
    m->pcm_len += size;
}

/* decodes until there is PCM to hand over; 0 at the end of the data */
static int more(CPU *c, Mp3 *m)
{
    while (m->pcm_at == m->pcm_len) {
        if (m->in_at == m->in_len) {
            if (m->eof) return 0;
            int got = (int)guest_call(c, m->fetch, 4, m->user, m->buf, (uint32_t)IN_BLOCK, 0xffffffffu);
            m->in_at = 0;
            m->in_len = got > 0 && got <= IN_BLOCK ? got : 0;
            memcpy(m->in, gptr(m->buf), (size_t)m->in_len);
            if (!m->in_len) m->eof = 1;
        }
        uint8_t *data;
        int size, used = av_parser_parse2(m->parser, m->dec, &data, &size, m->in + m->in_at, m->in_len - m->in_at,
                                          AV_NOPTS_VALUE, AV_NOPTS_VALUE, 0);
        m->in_at += used;
        if (size) {
            m->pkt->data = data;
            m->pkt->size = size;
            if (avcodec_send_packet(m->dec, m->pkt) >= 0)       /* (a damaged frame is skipped) */
                while (avcodec_receive_frame(m->dec, m->frame) >= 0) take_frame(m);
        } else if (m->eof) {
            return m->pcm_at < m->pcm_len;
        }
    }
    return 1;
}

static void release(Mp3 *m)
{
    av_parser_close(m->parser);
    avcodec_free_context(&m->dec);
    av_packet_free(&m->pkt);
    av_frame_free(&m->frame);
    free(m->pcm);
    uint32_t buf = m->buf;                  /* kept for the slot's next stream */
    memset(m, 0, sizeof *m);
    m->buf = buf;
}

METHOD(asi_open, 3)                         /* (user, fetch callback, size) -> stream, 0 = failed */
{
    pthread_mutex_lock(&lock);
    int k = 0;
    while (k < 128 && streams[k].used) k++;
    if (k < 128) streams[k].used = 1;
    pthread_mutex_unlock(&lock);
    if (k == 128) { LOG(LOG_ALWAYS, "mp3: 128 streams open"); return 0; }
    Mp3 *m = &streams[k];
    const AVCodec *codec = avcodec_find_decoder(AV_CODEC_ID_MP3);
    m->user = ARG(0);
    m->fetch = ARG(1);
    if (!m->buf) m->buf = galloc(IN_BLOCK);
    m->dec = codec ? avcodec_alloc_context3(codec) : NULL;
    m->parser = av_parser_init(AV_CODEC_ID_MP3);
    m->pkt = av_packet_alloc();
    m->frame = av_frame_alloc();
    if (!m->dec || !m->parser || avcodec_open2(m->dec, codec, NULL) < 0 || !more(c, m)) {
        LOG(LOG_ALWAYS, "mp3: a stream did not open (no decoder, or no MP3 data)");
        release(m);
        return 0;
    }
    LOG(LOG_SOUND, "mp3: stream %d open, %d Hz, %d channels", k + 1, m->rate, m->channels);
    return (uint32_t)k + 1;
}

METHOD(asi_close, 1)
{
    Mp3 *m = stream(ARG(0));
    if (m) release(m);
    return 0;
}

METHOD(asi_process, 3)                      /* (stream, buffer, bytes) -> bytes made */
{
    Mp3 *m = stream(ARG(0));
    uint32_t done = 0, want = ARG(2);
    while (m && done < want && more(c, m)) {
        uint32_t n = (uint32_t)(m->pcm_len - m->pcm_at);
        if (n > want - done) n = want - done;
        memcpy(gptr(ARG(1) + done), m->pcm + m->pcm_at, n);
        m->pcm_at += (int)n;
        done += n;
    }
    return done;
}

METHOD(asi_pref, 3)      { return 0; }

METHOD(asi_attribute, 2)                    /* (stream, token) */
{
    Mp3 *m = stream(ARG(0));
    switch (ARG(1)) {
    case ATTR_RATE: case ATTR_IN_RATE: return m ? (uint32_t)m->rate : 44100;
    case ATTR_WIDTH: case ATTR_IN_WIDTH: return 16;
    case ATTR_CHANNELS: case ATTR_IN_CHANNELS: return m ? (uint32_t)m->channels : 2;
    case ATTR_BLOCK: return IN_BLOCK;
    }
    return (uint32_t)-1;
}

/* S32 RIB_find_files_provider(name, file mask, entry, value, flags): one provider */
API(MSS32, _RIB_find_files_provider_20, 5) { return 1; }

/* RIBRESULT RIB_request_interface(provider, name, count, entries): 0 = no error */
API(MSS32, RIB_request_interface, 4)
{
    static const struct { const char *name; void (*fn)(CPU *); uint32_t token; } known[] = {
        {"ASI_stream_open", asi_open, 0}, {"ASI_stream_close", asi_close, 0},
        {"ASI_stream_process", asi_process, 0}, {"ASI_stream_attribute", asi_attribute, 0},
        {"ASI_stream_set_preference", asi_pref, 0},
        {"Output sample rate", NULL, ATTR_RATE}, {"Output sample width", NULL, ATTR_WIDTH},
        {"Output channels", NULL, ATTR_CHANNELS}, {"Input sample rate", NULL, ATTR_IN_RATE},
        {"Input channels", NULL, ATTR_IN_CHANNELS}, {"Input sample width", NULL, ATTR_IN_WIDTH},
        {"Minimum input block size", NULL, ATTR_BLOCK},
    };
    for (uint32_t i = 0; i < ARG(2); i++) {
        uint32_t e = ARG(3) + 16 * i;
        const char *name = gstr(R32(e + 4));
        unsigned k = 0;
        while (k < sizeof known / sizeof known[0] && strcmp(known[k].name, name))
            k++;
        if (k == sizeof known / sizeof known[0]) {
            LOG(LOG_ALWAYS, "mp3: unknown entry %s", name);
            return 1;
        }
        W32(R32(e + 8), known[k].fn ? thunk_addr(known[k].fn, known[k].name) : known[k].token);
    }
    return 0;
}
API(MSS32, RIB_unregister_interface, 4) { return 0; }
API(MSS32, RIB_free_provider_library, 1) { return 0; }

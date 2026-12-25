/* AMBIENT OCCLUSION (option ao = on | off, off until measured; our renderer only, renderer = vulkan):
   soft darkening where surfaces meet, from the scene's depth. Scalable Ambient Obscurance (McGuire,
   Mara, Luebke, HPG 2012) at two scales, carried over from our L.A. Rush port, with its
   shaders (shaders/post/ao_*). Bloodlines' own part is where it runs and the view it takes.

   Where: client.dll's CViewRender::DrawTranslucentRenderables (+0x199ed0, named by its own profiler
   strings): the world and every solid object are drawn, glass, smoke, the hands and the HUD are not
   yet. DrawHelper calls it with the view first (+0x1019ab37). Views into another target (water, monitors:
   not the back buffer's size) are left alone, and it runs once a frame.

   Tests: VTMB_AO="key=value,..." (on 0/1, debug 1: the occlusion alone, 2: the distance; the rest as
   Params); VTMB_AO_TIME=1 logs the passes' GPU time every 300 frames. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "d3d9_bridge.h"
#include "options.h"
#include "funcs.h"
#include "bases.h"

typedef void Obj;
#define M(o, i, T) ((T)VT(o)[i])
#define REL(o) do { if (o) { M(o, 2, ULONG (*)(Obj *))(o); (o) = NULL; } } while (0)
static HRESULT d_GetBackBuffer(Obj *d, Obj **o) { return M(d, 18, HRESULT (*)(Obj *, UINT, UINT, D3DBACKBUFFER_TYPE, Obj **))(d, 0, 0, D3DBACKBUFFER_TYPE_MONO, o); }
static HRESULT d_CreateTexture(Obj *d, UINT w, UINT h, DWORD usage, D3DFORMAT f, Obj **o) { return M(d, 23, HRESULT (*)(Obj *, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, Obj **, HANDLE *))(d, w, h, 1, usage, f, D3DPOOL_DEFAULT, o, NULL); }
static HRESULT d_StretchRect(Obj *d, Obj *a, Obj *b) { return M(d, 34, HRESULT (*)(Obj *, Obj *, const RECT *, Obj *, const RECT *, D3DTEXTUREFILTERTYPE))(d, a, NULL, b, NULL, D3DTEXF_NONE); }
static HRESULT d_SetRenderTarget(Obj *d, Obj *s) { return M(d, 37, HRESULT (*)(Obj *, DWORD, Obj *))(d, 0, s); }
static HRESULT d_GetRenderTarget(Obj *d, Obj **s) { return M(d, 38, HRESULT (*)(Obj *, DWORD, Obj **))(d, 0, s); }
static HRESULT d_SetDepthStencilSurface(Obj *d, Obj *s) { return M(d, 39, HRESULT (*)(Obj *, Obj *))(d, s); }
static HRESULT d_GetDepthStencilSurface(Obj *d, Obj **s) { return M(d, 40, HRESULT (*)(Obj *, Obj **))(d, s); }
static void d_SetRenderState(Obj *d, DWORD st, DWORD v) { M(d, 57, HRESULT (*)(Obj *, D3DRENDERSTATETYPE, DWORD))(d, (D3DRENDERSTATETYPE)st, v); }
static HRESULT d_CreateStateBlock(Obj *d, Obj **o) { return M(d, 59, HRESULT (*)(Obj *, D3DSTATEBLOCKTYPE, Obj **))(d, D3DSBT_ALL, o); }
static void d_SetTexture(Obj *d, DWORD s, Obj *t) { M(d, 65, HRESULT (*)(Obj *, DWORD, Obj *))(d, s, t); }
static void d_SetSamplerState(Obj *d, DWORD s, D3DSAMPLERSTATETYPE t, DWORD v) { M(d, 69, HRESULT (*)(Obj *, DWORD, D3DSAMPLERSTATETYPE, DWORD))(d, s, t, v); }
static void d_SetScissorRect(Obj *d, const RECT *r) { M(d, 75, HRESULT (*)(Obj *, const RECT *))(d, r); }
static void d_GetScissorRect(Obj *d, RECT *r) { M(d, 76, HRESULT (*)(Obj *, RECT *))(d, r); }
static void d_DrawPrimitiveUP(Obj *d, const void *v, UINT stride) { M(d, 83, HRESULT (*)(Obj *, D3DPRIMITIVETYPE, UINT, const void *, UINT))(d, D3DPT_TRIANGLESTRIP, 2, v, stride); }
static HRESULT d_CreateVertexDeclaration(Obj *d, const D3DVERTEXELEMENT9 *e, Obj **o) { return M(d, 86, HRESULT (*)(Obj *, const D3DVERTEXELEMENT9 *, Obj **))(d, e, o); }
static void d_SetVertexDeclaration(Obj *d, Obj *o) { M(d, 87, HRESULT (*)(Obj *, Obj *))(d, o); }
static HRESULT d_CreateVertexShader(Obj *d, const uint32_t *c, Obj **o) { return M(d, 91, HRESULT (*)(Obj *, const DWORD *, Obj **))(d, (const DWORD *)c, o); }
static void d_SetVertexShader(Obj *d, Obj *o) { M(d, 92, HRESULT (*)(Obj *, Obj *))(d, o); }
static HRESULT d_CreatePixelShader(Obj *d, const uint32_t *c, Obj **o) { return M(d, 106, HRESULT (*)(Obj *, const DWORD *, Obj **))(d, (const DWORD *)c, o); }
static void d_SetPixelShader(Obj *d, Obj *o) { M(d, 107, HRESULT (*)(Obj *, Obj *))(d, o); }
static void d_SetPixelShaderConstantF(Obj *d, UINT r, const float *v, UINT n) { M(d, 109, HRESULT (*)(Obj *, UINT, const float *, UINT))(d, r, v, n); }
static void d_SetPixelShaderConstantI(Obj *d, UINT r, const int *v, UINT n) { M(d, 111, HRESULT (*)(Obj *, UINT, const int *, UINT))(d, r, v, n); }
static HRESULT t_GetSurfaceLevel(Obj *t, Obj **s) { return M(t, 18, HRESULT (*)(Obj *, UINT, Obj **))(t, 0, s); }
static void s_GetDesc(Obj *s, D3DSURFACE_DESC *dd) { M(s, 12, HRESULT (*)(Obj *, D3DSURFACE_DESC *))(s, dd); }
static void sb_Capture(Obj *b) { M(b, 4, HRESULT (*)(Obj *))(b); }
static void sb_Apply(Obj *b) { M(b, 5, HRESULT (*)(Obj *))(b); }

static HRESULT d_CreateQuery(Obj *d, D3DQUERYTYPE t, Obj **o) { return M(d, 118, HRESULT (*)(Obj *, D3DQUERYTYPE, Obj **))(d, t, o); }
static void q_Issue(Obj *q) { M(q, 6, HRESULT (*)(Obj *, DWORD))(q, D3DISSUE_END); }
static HRESULT q_GetData(Obj *q, void *v, DWORD n) { return M(q, 7, HRESULT (*)(Obj *, void *, DWORD, DWORD))(q, v, n, 0); }
extern const uint32_t post_ao_quad[], post_ao_lin[], post_ao_occl[], post_ao_blur[], post_ao_comp[];
#define D3DFMT_INTZ ((D3DFORMAT)0x5a544e49)     /* MAKEFOURCC('I','N','T','Z') */
#define MAXN 32

typedef struct {
    int on, debug, n, n2;
    float r, i, bias, eps;              /* the near scale: radius (world units), intensity, the dot's
                                           bias, the distance's epsilon */
    float px;                           /* the most half-sized pixels its radius takes */
    float r2, i2, bias2, px2;           /* the far scale's (n2 0: none) */
    float fs, fe;                       /* the fade with distance: start, end (world units) */
    float lo, hi;                       /* bright pixels kept: brightest channel from lo (all the
                                           occlusion) to hi (none) */
    float sharp, us;                    /* the blur's and the upsample's sharpness by distance */
    float dunit;                        /* debug 2: the distance shown wrapping every so many units */
} Params;

/* the view: its projection (p..), viewport (x, y, w, h); the depth buffer's d = dz + dp / z, dmax its far
   end; the world's up in view space */
typedef struct { float p00, p11, p20, p21; float x, y, w, h; float dz, dp, dmax; float up[3]; } View;

static Params base;
static int inited, failed;
static Obj *dev, *bb;                   /* the device; its back buffer (pointer only) */
static Obj *depth_tex, *depth_surf;     /* the scene's depth (INTZ) */
static Obj *lin_tex, *lin_surf;         /* half size: the distance (R32F) */
static Obj *ao_tex[2], *ao_surf[2];     /* half size: the occlusion (R32F) */
static Obj *copy_tex, *copy_surf;       /* the scene copied (its brightness for the composite) */
static UINT cur_w, cur_h, half_w, half_h;
static D3DFORMAT cur_fmt;
static Obj *vs, *ps_lin, *ps_occl, *ps_blur, *ps_comp, *decl;
static Obj *saved;
static unsigned long done_frame = (unsigned long)-1;

/* GPU time (VTMB_AO_TIME) */
#define TQ 4
static int timing;
static Obj *tq_begin[TQ], *tq_end[TQ], *tq_freq;
static int tq_used[TQ], tq_next;
static UINT64 tq_hz;
static double tq_sum;
static int tq_n;

/* SAO's turns of the spiral for N samples (well spread for that N) */
static const int turns[MAXN] = {1, 1, 2, 3, 2, 5, 2, 3, 2, 3, 3, 5, 5, 3, 4, 7, 5, 5, 7, 9, 8, 5, 5, 7, 7, 7, 8, 5, 8, 11, 12, 7};

static void parse(Params *p, const char *s)
{
    while (s && *s) {
        char key[16] = "";
        int n = 0;
        while (*s && *s != '=' && *s != ',' && *s != ';' && n < 15) key[n++] = *s++;
        key[n] = 0;
        float v = 0;
        if (*s == '=') v = strtof(s + 1, (char **)&s);
        if (!strcmp(key, "on")) p->on = v != 0;
        else if (!strcmp(key, "debug")) p->debug = (int)v;
        else if (!strcmp(key, "n")) p->n = (int)v;
        else if (!strcmp(key, "r")) p->r = v;
        else if (!strcmp(key, "i")) p->i = v;
        else if (!strcmp(key, "bias")) p->bias = v;
        else if (!strcmp(key, "eps")) p->eps = v;
        else if (!strcmp(key, "fs")) p->fs = v;
        else if (!strcmp(key, "fe")) p->fe = v;
        else if (!strcmp(key, "px")) p->px = v;
        else if (!strcmp(key, "n2")) p->n2 = (int)v;
        else if (!strcmp(key, "r2")) p->r2 = v;
        else if (!strcmp(key, "i2")) p->i2 = v;
        else if (!strcmp(key, "bias2")) p->bias2 = v;
        else if (!strcmp(key, "px2")) p->px2 = v;
        else if (!strcmp(key, "lo")) p->lo = v;
        else if (!strcmp(key, "hi")) p->hi = v;
        else if (!strcmp(key, "sharp")) p->sharp = v;
        else if (!strcmp(key, "us")) p->us = v;
        else if (!strcmp(key, "dunit")) p->dunit = v;
        while (*s && *s != ',' && *s != ';') s++;
        if (*s == ',') s++;
        else break;
    }
    if (p->n < 4) p->n = 4;
    if (p->n > MAXN) p->n = MAXN;
    if (p->n2 < 0) p->n2 = 0;
    if (p->n2 > MAXN) p->n2 = MAXN;
}

/* distances in Source's units (about 40 to a metre [guess]) */
static void init(void)
{
    if (inited) return;
    inited = 1;
    base = (Params){.n = 12, .r = 24, .i = 0.8f, .bias = 1, .eps = 4.5f, .fs = 1500, .fe = 3500, .px = 80,
                    .n2 = 8, .r2 = 96, .i2 = 0.5f, .bias2 = 4, .px2 = 160, .lo = 0.5f, .hi = 0.85f, .sharp = 8, .us = 16};
    base.on = !strcasecmp(option_str("ao", "off"), "on");
    parse(&base, port_getenv("AO"));
    timing = port_getenv("AO_TIME") != NULL;
    if (base.on) LOG(LOG_ALWAYS, "ambient occlusion on");
}

/* the menu's switch (port/edition.c) */
int ao_on(void) { init(); return base.on && !failed; }
void ao_set(int on) { init(); base.on = on; }

static void release_targets(void)
{
    REL(depth_surf); REL(depth_tex); REL(lin_surf); REL(lin_tex); REL(copy_surf); REL(copy_tex);
    for (int i = 0; i < 2; i++) { REL(ao_surf[i]); REL(ao_tex[i]); }
    cur_w = cur_h = 0;
}

static int give_up(const char *what, HRESULT r)
{
    LOG(LOG_ALWAYS, "ambient occlusion: %s failed (%08x): off", what, (unsigned)r);
    release_targets();
    REL(saved);
    failed = 1;
    return 0;
}

/* shaders, the state block, and targets of the depth buffer's size: made on first use */
static int resources(Obj *d, UINT w, UINT h, D3DFORMAT fmt)
{
    HRESULT r;
    if (!vs) {
        static const D3DVERTEXELEMENT9 el[] = {
            {0, 0, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
            {0, 16, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
            D3DDECL_END()};
        if ((r = d_CreateVertexShader(d, post_ao_quad, &vs)) < 0) return give_up("ao_quad.vsh", r);
        if ((r = d_CreatePixelShader(d, post_ao_lin, &ps_lin)) < 0) return give_up("ao_lin.psh", r);
        if ((r = d_CreatePixelShader(d, post_ao_occl, &ps_occl)) < 0) return give_up("ao_occl.psh", r);
        if ((r = d_CreatePixelShader(d, post_ao_blur, &ps_blur)) < 0) return give_up("ao_blur.psh", r);
        if ((r = d_CreatePixelShader(d, post_ao_comp, &ps_comp)) < 0) return give_up("ao_comp.psh", r);
        if ((r = d_CreateVertexDeclaration(d, el, &decl)) < 0) return give_up("the vertex declaration", r);
    }
    if (!saved && (r = d_CreateStateBlock(d, &saved)) < 0)
        return give_up("the state block", r);
    if (cur_w == w && cur_h == h && cur_fmt == fmt && depth_tex)
        return 1;
    release_targets();
    if ((r = d_CreateTexture(d, w, h, D3DUSAGE_DEPTHSTENCIL, D3DFMT_INTZ, &depth_tex)) < 0)
        return give_up("the depth texture (INTZ)", r);
    t_GetSurfaceLevel(depth_tex, &depth_surf);
    half_w = (w + 1) / 2;
    half_h = (h + 1) / 2;
    if ((r = d_CreateTexture(d, half_w, half_h, D3DUSAGE_RENDERTARGET, D3DFMT_R32F, &lin_tex)) < 0)
        return give_up("the half-sized distance", r);
    t_GetSurfaceLevel(lin_tex, &lin_surf);
    for (int i = 0; i < 2; i++) {
        if ((r = d_CreateTexture(d, half_w, half_h, D3DUSAGE_RENDERTARGET, D3DFMT_R32F, &ao_tex[i])) < 0)
            return give_up("the half-sized occlusion", r);
        t_GetSurfaceLevel(ao_tex[i], &ao_surf[i]);
    }
    if ((r = d_CreateTexture(d, w, h, D3DUSAGE_RENDERTARGET, fmt, &copy_tex)) < 0)
        return give_up("the scene's copy", r);
    t_GetSurfaceLevel(copy_tex, &copy_surf);
    cur_w = w;
    cur_h = h;
    cur_fmt = fmt;
    LOG(LOG_ALWAYS, "ambient occlusion: depth %ux%u, occlusion %ux%u", w, h, half_w, half_h);
    return 1;
}

/* a quad over the whole bound target (w x h) */
static void quad(Obj *d, UINT w, UINT h)
{
    float px = 1.0f / (float)w, py = 1.0f / (float)h;      /* half a pixel in clip space */
    float l = -1.0f - px, r = 1.0f - px, t = 1.0f + py, b = -1.0f + py;
    const float v[4][6] = {{l, t, 0, 1, 0, 0}, {r, t, 0, 1, 1, 0}, {l, b, 0, 1, 0, 1}, {r, b, 0, 1, 1, 1}};
    d_DrawPrimitiveUP(d, v, sizeof v[0]);
}

static void sampler(Obj *d, DWORD s)
{
    d_SetSamplerState(d, s, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    d_SetSamplerState(d, s, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    d_SetSamplerState(d, s, D3DSAMP_MINFILTER, D3DTEXF_POINT);
    d_SetSamplerState(d, s, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
    d_SetSamplerState(d, s, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
    d_SetSamplerState(d, s, D3DSAMP_SRGBTEXTURE, FALSE);
}

static void timing_mark(Obj *d, int end)
{
    if (!timing) return;
    if (!tq_freq) {
        if (d_CreateQuery(d, D3DQUERYTYPE_TIMESTAMPFREQ, &tq_freq) < 0) { timing = 0; return; }
        for (int i = 0; i < TQ; i++)
            if (d_CreateQuery(d, D3DQUERYTYPE_TIMESTAMP, &tq_begin[i]) < 0 ||
                d_CreateQuery(d, D3DQUERYTYPE_TIMESTAMP, &tq_end[i]) < 0) { timing = 0; return; }
        q_Issue(tq_freq);
    }
    int i = tq_next;
    if (!end) {
        if (tq_used[i]) {                       /* (the pair issued TQ runs ago, if it is ready) */
            UINT64 a, b;
            if (!tq_hz) q_GetData(tq_freq, &tq_hz, sizeof tq_hz);
            if (tq_hz && q_GetData(tq_begin[i], &a, sizeof a) == S_OK &&
                q_GetData(tq_end[i], &b, sizeof b) == S_OK) {
                tq_sum += (double)(b - a) * 1000.0 / (double)tq_hz;
                if (++tq_n == 300) {
                    LOG(LOG_ALWAYS, "ambient occlusion: GPU %.3f ms a run (300 runs, %ux%u)", tq_sum / tq_n, cur_w, cur_h);
                    tq_sum = 0;
                    tq_n = 0;
                }
            }
        }
        q_Issue(tq_begin[i]);
    } else {
        q_Issue(tq_end[i]);
        tq_used[i] = 1;
        tq_next = (i + 1) % TQ;
    }
}

static void run(Obj *d, Obj *rt, const D3DSURFACE_DESC *rd, Obj *ds, const Params *p, const View *v)
{
    if (!resources(d, rd->Width, rd->Height, rd->Format)) return;
    RECT scissor;
    sb_Capture(saved);
    d_GetScissorRect(d, &scissor);
    /* the depth into our texture (inside the scene: the patch allows it there, where an EndScene
       would make DXVK flush mid-frame) */
    HRESULT hr = d_StretchRect(d, ds, depth_surf);
    if (hr < 0) {
        sb_Apply(saved);
        give_up("the depth copy (StretchRect into INTZ: DXVK needs a patch for it)", hr);
        return;
    }
    d_SetDepthStencilSurface(d, NULL);
    d_StretchRect(d, rt, copy_surf);       /* (the scene: resolved with antialiasing) */

    static const DWORD rs[][2] = {
        {D3DRS_ZENABLE, D3DZB_FALSE}, {D3DRS_ZWRITEENABLE, FALSE}, {D3DRS_STENCILENABLE, FALSE},
        {D3DRS_ALPHATESTENABLE, FALSE}, {D3DRS_ALPHABLENDENABLE, FALSE}, {D3DRS_CULLMODE, D3DCULL_NONE},
        {D3DRS_FOGENABLE, FALSE}, {D3DRS_COLORWRITEENABLE, 0xf}, {D3DRS_SRGBWRITEENABLE, FALSE},
        {D3DRS_SCISSORTESTENABLE, FALSE}, {D3DRS_CLIPPLANEENABLE, 0}, {D3DRS_FILLMODE, D3DFILL_SOLID},
        {D3DRS_SEPARATEALPHABLENDENABLE, FALSE}, {D3DRS_BLENDOP, D3DBLENDOP_ADD}};
    for (size_t i = 0; i < sizeof rs / sizeof rs[0]; i++)
        d_SetRenderState(d, rs[i][0], rs[i][1]);
    d_SetVertexDeclaration(d, decl);
    d_SetVertexShader(d, vs);
    for (DWORD s = 0; s < 4; s++)
        sampler(d, s);
    for (DWORD s = 1; s < 8; s++)
        d_SetTexture(d, s, NULL);

    float W = (float)rd->Width, H = (float)rd->Height, w2 = (float)half_w, h2 = (float)half_h;
    /* the distance at half size */
    float lc[8] = {-0.5f / W, -0.5f / H, 0, 0, v->dz, v->dp, v->dmax, 0};
    d_SetRenderTarget(d, lin_surf);
    d_SetPixelShader(d, ps_lin);
    d_SetTexture(d, 0, depth_tex);
    d_SetPixelShaderConstantF(d, 0, lc, 2);
    quad(d, half_w, half_h);

    /* the occlusion: a half-sized pixel u sits at the full-sized 2 u w2 - 1/2 (its top-left one) */
    float ax = 4.0f * w2 / (v->w * v->p00), bx = (2.0f * (-0.5f - v->x) / v->w - 1.0f - v->p20) / v->p00;
    float ay = -4.0f * h2 / (v->h * v->p11), by = (1.0f + 2.0f * (0.5f + v->y) / v->h - v->p21) / v->p11;
    float r = p->r, n = (float)p->n;
    float step = 6.28318531f * (float)turns[p->n - 1] / n;
    float k = p->i * 5.0f / (n * powf(r, 5.0f));
    float fe = p->fe > p->fs + 1.0f ? p->fe : p->fs + 1.0f;
    float r2 = p->r2 > 1.0f ? p->r2 : 1.0f, n2 = (float)(p->n2 ? p->n2 : 1);
    float step2 = 6.28318531f * (float)turns[(p->n2 ? p->n2 : 1) - 1] / n2;
    float k2 = p->n2 ? p->i2 * 5.0f / (n2 * powf(r2, 5.0f)) : 0.0f;
    float oc[56] = {1.0f / w2, 1.0f / h2, 0, 0,
                    ax, ay, bx, by,
                    r, r * r, r * fabsf(v->p11) * v->h * 0.25f, p->px,
                    k, p->bias, p->eps, 0,
                    p->fs, 1.0f / (fe - p->fs), fe, 0,
                    cosf(step), sinf(step), 1.0f / n, 0,
                    w2, h2, 0, 0,
                    r2, r2 * r2, r2 * fabsf(v->p11) * v->h * 0.25f, p->px2,
                    k2, p->bias2, p->eps * r2 * r2 / (r * r), 0,
                    cosf(step2), sinf(step2), 1.0f / n2, 0,
                    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                    v->up[0], v->up[1], v->up[2], 2.0f};
    const int oi[8] = {p->n, 0, 0, 0, p->n2, 0, 0, 0};
    d_SetRenderTarget(d, ao_surf[0]);
    d_SetPixelShader(d, ps_occl);
    d_SetTexture(d, 0, lin_tex);
    d_SetPixelShaderConstantF(d, 0, oc, 14);
    d_SetPixelShaderConstantI(d, 0, oi, 2);
    quad(d, half_w, half_h);

    /* blurred across, then down */
    d_SetPixelShader(d, ps_blur);
    for (int pass = 0; pass < 2; pass++) {
        float sx = pass ? 0 : 1.0f / w2, sy = pass ? 1.0f / h2 : 0;
        float bc[20] = {sx, sy, 0, 0, 2 * sx, 2 * sy, 0, 0, 3 * sx, 3 * sy, 0, 0, 4 * sx, 4 * sy, 0, 0, p->sharp, 0, 0, 0};
        d_SetRenderTarget(d, ao_surf[!pass]);
        d_SetTexture(d, 0, ao_tex[pass]);
        d_SetTexture(d, 1, lin_tex);
        d_SetPixelShaderConstantF(d, 0, bc, 5);
        quad(d, half_w, half_h);
    }

    /* into the scene, within the view's viewport */
    float cc[20] = {W * 0.5f, H * 0.5f, 1.0f / w2, 1.0f / h2,
                    v->dz, v->dp, v->dmax, 0,
                    fe, p->us, p->debug == 2 ? 1.0f : 0.0f, p->debug == 2 && p->dunit > 0 ? 1.0f / p->dunit : 0.1f,
                    1.0f / w2, 0, 0, 1.0f / h2,
                    p->debug ? 2.0f : p->lo, p->debug || p->hi <= p->lo ? 1.0f : 1.0f / (p->hi - p->lo), 0, 0};
    d_SetRenderTarget(d, rt);
    RECT vr = {(LONG)v->x, (LONG)v->y, (LONG)(v->x + v->w), (LONG)(v->y + v->h)};
    d_SetScissorRect(d, &vr);
    d_SetRenderState(d, D3DRS_SCISSORTESTENABLE, TRUE);
    if (!p->debug) {
        d_SetRenderState(d, D3DRS_ALPHABLENDENABLE, TRUE);
        d_SetRenderState(d, D3DRS_SRCBLEND, D3DBLEND_ZERO);
        d_SetRenderState(d, D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR);
        d_SetRenderState(d, D3DRS_COLORWRITEENABLE, 0x7);
    }
    d_SetPixelShader(d, ps_comp);
    d_SetTexture(d, 0, depth_tex);
    d_SetTexture(d, 1, ao_tex[0]);
    d_SetTexture(d, 3, lin_tex);
    d_SetTexture(d, 2, copy_tex);
    d_SetPixelShaderConstantF(d, 0, cc, 5);
    quad(d, rd->Width, rd->Height);

    /* the game's: depth buffer, scissor, then every state (the viewport too) */
    d_SetDepthStencilSurface(d, ds);
    d_SetScissorRect(d, &scissor);
    sb_Apply(saved);
}

/* The runtime's d3d9.c tells d3d9_msaa.c of the device after CreateDevice / Reset and before Reset
   (-Wl,--wrap): the back buffer, and our targets gone before a Reset. */
void __real_msaa_device(void *d);
void __real_msaa_reset(void);
void __wrap_msaa_device(void *d)
{
    __real_msaa_device(d);
    init();
    dev = d;
    Obj *o = NULL;
    bb = NULL;
    if (d_GetBackBuffer(d, &o) >= 0 && o) {
        bb = o;
        M(o, 2, ULONG (*)(Obj *))(o);
    }
}
void __wrap_msaa_reset(void)
{
    release_targets();
    REL(saved);
    for (int i = 0; i < TQ; i++) { REL(tq_begin[i]); REL(tq_end[i]); tq_used[i] = 0; }
    REL(tq_freq);
    __real_msaa_reset();
}

/* the game's CViewSetup [verified: run 20261222-000658-325, sp_theatre at 1280x800: x, y, 1280, 800; 85.28 and at
   +0x30 its half angle's tangent; angles 0 -158 0; 0.5 and 28400, then the hands' own fov, near and far] */
#define VS_X 0x04
#define VS_FOV 0x28
#define VS_ANGLES 0x50
#define VS_ZNEAR 0x5c
static float rf(uint32_t a) { union { uint32_t u; float f; } x = {R32(a)}; return x.f; }

static int view_of(uint32_t a, View *v)
{
    float fov = rf(a + VS_FOV), n = rf(a + VS_ZNEAR), f = rf(a + VS_ZNEAR + 4), pitch = rf(a + VS_ANGLES) * 0.01745329f;
    v->x = (float)(int32_t)R32(a + VS_X); v->y = (float)(int32_t)R32(a + VS_X + 4);
    v->w = (float)(int32_t)R32(a + VS_X + 8); v->h = (float)(int32_t)R32(a + VS_X + 12);
    if (!(fov > 1 && fov < 179 && n > 0.01f && f > n * 2 && f < 1e7f && v->w >= 64 && v->h >= 64 && v->w <= 16384 && v->h <= 16384))
        return 0;
    v->p00 = 1.0f / tanf(fov * 0.5f * 0.01745329f);
    v->p11 = v->p00 * v->w / v->h;
    v->p20 = v->p21 = 0;
    v->dz = f / (f - n);
    v->dp = -f * n / (f - n);
    v->dmax = 1;
    /* Source's angles: pitch down positive, z up (the roll left out) */
    v->up[0] = 0; v->up[1] = cosf(pitch); v->up[2] = -sinf(pitch);
    return 1;
}

static int translucents(CPU *c)
{
    if (failed || !inited || !base.on || !dev || done_frame == frame_count) return 0;
    /* the call in DrawHelper alone (it returns to +0x19ab3f): the 3D sky's (+0x19d8ab) comes first in a frame, over the
       whole target with its own depth, and the world is drawn over it */
    if ((R32(c->esp) & 0xffff) != 0xab3f) return 0;
    View v;
    if (!view_of(ARG(0), &v)) return 0;
    Obj *rt = NULL, *ds = NULL;
    d3d_lock();
    if (d_GetRenderTarget(dev, &rt) >= 0 && rt) {
        if (d_GetDepthStencilSurface(dev, &ds) < 0) ds = NULL;
        D3DSURFACE_DESC rd, dd, bd;
        s_GetDesc(rt, &rd);
        if (ds && bb) {
            s_GetDesc(ds, &dd);
            s_GetDesc(bb, &bd);
            if (rd.Width == bd.Width && rd.Height == bd.Height && dd.Width == rd.Width && dd.Height == rd.Height) {
                static int once;
                if (!once) {
                    once = 1;
                    LOG(LOG_ALWAYS, "ambient occlusion: from frame %lu, target %ux%u format %u, depth format %u, view %gx%g fov p00 %g p11 %g",
                        frame_count + 1, rd.Width, rd.Height, (unsigned)rd.Format, (unsigned)dd.Format, v.w, v.h, v.p00, v.p11);
                }
                done_frame = frame_count;
                timing_mark(dev, 0);
                run(dev, rt, &rd, ds, &base, &v);
                timing_mark(dev, 1);
            }
        }
        REL(rt);
        REL(ds);
    }
    d3d_unlock();
    return 0;
}

void ao_install(void) { hook_translucents = translucents; }

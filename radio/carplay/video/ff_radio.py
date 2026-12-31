"""Zmiany w FFmpeg 2.8.22 (LGPL 2.1) dla procesora radia: kod dekodera nie miesci sie w 16 KB pamieci podrecznej, wiec kazdy blok 16x16 wczytywal go od nowa.
Dekodowanie idzie w dwoch etapach: najpierw odczyt CABAC dla calego wiersza blokow, potem ich rysowanie. Wynik bez zmian co do bitu. Zrodla FFmpeg zostaja nietkniete, zmieniona kopia powstaje przy budowie."""

GROUP = '''
/* ---- radio: dwa etapy ---- */
#ifndef HY_GRP
#define HY_GRP 50                                       /* caly wiersz 800 pikseli */
#endif
typedef struct {
    DECLARE_ALIGNED(32, int16_t, coef)[16 * 48 + 16];       /* Y od 0, Cb od 256, Cr od 512; po rysowaniu znow zera */
    int16_t dc[16];
    uint32_t mv[16];uint8_t ref[4];uint16_t sub[4];uint32_t nnz[30], ipm[10];
    int chroma_pred_mode, intra16x16_pred_mode, cbp, qscale, chroma_qp[2], mb_x, mb_xy, top_type;
    unsigned topleft, topright;const uint8_t *pcm;
} HYSlot;
static HYSlot hy_slot[HY_GRP];
static H264SliceContext hy_rs;                               /* kontekst rysowania: osobny, zeby nie ruszac stanu odczytu */
static int hy_n;
static void hy_begin(H264SliceContext *sl)
{
    hy_rs = *sl;hy_n = 0;sl->mb = hy_slot[0].coef;
}
static void hy_end(H264SliceContext *sl) { sl->mb = sl->mb_store; }
static av_noinline void hy_save(const H264Context *h, H264SliceContext *sl)
{
    HYSlot *p = &hy_slot[hy_n++];const int t = h->cur_pic.mb_type[sl->mb_xy];int i;
    const uint32_t *mv = (const uint32_t *)sl->mv_cache[0];
    p->mb_x = sl->mb_x;p->mb_xy = sl->mb_xy;p->cbp = sl->cbp;p->qscale = sl->qscale;p->chroma_qp[0] = sl->chroma_qp[0];p->chroma_qp[1] = sl->chroma_qp[1];
    if (IS_INTRA(t)) {
        const uint32_t *a = (const uint32_t *)sl->intra4x4_pred_mode_cache;
        for (i = 0; i < 10; i++) p->ipm[i] = a[i];
        p->chroma_pred_mode = sl->chroma_pred_mode;p->intra16x16_pred_mode = sl->intra16x16_pred_mode;p->topleft = sl->topleft_samples_available;p->topright = sl->topright_samples_available;
        p->top_type = sl->top_type;p->pcm = sl->intra_pcm_ptr;
        if (IS_INTRA16x16(t)) memcpy(p->dc, sl->mb_luma_dc[0], sizeof(p->dc));
    } else {
        for (i = 0; i < 4; i++) p->ref[i] = sl->ref_cache[0][scan8[4 * i]];
        if (IS_8X8(t)) { for (i = 0; i < 16; i++) p->mv[i] = mv[scan8[i]];memcpy(p->sub, sl->sub_mb_type, 8); }
        else { p->mv[0] = mv[scan8[0]];p->mv[4] = mv[scan8[4]];p->mv[8] = mv[scan8[8]]; }
    }
    if (sl->cbp || IS_INTRA(t)) { const uint32_t *a = (const uint32_t *)sl->non_zero_count_cache;for (i = 0; i < 30; i++) p->nnz[i] = a[i]; }
    sl->mb = hy_slot[hy_n < HY_GRP ? hy_n : 0].coef;
}
/* Bloki, ktore w tej klatce roznia sie od poprzedniej (zbierane az do pokazania); odtwarzacz sprawdza tylko je i ich sasiadow. */
unsigned char ff_hy_moved[34][64];int ff_hy_all = 1;
static const uint8_t *hy_prev;
static av_noinline void hy_still(uint8_t *d, const uint8_t *s, int stride, int w, int h)
{
    for (; h--; d += stride, s += stride) {
        uint32_t *a = (uint32_t *)d;const uint32_t *b = (const uint32_t *)s;int n = w >> 3;
        do { uint32_t x = b[0], y = b[1];a[0] = x;a[1] = y;a += 2;b += 2; } while (--n);
    }
}
static av_noinline void hy_draw(const H264Context *h, H264SliceContext *sl)
{
    H264SliceContext *r = &hy_rs;int k, i;uint32_t *mv = (uint32_t *)r->mv_cache[0];
    const uint8_t *ref = r->list_count ? r->ref_list[0][0].data[0] : NULL;const int still = ref && ref == hy_prev && r->use_weight != 1 && r->mb_y >= 0;
    r->mb_y = sl->mb_y;
    for (k = 0; k < hy_n; k++) {
        HYSlot *p = &hy_slot[k];const int t = h->cur_pic.mb_type[p->mb_xy];
        if (still && !p->cbp && !IS_INTRA(t) && IS_16X16(t) && !p->mv[0] && !p->ref[0]) {      /* nic sie nie rusza: kopia calego ciagu takich blokow */
            int n = 1, x = p->mb_x, y = r->mb_y, ls = r->linesize, us = r->uvlinesize;const H264Picture *c = &h->cur_pic;
            h->list_counts[p->mb_xy] = 1;
            for (; k + n < hy_n; n++) { HYSlot *q = p + n;const int u = h->cur_pic.mb_type[q->mb_xy];if (q->cbp || IS_INTRA(u) || !IS_16X16(u) || q->mv[0] || q->ref[0]) break;h->list_counts[q->mb_xy] = 1; }
            hy_still(c->f->data[0] + 16 * (x + y * ls), ref + 16 * (x + y * ls), ls, 16 * n, 16);
            hy_still(c->f->data[1] + 8 * (x + y * us), r->ref_list[0][0].data[1] + 8 * (x + y * us), us, 8 * n, 8);
            hy_still(c->f->data[2] + 8 * (x + y * us), r->ref_list[0][0].data[2] + 8 * (x + y * us), us, 8 * n, 8);
            k += n - 1;continue;
        }
        ff_hy_moved[r->mb_y + 1][p->mb_x + 1] = 1;
        r->mb = p->coef;r->mb_x = p->mb_x;r->mb_xy = p->mb_xy;r->cbp = p->cbp;r->qscale = p->qscale;r->chroma_qp[0] = p->chroma_qp[0];r->chroma_qp[1] = p->chroma_qp[1];
        if (IS_INTRA(t)) {
            uint32_t *a = (uint32_t *)r->intra4x4_pred_mode_cache;
            for (i = 0; i < 10; i++) a[i] = p->ipm[i];
            r->chroma_pred_mode = p->chroma_pred_mode;r->intra16x16_pred_mode = p->intra16x16_pred_mode;r->topleft_samples_available = p->topleft;r->topright_samples_available = p->topright;
            r->top_type = p->top_type;r->intra_pcm_ptr = p->pcm;
            if (IS_INTRA16x16(t)) memcpy(r->mb_luma_dc[0], p->dc, sizeof(p->dc));
        } else {
            for (i = 0; i < 4; i++) { int8_t *f = &r->ref_cache[0][scan8[4 * i]];f[0] = f[1] = f[8] = f[9] = p->ref[i]; }
            if (IS_8X8(t)) { for (i = 0; i < 16; i++) mv[scan8[i]] = p->mv[i];memcpy(r->sub_mb_type, p->sub, 8); }
            else { mv[scan8[0]] = p->mv[0];mv[scan8[4]] = p->mv[4];mv[scan8[8]] = p->mv[8]; }
        }
        if (p->cbp || IS_INTRA(t)) { uint32_t *a = (uint32_t *)r->non_zero_count_cache;for (i = 0; i < 30; i++) a[i] = p->nnz[i]; }
        ff_h264_hl_decode_mb(h, r);
    }
    hy_n = 0;sl->mb = hy_slot[0].coef;
}

static int decode_slice(struct AVCodecContext *avctx, void *arg)
{
    H264SliceContext *sl = arg;
    const H264Context *h = sl->h264;
    int hy;
'''
def rep(t, a, b, n=1): assert t.count(a) == n, (t.count(a), a[:80]); return t.replace(a, b)
def h264_h(t): return rep(t, 'DECLARE_ALIGNED(16, int16_t, mb)[16 * 48 * 2];', 'int16_t *mb;                                    /* radio: wskaznik, zeby wspolczynniki szly do porcji */\n    DECLARE_ALIGNED(16, int16_t, mb_store)[16 * 48 * 2];')
def h264_c(t): return rep(t, '        h->slice_ctx[i].h264 = h;\n', '        h->slice_ctx[i].h264 = h, h->slice_ctx[i].mb = h->slice_ctx[i].mb_store;\n', t.count('        h->slice_ctx[i].h264 = h;\n'))
def h264_slice(t):
    i = t.rindex('static int decode_slice(struct AVCodecContext *avctx, void *arg)'); a, d = t[:i], t[i:]; e = d.index('    } else {\n        for (;;) {\n            int ret;'); c, rest = d[:e], d[e:]
    c = rep(c, 'static int decode_slice(struct AVCodecContext *avctx, void *arg)\n{\n    H264SliceContext *sl = arg;\n    const H264Context *h = sl->h264;\n', GROUP)
    c = rep(c, '        ff_h264_init_cabac_states(h, sl);\n', '        ff_h264_init_cabac_states(h, sl);\n        hy = !sl->is_complex && !h->pixel_shift && CHROMA(h) && h->sps.chroma_format_idc == 1 && sl->list_count <= 1 && !h->sps.transform_bypass;\n        if (hy && h->mb_width <= 62 && h->mb_height <= 32) hy_begin(sl); else hy = 0, ff_hy_all = 1;\n#define HY_DRAW if (hy && hy_n) hy_draw(h, sl)\n#define HY_END do { HY_DRAW; if (hy) hy_end(sl), hy_prev = h->cur_pic.f->data[0]; } while (0)\n')
    c = rep(c, '            if (ret >= 0)\n                ff_h264_hl_decode_mb(h, sl);\n', '            if (ret >= 0) {\n                if (hy) { hy_save(h, sl); if (hy_n == HY_GRP) hy_draw(h, sl); }\n                else ff_h264_hl_decode_mb(h, sl);\n            }\n')
    c = rep(c, '                er_add_slice(sl, sl->resync_mb_x, sl->resync_mb_y, sl->mb_x,\n                             sl->mb_y, ER_MB_ERROR);\n                return AVERROR_INVALIDDATA;', '                HY_END; if (hy) memset(hy_slot, 0, sizeof(hy_slot));\n                er_add_slice(sl, sl->resync_mb_x, sl->resync_mb_y, sl->mb_x,\n                             sl->mb_y, ER_MB_ERROR);\n                return AVERROR_INVALIDDATA;', 2)
    c = rep(c, '            if (++sl->mb_x >= h->mb_width) {\n', '            if (++sl->mb_x >= h->mb_width) {\n                HY_DRAW;\n')
    c = rep(c, '            if (eos || sl->mb_y >= h->mb_height) {\n', '            if (eos || sl->mb_y >= h->mb_height) {\n                HY_END;\n')
    c = rep(c, 'sl->cabac.bytestream_end + 2) {\n', 'sl->cabac.bytestream_end + 2) {\n                HY_END;\n')
    return a + c + rest
def h264_mb(t):
    """Kolory przesuniete o cale piksele: zwykla kopia zamiast mnozenia przez 64."""
    t = rep(t, 'static av_always_inline void mc_dir_part(', '''static av_noinline void hy_copy8(uint8_t *d, const uint8_t *s, int stride, int h)
{
    do { uint32_t a = AV_RN32(s), b = AV_RN32(s + 4);AV_WN32A(d, a);AV_WN32A(d + 4, b);d += stride;s += stride; } while (--h);
}
static av_always_inline void mc_dir_part(''')
    a = '    if (emu) {\n        h->vdsp.emulated_edge_mc(sl->edge_emu_buffer, src_cb,\n'
    return rep(t, a, '    if (!emu && !pixel_shift && chroma_idc == 1 && !((mx | my) & 7) && chroma_op == h->h264chroma.put_h264_chroma_pixels_tab[0]) {\n        hy_copy8(dest_cb, src_cb, sl->mb_uvlinesize, height >> 1);\n        hy_copy8(dest_cr, src_cr, sl->mb_uvlinesize, height >> 1);\n        return;\n    }\n' + a)
PATCH = {'h264_mb.c': h264_mb, 'h264.h': h264_h, 'h264.c': h264_c, 'h264_slice.c': h264_slice}

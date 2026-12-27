/* kb_gif.h: animated GIFs played one frame at a time, from a file read into memory (the options screen's skill demos).
 *
 * The decoder is gifdec by Marcel Rodrigues (github.com/lecram/gifdec, public domain), turned to read from memory
 * instead of a file descriptor, its reads bounded by the buffer, its frames written as RGBA, its functions static.
 *
 *   KbGif* g = KbGifOpen(OpenUtf8(path, L"rb"));  the file (closed here); NULL: none, or not a GIF
 *   int ms = KbGifNext(g, rgba);   the next frame into rgba (width x height x 4), its delay in ms; at the end it starts over
 *   KbGifClose(g);
 */
#ifndef KB_GIF_H
#define KB_GIF_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef KB_FN
#define KB_FN static __attribute__((unused))
#endif

typedef struct KbGifPalette { int size; uint8_t colors[0x100 * 3]; } KbGifPalette;
typedef struct KbGifGce { uint16_t delay; uint8_t tindex, disposal; int transparency; } KbGifGce;
typedef struct KbGif
{
    uint8_t* data;
    size_t size, pos, animStart;
    uint16_t width, height;
    KbGifGce gce;
    KbGifPalette* palette;
    KbGifPalette lct, gct;
    uint16_t fx, fy, fw, fh;
    uint8_t bgindex;
    uint8_t *canvas, *frame;
} KbGif;

typedef struct KbGifEntry { uint16_t length, prefix; uint8_t suffix; } KbGifEntry;
typedef struct KbGifTable { int bulk, nentries; KbGifEntry* entries; } KbGifTable;

KB_FN void KbGifRead(KbGif* g, void* out, size_t n)
{
    size_t have = g->pos < g->size ? g->size - g->pos : 0;
    size_t take = n < have ? n : have;
    memcpy(out, g->data + g->pos, take);
    if (take < n) memset((uint8_t*)out + take, 0, n - take);
    g->pos += n;
}
KB_FN uint8_t KbGifByte(KbGif* g) { uint8_t b; KbGifRead(g, &b, 1); return b; }
KB_FN uint16_t KbGifNum(KbGif* g) { uint8_t b[2]; KbGifRead(g, b, 2); return (uint16_t)(b[0] + (b[1] << 8)); }
KB_FN void KbGifSkipBlocks(KbGif* g)
{
    uint8_t size;
    do { size = KbGifByte(g); g->pos += size; } while (size && g->pos < g->size);
}

KB_FN void KbGifClose(KbGif* g)
{
    if (!g) return;
    free(g->frame);
    free(g->data);
    free(g);
}

KB_FN KbGif* KbGifOpen(FILE* f)
{
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (len < 32 || len > 64L * 1024 * 1024) { fclose(f); return NULL; }
    uint8_t* data = (uint8_t*)malloc((size_t)len);
    if (!data || fread(data, 1, (size_t)len, f) != (size_t)len) { free(data); fclose(f); return NULL; }
    fclose(f);
    KbGif* g = (KbGif*)calloc(1, sizeof *g);
    if (!g) { free(data); return NULL; }
    g->data = data;
    g->size = (size_t)len;
    uint8_t sig[6];
    KbGifRead(g, sig, 6);
    if (memcmp(sig, "GIF89a", 6) != 0 && memcmp(sig, "GIF87a", 6) != 0) { KbGifClose(g); return NULL; }
    g->width = KbGifNum(g);
    g->height = KbGifNum(g);
    uint8_t fdsz = KbGifByte(g);
    if (!(fdsz & 0x80) || !g->width || !g->height || g->width > 2048 || g->height > 2048) { KbGifClose(g); return NULL; }
    g->gct.size = 1 << ((fdsz & 7) + 1);
    g->bgindex = KbGifByte(g);
    (void)KbGifByte(g); /* aspect */
    KbGifRead(g, g->gct.colors, 3 * (size_t)g->gct.size);
    g->palette = &g->gct;
    size_t px = (size_t)g->width * g->height;
    g->frame = (uint8_t*)calloc(4, px);   /* indices, then the RGB canvas */
    if (!g->frame) { KbGifClose(g); return NULL; }
    g->canvas = g->frame + px;
    if (g->bgindex) memset(g->frame, g->bgindex, px);
    const uint8_t* bg = &g->palette->colors[g->bgindex * 3];
    if (bg[0] || bg[1] || bg[2])
        for (size_t i = 0; i < px; i++) memcpy(&g->canvas[i * 3], bg, 3);
    g->animStart = g->pos;
    return g;
}

KB_FN void KbGifExt(KbGif* g)
{
    uint8_t label = KbGifByte(g);
    if (label == 0xF9)
    {
        g->pos += 1;
        uint8_t rdit = KbGifByte(g);
        g->gce.disposal = (rdit >> 2) & 3;
        g->gce.transparency = rdit & 1;
        g->gce.delay = KbGifNum(g);
        g->gce.tindex = KbGifByte(g);
        g->pos += 1;
    }
    else if (label == 0x01) { g->pos += 13; KbGifSkipBlocks(g); }
    else if (label == 0xFF) { g->pos += 12; KbGifSkipBlocks(g); }   /* block size, id, auth: then its sub-blocks */
    else KbGifSkipBlocks(g);
}

KB_FN KbGifTable* KbGifNewTable(int keySize)
{
    int bulk = 1 << (keySize + 1);
    if (bulk < 0x100) bulk = 0x100;
    KbGifTable* t = (KbGifTable*)malloc(sizeof *t + sizeof(KbGifEntry) * (size_t)bulk);
    if (!t) return NULL;
    t->bulk = bulk;
    t->nentries = (1 << keySize) + 2;
    t->entries = (KbGifEntry*)&t[1];
    for (int k = 0; k < (1 << keySize); k++) t->entries[k] = (KbGifEntry){1, 0xFFF, (uint8_t)k};
    return t;
}
/* 0 added, 1 the key size must grow, -1 out of memory */
KB_FN int KbGifAdd(KbGifTable** tp, uint16_t length, uint16_t prefix, uint8_t suffix)
{
    KbGifTable* t = *tp;
    if (t->nentries == t->bulk)
    {
        t->bulk *= 2;
        KbGifTable* n = (KbGifTable*)realloc(t, sizeof *t + sizeof(KbGifEntry) * (size_t)t->bulk);
        if (!n) return -1;
        t = n;
        t->entries = (KbGifEntry*)&t[1];
        *tp = t;
    }
    t->entries[t->nentries] = (KbGifEntry){length, prefix, suffix};
    t->nentries++;
    return (t->nentries & (t->nentries - 1)) == 0 ? 1 : 0;
}
KB_FN uint16_t KbGifKey(KbGif* g, int keySize, uint8_t* subLen, uint8_t* shift, uint8_t* byte)
{
    uint16_t key = 0;
    int frag;
    for (int bits = 0; bits < keySize; bits += frag)
    {
        int rpad = (*shift + bits) % 8;
        if (rpad == 0)
        {
            if (*subLen == 0)
            {
                *subLen = KbGifByte(g);
                if (*subLen == 0) return 0x1000;
            }
            *byte = KbGifByte(g);
            (*subLen)--;
        }
        frag = keySize - bits < 8 - rpad ? keySize - bits : 8 - rpad;
        key |= (uint16_t)((uint16_t)(*byte >> rpad) << bits);
    }
    key &= (uint16_t)((1 << keySize) - 1);
    *shift = (uint8_t)((*shift + keySize) % 8);
    return key;
}
KB_FN int KbGifInterlaced(int h, int y)
{
    int p = (h - 1) / 8 + 1;
    if (y < p) return y * 8;
    y -= p;
    p = (h - 5) / 8 + 1;
    if (y < p) return y * 8 + 4;
    y -= p;
    p = (h - 3) / 4 + 1;
    if (y < p) return y * 4 + 2;
    y -= p;
    return y * 2 + 1;
}
KB_FN int KbGifImageData(KbGif* g, int interlace)
{
    int keySize = KbGifByte(g);
    if (keySize < 2 || keySize > 8) return -1;
    size_t start = g->pos;
    KbGifSkipBlocks(g);
    size_t end = g->pos;
    g->pos = start;
    uint16_t clear = (uint16_t)(1 << keySize), stop = (uint16_t)(clear + 1);
    KbGifTable* table = KbGifNewTable(keySize);
    if (!table) return -1;
    keySize++;
    int initKeySize = keySize, full = 0, ret = 0, strLen = 0;
    uint8_t subLen = 0, shift = 0, byte = 0;
    KbGifEntry entry = {0, 0xFFF, 0};
    uint16_t key = KbGifKey(g, keySize, &subLen, &shift, &byte);   /* the clear code */
    int off = 0, size = g->fw * g->fh;
    while (off < size)
    {
        if (key == clear)
        {
            keySize = initKeySize;
            table->nentries = (1 << (keySize - 1)) + 2;
            full = 0;
        }
        else if (!full)
        {
            ret = KbGifAdd(&table, (uint16_t)(strLen + 1), key, entry.suffix);
            if (ret == -1) { free(table); return -1; }
            if (table->nentries == 0x1000) { ret = 0; full = 1; }
        }
        key = KbGifKey(g, keySize, &subLen, &shift, &byte);
        if (key == clear) continue;
        if (key == stop || key == 0x1000) break;
        if (ret == 1) keySize++;
        if (key >= table->nentries) break;   /* a broken stream: keep what was drawn */
        entry = table->entries[key];
        strLen = entry.length;
        for (int i = 0; i < strLen; i++)
        {
            int p = off + entry.length - 1;
            if (p < size)
            {
                int x = p % g->fw, y = p / g->fw;
                if (interlace) y = KbGifInterlaced(g->fh, y);
                if (y < g->fh) g->frame[(size_t)(g->fy + y) * g->width + g->fx + x] = entry.suffix;
            }
            if (entry.prefix == 0xFFF || entry.prefix >= table->nentries) break;
            entry = table->entries[entry.prefix];
        }
        off += strLen;
        if (key < table->nentries - 1 && !full) table->entries[table->nentries - 1].suffix = entry.suffix;
    }
    free(table);
    g->pos = end;
    return 0;
}
KB_FN int KbGifImage(KbGif* g)
{
    g->fx = KbGifNum(g);
    g->fy = KbGifNum(g);
    if (g->fx >= g->width || g->fy >= g->height) return -1;
    g->fw = KbGifNum(g);
    g->fh = KbGifNum(g);
    if (g->fw > g->width - g->fx) g->fw = (uint16_t)(g->width - g->fx);
    if (g->fh > g->height - g->fy) g->fh = (uint16_t)(g->height - g->fy);
    uint8_t f = KbGifByte(g);
    if (f & 0x80)
    {
        g->lct.size = 1 << ((f & 7) + 1);
        KbGifRead(g, g->lct.colors, 3 * (size_t)g->lct.size);
        g->palette = &g->lct;
    }
    else g->palette = &g->gct;
    return KbGifImageData(g, f & 0x40);
}
KB_FN void KbGifRect(KbGif* g, uint8_t* rgb)
{
    for (int j = 0; j < g->fh; j++)
        for (int k = 0; k < g->fw; k++)
        {
            size_t i = (size_t)(g->fy + j) * g->width + g->fx + k;
            uint8_t index = g->frame[i];
            if (!g->gce.transparency || index != g->gce.tindex) memcpy(&rgb[i * 3], &g->palette->colors[index * 3], 3);
        }
}
KB_FN void KbGifDispose(KbGif* g)
{
    if (g->gce.disposal == 2)
    {
        const uint8_t* bg = &g->palette->colors[g->bgindex * 3];
        for (int j = 0; j < g->fh; j++)
            for (int k = 0; k < g->fw; k++) memcpy(&g->canvas[((size_t)(g->fy + j) * g->width + g->fx + k) * 3], bg, 3);
    }
    else if (g->gce.disposal != 3) KbGifRect(g, g->canvas);
}
/* 1 a frame, 0 the end, -1 broken */
KB_FN int KbGifFrame(KbGif* g)
{
    KbGifDispose(g);
    for (;;)
    {
        if (g->pos >= g->size) return 0;
        uint8_t sep = KbGifByte(g);
        if (sep == ',') return KbGifImage(g) == -1 ? -1 : 1;
        if (sep == ';') return 0;
        if (sep != '!') return -1;
        KbGifExt(g);
    }
}
/* the next frame into rgba (width x height x 4, opaque), starting over at the end; its delay in ms (0: none could be read) */
KB_FN int KbGifNext(KbGif* g, uint8_t* rgba)
{
    int r = KbGifFrame(g);
    if (r != 1)
    {
        g->pos = g->animStart;
        g->gce.disposal = 0;
        g->fw = g->fh = 0;
        if (KbGifFrame(g) != 1) return 0;
    }
    size_t px = (size_t)g->width * g->height;
    for (size_t i = 0; i < px; i++)
    {
        const uint8_t* c = &g->canvas[i * 3];
        rgba[i * 4] = c[0];
        rgba[i * 4 + 1] = c[1];
        rgba[i * 4 + 2] = c[2];
        rgba[i * 4 + 3] = 255;
    }
    /* this frame over the canvas (the canvas takes it at the next call, by its disposal) */
    for (int j = 0; j < g->fh; j++)
        for (int k = 0; k < g->fw; k++)
        {
            size_t i = (size_t)(g->fy + j) * g->width + g->fx + k;
            uint8_t index = g->frame[i];
            if (g->gce.transparency && index == g->gce.tindex) continue;
            memcpy(&rgba[i * 4], &g->palette->colors[index * 3], 3);
        }
    int ms = g->gce.delay * 10;
    return ms < 20 ? 100 : ms;
}

#endif

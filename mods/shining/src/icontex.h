/* The stratagem icons the game's own picker shows (0.29.0; Yui: "a few stratagems are still missing their icon, or the
 * icon is missing elements; see how the stratagem menu is displayed in the game picker"). The picker does not use the
 * vector dictionary icons.h draws from (4 of its templates are empty, 5 stratagems have none, and some hold stroked
 * lines): each stratagem's settings row names a texture (HfStratagemSettings +0xB0), a 256 x 256 BC1 picture in the
 * UI archive 6a3eecfddce28fe8 whose red channel is the part in its section's colour and whose green channel is the icon's white part
 * (0.29.1; 0.29.0 had the two the wrong way round, Yui: "the white ones should be coloured instead"). Nothing of the game's is shipped: the texture is read from the player's own game data, as the
 * game stores it (data/bundles.nxa: a DSAR file of LZ4 blocks holding the index of every archive: for each, the runs
 * of it kept in the bundles.NN.nxa files, DSAR themselves), and its 64 x 64 mip (2,048 bytes at +40,960 of its GPU
 * part) is decoded here. */
#ifndef ICONTEX_H
#define ICONTEX_H
#define TX_ARCHIVE "6a3eecfddce28fe8"
#define TX_TEXTURE 0xCD4238C6A0C69E32ull
typedef struct TxChunk { uint64_t uoff, coff; uint32_t usize, csize; uint8_t comp, _pad[7]; } TxChunk;   /* a DSAR table entry, 32 bytes */
typedef struct TxBundle { wchar_t path[320]; TxChunk* chunks; uint32_t count; int tried; } TxBundle;
static uint8_t* tx_index;
static size_t tx_indexLen;
static uint32_t tx_bundleN, tx_itemN;
static TxBundle* tx_bundle;
static wchar_t tx_dir[300];
static uint8_t* tx_table;        /* the archive's table of resources */
static uint32_t tx_types, tx_files;

static int TxLz4(const uint8_t* src, size_t n, uint8_t* dst, size_t size)
{
    size_t s = 0, d = 0;
    while (s < n)
    {
        uint32_t token = src[s++], lit = token >> 4, match;
        if (lit == 15) { uint8_t b; do { if (s >= n) return 0; b = src[s++]; lit += b; } while (b == 255); }
        if (s + lit > n || d + lit > size) return 0;
        memcpy(dst + d, src + s, lit); s += lit; d += lit;
        if (s >= n) break;
        if (s + 2 > n) return 0;
        uint32_t off = src[s] | (uint32_t)src[s + 1] << 8; s += 2;
        match = (token & 15) + 4;
        if ((token & 15) == 15) { uint8_t b; do { if (s >= n) return 0; b = src[s++]; match += b; } while (b == 255); }
        if (!off || off > d || d + match > size) return 0;
        for (uint32_t i = 0; i < match; i++, d++) dst[d] = dst[d - off];
    }
    return d == size;
}
static TxChunk* TxDsar(const wchar_t* path, uint32_t* count)
{
    FILE* f = _wfopen(path, L"rb");
    uint8_t head[32];
    TxChunk* c = NULL;
    *count = 0;
    if (!f) return NULL;
    if (fread(head, 1, 32, f) == 32 && !memcmp(head, "DSAR", 4))
    {
        uint32_t n; memcpy(&n, head + 8, 4);
        if (n && n < 4000000 && (c = (TxChunk*)malloc((size_t)n * 32)) != NULL)
        {
            if (fread(c, 32, n, f) == n) *count = n; else { free(c); c = NULL; }
        }
    }
    fclose(f);
    return c;
}
/* one block of a DSAR file, unpacked (malloc'd, usize bytes) */
static uint8_t* TxBlock(const wchar_t* path, const TxChunk* c)
{
    FILE* f;
    uint8_t* raw, * out = NULL;
    if (c->usize > 64u * 1024 * 1024 || c->csize > 64u * 1024 * 1024 || !(f = _wfopen(path, L"rb"))) return NULL;
    raw = (uint8_t*)malloc(c->csize ? c->csize : 1);
    if (raw && !_fseeki64(f, (long long)c->coff, SEEK_SET) && fread(raw, 1, c->csize, f) == c->csize)
    {
        if (c->comp == 0 && c->csize == c->usize) { out = raw; raw = NULL; }
        else if (c->comp == 3 && (out = (uint8_t*)malloc(c->usize ? c->usize : 1)) != NULL && !TxLz4(raw, c->csize, out, c->usize)) { free(out); out = NULL; }
    }
    free(raw);
    fclose(f);
    return out;
}
static uint32_t TxU32(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t TxU64(const uint8_t* p) { uint64_t v; memcpy(&v, p, 8); return v; }
static const char* TxStr(uint32_t off) { return off < tx_indexLen && memchr(tx_index + off, 0, tx_indexLen - off) ? (const char*)tx_index + off : ""; }
/* the index of the game's data: 1 when it reads */
static int TxOpen(void)
{
    wchar_t path[340];
    uint32_t n = 0;
    TxChunk* c;
    size_t total = 0, at = 0;
    if (tx_index) return 1;
    {
        DWORD len = GetModuleFileNameW(GetModuleHandleW(L"helldivers2.exe"), tx_dir, 260);
        wchar_t* cut;
        if (!len || len >= 260) return 0;
        cut = wcsrchr(tx_dir, L'\\'); if (!cut) return 0; *cut = 0;          /* ...\bin */
        cut = wcsrchr(tx_dir, L'\\'); if (!cut) return 0; cut[1] = 0;        /* ...\ */
        wcscat(tx_dir, L"data\\");
    }
    _snwprintf(path, 340, L"%lsbundles.nxa", tx_dir);
    c = TxDsar(path, &n);
    if (!c) return 0;
    for (uint32_t i = 0; i < n; i++) total += c[i].usize;
    if (total < 64 || total > 512u * 1024 * 1024 || !(tx_index = (uint8_t*)malloc(total))) { free(c); return 0; }
    for (uint32_t i = 0; i < n; i++)
    {
        uint8_t* b = TxBlock(path, &c[i]);
        if (!b) { free(c); free(tx_index); tx_index = NULL; return 0; }
        memcpy(tx_index + at, b, c[i].usize); at += c[i].usize; free(b);
    }
    free(c);
    tx_indexLen = total;
    if (memcmp(tx_index, "DSAA", 4)) { free(tx_index); tx_index = NULL; return 0; }
    tx_bundleN = TxU32(tx_index + 12); tx_itemN = TxU32(tx_index + 16);
    if (tx_bundleN > 4096 || 24 + 24ull * tx_itemN + 4ull * tx_bundleN > total || !(tx_bundle = (TxBundle*)calloc(tx_bundleN ? tx_bundleN : 1, sizeof *tx_bundle))) { free(tx_index); tx_index = NULL; return 0; }
    return 1;
}
static void TxClose(void)
{
    for (uint32_t i = 0; tx_bundle && i < tx_bundleN; i++) free(tx_bundle[i].chunks);
    free(tx_bundle); tx_bundle = NULL;
    free(tx_index); tx_index = NULL; tx_indexLen = 0;
    free(tx_table); tx_table = NULL;
}
/* bytes of one of the data's items (an archive, or its .gpu_resources): 1 when all were read */
static int TxRead(const char* name, uint64_t start, uint32_t length, uint8_t* out)
{
    const uint8_t* item = NULL;
    uint64_t size, entriesOff;
    uint32_t count, done = 0;
    for (uint32_t i = 0; i < tx_itemN && !item; i++)
    {
        const uint8_t* r = tx_index + 24 + 24ull * i;
        if (!strcmp(TxStr(TxU32(r + 8)), name)) item = r;
    }
    if (!item) return 0;
    size = TxU64(item); count = TxU32(item + 12); entriesOff = TxU64(item + 16);
    if (start + length > size || entriesOff + 16ull * count > tx_indexLen) return 0;
    for (uint32_t j = 0; j < count && done < length; j++)
    {
        const uint8_t* e = tx_index + entriesOff + 16ull * j;
        uint64_t aoff = TxU32(e), end = j + 1 < count ? TxU32(e + 16) : size, boff = TxU32(e + 8), pos;
        uint32_t b = e[15], lo = 0, hi;
        TxBundle* B;
        if (end <= start || aoff >= start + length) continue;
        if (b >= tx_bundleN) return 0;
        B = &tx_bundle[b];
        if (!B->tried)
        {
            B->tried = 1;
            _snwprintf(B->path, 320, L"%ls%hs", tx_dir, TxStr(TxU32(tx_index + 24 + 24ull * tx_itemN + 4ull * b)));
            B->chunks = TxDsar(B->path, &B->count);
        }
        if (!B->chunks) return 0;
        hi = B->count;
        while (lo < hi) { uint32_t mid = (lo + hi) / 2; if (B->chunks[mid].uoff < boff) lo = mid + 1; else hi = mid; }
        if (lo >= B->count || B->chunks[lo].uoff != boff) return 0;
        for (pos = aoff; pos < end && lo < B->count; lo++)
        {
            const TxChunk* c = &B->chunks[lo];
            uint64_t a = pos > start ? pos : start, z = pos + c->usize < start + length ? pos + c->usize : start + length;
            if (a < z)
            {
                uint8_t* blk = TxBlock(B->path, c);
                if (!blk) return 0;
                memcpy(out + (a - start), blk + (a - pos), (size_t)(z - a));
                done += (uint32_t)(z - a);
                free(blk);
            }
            pos += c->usize;
            if (pos >= start + length) break;
        }
    }
    return done == length;
}
/* One stratagem icon by its texture's name into px (ICON x ICON RGBA8, straight alpha): the section's colour where the texture
 * is red, white where it is green. 0: not there. */
static int TxIcon(uint64_t name, const uint8_t colour[3], uint8_t* px)
{
    uint8_t mip[2048];
    uint64_t gpu = 0;
    uint32_t gsize = 0;
    if (!TxOpen()) return 0;
    if (!tx_table)
    {
        uint8_t head[72];
        if (!TxRead(TX_ARCHIVE, 0, 72, head) || TxU32(head) != 0xF0000011u) return 0;
        tx_types = TxU32(head + 4); tx_files = TxU32(head + 8);
        if (tx_types > 4096 || tx_files > 200000 || !(tx_table = (uint8_t*)malloc(72 + 32ull * tx_types + 80ull * tx_files))) return 0;
        if (!TxRead(TX_ARCHIVE, 0, 72 + 32 * tx_types + 80 * tx_files, tx_table)) { free(tx_table); tx_table = NULL; return 0; }
    }
    for (uint32_t i = 0; i < tx_files; i++)
    {
        const uint8_t* e = tx_table + 72 + 32ull * tx_types + 80ull * i;
        if (TxU64(e) == name && TxU64(e + 8) == TX_TEXTURE) { gpu = TxU64(e + 32); gsize = TxU32(e + 64); break; }
    }
    if (gsize != 43704 || !TxRead(TX_ARCHIVE ".gpu_resources", gpu + 40960, 2048, mip)) return 0;   /* 256 x 256 BC1 with its mips: the only shape reviewed */
    for (int by = 0; by < 16; by++)
        for (int bx = 0; bx < 16; bx++)
        {
            const uint8_t* b = mip + (by * 16 + bx) * 8;
            uint32_t c0 = b[0] | (uint32_t)b[1] << 8, c1 = b[2] | (uint32_t)b[3] << 8, bits = TxU32(b + 4);
            float r[4], g[4];
            r[0] = (float)(c0 >> 11) / 31; g[0] = (float)((c0 >> 5) & 63) / 63;
            r[1] = (float)(c1 >> 11) / 31; g[1] = (float)((c1 >> 5) & 63) / 63;
            if (c0 > c1) { r[2] = (2 * r[0] + r[1]) / 3; g[2] = (2 * g[0] + g[1]) / 3; r[3] = (r[0] + 2 * r[1]) / 3; g[3] = (g[0] + 2 * g[1]) / 3; }
            else { r[2] = (r[0] + r[1]) / 2; g[2] = (g[0] + g[1]) / 2; r[3] = g[3] = 0; }
            for (int k = 0; k < 16; k++)
            {
                uint32_t s = (bits >> (2 * k)) & 3;
                float R = r[s], G = g[s], a = R + G > 1 ? 1 : R + G;
                uint8_t* p = px + (((by * 4 + k / 4) * ICON) + bx * 4 + k % 4) * 4;
                if (a > 0.004f)
                {
                    p[0] = (uint8_t)((G * 237 + R * colour[0]) / (R + G) + 0.5f);
                    p[1] = (uint8_t)((G * 237 + R * colour[1]) / (R + G) + 0.5f);
                    p[2] = (uint8_t)((G * 237 + R * colour[2]) / (R + G) + 0.5f);
                }
                else p[0] = p[1] = p[2] = 0;
                p[3] = (uint8_t)(a * 255 + 0.5f);
            }
        }
    return 1;
}
#endif

/* crypto.c - see crypto.h. The big buffers are static: one thread uses this. */
#include "inner.h"
#include "crypto.h"
typedef long long i64;
typedef unsigned long long u64_t;

void cr_sha1(u8 out[20], const cr_part *part, int parts)
{
  br_sha1_context c;
  br_sha1_init(&c);
  for (int i = 0; i < parts; i++) br_sha1_update(&c, part[i].p, part[i].n);
  br_sha1_out(&c, out);
}
void cr_sha512(u8 out[64], const cr_part *part, int parts)
{
  br_sha512_context c;
  br_sha512_init(&c);
  for (int i = 0; i < parts; i++) br_sha512_update(&c, part[i].p, part[i].n);
  br_sha512_out(&c, out);
}
void cr_hkdf(u8 out[32], const void *key, unsigned keylen, const void *salt, unsigned saltlen, const char *info)
{
  br_hkdf_context c;
  unsigned n = 0;
  while (info[n]) n++;
  br_hkdf_init(&c, &br_sha512_vtable, salt, saltlen);
  br_hkdf_inject(&c, key, keylen);
  br_hkdf_flip(&c);
  br_hkdf_produce(&c, info, n, out, 32);
}
void cr_ctr(const u8 key[16], const u8 iv[16], u8 *data, unsigned n)
{
  br_aes_ct_ctr_keys k;
  br_aes_ct_ctr_init(&k, key, 16);
  br_aes_ct_ctr_run(&k, iv, br_dec32be(iv + 12), data, n);
}
static void full_nonce(u8 out[12], const u8 nonce[8]) { memset(out, 0, 4); memcpy(out + 4, nonce, 8); }
void cr_seal(const u8 key[32], const u8 nonce[8], const void *aad, unsigned aadlen, u8 *data, unsigned n, u8 tag[16])
{
  u8 iv[12];
  full_nonce(iv, nonce);
  br_poly1305_ctmul_run(key, iv, data, n, aad, aadlen, tag, br_chacha20_ct_run, 1);
}
/* 0: the tag is wrong, and what is then in data means nothing. */
int cr_open(const u8 key[32], const u8 nonce[8], const void *aad, unsigned aadlen, u8 *data, unsigned n, const u8 tag[16])
{
  u8 iv[12], own[16], bad = 0;
  full_nonce(iv, nonce);
  br_poly1305_ctmul_run(key, iv, data, n, aad, aadlen, own, br_chacha20_ct_run, 0);
  for (int i = 0; i < 16; i++) bad |= own[i] ^ tag[i];
  return !bad;
}
/* X25519: BearSSL takes the scalar with its highest byte first */
static int x_mul(u8 point[32], const u8 secret[32])
{
  u8 k[32], any = 0;
  for (int i = 0; i < 32; i++) k[i] = secret[31 - i];
  k[31] &= 248; k[0] = (k[0] & 127) | 64;
  br_ec_c25519_m31.mul(point, 32, k, 32, BR_EC_curve25519);
  for (int i = 0; i < 32; i++) any |= point[i];
  return any != 0;
}
void cr_x_public(u8 out[32], const u8 secret[32]) { memset(out, 0, 32); out[0] = 9; x_mul(out, secret); }
int cr_x_shared(u8 out[32], const u8 secret[32], const u8 peer[32]) { memcpy(out, peer, 32); return x_mul(out, secret); }

/* ---- Ed25519, after TweetNaCl ---- */
typedef i64 gf[16];
static const gf gf0, gf1 = { 1 },
  D = { 0x78a3, 0x1359, 0x4dca, 0x75eb, 0xd8ab, 0x4141, 0x0a4d, 0x0070, 0xe898, 0x7779, 0x4079, 0x8cc7, 0xfe73, 0x2b6f, 0x6cee, 0x5203 },
  D2 = { 0xf159, 0x26b2, 0x9b94, 0xebd6, 0xb156, 0x8283, 0x149a, 0x00e0, 0xd130, 0xeef3, 0x80f2, 0x198e, 0xfce7, 0x56df, 0xd9dc, 0x2406 },
  X = { 0xd51a, 0x8f25, 0x2d60, 0xc956, 0xa7b2, 0x9525, 0xc760, 0x692c, 0xdc5c, 0xfdd6, 0xe231, 0xc0a4, 0x53fe, 0xcd6e, 0x36d3, 0x2169 },
  Y = { 0x6658, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666 },
  I = { 0xa0b0, 0x4a0e, 0x1b27, 0xc4ee, 0xe478, 0xad2f, 0x1806, 0x2f43, 0xd7a7, 0x3dfb, 0x0099, 0x2b4d, 0xdf0b, 0x4fc1, 0x2480, 0x2b83 };
static void set(gf r, const gf a) { for (int i = 0; i < 16; i++) r[i] = a[i]; }
static void car(gf o)
{
  for (int i = 0; i < 16; i++) {
    o[i] += 1LL << 16;
    i64 c = o[i] >> 16;
    o[(i + 1) * (i < 15)] += c - 1 + 37 * (c - 1) * (i == 15);
    o[i] -= c * 65536;
  }
}
static void sel(gf p, gf q, int b)
{
  i64 c = ~((i64)b - 1);
  for (int i = 0; i < 16; i++) { i64 t = c & (p[i] ^ q[i]); p[i] ^= t; q[i] ^= t; }
}
static void pack(u8 *o, const gf n)
{
  gf m, t;
  set(t, n); car(t); car(t); car(t);
  for (int j = 0; j < 2; j++) {
    m[0] = t[0] - 0xffed;
    for (int i = 1; i < 15; i++) { m[i] = t[i] - 0xffff - ((m[i - 1] >> 16) & 1); m[i - 1] &= 0xffff; }
    m[15] = t[15] - 0x7fff - ((m[14] >> 16) & 1);
    int b = (int)((m[15] >> 16) & 1);
    m[14] &= 0xffff;
    sel(t, m, 1 - b);
  }
  for (int i = 0; i < 16; i++) { o[2 * i] = (u8)t[i]; o[2 * i + 1] = (u8)(t[i] >> 8); }
}
static int differ(const u8 *a, const u8 *b) { u8 d = 0; for (int i = 0; i < 32; i++) d |= a[i] ^ b[i]; return d != 0; }
static int neq(const gf a, const gf b) { u8 c[32], d[32]; pack(c, a); pack(d, b); return differ(c, d); }
static int par(const gf a) { u8 d[32]; pack(d, a); return d[0] & 1; }
static void add(gf o, const gf a, const gf b) { for (int i = 0; i < 16; i++) o[i] = a[i] + b[i]; }
static void sub(gf o, const gf a, const gf b) { for (int i = 0; i < 16; i++) o[i] = a[i] - b[i]; }
static void mul(gf o, const gf a, const gf b)
{
  i64 t[31];
  for (int i = 0; i < 31; i++) t[i] = 0;
  for (int i = 0; i < 16; i++) for (int j = 0; j < 16; j++) t[i + j] += a[i] * b[j];
  for (int i = 0; i < 15; i++) t[i] += 38 * t[i + 16];
  for (int i = 0; i < 16; i++) o[i] = t[i];
  car(o); car(o);
}
static void inv(gf o, const gf a) { gf c; set(c, a); for (int i = 253; i >= 0; i--) { mul(c, c, c); if (i != 2 && i != 4) mul(c, c, a); } set(o, c); }
static void pow2523(gf o, const gf a) { gf c; set(c, a); for (int i = 250; i >= 0; i--) { mul(c, c, c); if (i != 1) mul(c, c, a); } set(o, c); }
static void padd(gf p[4], gf q[4])
{
  static gf a, b, c, d, t, e, f, g, h;
  sub(a, p[1], p[0]); sub(t, q[1], q[0]); mul(a, a, t);
  add(b, p[0], p[1]); add(t, q[0], q[1]); mul(b, b, t);
  mul(c, p[3], q[3]); mul(c, c, D2);
  mul(d, p[2], q[2]); add(d, d, d);
  sub(e, b, a); sub(f, d, c); add(g, d, c); add(h, b, a);
  mul(p[0], e, f); mul(p[1], h, g); mul(p[2], g, f); mul(p[3], e, h);
}
static void ppack(u8 *r, gf p[4])
{
  gf tx, ty, zi;
  inv(zi, p[2]); mul(tx, p[0], zi); mul(ty, p[1], zi);
  pack(r, ty);
  r[31] ^= (u8)(par(tx) << 7);
}
static void smul(gf p[4], gf q[4], const u8 *s)
{
  set(p[0], gf0); set(p[1], gf1); set(p[2], gf1); set(p[3], gf0);
  for (int i = 255; i >= 0; i--) {
    int b = (s[i / 8] >> (i & 7)) & 1;
    for (int k = 0; k < 4; k++) sel(p[k], q[k], b);
    padd(q, p); padd(p, p);
    for (int k = 0; k < 4; k++) sel(p[k], q[k], b);
  }
}
static void sbase(gf p[4], const u8 *s) { static gf q[4]; set(q[0], X); set(q[1], Y); set(q[2], gf1); mul(q[3], X, Y); smul(p, q, s); }
static const i64 L[32] = { 0xed, 0xd3, 0xf5, 0x5c, 0x1a, 0x63, 0x12, 0x58, 0xd6, 0x9c, 0xf7, 0xa2, 0xde, 0xf9, 0xde, 0x14, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x10 };
static void modl(u8 *r, i64 x[64])
{
  i64 carry;
  int j;
  for (int i = 63; i >= 32; --i) {
    carry = 0;
    for (j = i - 32; j < i - 12; ++j) { x[j] += carry - 16 * x[i] * L[j - (i - 32)]; carry = (x[j] + 128) >> 8; x[j] -= carry * 256; }
    x[j] += carry;
    x[i] = 0;
  }
  carry = 0;
  for (j = 0; j < 32; j++) { x[j] += carry - (x[31] >> 4) * L[j]; carry = x[j] >> 8; x[j] &= 255; }
  for (j = 0; j < 32; j++) x[j] -= carry * L[j];
  for (int i = 0; i < 32; i++) { x[i + 1] += x[i] >> 8; r[i] = (u8)x[i]; }
}
static void reduce(u8 *r) { static i64 x[64]; for (int i = 0; i < 64; i++) { x[i] = r[i]; r[i] = 0; } modl(r, x); }
static int unneg(gf r[4], const u8 p[32])
{
  static gf t, chk, num, den, den2, den4, den6;
  set(r[2], gf1);
  for (int i = 0; i < 16; i++) r[1][i] = p[2 * i] + ((i64)p[2 * i + 1] << 8);
  r[1][15] &= 0x7fff;
  mul(num, r[1], r[1]); mul(den, num, D); sub(num, num, r[2]); add(den, r[2], den);
  mul(den2, den, den); mul(den4, den2, den2); mul(den6, den4, den2); mul(t, den6, num); mul(t, t, den);
  pow2523(t, t); mul(t, t, num); mul(t, t, den); mul(t, t, den); mul(r[0], t, den);
  mul(chk, r[0], r[0]); mul(chk, chk, den);
  if (neq(chk, num)) mul(r[0], r[0], I);
  mul(chk, r[0], r[0]); mul(chk, chk, den);
  if (neq(chk, num)) return 0;
  if (par(r[0]) == p[31] >> 7) sub(r[0], gf0, r[0]);
  mul(r[3], r[0], r[1]);
  return 1;
}
static void expand(u8 d[64], const u8 seed[32]) { cr_part p = { seed, 32 }; cr_sha512(d, &p, 1); d[0] &= 248; d[31] &= 127; d[31] |= 64; }
static void hash3(u8 out[64], const void *a, unsigned an, const void *b, unsigned bn, const cr_part *part, int parts)
{
  br_sha512_context c;
  br_sha512_init(&c);
  br_sha512_update(&c, a, an);
  br_sha512_update(&c, b, bn);
  for (int i = 0; i < parts; i++) br_sha512_update(&c, part[i].p, part[i].n);
  br_sha512_out(&c, out);
}
void cr_ed_public(u8 out[32], const u8 seed[32]) { static gf p[4]; u8 d[64]; expand(d, seed); sbase(p, d); ppack(out, p); }
void cr_ed_sign(u8 sig[64], const cr_part *part, int parts, const u8 seed[32], const u8 pk[32])
{
  static gf p[4];
  static i64 x[64];
  u8 d[64], r[64], h[64];
  expand(d, seed);
  hash3(r, d + 32, 32, 0, 0, part, parts);
  reduce(r); sbase(p, r); ppack(sig, p);
  hash3(h, sig, 32, pk, 32, part, parts);
  reduce(h);
  for (int i = 0; i < 64; i++) x[i] = i < 32 ? r[i] : 0;
  for (int i = 0; i < 32; i++) for (int j = 0; j < 32; j++) x[i + j] += h[i] * (i64)d[j];
  modl(sig + 32, x);
}
int cr_ed_verify(const u8 sig[64], const cr_part *part, int parts, const u8 pk[32])
{
  static gf p[4], q[4];
  u8 h[64], t[32];
  if (!unneg(q, pk)) return 0;
  hash3(h, sig, 32, pk, 32, part, parts);
  reduce(h);
  smul(p, q, h); sbase(q, sig + 32); padd(p, q); ppack(t, p);
  return !differ(sig, t);
}

/* ---- SRP ---- */
static const char N_HEX[] = "FFFFFFFFFFFFFFFFC90FDAA22168C234C4C6628B80DC1CD129024E088A67CC74020BBEA63B139B22514A08798E3404DDEF9519B3CD3A431B302B0A6DF25F14374FE1356D6D51C245E485B576625E7EC6F44C42E9A637ED6B0BFF5CB6F406B7EDEE386BFB5A899FA5AE9F24117C4B1FE649286651ECE45B3DC2007CB8A163BF0598DA48361C55D39A69163FA8FD24CF5F83655D23DCA3AD961C62F356208552BB9ED529077096966D670C354E4ABC9804F1746C08CA18217C32905E462E36CE3BE39E772C180E86039B2783A2EC07A28FB5C55DF06F4C52C9DE2BCBF6955817183995497CEA956AE515D2261898FA051015728E5A8AAAC42DAD33170D04507A33A85521ABDF1CBA64ECFB850458DBEF0A8AEA71575D060C7DB3970F85A6E1E4C7ABF5AE8CDB0933D71E8C94E04A25619DCEE3D2261AD2EE6BF12FFA06D98A0864D87602733EC86A64521F2B18177B200CBBE117577A615D6C770988C0BAD946E208E24FA074E5AB3143DB5BFCE0FD108E4B82D120A93AD2CAFFFFFFFFFFFFFFFF";
enum { BYTES = 384, WORDS = 1 + (BYTES * 8 + 30) / 31 };
static u8 n_bytes[BYTES], pad_g[BYTES];
static uint32_t n[WORDS + 1], room[8 * (WORDS + 2)], n0;
static void modulus(void)
{
  if (n0) return;
  for (int i = 0; i < 2 * BYTES; i++) { char c = N_HEX[i]; n_bytes[i / 2] = (u8)(n_bytes[i / 2] << 4 | (c <= '9' ? c - '0' : c - 'A' + 10)); }
  pad_g[BYTES - 1] = 5;
  br_i31_decode(n, n_bytes, BYTES);
  n0 = br_i31_ninv31(n[1]);
}
static void power(uint32_t *x, const u8 *e, unsigned elen) { br_i31_modpow_opt(x, e, elen, n, n0, room, sizeof room / sizeof *room); }
static void times(uint32_t *out, const uint32_t *a, const uint32_t *b)
{
  static uint32_t t[WORDS + 1];
  memcpy(t, a, sizeof t);
  br_i31_to_monty(t, n);
  br_i31_montymul(out, t, b, n, n0);
}
static void hash_code(u8 x[64], const cr_srp *s, const char *user, const char *code)
{
  unsigned un = 0, cn = 0;
  while (user[un]) un++;
  while (code[cn]) cn++;
  cr_part a[3] = { { user, un }, { ":", 1 }, { code, cn } }, b[2] = { { s->salt, 16 }, { x, 64 } };
  cr_sha512(x, a, 3);
  cr_sha512(x, b, 2);
}
int cr_srp_start(cr_srp *s, const char *user, const char *code)
{
  static uint32_t k[WORDS + 1], g[WORDS + 1], b[WORDS + 1];
  typedef char fits[sizeof s->v >= sizeof k ? 1 : -1];
  u8 h[64];
  s->ready = 0;
  modulus();
  if (!cr_random(s->salt, 16) || !cr_random(s->secret, 32)) return 0;
  hash_code(h, s, user, code);
  br_i31_decode_reduce(g, pad_g, BYTES, n);
  memcpy(s->v, g, sizeof g);
  power((uint32_t *)s->v, h, 64);
  cr_part kp[2] = { { n_bytes, BYTES }, { pad_g, BYTES } };
  cr_sha512(h, kp, 2);
  br_i31_decode_reduce(k, h, 64, n);
  times(b, (uint32_t *)s->v, k);
  power(g, s->secret, 32);
  uint32_t over = br_i31_add(b, g, 1);
  br_i31_sub(b, n, over | NOT(br_i31_sub(b, n, 0)));
  br_i31_encode(s->pub, BYTES, b);
  s->ready = 1;
  return 1;
}
int cr_srp_verify(cr_srp *s, const char *user, const u8 *a, unsigned alen, const u8 *proof, unsigned prooflen, u8 key[64], u8 answer[64])
{
  static uint32_t x[WORDS + 1], t[WORDS + 1];
  static u8 big_a[BYTES], out[BYTES];
  u8 u[64], hn[64], hg[64], hu[64], five = 5, bad = 0;
  unsigned un = 0, skip = 0;
  if (!s->ready || !alen || alen > BYTES || prooflen != 64) return 0;
  memset(big_a, 0, BYTES);
  memcpy(big_a + BYTES - alen, a, alen);
  br_i31_decode_reduce(x, big_a, BYTES, n);
  if (br_i31_iszero(x)) return 0;
  cr_part up[2] = { { big_a, BYTES }, { s->pub, BYTES } };
  cr_sha512(u, up, 2);
  memcpy(t, s->v, sizeof t);
  power(t, u, 64);
  static uint32_t r[WORDS + 1];
  times(r, t, x);
  power(r, s->secret, 32);
  br_i31_encode(out, BYTES, r);
  while (skip < BYTES - 1 && !out[skip]) skip++;
  cr_part kp = { out + skip, BYTES - skip }, np = { n_bytes, BYTES }, gp = { &five, 1 };
  cr_sha512(key, &kp, 1);
  cr_sha512(hn, &np, 1);
  cr_sha512(hg, &gp, 1);
  for (int i = 0; i < 64; i++) hn[i] ^= hg[i];
  while (user[un]) un++;
  cr_part ip = { user, un };
  cr_sha512(hu, &ip, 1);
  cr_part all[6] = { { hn, 64 }, { hu, 64 }, { s->salt, 16 }, { big_a, BYTES }, { s->pub, BYTES }, { key, 64 } };
  cr_sha512(u, all, 6);
  for (int i = 0; i < 64; i++) bad |= u[i] ^ proof[i];
  if (bad) return 0;
  cr_part ap[3] = { { big_a, BYTES }, { proof, 64 }, { key, 64 } };
  cr_sha512(answer, ap, 3);
  return 1;
}

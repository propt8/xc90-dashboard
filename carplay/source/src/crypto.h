/* The cryptography of a CarPlay session, on BearSSL. Ed25519 is written after TweetNaCl (public domain). */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
typedef unsigned char u8;
typedef struct { const void *p; unsigned n; } cr_part;
int cr_random(void *out, unsigned n);                                    /* 0: there is none. Given by the platform */
void cr_sha1(u8 out[20], const cr_part *part, int parts);
void cr_sha512(u8 out[64], const cr_part *part, int parts);
void cr_hkdf(u8 out[32], const void *key, unsigned keylen, const void *salt, unsigned saltlen, const char *info);
void cr_ctr(const u8 key[16], const u8 iv[16], u8 *data, unsigned n);      /* AES-128-CTR, in place */
void cr_seal(const u8 key[32], const u8 nonce[8], const void *aad, unsigned aadlen, u8 *data, unsigned n, u8 tag[16]);
int cr_open(const u8 key[32], const u8 nonce[8], const void *aad, unsigned aadlen, u8 *data, unsigned n, const u8 tag[16]);
void cr_x_public(u8 out[32], const u8 secret[32]);
int cr_x_shared(u8 out[32], const u8 secret[32], const u8 peer[32]);        /* 0: a peer key that forces zero */
void cr_ed_public(u8 out[32], const u8 seed[32]);
void cr_ed_sign(u8 sig[64], const cr_part *part, int parts, const u8 seed[32], const u8 pk[32]);
int cr_ed_verify(const u8 sig[64], const cr_part *part, int parts, const u8 pk[32]);
/* SRP-6a with the 3072-bit group and SHA-512: the side of the car */
typedef struct { u8 salt[16], pub[384], secret[32]; unsigned v[104]; int ready; } cr_srp;
int cr_srp_start(cr_srp *s, const char *user, const char *code);
int cr_srp_verify(cr_srp *s, const char *user, const u8 *a, unsigned alen, const u8 *proof, unsigned prooflen, u8 key[64], u8 answer[64]);
#ifdef __cplusplus
}
#endif

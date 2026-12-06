#ifndef MLKEM768_TESTONLY_H
#define MLKEM768_TESTONLY_H

#if !defined(MLKEM768_TEST_API) || !MLKEM768_TEST_API
#error "The test-only interfaces require MLKEM768_TEST_API=1"
#endif

#include "checked.h"

/* Deterministic interfaces for KATs and repeatable measurements. dz is d || z. */
void mlkem768_keygen_from_seed(uint8_t ek[MLKEM768_EK_BYTES], uint8_t dk[MLKEM768_DK_BYTES],
                              const uint8_t dz[64]);
int mlkem768_encaps_with_coins(uint8_t ct[MLKEM768_CT_BYTES], uint8_t ss[MLKEM768_SS_BYTES],
                              const uint8_t ek[MLKEM768_EK_BYTES], const uint8_t m[32]);
int mlkem768_seed_checked(uint8_t *ek, size_t ek_cap, uint8_t *dk, size_t dk_cap,
                          const uint8_t *seed, size_t seed_len);
int mlkem768_coins_checked(uint8_t *ct, size_t ct_cap, uint8_t *ss, size_t ss_cap,
                           const uint8_t *ek, size_t ek_len, const uint8_t *coins, size_t coins_len);

#endif

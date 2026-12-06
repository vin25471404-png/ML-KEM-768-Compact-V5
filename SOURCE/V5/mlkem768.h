#ifndef MLKEM768_H
#define MLKEM768_H

#include <stddef.h>
#include <stdint.h>

enum {
    MLKEM768_EK_BYTES = 1184,
    MLKEM768_DK_BYTES = 2400,
    MLKEM768_CT_BYTES = 1088,
    MLKEM768_SS_BYTES = 32
};

enum {
    MLKEM768_OK = 0,
    MLKEM768_INVALID_KEY = -1,
    MLKEM768_RNG_FAILED = -2,
    MLKEM768_INVALID_ARGUMENT = -3
};

/* Supply a cryptographic RNG. Return 0 only after filling all requested bytes. */
typedef int (*mlkem768_rng)(void *context, uint8_t *out, size_t n);

/* Pass separate, non-overlapping buffers of exactly the declared lengths.
 * Validate input lengths before calling. The RNG callback must be non-NULL. */
int mlkem768_keygen(uint8_t ek[MLKEM768_EK_BYTES], uint8_t dk[MLKEM768_DK_BYTES],
                    mlkem768_rng rng, void *rng_context);
int mlkem768_encaps(uint8_t ct[MLKEM768_CT_BYTES], uint8_t ss[MLKEM768_SS_BYTES],
                    const uint8_t ek[MLKEM768_EK_BYTES], mlkem768_rng rng,
                    void *rng_context);
/* A modified ciphertext of the correct length yields an implicit-rejection secret. */
int mlkem768_decaps(uint8_t ss[MLKEM768_SS_BYTES], const uint8_t ct[MLKEM768_CT_BYTES],
                    const uint8_t dk[MLKEM768_DK_BYTES]);

int mlkem768_check_ek(const uint8_t ek[MLKEM768_EK_BYTES]);
int mlkem768_check_dk(const uint8_t dk[MLKEM768_DK_BYTES]);

#endif

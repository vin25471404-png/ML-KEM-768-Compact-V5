#ifndef MLKEM768_CHECKED_H
#define MLKEM768_CHECKED_H
#include "mlkem768.h"

/* Supply separate, non-overlapping buffers. Sizes are in bytes. Outputs must
 * have at least the stated capacity; serialized inputs must have exact length.
 * On error discard all outputs. rng must fill the request with fresh random
 * bytes or return an error. */
int mlkem768_keygen_checked(uint8_t *ek, size_t ek_cap, uint8_t *dk, size_t dk_cap,
                            mlkem768_rng rng, void *ctx);
int mlkem768_encaps_checked(uint8_t *ct, size_t ct_cap, uint8_t *ss, size_t ss_cap,
                            const uint8_t *ek, size_t ek_len, mlkem768_rng rng, void *ctx);
int mlkem768_decaps_checked(uint8_t *ss, size_t ss_cap, const uint8_t *ct, size_t ct_len,
                            const uint8_t *dk, size_t dk_len);

#endif

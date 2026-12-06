#include "checked.h"

#if defined(MLKEM768_TEST_API) && MLKEM768_TEST_API
#include "mlkem768_testonly.h"
#endif

static int key_outputs(const uint8_t *ek, size_t ek_cap, const uint8_t *dk, size_t dk_cap)
{
    return ek && ek_cap >= MLKEM768_EK_BYTES && dk && dk_cap >= MLKEM768_DK_BYTES;
}

static int encaps_buffers(const uint8_t *ct, size_t ct_cap, const uint8_t *ss, size_t ss_cap,
                          const uint8_t *ek, size_t ek_len)
{
    return ct && ct_cap >= MLKEM768_CT_BYTES && ss && ss_cap >= MLKEM768_SS_BYTES &&
           ek && ek_len == MLKEM768_EK_BYTES;
}

int mlkem768_keygen_checked(uint8_t *ek, size_t ek_cap, uint8_t *dk, size_t dk_cap,
                            mlkem768_rng rng, void *ctx)
{
    if (!key_outputs(ek, ek_cap, dk, dk_cap) || !rng)
        return MLKEM768_INVALID_ARGUMENT;
    return mlkem768_keygen(ek, dk, rng, ctx);
}

int mlkem768_encaps_checked(uint8_t *ct, size_t ct_cap, uint8_t *ss, size_t ss_cap,
                            const uint8_t *ek, size_t ek_len, mlkem768_rng rng, void *ctx)
{
    if (!encaps_buffers(ct, ct_cap, ss, ss_cap, ek, ek_len) || !rng)
        return MLKEM768_INVALID_ARGUMENT;
    return mlkem768_encaps(ct, ss, ek, rng, ctx);
}

int mlkem768_decaps_checked(uint8_t *ss, size_t ss_cap, const uint8_t *ct, size_t ct_len,
                            const uint8_t *dk, size_t dk_len)
{
    if (!ss || ss_cap < MLKEM768_SS_BYTES || !ct || ct_len != MLKEM768_CT_BYTES ||
        !dk || dk_len != MLKEM768_DK_BYTES)
        return MLKEM768_INVALID_ARGUMENT;
    return mlkem768_decaps(ss, ct, dk);
}

#if defined(MLKEM768_TEST_API) && MLKEM768_TEST_API
int mlkem768_seed_checked(uint8_t *ek, size_t ek_cap, uint8_t *dk, size_t dk_cap,
                          const uint8_t *seed, size_t seed_len)
{
    if (!key_outputs(ek, ek_cap, dk, dk_cap) || !seed || seed_len != 64)
        return MLKEM768_INVALID_ARGUMENT;
    mlkem768_keygen_from_seed(ek, dk, seed);
    return MLKEM768_OK;
}

int mlkem768_coins_checked(uint8_t *ct, size_t ct_cap, uint8_t *ss, size_t ss_cap,
                           const uint8_t *ek, size_t ek_len, const uint8_t *coins, size_t coins_len)
{
    if (!encaps_buffers(ct, ct_cap, ss, ss_cap, ek, ek_len) || !coins || coins_len != 32)
        return MLKEM768_INVALID_ARGUMENT;
    return mlkem768_encaps_with_coins(ct, ss, ek, coins);
}
#endif

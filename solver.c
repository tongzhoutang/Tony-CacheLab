/*
 * solver.c - Cache Lab Bonus: reverse-engineer an unknown cache.
 * solve() is called once per mystery cache. See solver.h and README.md.
 */
#include "solver.h"

void solve(void)
{
    int b = 0;
    int s = 1;
    int E = 1;
    int write_allocate = 0;
    int policy = POLICY_LRU;

    /* 1. Block offset bits b: first power-of-two offset that misses is 2^b. */
    cache_flush();
    cache_load(0);
    while (b < 31 && cache_load(1u << b))
        b++;

    /* 2. Write-allocate: store miss at 0 followed by load at 0. */
    cache_flush();
    cache_store(0);
    write_allocate = cache_load(0);

    /*
     * 3. Associativity E: stride 2^(b + 9) is a multiple of 2^(b + s) for all
     *    valid s in [1, 9], so all probed blocks map to set 0. The first k
     *    whose re-read has a miss is E + 1 (holds even under RANDOM).
     */
    uint32_t max_stride = 1u << (b + 9);
    for (int k = 1; k <= 17; k++) {
        cache_flush();
        for (int i = 0; i < k; i++)
            cache_load((uint32_t)i * max_stride);

        int all_hit = 1;
        for (int i = 0; i < k; i++) {
            if (!cache_load((uint32_t)i * max_stride)) {
                all_hit = 0;
                break;
            }
        }
        if (!all_hit) {
            E = k - 1;
            break;
        }
    }

    /*
     * 4. Set index bits s: load E + 1 blocks at stride 2^(b + t).
     *    For t < s, blocks spread across 2^(s - t) >= 2 sets, so each set gets
     *    at most ceil((E + 1) / 2) <= E blocks (zero evictions, all hit).
     *    For t == s, all E + 1 blocks collide in set 0 (guaranteed miss).
     */
    for (int t = 1; t <= 9; t++) {
        uint32_t stride = 1u << (b + t);
        cache_flush();
        for (int i = 0; i <= E; i++)
            cache_load((uint32_t)i * stride);

        int all_hit = 1;
        for (int i = 0; i <= E; i++) {
            if (!cache_load((uint32_t)i * stride)) {
                all_hit = 0;
                break;
            }
        }
        if (!all_hit) {
            s = t;
            break;
        }
    }

    /*
     * 5. Replacement policy (only needed for E > 1):
     *    Fill set 0 with blocks 0..E-1, hit block 0, then load block E.
     *    - LRU evicts block 1 (block 0 hits, block 1 misses).
     *    - FIFO evicts block 0 (block 0 misses).
     *    - RANDOM matches either with probability 1/E per trial; repeating 100
     *      trials reduces false-positive probability below 2^-100.
     */
    if (E > 1) {
        uint32_t stride = 1u << (b + s);
        int is_lru = 1;
        int is_fifo = 1;

        for (int trial = 0; trial < 100 && (is_lru || is_fifo); trial++) {
            cache_flush();
            for (int i = 0; i < E; i++)
                cache_load((uint32_t)i * stride);
            cache_load(0);
            cache_load((uint32_t)E * stride);

            int h0 = cache_load(0);
            if (!h0) {
                is_lru = 0;
            } else {
                is_fifo = 0;
                int h1 = cache_load(stride);
                if (h1)
                    is_lru = 0;
            }
        }

        if (is_lru)
            policy = POLICY_LRU;
        else if (is_fifo)
            policy = POLICY_FIFO;
        else
            policy = POLICY_RANDOM;
    }

    report(b, s, E, policy, write_allocate);
}

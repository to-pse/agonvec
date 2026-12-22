"""Generate shared host and ADL oracles with unbounded Python integers."""
# SPDX-License-Identifier: GPL-3.0-or-later
import random


def limbs(n):
    return "{%dUL,%dU}" % (n & 0xffffffff, n >> 32)


def vector(n, d, factor, places, negative, nearest):
    result = ""
    if d:
        q, r = divmod(n * factor * 10**places, d)
        q += int(nearest and 2*r >= d)
        result = str(q) if not places else f"{q//10}.{q%10}"
        if negative and q:
            result = "-" + result
    print(f'{{{limbs(n)},{limbs(d)},{factor}U,{places},{int(negative)},{int(nearest)},'
          f'"{n},{result}\\n"}},')


if __name__ == "__main__":
    limit = (1 << 48) - 1
    for n in [0, 1, 255, 256, 2**24-1, 2**32-1, 2**32, 2**47, limit]:
        for d in [0, 1, limit]:
            vector(n, d, 65535, 1, True, True)
    for n in [4, 5, 6, 95, 995, 9995]:
        for places in [0, 1]:
            for nearest in [False, True]:
                vector(n, 10**(places+1), 1, places, True, nearest)
    vector(1, 8, 100, 1, True, True)
    vector(limit, 3, 120, 1, False, False)
    vector(limit, 1, 0, 0, True, True)
    rng = random.Random(25)
    for i in range(64):
        vector(rng.getrandbits(48), rng.getrandbits(i % 48 + 1), rng.getrandbits(16),
               i % 2, i & 2 != 0, i & 4 != 0)

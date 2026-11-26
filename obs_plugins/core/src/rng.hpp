#pragma once
#include <cstdint>
/* CPython random.Random(16) MT19937, used only for the schema-1 reservoir. */
struct PyRng {
	uint32_t index = 624;
	uint32_t mt[624]{};
	void seed(uint32_t s)
	{
		mt[0] = 19650218u;
		for (uint32_t i = 1; i < 624; i++)
			mt[i] = 1812433253u * (mt[i - 1] ^ (mt[i - 1] >> 30)) + i;
		uint32_t i = 1;
		for (uint32_t k = 624; k > 0; k--) {
			mt[i] = (mt[i] ^ ((mt[i - 1] ^ (mt[i - 1] >> 30)) * 1664525u)) + s;
			i++;
			if (i >= 624) {
				mt[0] = mt[623];
				i = 1;
			}
		}
		for (uint32_t k = 623; k > 0; k--) {
			mt[i] = (mt[i] ^ ((mt[i - 1] ^ (mt[i - 1] >> 30)) * 1566083941u)) - i;
			i++;
			if (i >= 624) {
				mt[0] = mt[623];
				i = 1;
			}
		}
		mt[0] = 0x80000000u;
		index = 624;
	}
	uint32_t next()
	{
		if (index >= 624) {
			for (uint32_t i = 0; i < 624; i++) {
				uint32_t y = (mt[i] & 0x80000000u) | (mt[(i + 1) % 624] & 0x7fffffffu);
				mt[i] = mt[(i + 397) % 624] ^ (y >> 1);
				if (y & 1)
					mt[i] ^= 0x9908b0dfu;
			}
			index = 0;
		}
		uint32_t y = mt[index++];
		y ^= y >> 11;
		y ^= (y << 7) & 0x9d2c5680u;
		y ^= (y << 15) & 0xefc60000u;
		y ^= y >> 18;
		return y;
	}
	uint32_t below(uint32_t n)
	{
		if (n <= 1)
			return 0;
		uint32_t k = 0, m = n;
		while (m) {
			k++;
			m >>= 1;
		}
		for (;;) {
			uint32_t v = next() >> (32 - k);
			if (v < n)
				return v;
		}
	}
};

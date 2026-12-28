/**
 * @file core_sha256.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief SHA-256 checksum of a file, as described in FIPS 180-4
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2026 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define BLOCK_SIZE 64	/*!< Bytes of a block */
#define LENGTH_START 56 /*!< In the last block, place of the number of bits */

static const uint32_t constants[64] = {
	0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
	0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
	0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
	0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

static uint32_t rotate(uint32_t value, int bits)
{
	return (value >> bits) | (value << (32 - bits));
}

static void add_block(uint32_t state[8], const unsigned char *block)
{
	uint32_t words[64], now[8];

	for (int i = 0; i < 16; i++)
	{
		words[i] = (uint32_t)block[4 * i] << 24 | (uint32_t)block[4 * i + 1] << 16 | (uint32_t)block[4 * i + 2] << 8 | block[4 * i + 3];
	}

	for (int i = 16; i < 64; i++)
	{
		uint32_t a = words[i - 15], b = words[i - 2];

		words[i] = words[i - 16] + (rotate(a, 7) ^ rotate(a, 18) ^ (a >> 3)) + words[i - 7] + (rotate(b, 17) ^ rotate(b, 19) ^ (b >> 10));
	}

	memcpy(now, state, sizeof(now));

	for (int i = 0; i < 64; i++)
	{
		uint32_t a = now[0], e = now[4];
		uint32_t first = now[7] + (rotate(e, 6) ^ rotate(e, 11) ^ rotate(e, 25)) + ((e & now[5]) ^ (~e & now[6])) + constants[i] + words[i];
		uint32_t second = (rotate(a, 2) ^ rotate(a, 13) ^ rotate(a, 22)) + ((a & now[1]) ^ (a & now[2]) ^ (now[1] & now[2]));

		memmove(now + 1, now, 7 * sizeof(now[0]));
		now[4] += first;
		now[0] = first + second;
	}

	for (int i = 0; i < 8; i++)
	{
		state[i] += now[i];
	}
}

/**
 * @brief Calculate the SHA-256 checksum of a file
 *
 * @param path File
 * @param text Receives the checksum, in hexadecimal
 * @return false if the file cannot be read
 */
bool sha256_file(const char *path, char text[SHA256_SIZE])
{
	uint32_t state[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
	unsigned char block[BLOCK_SIZE];
	uint64_t total = 0;
	size_t size = 0;
	FILE *f = fopen(path, "rb");

	if (!f)
	{
		return false;
	}

	while ((size = fread(block, 1, BLOCK_SIZE, f)) == BLOCK_SIZE)
	{
		add_block(state, block);
		total += BLOCK_SIZE;
	}

	bool complete = !ferror(f);

	fclose(f);

	/* The end: a bit 1, zeros, then the number of bits */
	total += size;
	block[size++] = 0x80;

	if (size > LENGTH_START)
	{
		memset(block + size, 0, BLOCK_SIZE - size);
		add_block(state, block);
		size = 0;
	}

	memset(block + size, 0, LENGTH_START - size);

	for (int i = 0; i < 8; i++)
	{
		block[LENGTH_START + i] = (unsigned char)((total * 8) >> (56 - 8 * i));
	}

	add_block(state, block);

	for (int i = 0; i < 8; i++)
	{
		snprintf(text + 8 * i, 9, "%08x", state[i]);
	}

	return complete;
}

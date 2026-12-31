/**
 * @file core_digest.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Digests of texts: MD5 (RFC 1321), SHA-1 and SHA-2 (FIPS 180-4), HMAC (RFC 2104), and CRC-32
 * @ingroup core
 * @version 4.0
 *
 * They are for the backups, and for the softcode, to exchange texts with other programs. The passwords of the
 * players use crypt().
 * They are written here, so that a game has them without another library.
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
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
#include <strings.h>

#define MAX_BLOCK 128 /*!< Bytes of the longest block */

/** @brief How to compute a digest */
typedef enum
{
	DIGEST_MD5, /*!< MD5 */
	DIGEST_SHA1, /*!< SHA-1 */
	DIGEST_SHA2, /*!< With words of 32 bits */
	DIGEST_SHA2_LONG /*!< With words of 64 bits */
} DIGEST_KIND;

typedef struct
{
	const char *name;
	DIGEST_KIND kind;
	size_t block;		/*!< Bytes of a block */
	size_t size;		/*!< Bytes of the result */
	uint64_t start[8];
} DIGEST_TYPE;

typedef struct
{
	const DIGEST_TYPE *type;
	uint64_t state[8];
	uint64_t length; /*!< Bytes so far */
	unsigned char block[MAX_BLOCK];
} DIGEST;

static const DIGEST_TYPE types[] = {
	{"md5", DIGEST_MD5, 64, 16, {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476}},
	{"sha1", DIGEST_SHA1, 64, 20, {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0}},
	{"sha224", DIGEST_SHA2, 64, 28, {0xc1059ed8, 0x367cd507, 0x3070dd17, 0xf70e5939, 0xffc00b31, 0x68581511, 0x64f98fa7, 0xbefa4fa4}},
	{"sha256", DIGEST_SHA2, 64, 32, {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19}},
	{"sha384", DIGEST_SHA2_LONG, 128, 48, {0xcbbb9d5dc1059ed8ULL, 0x629a292a367cd507ULL, 0x9159015a3070dd17ULL, 0x152fecd8f70e5939ULL, 0x67332667ffc00b31ULL, 0x8eb44a8768581511ULL, 0xdb0c2e0d64f98fa7ULL, 0x47b5481dbefa4fa4ULL}},
	{"sha512", DIGEST_SHA2_LONG, 128, 64, {0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL, 0x3c6ef372fe94f82bULL, 0xa54ff53a5f1d36f1ULL, 0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL, 0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL}}};

static const uint32_t md5_constants[64] = {
	0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
	0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
	0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
	0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
	0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
	0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
	0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
	0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};

/** Constants of SHA-512. Those of SHA-256 are the first 64, without their last 32 bits */
static const uint64_t sha2_constants[80] = {
	0x428a2f98d728ae22ULL, 0x7137449123ef65cdULL, 0xb5c0fbcfec4d3b2fULL, 0xe9b5dba58189dbbcULL,
	0x3956c25bf348b538ULL, 0x59f111f1b605d019ULL, 0x923f82a4af194f9bULL, 0xab1c5ed5da6d8118ULL,
	0xd807aa98a3030242ULL, 0x12835b0145706fbeULL, 0x243185be4ee4b28cULL, 0x550c7dc3d5ffb4e2ULL,
	0x72be5d74f27b896fULL, 0x80deb1fe3b1696b1ULL, 0x9bdc06a725c71235ULL, 0xc19bf174cf692694ULL,
	0xe49b69c19ef14ad2ULL, 0xefbe4786384f25e3ULL, 0x0fc19dc68b8cd5b5ULL, 0x240ca1cc77ac9c65ULL,
	0x2de92c6f592b0275ULL, 0x4a7484aa6ea6e483ULL, 0x5cb0a9dcbd41fbd4ULL, 0x76f988da831153b5ULL,
	0x983e5152ee66dfabULL, 0xa831c66d2db43210ULL, 0xb00327c898fb213fULL, 0xbf597fc7beef0ee4ULL,
	0xc6e00bf33da88fc2ULL, 0xd5a79147930aa725ULL, 0x06ca6351e003826fULL, 0x142929670a0e6e70ULL,
	0x27b70a8546d22ffcULL, 0x2e1b21385c26c926ULL, 0x4d2c6dfc5ac42aedULL, 0x53380d139d95b3dfULL,
	0x650a73548baf63deULL, 0x766a0abb3c77b2a8ULL, 0x81c2c92e47edaee6ULL, 0x92722c851482353bULL,
	0xa2bfe8a14cf10364ULL, 0xa81a664bbc423001ULL, 0xc24b8b70d0f89791ULL, 0xc76c51a30654be30ULL,
	0xd192e819d6ef5218ULL, 0xd69906245565a910ULL, 0xf40e35855771202aULL, 0x106aa07032bbd1b8ULL,
	0x19a4c116b8d2d0c8ULL, 0x1e376c085141ab53ULL, 0x2748774cdf8eeb99ULL, 0x34b0bcb5e19b48a8ULL,
	0x391c0cb3c5c95a63ULL, 0x4ed8aa4ae3418acbULL, 0x5b9cca4f7763e373ULL, 0x682e6ff3d6b2b8a3ULL,
	0x748f82ee5defb2fcULL, 0x78a5636f43172f60ULL, 0x84c87814a1f0ab72ULL, 0x8cc702081a6439ecULL,
	0x90befffa23631e28ULL, 0xa4506cebde82bde9ULL, 0xbef9a3f7b2c67915ULL, 0xc67178f2e372532bULL,
	0xca273eceea26619cULL, 0xd186b8c721c0c207ULL, 0xeada7dd6cde0eb1eULL, 0xf57d4f7fee6ed178ULL,
	0x06f067aa72176fbaULL, 0x0a637dc5a2c898a6ULL, 0x113f9804bef90daeULL, 0x1b710b35131c471bULL,
	0x28db77f523047d84ULL, 0x32caab7b40c72493ULL, 0x3c9ebe0a15c9bebcULL, 0x431d67c49c100d4cULL,
	0x4cc5d4becb3e42b6ULL, 0x597f299cfc657e2aULL, 0x5fcb6fab3ad6faecULL, 0x6c44198c4a475817ULL};

/** @brief Turn the bits of a number to the left */
static inline uint32_t left32(uint32_t value, unsigned count)
{
	return value << count | value >> (32 - count);
}

/** @brief Turn the bits of a number to the right */
static inline uint32_t right32(uint32_t value, unsigned count)
{
	return value >> count | value << (32 - count);
}

/** @brief Turn the bits of a 64 bits number to the right */
static inline uint64_t right64(uint64_t value, unsigned count)
{
	return value >> count | value << (64 - count);
}

/**
 * @brief Read a number, with its highest byte first
 *
 * @param bytes Bytes
 * @param size  How many
 */
static inline uint64_t read_number(const unsigned char *bytes, size_t size)
{
	uint64_t value = 0;

	for (size_t i = 0; i < size; i++)
	{
		value = value << 8 | bytes[i];
	}

	return value;
}

/**
 * @brief Add a block to a MD5 digest
 *
 * @param state State of the digest
 * @param block 64 bytes
 */
static void md5_block(uint64_t state[], const unsigned char *block)
{
	static const unsigned char turns[4][4] = {{7, 12, 17, 22}, {5, 9, 14, 20}, {4, 11, 16, 23}, {6, 10, 15, 21}};
	uint32_t a = (uint32_t)state[0], b = (uint32_t)state[1], c = (uint32_t)state[2], d = (uint32_t)state[3];

	for (unsigned i = 0; i < 64; i++)
	{
		uint32_t mix = 0, next = d;
		unsigned word = i;

		switch (i / 16)
		{
		case 0:
			mix = (b & c) | (~b & d);
			break;

		case 1:
			mix = (d & b) | (~d & c);
			word = (5 * i + 1) % 16;
			break;

		case 2:
			mix = b ^ c ^ d;
			word = (3 * i + 5) % 16;
			break;

		default:
			mix = c ^ (b | ~d);
			word = (7 * i) % 16;
			break;
		}

		const unsigned char *bytes = block + 4 * word;

		mix += a + md5_constants[i] + ((uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 | (uint32_t)bytes[3] << 24);
		d = c;
		c = b;
		b += left32(mix, turns[i / 16][i % 4]);
		a = next;
	}

	state[0] = (uint32_t)(state[0] + a);
	state[1] = (uint32_t)(state[1] + b);
	state[2] = (uint32_t)(state[2] + c);
	state[3] = (uint32_t)(state[3] + d);
}

/**
 * @brief Add a block to a SHA-1 digest
 *
 * @param state State of the digest
 * @param block 64 bytes
 */
static void sha1_block(uint64_t state[], const unsigned char *block)
{
	uint32_t words[80], a = (uint32_t)state[0], b = (uint32_t)state[1], c = (uint32_t)state[2], d = (uint32_t)state[3], e = (uint32_t)state[4];

	for (int i = 0; i < 80; i++)
	{
		words[i] = (i < 16) ? (uint32_t)read_number(block + 4 * i, 4) : left32(words[i - 3] ^ words[i - 8] ^ words[i - 14] ^ words[i - 16], 1);
	}

	for (int i = 0; i < 80; i++)
	{
		uint32_t mix = (i < 20) ? ((b & c) | (~b & d)) + 0x5a827999 : (i < 40) ? (b ^ c ^ d) + 0x6ed9eba1 : (i < 60) ? ((b & c) | (b & d) | (c & d)) + 0x8f1bbcdc : (b ^ c ^ d) + 0xca62c1d6;
		uint32_t next = left32(a, 5) + mix + e + words[i];

		e = d;
		d = c;
		c = left32(b, 30);
		b = a;
		a = next;
	}

	state[0] = (uint32_t)(state[0] + a);
	state[1] = (uint32_t)(state[1] + b);
	state[2] = (uint32_t)(state[2] + c);
	state[3] = (uint32_t)(state[3] + d);
	state[4] = (uint32_t)(state[4] + e);
}

/**
 * @brief Add a block to a SHA-224 or SHA-256 digest
 *
 * @param state State of the digest
 * @param block 64 bytes
 */
static void sha2_block(uint64_t state[], const unsigned char *block)
{
	uint32_t words[64], v[8];

	for (int i = 0; i < 8; i++)
	{
		v[i] = (uint32_t)state[i];
	}

	for (int i = 0; i < 64; i++)
	{
		if (i < 16)
		{
			words[i] = (uint32_t)read_number(block + 4 * i, 4);
		}
		else
		{
			uint32_t x = words[i - 15], y = words[i - 2];

			words[i] = words[i - 16] + words[i - 7] + (right32(x, 7) ^ right32(x, 18) ^ x >> 3) + (right32(y, 17) ^ right32(y, 19) ^ y >> 10);
		}

		uint32_t one = v[7] + (right32(v[4], 6) ^ right32(v[4], 11) ^ right32(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + (uint32_t)(sha2_constants[i] >> 32) + words[i];
		uint32_t two = (right32(v[0], 2) ^ right32(v[0], 13) ^ right32(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));

		memmove(v + 1, v, 7 * sizeof(v[0]));
		v[4] += one;
		v[0] = one + two;
	}

	for (int i = 0; i < 8; i++)
	{
		state[i] = (uint32_t)(state[i] + v[i]);
	}
}

/**
 * @brief Add a block to a SHA-384 or SHA-512 digest
 *
 * @param state State of the digest
 * @param block 128 bytes
 */
static void sha2_long_block(uint64_t state[], const unsigned char *block)
{
	uint64_t words[80], v[8];

	memcpy(v, state, sizeof(v));

	for (int i = 0; i < 80; i++)
	{
		if (i < 16)
		{
			words[i] = read_number(block + 8 * i, 8);
		}
		else
		{
			uint64_t x = words[i - 15], y = words[i - 2];

			words[i] = words[i - 16] + words[i - 7] + (right64(x, 1) ^ right64(x, 8) ^ x >> 7) + (right64(y, 19) ^ right64(y, 61) ^ y >> 6);
		}

		uint64_t one = v[7] + (right64(v[4], 14) ^ right64(v[4], 18) ^ right64(v[4], 41)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + sha2_constants[i] + words[i];
		uint64_t two = (right64(v[0], 28) ^ right64(v[0], 34) ^ right64(v[0], 39)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));

		memmove(v + 1, v, 7 * sizeof(v[0]));
		v[4] += one;
		v[0] = one + two;
	}

	for (int i = 0; i < 8; i++)
	{
		state[i] += v[i];
	}
}

/** @brief Add the full block to the digest, whatever its type */
static void digest_block(DIGEST *digest)
{
	switch (digest->type->kind)
	{
	case DIGEST_MD5:
		md5_block(digest->state, digest->block);
		break;

	case DIGEST_SHA1:
		sha1_block(digest->state, digest->block);
		break;

	case DIGEST_SHA2:
		sha2_block(digest->state, digest->block);
		break;

	default:
		sha2_long_block(digest->state, digest->block);
		break;
	}
}

/**
 * @brief Start a digest
 *
 * @param digest Digest
 * @param type   Algorithm
 */
static void digest_start(DIGEST *digest, const DIGEST_TYPE *type)
{
	digest->type = type;
	digest->length = 0;
	memcpy(digest->state, type->start, sizeof(digest->state));
}

/**
 * @brief Add bytes to a digest
 *
 * @param digest Digest
 * @param data   Bytes
 * @param size   How many
 */
static void digest_add(DIGEST *digest, const void *data, size_t size)
{
	const unsigned char *bytes = data;

	while (size > 0)
	{
		const size_t used = digest->length % digest->type->block, room = digest->type->block - used, part = (size < room) ? size : room;

		memcpy(digest->block + used, bytes, part);
		digest->length += part;
		bytes += part;
		size -= part;

		if (part == room)
		{
			digest_block(digest);
		}
	}
}

/**
 * @brief Write the result, of type->size bytes
 *
 * @param digest Computation
 * @param result Gets the result
 */
static void digest_end(DIGEST *digest, unsigned char *result)
{
	const DIGEST_TYPE *type = digest->type;
	const uint64_t bits = digest->length * 8;
	const size_t word = (type->kind == DIGEST_SHA2_LONG) ? 8 : 4;

	digest_add(digest, "\x80", 1);

	/* The length of the text has two words, and a first one of 8 bytes is always 0 */
	while (digest->length % type->block != type->block - 2 * word)
	{
		digest_add(digest, "", 1);
	}

	if (word == 8)
	{
		digest_add(digest, "\0\0\0\0\0\0\0", 8);
	}

	for (int i = 0; i < 8; i++)
	{
		unsigned char byte = (unsigned char)(bits >> 8 * ((type->kind == DIGEST_MD5) ? i : 7 - i));

		digest_add(digest, &byte, 1);
	}

	for (size_t i = 0; i < type->size; i++)
	{
		size_t place = i % word;

		result[i] = (unsigned char)(digest->state[i / word] >> 8 * ((type->kind == DIGEST_MD5) ? place : word - 1 - place));
	}
}

/** @brief Find an algorithm. "sha256" and "SHA-256" are the same. Returns NULL if there is no such one */
static const DIGEST_TYPE *find_type(const char *name)
{
	char plain[SBUF_SIZE];
	size_t length = 0;

	for (; *name && length < sizeof(plain) - 1; name++)
	{
		if (*name != '-')
		{
			plain[length++] = *name;
		}
	}

	plain[length] = '\0';

	for (size_t i = 0; i < sizeof(types) / sizeof(types[0]); i++)
	{
		if (!strcasecmp(types[i].name, plain))
		{
			return &types[i];
		}
	}

	return NULL;
}

/**
 * @brief Digest of a text
 *
 * @param name   Algorithm: md5, sha1, sha224, sha256, sha384 or sha512
 * @param text   Text
 * @param result Room for MAX_DIGEST bytes
 * @return size_t Bytes of the result, 0 if there is no such algorithm
 */
size_t digest_text(const char *name, const char *text, unsigned char *result)
{
	const DIGEST_TYPE *type = find_type(name);
	DIGEST digest;

	if (!type)
	{
		return 0;
	}

	digest_start(&digest, type);
	digest_add(&digest, text, strlen(text));
	digest_end(&digest, result);
	return type->size;
}

/**
 * @brief Write a digest in base64
 *
 * @param digest Result of digest_text()
 * @param size   Its bytes, at most MAX_DIGEST
 * @param text   Room for 2 * MAX_DIGEST bytes
 */
void digest_base64(const unsigned char *digest, size_t size, char *text)
{
	static const char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

	for (size_t i = 0; i < size; i += 3)
	{
		size_t left = size - i;
		unsigned int bits = digest[i] << 16 | (left > 1 ? digest[i + 1] << 8 : 0) | (left > 2 ? digest[i + 2] : 0);

		*text++ = digits[bits >> 18];
		*text++ = digits[bits >> 12 & 63];
		*text++ = left > 1 ? digits[bits >> 6 & 63] : '=';
		*text++ = left > 2 ? digits[bits & 63] : '=';
	}

	*text = '\0';
}

/**
 * @brief Digest of a text and a secret (HMAC): only those who know the secret can make it
 *
 * @param name   Algorithm, as for digest_text()
 * @param text   Text
 * @param key    Secret
 * @param result Room for MAX_DIGEST bytes
 * @return size_t Bytes of the result, 0 if there is no such algorithm
 */
size_t digest_hmac(const char *name, const char *text, const char *key, unsigned char *result)
{
	const DIGEST_TYPE *type = find_type(name);
	unsigned char block[MAX_BLOCK] = {0}, inner[MAX_BLOCK], outer[MAX_BLOCK];
	DIGEST digest;

	if (!type)
	{
		return 0;
	}

	if (strlen(key) > type->block)
	{
		digest_text(name, key, block);
	}
	else
	{
		memcpy(block, key, strlen(key));
	}

	for (size_t i = 0; i < type->block; i++)
	{
		inner[i] = block[i] ^ 0x36;
		outer[i] = block[i] ^ 0x5c;
	}

	digest_start(&digest, type);
	digest_add(&digest, inner, type->block);
	digest_add(&digest, text, strlen(text));
	digest_end(&digest, result);
	digest_start(&digest, type);
	digest_add(&digest, outer, type->block);
	digest_add(&digest, result, type->size);
	digest_end(&digest, result);
	return type->size;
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
	unsigned char data[LBUF_SIZE], result[MAX_DIGEST];
	size_t size = 0;
	DIGEST digest;
	FILE *f = fopen(path, "rb");

	if (!f)
	{
		return false;
	}

	digest_start(&digest, find_type("sha256"));

	while ((size = fread(data, 1, sizeof(data), f)) > 0)
	{
		digest_add(&digest, data, size);
	}

	bool complete = !ferror(f);

	fclose(f);
	digest_end(&digest, result);

	for (int i = 0; i < (SHA256_SIZE - 1) / 2; i++)
	{
		snprintf(text + 2 * i, 3, "%02x", result[i]);
	}

	return complete;
}

/**
 * @brief CRC-32 of a text, as in zip and PNG. To go on with another text, give the result of the one before, or 0
 *
 * @param crc  0, or the result for the text before
 * @param text Text
 */
uint32_t digest_crc32(uint32_t crc, const char *text)
{
	crc = ~crc;

	for (; *text; text++)
	{
		crc ^= (unsigned char)*text;

		for (int bit = 0; bit < 8; bit++)
		{
			crc = crc >> 1 ^ ((crc & 1) ? 0xedb88320 : 0);
		}
	}

	return ~crc;
}

/**
 * @file tls.c
 * @ingroup slaves
 * @brief TLS between a client and netmush-tls, or netmush-api, with OpenSSL
 *
 * telnet.c or api.c does the rest: once decrypted, the bytes are those of any other client.
 * The game reads the certificate and its key, and sends them again when their files change.
 */

#include "tls.h"
#include "messages.h"

#include <errno.h>
#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>

static SSL_CTX *context = NULL; /*!< With the certificate, or NULL until there is a good one */

/** @brief Write a problem in the log of the game, with the reason that OpenSSL gives */
static void log_problem(const char *problem)
{
	char text[256];
	const char *reason = ERR_reason_error_string(ERR_peek_error());

	snprintf(text, sizeof(text), "%s%s%s", problem, reason ? ": " : "", reason ? reason : "");
	log_text(text);
	ERR_clear_error();
}

/**
 * @brief A key with a password cannot be used: nobody is there to type it, and OpenSSL must not try
 *
 * @param password Not used
 * @param size     Not used
 * @param writing  Not used
 * @param data     Not used
 */
static int no_password(char *password, int size, int writing, void *data)
{
	(void)password;
	(void)size;
	(void)writing;
	(void)data;
	return 0;
}

/**
 * @brief Read the certificate, those that signed it, and the key. In any order: the PEM format names each part
 *
 * @param new_context Gets the certificate and the key
 * @param text        They, in the PEM format
 */
static bool read_certificate(SSL_CTX *new_context, const char *text)
{
	BIO *certificates = BIO_new_mem_buf(text, -1), *keys = BIO_new_mem_buf(text, -1);
	X509 *certificate = certificates ? PEM_read_bio_X509(certificates, NULL, no_password, NULL) : NULL;
	EVP_PKEY *key = keys ? PEM_read_bio_PrivateKey(keys, NULL, no_password, NULL) : NULL;
	bool good = certificate && key && SSL_CTX_use_certificate(new_context, certificate) == 1 && SSL_CTX_use_PrivateKey(new_context, key) == 1 &&
				SSL_CTX_check_private_key(new_context) == 1;

	for (X509 *signer = NULL; good && (signer = PEM_read_bio_X509(certificates, NULL, no_password, NULL)) != NULL;)
	{
		if (SSL_CTX_add0_chain_cert(new_context, signer) != 1)
		{
			X509_free(signer);
			good = false;
		}
	}

	if (good)
	{
		/* The last reading finds nothing more: this is no error */
		ERR_clear_error();
	}

	X509_free(certificate);
	EVP_PKEY_free(key);
	BIO_free(certificates);
	BIO_free(keys);
	return good;
}

/** @brief Tell in the log until when the certificate is valid */
static void log_certificate(void)
{
	const ASN1_TIME *end = X509_get0_notAfter(SSL_CTX_get0_certificate(context));
	char text[128] = "";
	BIO *memory = BIO_new(BIO_s_mem());
	int days = 0, seconds = 0; /* From now to the end */

	if (memory && ASN1_TIME_print(memory, end) && ASN1_TIME_diff(&days, &seconds, NULL, end))
	{
		int start = snprintf(text, sizeof(text), "%s ", (days < 0 || seconds < 0) ? "The certificate is no longer valid since" : "Certificate valid until");
		int size = BIO_read(memory, text + start, (int)sizeof(text) - start - 1);

		text[start + (size > 0 ? size : 0)] = '\0';
		log_text(text);
	}

	BIO_free(memory);
	ERR_clear_error();
}

/** @brief Ask the game for the certificate */
void tls_start(void)
{
	control_ask(VALUE_CERTIFICATE);
}

/** @brief Use a certificate. A bad one does not replace a good one. The clients that are there keep theirs */
bool tls_value(const char *name, const char *value)
{
	if (strcmp(name, VALUE_CERTIFICATE))
	{
		return false;
	}

	SSL_CTX *new_context = SSL_CTX_new(TLS_server_method());

	if (value && *value && new_context && SSL_CTX_set_min_proto_version(new_context, TLS1_2_VERSION) == 1 && read_certificate(new_context, value))
	{
		SSL_CTX_set_options(new_context, SSL_OP_NO_COMPRESSION | SSL_OP_NO_RENEGOTIATION);
		SSL_CTX_set_mode(new_context, SSL_MODE_ENABLE_PARTIAL_WRITE | SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER | SSL_MODE_RELEASE_BUFFERS);
		SSL_CTX_set_session_cache_mode(new_context, SSL_SESS_CACHE_OFF);
		SSL_CTX_free(context);
		context = new_context;
		log_certificate();
	}
	else
	{
		log_problem(context ? "Cannot use the new certificate and its key, the previous ones stay" : "Cannot use the certificate and its key: no TLS");
		SSL_CTX_free(new_context);
	}

	/* Without a certificate, tls_opened() closes the connections: a client must not wait for nothing */
	return true;
}

/**
 * @brief Start the encryption with a client that just connected
 *
 * @param c Client
 * @return false after an error
 */
bool tls_opened(CLIENT *c)
{
	SSL *session = context ? SSL_new(context) : NULL;

	c->secure = session;

	if (!session || SSL_set_fd(session, c->client) != 1)
	{
		ERR_clear_error();
		return false;
	}

	SSL_set_accept_state(session);
	return true;
}

/**
 * @brief See if OpenSSL only waits for the network. Returns false if the client is gone
 *
 * @param c      Client
 * @param result What OpenSSL returned
 */
static bool can_go_on(CLIENT *c, int result)
{
	switch (SSL_get_error((SSL *)c->secure, result))
	{
	case SSL_ERROR_WANT_WRITE:
		c->writing = true;
		return true;

	case SSL_ERROR_WANT_READ:
		return true;

	case SSL_ERROR_ZERO_RETURN:
		c->client_ended = true;
		return true;

	default:
		return false;
	}
}

/** @brief The client said that it sends nothing more: see if it also closed the connection, or poll() would always wake us */
static bool is_connected(const CLIENT *c)
{
	static char rest[CLIENT_READ];
	/* Only once: poll() wakes us again for the rest, after the other clients */
	const ssize_t got = recv(c->client, rest, sizeof(rest), MSG_DONTWAIT);

	return got > 0 || (got < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR));
}

/** @brief Send the text that waits */
static bool write_text(CLIENT *c)
{
	const char *data = NULL;
	size_t size = 0;

	while ((size = client_waiting(c, &data)) > 0)
	{
		size_t sent = 0;
		int result = SSL_write_ex((SSL *)c->secure, data, size, &sent);

		if (result != 1)
		{
			return can_go_on(c, result);
		}

		client_sent(c, sent);
	}

	return true;
}

/** @brief Read and write on the network. Returns false if the client is gone */
bool tls_exchange(CLIENT *c)
{
	static char data[CLIENT_READ]; /* As long as the longest record of TLS: OpenSSL keeps nothing that poll() cannot see */
	SSL *session = (SSL *)c->secure;
	size_t got = 0;
	int result = 0;

	ERR_clear_error();
	c->again = c->writing = false;

	if (!SSL_is_init_finished(session) && (result = SSL_accept(session)) != 1)
	{
		bool goes_on = can_go_on(c, result);

		ERR_clear_error();
		return goes_on;
	}

	if (c->client_ended)
	{
		if (!is_connected(c))
		{
			return false;
		}
	}
	else if ((result = SSL_read_ex(session, data, sizeof(data), &got)) == 1)
	{
		c->received += (unsigned int)got;
		protocol.input(c, data, got);
		c->again = true; /* There can be another record */
	}
	else if (!can_go_on(c, result))
	{
		ERR_clear_error();
		return false;
	}

	return write_text(c);
}

/**
 * @brief Tell the client that this is the end, and not a cut in the network
 *
 * @param c   Client
 * @param now Do not wait for the client
 */
bool tls_finish(CLIENT *c, bool now)
{
	(void)now;

	if (c->secure && SSL_is_init_finished((SSL *)c->secure))
	{
		SSL_shutdown((SSL *)c->secure);
	}

	ERR_clear_error();
	return true;
}

/** @brief Free what the encryption kept for a client */
void tls_closed(CLIENT *c)
{
	SSL_free((SSL *)c->secure);
	c->secure = NULL;
}

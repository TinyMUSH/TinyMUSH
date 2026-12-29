/**
 * @file tls.h
 * @brief TLS between a client and netmush-tls: the functions that telnet.c gives to connection.c
 */

#ifndef TLS_H
#define TLS_H

#include "connection.h"

extern void tls_start(void);
extern bool tls_value(const char *name, const char *value);
extern bool tls_opened(CLIENT *c);
extern bool tls_exchange(CLIENT *c);
extern bool tls_finish(CLIENT *c, bool now);
extern void tls_closed(CLIENT *c);

#endif

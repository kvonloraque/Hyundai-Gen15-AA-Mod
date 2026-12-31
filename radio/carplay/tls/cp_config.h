#ifndef CP_CONFIG_H
#define CP_CONFIG_H
/* Konfiguracja TLS z Android Auto plus wytwarzanie klucza RSA i certyfikatow do parowania iPhone'a. */
#include "../../tls/src/hy_mbed_config.h"
#define MBEDTLS_GENPRIME
#define MBEDTLS_X509_CREATE_C
#define MBEDTLS_X509_CRT_WRITE_C
#define MBEDTLS_BASE64_C
#define MBEDTLS_PEM_PARSE_C
#define MBEDTLS_PEM_WRITE_C
#define MBEDTLS_SSL_KEEP_PEER_CERTIFICATE
/* serwer AirPlay (cp_air.c) */
#define MBEDTLS_CHACHA20_C
#define MBEDTLS_POLY1305_C
#define MBEDTLS_CHACHAPOLY_C
#define MBEDTLS_HKDF_C
#define MBEDTLS_SHA1_C
#define MBEDTLS_CIPHER_MODE_CTR
/* brak w radio/tls/shim */
#ifndef HY_TLS_HOST
static inline char*cp_strncpy(char*d,const char*s,size_t n){size_t i=0;for(;i<n&&s[i];i++)d[i]=s[i];for(;i<n;i++)d[i]=0;return d;}
#define strncpy cp_strncpy
#endif
#endif

#ifndef HY_TLS_H
#define HY_TLS_H
typedef unsigned int T32;typedef unsigned char T8;
_Static_assert(sizeof(T32)==4,"32-bit API");
typedef struct {const T8*cert;T32 cert_len;const T8*key;T32 key_len;const T8*ca;T32 ca_len;const char*peer_name;} HY_TLS_CONFIG;
/* Single session, serialized user-process DLL. DER credentials supplied by
 * caller. No embedded key or entropy fallback. Feed/drain TLS records through
 * AA message 3; this DLL does not know USB or AA framing. */
T32 HYTLS_Open(const HY_TLS_CONFIG*);
T32 HYTLS_Feed(const T8*,T32);
T32 HYTLS_Drain(T8*,T32);
int HYTLS_Step(void);
int HYTLS_Write(const T8*,T32);
int HYTLS_Read(T8*,T32);
T32 HYTLS_HandshakeDone(void);
T32 HYTLS_PeerFlags(void);
int HYTLS_LastError(void);
T32 HYTLS_Close(void);
T32 HYTLS_SelfTest(void);
#endif

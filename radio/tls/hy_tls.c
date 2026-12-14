#include "hy_tls.h"
#include "mbedtls/ssl.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/memory_buffer_alloc.h"
#include "mbedtls/platform.h"
#include "mbedtls/x509_crt.h"
#include "mbedtls/pk.h"
#include "mbedtls/sha256.h"
#include "mbedtls/gcm.h"
#include <string.h>
#include <time.h>
#define RING 65536U
#define ARENA 524288U
/* All API calls require serialization. No pointer to a caller buffer is retained. */
typedef struct {T8 data[RING];T32 head,used;} BYTES;
static union {unsigned long long align;T8 data[ARENA];} heap;
static struct {
 mbedtls_ssl_context ssl;mbedtls_ssl_config conf;mbedtls_ctr_drbg_context rng;
 mbedtls_x509_crt own,ca;mbedtls_pk_context key;
 BYTES in,out;T32 live,done;int error;
} g;
extern int hy_os_random(T8*,T32);
extern time_t hy_os_time(time_t*);
static int entropy(void*p,unsigned char*out,size_t n){(void)p;if(n>0xffffffffU||!hy_os_random(out,(T32)n))return MBEDTLS_ERR_CTR_DRBG_ENTROPY_SOURCE_FAILED;return 0;}
static T32 write_ring(BYTES*r,const T8*p,T32 n){T32 i;if(n>RING-r->used)n=RING-r->used;for(i=0;i<n;i++)r->data[(r->head+r->used+i)%RING]=p[i];r->used+=n;return n;}
static T32 read_ring(BYTES*r,T8*p,T32 n){T32 i;if(n>r->used)n=r->used;for(i=0;i<n;i++)p[i]=r->data[(r->head+i)%RING];r->head=(r->head+n)%RING;r->used-=n;return n;}
static int send_tls(void*p,const unsigned char*b,size_t n){T32 got;(void)p;if(!g.out.used&&n==0)return 0;got=write_ring(&g.out,b,(T32)n);return got?(int)got:MBEDTLS_ERR_SSL_WANT_WRITE;}
static int recv_tls(void*p,unsigned char*b,size_t n){T32 got;(void)p;got=read_ring(&g.in,b,(T32)n);return got?(int)got:MBEDTLS_ERR_SSL_WANT_READ;}
static int remember(int rc){if(rc<0&&rc!=MBEDTLS_ERR_SSL_WANT_READ&&rc!=MBEDTLS_ERR_SSL_WANT_WRITE)g.error=rc;return rc;}
T32 HYTLS_Close(void){
 if(g.live){mbedtls_ssl_free(&g.ssl);mbedtls_ssl_config_free(&g.conf);mbedtls_ctr_drbg_free(&g.rng);mbedtls_x509_crt_free(&g.own);mbedtls_x509_crt_free(&g.ca);mbedtls_pk_free(&g.key);mbedtls_memory_buffer_alloc_free();}
 {volatile T8*p=heap.data;T32 n=ARENA;while(n--)*p++=0;}
 memset(&g,0,sizeof(g));return 1;
}
T32 HYTLS_Open(const HY_TLS_CONFIG*c){
 int rc;static const int suites[]={MBEDTLS_TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256,MBEDTLS_TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384,MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256,MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384,0};
 static const unsigned char personalization[]="Hyundai-GEN15-AA-TLS15";
 if(g.live)return 0;
 /* USB103 variant: head unit still presents its own cert+key (the phone verifies
  * us), but CA and peer_name are optional because we do NOT verify the phone
  * (authmode NONE below), matching aasdk. */
 if(!c||!c->cert||!c->key||!c->cert_len||!c->key_len||c->cert_len>16384||c->key_len>16384||c->ca_len>16384||(c->peer_name&&strlen(c->peer_name)>255)){g.error=-2;return 0;}
 memset(&g,0,sizeof(g));mbedtls_memory_buffer_alloc_init(heap.data,ARENA);g.live=1;
 mbedtls_ssl_init(&g.ssl);mbedtls_ssl_config_init(&g.conf);mbedtls_ctr_drbg_init(&g.rng);mbedtls_x509_crt_init(&g.own);mbedtls_x509_crt_init(&g.ca);mbedtls_pk_init(&g.key);
 mbedtls_platform_set_time(hy_os_time);
 rc=mbedtls_ctr_drbg_seed(&g.rng,entropy,0,personalization,sizeof(personalization)-1);if(rc)goto fail;
 rc=mbedtls_x509_crt_parse_der(&g.own,c->cert,c->cert_len);if(rc)goto fail;
 if(c->ca&&c->ca_len){rc=mbedtls_x509_crt_parse_der(&g.ca,c->ca,c->ca_len);if(rc)goto fail;}
 rc=mbedtls_pk_parse_key(&g.key,c->key,c->key_len,0,0,mbedtls_ctr_drbg_random,&g.rng);if(rc)goto fail;
 rc=mbedtls_pk_check_pair(&g.own.pk,&g.key,mbedtls_ctr_drbg_random,&g.rng);if(rc)goto fail;
 rc=mbedtls_ssl_config_defaults(&g.conf,MBEDTLS_SSL_IS_CLIENT,MBEDTLS_SSL_TRANSPORT_STREAM,MBEDTLS_SSL_PRESET_DEFAULT);if(rc)goto fail;
 /* aasdk behaviour: the head unit does not verify the phone. Handshake still
  * runs; PeerFlags reports what verification WOULD have said, for the record. */
 mbedtls_ssl_conf_authmode(&g.conf,MBEDTLS_SSL_VERIFY_NONE);if(c->ca&&c->ca_len)mbedtls_ssl_conf_ca_chain(&g.conf,&g.ca,0);
 mbedtls_ssl_conf_rng(&g.conf,mbedtls_ctr_drbg_random,&g.rng);mbedtls_ssl_conf_ciphersuites(&g.conf,suites);
 rc=mbedtls_ssl_conf_own_cert(&g.conf,&g.own,&g.key);if(rc)goto fail;
 rc=mbedtls_ssl_setup(&g.ssl,&g.conf);if(rc)goto fail;
 if(c->peer_name&&c->peer_name[0]){rc=mbedtls_ssl_set_hostname(&g.ssl,c->peer_name);if(rc)goto fail;}
 mbedtls_ssl_set_bio(&g.ssl,0,send_tls,recv_tls,0);return 1;
 fail:HYTLS_Close();g.error=rc;return 0;
}
T32 HYTLS_Feed(const T8*p,T32 n){if(!g.live||g.error||!p||n>RING)return 0;return write_ring(&g.in,p,n);}
T32 HYTLS_Drain(T8*p,T32 n){if(!g.live||!p)return 0;return read_ring(&g.out,p,n);}
int HYTLS_Step(void){int rc;if(!g.live||g.error)return -1;if(g.done)return 0;rc=mbedtls_ssl_handshake(&g.ssl);if(!rc)g.done=1;return remember(rc);}
int HYTLS_Write(const T8*p,T32 n){if(!g.live||g.error||!g.done||!p||n>16384)return -1;return remember(mbedtls_ssl_write(&g.ssl,p,n));}
int HYTLS_Read(T8*p,T32 n){if(!g.live||g.error||!g.done||!p||!n||n>16384)return -1;return remember(mbedtls_ssl_read(&g.ssl,p,n));}
T32 HYTLS_HandshakeDone(void){return g.live&&g.done&&!g.error;}
T32 HYTLS_PeerFlags(void){return g.live?mbedtls_ssl_get_verify_result(&g.ssl):0xffffffffU;}
int HYTLS_LastError(void){return g.error;}
T32 HYTLS_SelfTest(void){
 /* SHA-256 abc, and AES-GCM zero-key/zero-IV empty plaintext NIST tag. */
 static const T8 sha[32]={0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,0xb0,0x03,0x61,0xa3,0x96,0x17,0x7a,0x9c,0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad};
 static const T8 tag[16]={0x58,0xe2,0xfc,0xce,0xfa,0x7e,0x30,0x61,0x36,0x7f,0x1d,0x57,0xa4,0xe7,0x45,0x5a};
 T8 hash[32],out[16],key[16]={0},iv[12]={0};mbedtls_gcm_context aes;int rc;T32 own=!g.live;
 if(mbedtls_sha256((const T8*)"abc",3,hash,0)||memcmp(hash,sha,32))return 0;
 if(own)mbedtls_memory_buffer_alloc_init(heap.data,ARENA);
 mbedtls_gcm_init(&aes);rc=mbedtls_gcm_setkey(&aes,MBEDTLS_CIPHER_ID_AES,key,128);
 if(!rc)rc=mbedtls_gcm_crypt_and_tag(&aes,MBEDTLS_GCM_ENCRYPT,0,iv,12,0,0,0,0,16,out);
 mbedtls_gcm_free(&aes);if(own){mbedtls_memory_buffer_alloc_free();{volatile T8*p=heap.data;T32 n=ARENA;while(n--)*p++=0;}}return !rc&&!memcmp(tag,out,16);
}

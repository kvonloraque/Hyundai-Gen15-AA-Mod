/* HyundaiCPTls.dll: klucz, certyfikaty parowania i jedna sesja TLS 1.2 dla uslug iPhone'a.
 * Klucz prywatny powstaje w radiu. CPT_KeySave oddaje go tylko usludze, ktora trzyma go w pliku na karcie radia,
 * zeby Zaufaj bylo raz na telefon; do raportow i na pendrive nie trafia.
 * Telefon jest sprawdzany: klucz z jego certyfikatu TLS musi byc tym samym, ktory podal przy parowaniu.
 * Wywolania z jednego watku. */
#include "mbedtls/ssl.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/memory_buffer_alloc.h"
#include "mbedtls/platform.h"
#include "mbedtls/x509_crt.h"
#include "mbedtls/base64.h"
#include "mbedtls/pk.h"
#include "mbedtls/rsa.h"
#include <string.h>
typedef unsigned int T32;typedef unsigned char T8;
#define RING 65536U
#define ARENA 786432U
#define E_STATE (-0x7f01)
#define E_PEER  (-0x7f02)          /* klucz telefonu inny niz przy parowaniu */
typedef struct {T8 data[RING];T32 head,used;} BYTES;
static union {unsigned long long align;T8 data[ARENA];} heap;
static BYTES in,out;
static mbedtls_ctr_drbg_context rng;static mbedtls_pk_context key,phone;static mbedtls_x509_crt own;
static mbedtls_ssl_context ssl;static mbedtls_ssl_config conf;
static T32 ready,live,done,have_phone;static int error;
extern int hy_os_random(T8*,T32);extern time_t hy_os_time(time_t*);
static int entropy(void*p,unsigned char*o,size_t n){(void)p;return hy_os_random(o,(T32)n)?0:MBEDTLS_ERR_CTR_DRBG_ENTROPY_SOURCE_FAILED;}
static T32 put(BYTES*r,const T8*p,T32 n){T32 i;if(n>RING-r->used)n=RING-r->used;for(i=0;i<n;i++)r->data[(r->head+r->used+i)%RING]=p[i];r->used+=n;return n;}
static T32 get(BYTES*r,T8*p,T32 n){T32 i;if(n>r->used)n=r->used;for(i=0;i<n;i++)p[i]=r->data[(r->head+i)%RING];r->head=(r->head+n)%RING;r->used-=n;return n;}
static int bio_out(void*p,const unsigned char*b,size_t n){T32 k;(void)p;k=put(&out,b,(T32)n);return k||!n?(int)k:MBEDTLS_ERR_SSL_WANT_WRITE;}
static int bio_in(void*p,unsigned char*b,size_t n){T32 k;(void)p;k=get(&in,b,(T32)n);return k?(int)k:MBEDTLS_ERR_SSL_WANT_READ;}
static int keep(int rc){if(rc<0&&rc!=MBEDTLS_ERR_SSL_WANT_READ&&rc!=MBEDTLS_ERR_SSL_WANT_WRITE)error=rc;return rc;}
/* Klucz RSA 2048. Trwa kilka do kilkudziesieciu sekund. */
static T32 begun;
static int begin(void){
 int rc;static const unsigned char pers[]="Hyundai-GEN15-CarPlay";if(begun)return 0;
 mbedtls_memory_buffer_alloc_init(heap.data,ARENA);mbedtls_platform_set_time(hy_os_time);
 mbedtls_ctr_drbg_init(&rng);mbedtls_pk_init(&key);mbedtls_pk_init(&phone);mbedtls_x509_crt_init(&own);
 rc=mbedtls_ctr_drbg_seed(&rng,entropy,0,pers,sizeof(pers)-1);
 if(!rc)begun=1;
 return rc;
}
int CPT_KeyGen(void){
 int rc;if(ready)return 0;
 rc=begin();
 if(!rc)rc=mbedtls_pk_setup(&key,mbedtls_pk_info_from_type(MBEDTLS_PK_RSA));
 if(!rc)rc=mbedtls_rsa_gen_key(mbedtls_pk_rsa(key),mbedtls_ctr_drbg_random,&rng,2048,65537);
 if(!rc)ready=1;
 return rc;
}
/* Klucz z poprzedniego uruchomienia (DER). Zly albo obcy: blad, a KeyGen nadal dziala. */
int CPT_KeyLoad(const T8*p,T32 n){
 int rc;if(ready)return 0;
 rc=begin();if(rc)return rc;
 rc=mbedtls_pk_parse_key(&key,p,n,0,0,mbedtls_ctr_drbg_random,&rng);
 if(!rc&&(!mbedtls_pk_can_do(&key,MBEDTLS_PK_RSA)||mbedtls_pk_get_bitlen(&key)!=2048||mbedtls_rsa_check_privkey(mbedtls_pk_rsa(key))))rc=E_STATE;
 if(rc){mbedtls_pk_free(&key);mbedtls_pk_init(&key);return rc;}
 ready=1;return 0;
}
int CPT_KeySave(T8*o,T32 cap){int k;if(!ready)return E_STATE;k=mbedtls_pk_write_key_der(&key,o,cap);if(k>0)memmove(o,o+cap-k,(size_t)k);return k;}
int CPT_Random(T8*p,T32 n){return ready?mbedtls_ctr_drbg_random(&rng,p,n):E_STATE;}
/* Klucz telefonu z lockdown (base64 z PEM "RSA PUBLIC KEY"). */
int CPT_SetPhone(const T8*b64,T32 n){
 T8 pem[2048];size_t k=0;int rc;if(!ready)return E_STATE;
 rc=mbedtls_base64_decode(pem,sizeof(pem)-1,&k,b64,n);if(rc)return rc;
 pem[k]=0;mbedtls_pk_free(&phone);mbedtls_pk_init(&phone);have_phone=0;
 rc=mbedtls_pk_parse_public_key(&phone,pem,k+1);if(!rc)have_phone=1;
 return rc;
}
/* Certyfikat jako base64 z PEM, gotowy do <data>. kind: 0 glowny, 1 radia, 2 telefonu. Zwraca dlugosc albo blad < 0. */
int CPT_Cert(T32 kind,T8*o,T32 cap){
 static T8 pem[4096];mbedtls_x509write_cert w;unsigned char serial=(unsigned char)(kind+1);size_t k=0;int rc;
 if(!ready||kind>2||(kind==2&&!have_phone))return E_STATE;
 mbedtls_x509write_crt_init(&w);mbedtls_x509write_crt_set_version(&w,MBEDTLS_X509_CRT_VERSION_3);mbedtls_x509write_crt_set_md_alg(&w,MBEDTLS_MD_SHA256);
 mbedtls_x509write_crt_set_subject_key(&w,kind==2?&phone:&key);mbedtls_x509write_crt_set_issuer_key(&w,&key);
 rc=mbedtls_x509write_crt_set_serial_raw(&w,&serial,1);
 if(!rc)rc=mbedtls_x509write_crt_set_issuer_name(&w,"CN=i40");
 if(!rc)rc=mbedtls_x509write_crt_set_subject_name(&w,kind==0?"CN=i40":kind==1?"CN=radio":"CN=phone");
 if(!rc)rc=mbedtls_x509write_crt_set_validity(&w,"20200101000000","20391231235959");      /* stale daty: zegar radia bywa zly */
 if(!rc)rc=mbedtls_x509write_crt_set_basic_constraints(&w,kind==0,-1);
 if(!rc&&kind)rc=mbedtls_x509write_crt_set_key_usage(&w,MBEDTLS_X509_KU_DIGITAL_SIGNATURE|MBEDTLS_X509_KU_KEY_ENCIPHERMENT);
 if(!rc)rc=mbedtls_x509write_crt_pem(&w,pem,sizeof(pem),mbedtls_ctr_drbg_random,&rng);
 mbedtls_x509write_crt_free(&w);if(rc)return rc;
 if(kind==1){mbedtls_x509_crt_free(&own);mbedtls_x509_crt_init(&own);rc=mbedtls_x509_crt_parse(&own,pem,strlen((char*)pem)+1);if(rc)return rc;}
 rc=mbedtls_base64_encode(o,cap,&k,pem,strlen((char*)pem));return rc?rc:(int)k;
}
int CPT_Close(void){if(live){mbedtls_ssl_free(&ssl);mbedtls_ssl_config_free(&conf);}live=done=0;error=0;in.head=in.used=out.head=out.used=0;return 0;}
int CPT_Open(void){
 static const int suites[]={MBEDTLS_TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256,MBEDTLS_TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384,0};int rc;
 if(!ready||!have_phone||!own.raw.p)return E_STATE;
 CPT_Close();mbedtls_ssl_init(&ssl);mbedtls_ssl_config_init(&conf);live=1;
 rc=mbedtls_ssl_config_defaults(&conf,MBEDTLS_SSL_IS_CLIENT,MBEDTLS_SSL_TRANSPORT_STREAM,MBEDTLS_SSL_PRESET_DEFAULT);
 /* Certyfikat telefonu jest wystawiony przez nas przy parowaniu; zamiast lancucha i nazwy porownujemy klucz w CPT_Step. */
 if(!rc){mbedtls_ssl_conf_authmode(&conf,MBEDTLS_SSL_VERIFY_NONE);mbedtls_ssl_conf_rng(&conf,mbedtls_ctr_drbg_random,&rng);mbedtls_ssl_conf_ciphersuites(&conf,suites);rc=mbedtls_ssl_conf_own_cert(&conf,&own,&key);}
 if(!rc)rc=mbedtls_ssl_setup(&ssl,&conf);
 if(!rc)rc=mbedtls_ssl_set_hostname(&ssl,0);
 if(rc){CPT_Close();return rc;}
 mbedtls_ssl_set_bio(&ssl,0,bio_out,bio_in,0);return 0;
}
int CPT_Feed(const T8*p,T32 n){return live&&!error?(int)put(&in,p,n):E_STATE;}
int CPT_Drain(T8*p,T32 n){return live?(int)get(&out,p,n):0;}
static int same_key(void){
 const mbedtls_x509_crt*c=mbedtls_ssl_get_peer_cert(&ssl);T8 a[600],b[600];int x,y;
 if(!c)return 0;
 x=mbedtls_pk_write_pubkey_der((mbedtls_pk_context*)&c->pk,a,sizeof(a));y=mbedtls_pk_write_pubkey_der(&phone,b,sizeof(b));
 return x>0&&x==y&&!memcmp(a+sizeof(a)-x,b+sizeof(b)-y,(size_t)x);
}
/* 0 = zestawione i telefon sprawdzony, -0x6900 = czeka na dane, inne < 0 = blad. */
int CPT_Step(void){
 int rc;if(!live||error)return error?error:E_STATE;
 if(done)return 0;
 rc=mbedtls_ssl_handshake(&ssl);
 if(!rc){if(same_key())done=1;else rc=E_PEER;}
 return keep(rc);
}
int CPT_Write(const T8*p,T32 n){return live&&done&&!error&&n<=16384?keep(mbedtls_ssl_write(&ssl,p,n)):E_STATE;}
int CPT_Read(T8*p,T32 n){return live&&done&&!error?keep(mbedtls_ssl_read(&ssl,p,n)):E_STATE;}

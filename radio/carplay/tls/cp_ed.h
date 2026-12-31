#ifndef CP_ED_H
#define CP_ED_H
void cp_x25519(unsigned char*q,const unsigned char*n,const unsigned char*p);          /* p = 0: punkt bazowy */
void cp_ed_public(unsigned char*pk,const unsigned char*seed);
void cp_ed_sign(unsigned char*sig,const unsigned char*m,unsigned n,const unsigned char*seed,const unsigned char*pk);
int cp_ed_check(const unsigned char*sig,const unsigned char*m,unsigned n,const unsigned char*pk);   /* 0 = podpis dobry */
void cp_sha512(unsigned char*o,const void*a,unsigned na,const void*b,unsigned nb,const void*c,unsigned nc);
#endif

#ifndef N57_DIAG_H
#define N57_DIAG_H
#include "core.h"
#define N57_DIAG_BYTES 512
#define N57_PROFILE_READS 26
typedef struct { unsigned char bytes[N57_DIAG_BYTES]; unsigned size, ack, nrc; } N57Response;
typedef struct {
 unsigned signal, size, offset, width, little, is_signed;
 unsigned char request[16], prefix[16]; unsigned prefix_size;
 double scale, add;
} N57Read;
typedef struct {
 unsigned target,tester,verified,count,match_size;
 unsigned char match[64];
 char name[64], evidence[96];
 N57Read reads[N57_PROFILE_READS];
} N57Profile;
/* Result: 0 positive, 1 negative, 2 timeout/EOF (possibly ACK-only), -1 malformed/I/O. */
int n57_query(unsigned port,unsigned target,unsigned tester,const unsigned char *req,
              unsigned size,const unsigned char *prefix,unsigned prefix_size,N57Response *out);
int n57_profile_load(const char *path,N57Profile *p,char *error,size_t cap);
int n57_decode(const N57Read *r,const unsigned char *bytes,unsigned size,double *value);
int n57_hex(const char *s,unsigned char *out,unsigned cap);
#endif

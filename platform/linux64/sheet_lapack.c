#include "sheet_lapack.h"
#include <dlfcn.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* liblapack.so.3 is the distro's conventional LP64 interface: int32
   Fortran INTEGER and binary64 DOUBLE PRECISION. ILP64 libraries are not
   interchangeable. The two entry points have no CHARACTER arguments. */
typedef void (*Getrf)(int *,int *,double *,int *,int *,int *);
typedef void (*Gesv)(int *,int *,double *,int *,int *,double *,int *,int *);
static struct {void *handle;Getrf getrf;Gesv gesv;} lapack;
int ar_lapack_available(void){
 if(lapack.handle)return 1;
 void *h=dlopen("liblapack.so.3",RTLD_NOW|RTLD_LOCAL);
 if(!h)return 0;
 void *f=dlsym(h,"dgetrf_"),*s=dlsym(h,"dgesv_");
 _Static_assert(sizeof(int)==4,"LP64 LAPACK integer");
 _Static_assert(sizeof(double)==8,"LP64 LAPACK double");
 _Static_assert(sizeof(f)==sizeof(Getrf)&&sizeof(s)==sizeof(Gesv),"Linux function pointer ABI");
 if(!f||!s){dlclose(h);return 0;}
 memcpy(&lapack.getrf,&f,sizeof f);memcpy(&lapack.gesv,&s,sizeof s);
 lapack.handle=h;return 1;
}
static int valid(unsigned n){return n>0&&n<=(unsigned)INT_MAX;}
int ar_lapack_det(double *a,unsigned n,double *out){
 if(!a||!out||!valid(n))return AR_LAPACK_FAILED;
 if(!ar_lapack_available())return AR_LAPACK_UNAVAILABLE;
 int N=(int)n,info=0,*p=malloc((size_t)n*sizeof *p);
 if(!p)return AR_LAPACK_FAILED;
 lapack.getrf(&N,&N,a,&N,p,&info);
 int ok=info>=0;
 if(info>0)*out=0; /* Singular determinant is zero, not a formula error. */
 if(!info){
  /* Keep a normalized mantissa and summed exponent to avoid avoidable
     over/underflow from multiplying diagonals in arbitrary order. */
  double mant=1;long long exponent=0;
  for(unsigned i=0;i<n;i++){
   double d=a[(size_t)i*n+i];int e,k;
   if(!isfinite(d)||p[i]<(int)i+1||p[i]>N){ok=0;break;}
   double m=frexp(d,&e);if(p[i]!=(int)i+1)m=-m;
   mant=frexp(mant*m,&k);exponent+=e+k;
  }
  if(ok){
   if(exponent>INT_MAX)ok=0;
   else{*out=exponent<INT_MIN?copysign(0,mant):scalbn(mant,(int)exponent);ok=isfinite(*out);}
  }
 }
 free(p);return ok?AR_LAPACK_OK:AR_LAPACK_FAILED;
}
int ar_lapack_inverse_element(double *a,unsigned n,unsigned row,unsigned col,double *out){
 if(!a||!out||!valid(n)||row>=n||col>=n)return AR_LAPACK_FAILED;
 if(!ar_lapack_available())return AR_LAPACK_UNAVAILABLE;
 int N=(int)n,one=1,info=0,*p=malloc((size_t)n*sizeof *p);
 double *b=calloc(n,sizeof *b);
 if(!p||!b){free(p);free(b);return AR_LAPACK_FAILED;}
 /* The requested column of A^-1 is the solution to A x = e_col. */
 b[col]=1;lapack.gesv(&N,&one,a,&N,p,b,&N,&info);
 int ok=!info;
 for(unsigned i=0;ok&&i<n;i++)ok=isfinite(b[i]);
 if(ok)*out=b[row];
 free(b);free(p);return ok?AR_LAPACK_OK:AR_LAPACK_FAILED;
}

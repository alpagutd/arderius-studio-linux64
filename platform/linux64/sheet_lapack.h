#ifndef ARD_SHEET_LAPACK_H
#define ARD_SHEET_LAPACK_H
/* Distribution LP64 LAPACK, loaded only on advanced matrix requests.
   Matrices are temporary dense column-major doubles. */
enum { AR_LAPACK_OK=1, AR_LAPACK_FAILED=0, AR_LAPACK_UNAVAILABLE=-1 };
int ar_lapack_available(void);
int ar_lapack_det(double *a,unsigned n,double *out);
int ar_lapack_inverse_element(double *a,unsigned n,unsigned row,unsigned col,double *out);
#endif

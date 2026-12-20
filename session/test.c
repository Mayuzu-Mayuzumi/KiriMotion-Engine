// SPDX-License-Identifier: MPL-2.0
#include "AuthorizedSet.h"
#include <assert.h>
struct KMVerifiedArchive { int status; };
static struct KMVerifiedArchive a,b;
static int verdict,calls,change;
int32_t km_verified_status(const KMVerifiedArchive *h){ return h->status; }
static int check(const char *root,const char *exe,const char *const *names,KMVerifiedArchive *const *h,size_t n) {
    assert(root && exe && names && n==2 && h[0]==&a && h[1]==&b);
    calls++;
    if(change)b.status=-18;
    return verdict;
}
int main(void) {
    const char *names[]={"data.xp3","sound.xp3"};
    KMVerifiedArchive *h[]={&a,&b};
#define RUN(fn) km_authorize_verified_set(fn,"folder","demo.exe",names,h,2)
    assert(RUN(NULL)==-10);
    b.status=-16;
    assert(RUN(check)==-16 && calls==0);
    b.status=0;
    for(verdict=-1;verdict<=2;verdict++) {
        assert(RUN(check)==(verdict==1 ? 0 : -19));
    }
    verdict=1;change=1;
    assert(RUN(check)==-18 && calls==5);
    return 0;
}

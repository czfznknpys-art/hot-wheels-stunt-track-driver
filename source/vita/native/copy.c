/* Stand-in for the kernel memcpy import for CPU-only tests. */
void *test_copy(unsigned char *dst,const unsigned char *src,unsigned n) {
    for(unsigned i=0;i<n;i++)dst[i]=src[i];
    return dst;
}

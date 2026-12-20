/* RHMI Parcel: two-byte type followed by big-endian UInt32.
 * Also accept the numeric UTF-16 string form with an optional length. */
static unsigned cic_language(const unsigned char *b,int n)
{
    unsigned v=0;
    int i;
    if(n<4 || n>16 || n%2)return 0;
    if(n==6 && !b[2] && !b[3] && !b[4] && b[5]<48)return b[5];
    if(n==4 && !b[0] && !b[1] && !b[2] && b[3]<48)return b[3];
    for(i=2;i<n && !b[i] && b[i+1]<10;i+=2){}
    for(;i<n;i+=2){
        if(!b[i] && !b[i+1] && i+2==n)break;
        if(b[i] || b[i+1]<'0' || b[i+1]>'9')return 0;
        v=v*10+b[i+1]-'0';
        if(v>255)return 0;
    }
    return v;
}
